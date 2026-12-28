// HSMS-SS (이더넷 SECS 통신). 장비(수신 대기)와 서버(먼저 접속) 양쪽 모두 가능.
#include "link.hpp"

#include <cstring>

namespace gem {

const char* nameOf(LinkState s) { return s == LinkState::Selected ? "Selected" : s == LinkState::Connected ? "Connected" : "NotConnected"; }
const char* nameOf(Fail f) { switch (f) { case Fail::NotSelected: return "NotSelected"; case Fail::T3Timeout: return "T3Timeout"; case Fail::Aborted: return "Aborted"; case Fail::Rejected: return "Rejected"; default: return "Disconnected"; } }

// ---------------- 소켓 ----------------
namespace { struct Wsa { Wsa() { WSADATA d; WSAStartup(MAKEWORD(2, 2), &d); } }; }
static void useSockets() { static Wsa w; (void)w; }
std::string socketError(int code) { return system((DWORD)code); }
bool waitReadable(SOCKET s, int ms) { fd_set r; FD_ZERO(&r); FD_SET(s, &r); timeval t = { ms / 1000, ms % 1000 * 1000 }; return select(0, &r, 0, 0, &t) != 0; } // 오류도 "읽을 것이 있음"으로 돌려주고 읽을 때 드러나게 한다
static sockaddr_in address(const std::string& ip, int port) { useSockets(); sockaddr_in a; std::memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons((u_short)port); if (inet_pton(AF_INET, ip.c_str(), &a.sin_addr) != 1) throw Error("IP 주소가 아님: " + ip); return a; }
static SOCKET newSocket() { return WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP, 0, 0, WSA_FLAG_OVERLAPPED | WSA_FLAG_NO_HANDLE_INHERIT); }
SOCKET acceptFrom(SOCKET l) { const SOCKET s = accept(l, 0, 0); if (s != INVALID_SOCKET) SetHandleInformation((HANDLE)s, HANDLE_FLAG_INHERIT, 0); return s; }
void cutOff(SOCKET s) { shutdown(s, SD_BOTH); CancelIoEx((HANDLE)s, 0); } // shutdown만으로는 이미 막혀 있는 send가 돌아오지 않는다. 그 뒤에 시작한 send는 shutdown 때문에 바로 실패한다
SOCKET connectTo(const std::string& ip, int port, int ms, const std::atomic<bool>& stopping)
{
    sockaddr_in a = address(ip, port); SOCKET s = newSocket(); if (s == INVALID_SOCKET) throw Error(socketError(WSAGetLastError())); u_long on = 1; ioctlsocket(s, FIONBIO, &on);
    int e = connect(s, (sockaddr*)&a, sizeof a) == 0 ? 0 : WSAGetLastError();
    if (e == WSAEWOULDBLOCK) { const int64 due = monotonicMs() + ms; int n = 0; while (n == 0 && !stopping && monotonicMs() < due) { fd_set w, x; FD_ZERO(&w); FD_SET(s, &w); FD_ZERO(&x); FD_SET(s, &x); timeval t = { 0, 100000 }; n = select(0, 0, &w, &x, &t); } if (n == 0) e = WSAETIMEDOUT; else { int len = sizeof e; e = 0; getsockopt(s, SOL_SOCKET, SO_ERROR, (char*)&e, &len); } }
    if (e != 0) { closesocket(s); throw Error(e == WSAETIMEDOUT ? "접속 시간 초과" : socketError(e)); } on = 0; ioctlsocket(s, FIONBIO, &on); return s;
}
SOCKET listenOn(const std::string& ip, int port, int& bound)
{
    sockaddr_in a = address(ip, port); SOCKET s = newSocket(); if (s == INVALID_SOCKET) throw Error(socketError(WSAGetLastError())); BOOL yes = TRUE; setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (char*)&yes, sizeof yes);
    if (bind(s, (sockaddr*)&a, sizeof a) != 0 || listen(s, 16) != 0) { int e = WSAGetLastError(); closesocket(s); throw Error("포트 " + str(port) + "를 열 수 없음: " + socketError(e)); } int n = sizeof a; getsockname(s, (sockaddr*)&a, &n); bound = ntohs(a.sin_port); return s;
}
static std::string peerName(SOCKET s) { sockaddr_in a; int n = sizeof a; char b[64] = "?"; if (getpeername(s, (sockaddr*)&a, &n) != 0 || !inet_ntop(AF_INET, &a.sin_addr, b, sizeof b)) return "?"; return std::string(b) + ":" + str((int)ntohs(a.sin_port)); }

// ---------------- 연결 ----------------
namespace {

const int64 NEVER = INT64_MAX;
struct Link // 소켓은 이 객체를 쓰는 스레드가 모두 끝났을 때 닫힌다. 닫힌 번호를 다른 연결이 이어 받는 일을 막는다
{
    SOCKET sock; std::string remote; std::mutex sending, control; std::atomic<bool> selected{ false }, closed{ false }, probe{ false }; int64 connectedAt = monotonicMs(); std::atomic<int64> lastLinktest{ monotonicMs() }, lastByte{ monotonicMs() }; std::uint32_t controlSys = 0; int64 controlDue = NEVER;
    explicit Link(SOCKET s) : sock(s), remote(peerName(s)) {} ~Link() { closesocket(sock); }
    Link(const Link&) = delete; Link& operator=(const Link&) = delete;
};
typedef std::shared_ptr<Link> LinkP;

class Hsms : public SecsLink, public std::enable_shared_from_this<Hsms>
{
    std::shared_ptr<const HsmsSettings> settings; Threads& threads; PendingTable pending; Queue<Message> inbox{ 20000 }; std::mutex linkLock; LinkP link; std::atomic<std::uint32_t> sys{ (std::uint32_t)GetTickCount64() & 0xFFFFF }; std::atomic<bool> stopping{ false }; Signal stopped; std::mutex gate; SOCKET listener = INVALID_SOCKET; std::atomic<bool> wanted{ true }, started{ false }, listening{ false }; std::atomic<int> bound{ 0 }; // gate: listener를 여닫을 때. 닫는 것은 linkLoop만 한다

public:
    Hsms(const HsmsSettings& s, Threads& t) : settings(std::make_shared<const HsmsSettings>(s)), threads(t), bound(s.port) {}
    LinkState state() override { LinkP l = current(); return !l ? LinkState::NotConnected : l->selected ? LinkState::Selected : LinkState::Connected; }
    int boundPort() override { return bound; }
    void start() override
    {
        auto me = shared_from_this(); useSockets(); if (wanted) openPort(); started = true; threads.run([me] { me->linkLoop(); }); threads.run([me] { me->monitorLoop(); }); threads.run([me] { me->dispatchLoop(); });
    }
    void enable(bool on) override
    {
        if (on) { wanted = true; try { if (started) openPort(); } catch (const std::exception&) { wanted = false; throw; } return; } wanted = false; LinkP l = current(); if (l) part(l, "통신을 끔"); for (int i = 0; i < 100 && listening && !stopping; i++) Sleep(10); // 돌아온 뒤에는 포트가 닫혀 있다
    }
    void change(const HsmsSettings& s) override { std::atomic_store(&settings, std::make_shared<const HsmsSettings>(s)); bound = s.port; }
    Message request(int s, int f, const Item& body) override
    {
        LinkP l = current(); if (!l || !l->selected) throw RequestError(Fail::NotSelected, "연결되지 않음"); std::uint32_t id = ++sys; auto p = std::make_shared<Pending>(); p->stream = s; p->function = f; p->link = l; p->header = head(conf()->deviceId, s | 0x80, f, 0, id);
        pending.add(id, p); struct Remove { PendingTable& t; std::uint32_t id; ~Remove() { t.remove(id); } } remove = { pending, id };
        post(l, s, f, true, id, body); if (l->closed) pending.fail(id, RequestError(Fail::Disconnected, "연결 끊김", p->header));
        if (!p->done.wait(conf()->t3)) { if (pending.remove(id)) throw RequestError(Fail::T3Timeout, "S" + str(s) + "F" + str(f) + " 응답 없음(T3)", p->header); p->done.wait(1000); } if (p->error) throw *p->error; return p->reply;
    }
    void giveUp(int s, int f) override { pending.giveUp(s, f); }
    void send(int s, int f, const Item& body) override { LinkP l = current(); if (!l || !l->selected) throw RequestError(Fail::NotSelected, "연결되지 않음"); post(l, s, f, false, ++sys, body); }
    void reply(const Message& m, int function, const Item& body) override { LinkP l = std::static_pointer_cast<Link>(m.from); if (!m.wait || l->closed) return; try { post(l, m.stream, function, false, m.system, body); } catch (const RequestError&) {} }
    void sendError(int function, const Header& h) override { LinkP l = current(); if (l && l->selected) sendS9(l, function, h); }
    void sendErrorFor(const Message& m, int function) override { LinkP l = std::static_pointer_cast<Link>(m.from); if (!l->closed) sendS9(l, function, m.header); }
    void stop() override
    {
        if (stopping.exchange(true)) return; stopped.set(); LinkP l = current(); if (l) part(l, "프로그램 종료"); inbox.close();
    }

private:
    LinkP current() { std::lock_guard<std::mutex> g(linkLock); return link; }
    std::shared_ptr<const HsmsSettings> conf() const { return std::atomic_load(&settings); }
    void openPort() { std::lock_guard<std::mutex> g(gate); const auto c = conf(); if (c->active || listener != INVALID_SOCKET) return; int p = 0; listener = listenOn(c->ip, bound, p); bound = p; listening = true; }
    void part(const LinkP& l, const std::string& why) // 끊겠다고 알리고 끊는다. 다른 스레드가 보내다 막혀 있으면 알리지 않고 끊는다
    {
        if (l->selected && l->sending.try_lock()) { l->sending.unlock(); DWORD t = 1000; setsockopt(l->sock, SOL_SOCKET, SO_SNDTIMEO, (char*)&t, sizeof t); try { control(l, 9, 0, ++sys, 0xFFFF); } catch (const Error&) {} } close(l, why);
    }
    void linkLoop()
    {
        auto me = shared_from_this(); std::string said;
        while (!stopping)
        {
            const bool active = conf()->active; SOCKET at; { std::lock_guard<std::mutex> g(gate); if ((!wanted || active) && listener != INVALID_SOCKET) { closesocket(listener); listener = INVALID_SOCKET; listening = false; } at = listener; }
            if (!wanted) { if (stopped.wait(50)) break; continue; } if (active) { callOut(); continue; }
            if (at == INVALID_SOCKET) { try { openPort(); said.clear(); } catch (const std::exception& e) { if (said != e.what()) say(e.what()); said = e.what(); stopped.wait(1000); } continue; }
            if (!waitReadable(at, 200)) continue; SOCKET s = acceptFrom(at); if (s == INVALID_SOCKET) { say("접속 대기 오류: " + socketError(WSAGetLastError())); if (stopped.wait(1000)) break; continue; }
            LinkP cur = current(); if (cur) { say("추가 접속 거절(이미 연결됨): " + peerName(s)); cur->probe = true; closesocket(s); continue; } // 이미 연결 중이면 새 접속은 거절하고, 기존 연결이 살아 있는지 바로 확인한다
            LinkP l; try { l = open(s); threads.run([me, l] { me->receiveLoop(l); }); } catch (const std::exception& e) { say(std::string("접속을 받지 못함: ") + e.what()); if (!l) { l = current(); if (l && l->sock != s) l.reset(); } if (l) close(l, e.what()); else closesocket(s); if (stopped.wait(200)) break; }
        }
        std::lock_guard<std::mutex> g(gate); if (listener != INVALID_SOCKET) closesocket(listener); listener = INVALID_SOCKET; listening = false;
    }
    void callOut()
    {
        const auto c = conf(); try { LinkP l = open(connectTo(c->ip, c->port, c->t6, stopping)); std::uint32_t id = ++sys; { std::lock_guard<std::mutex> g(l->control); l->controlSys = id; l->controlDue = monotonicMs() + c->t6; } control(l, 1, 0, id, 0xFFFF); receiveLoop(l); }
        catch (const std::exception& e) { if (!stopping && wanted) say(std::string("접속 실패: ") + e.what()); }
        for (int64 due = monotonicMs() + c->t5; wanted && !stopping && monotonicMs() < due;) stopped.wait(std::min<int64>(100, due - monotonicMs()));
    }
    LinkP open(SOCKET s)
    {
        BOOL yes = TRUE; setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (char*)&yes, sizeof yes); DWORD t = (DWORD)std::max(conf()->sendTimeout, conf()->t6); setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (char*)&t, sizeof t); LinkP l = std::make_shared<Link>(s); { std::lock_guard<std::mutex> g(linkLock); link = l; } changed(LinkState::Connected, l->remote); if (!wanted) close(l, "통신을 끔"); return l; // 여는 사이에 껐으면 바로 닫는다
    }
    void close(const LinkP& l, const std::string& why)
    {
        { std::lock_guard<std::mutex> g(linkLock); if (l->closed) return; l->closed = true; if (link == l) link = nullptr; } cutOff(l->sock); pending.failAll(l.get(), "연결 끊김: " + why); changed(LinkState::NotConnected, why);
    }
    void readExact(Link& l, char* b, std::size_t n, bool idle) // 메시지 중간에서만 T8을 적용한다
    {
        int64 due = monotonicMs() + conf()->t8;
        while (n > 0)
        {
            if (l.closed || stopping) throw Error("연결이 닫힘"); if (!waitReadable(l.sock, 200)) { if (!idle && monotonicMs() > due) throw Error("T8 시간 초과(메시지가 중간에 멈춤)"); continue; }
            int r = recv(l.sock, b, (int)std::min(n, (std::size_t)1 << 20), 0); if (r == 0) throw Error("상대가 연결을 닫음"); if (r < 0) throw Error(socketError(WSAGetLastError())); b += r; n -= r; idle = false; l.lastByte = monotonicMs(); due = monotonicMs() + conf()->t8;
        }
    }
    void receiveLoop(const LinkP& l)
    {
        std::string why = "종료";
        try
        {
            while (!l->closed)
            {
                byte len[4]; readExact(*l, (char*)len, 4, true); std::uint32_t n = (std::uint32_t)len[0] << 24 | (std::uint32_t)len[1] << 16 | (std::uint32_t)len[2] << 8 | len[3]; if (n < 10) throw Error("잘못된 길이 " + str(n));
                Header h; readExact(*l, (char*)h.data(), 10, false); if (n > conf()->maxBytes) { if (l->selected && h[5] == 0) sendS9(l, 11, h); throw Error("메시지가 너무 큼 " + str(n)); }
                std::string body(n - 10, 0); if (n > 10) readExact(*l, &body[0], body.size(), false); if (!onFrame(l, h, body)) { why = "상대가 종료 요청"; break; }
            }
        }
        catch (const std::exception& e) { why = e.what(); }
        close(l, why);
    }
    bool onFrame(const LinkP& l, const Header& h, const std::string& body)
    {
        const int type = h[5], session = h[0] << 8 | h[1]; const std::uint32_t id = systemBytes(h.data()); if (h[4] != 0) { control(l, 7, 2, id, session, h[4]); return true; }
        switch (type)
        {
            case 0: return onData(l, h, body, id, session);
            case 1: { bool was = l->selected; control(l, 2, was ? 1 : 0, id, session); if (!was) select(l); return true; }
            case 2: { std::lock_guard<std::mutex> g(l->control); if (id != l->controlSys) return true; l->controlDue = NEVER; } if (h[3] != 0 && h[3] != 1) throw Error("Select 거절 " + str((int)h[3])); select(l); return true;
            case 3: control(l, 4, l->selected ? 0 : 1, id, session); return !l->selected; // 단일 세션이므로 해제 = 종료
            case 5: control(l, 6, 0, id, session); return true;
            case 6: { std::lock_guard<std::mutex> g(l->control); if (id == l->controlSys) l->controlDue = NEVER; return true; }
            case 7: say("상대가 메시지를 거절함, 이유 " + str((int)h[3])); pending.fail(id, RequestError(Fail::Rejected, "HSMS Reject " + str((int)h[3]))); return true;
            case 9: return false;
            case 4: return true;
            default: control(l, 7, 1, id, session, type); return true;
        }
    }
    void select(const LinkP& l) { l->selected = true; l->lastLinktest = monotonicMs(); changed(LinkState::Selected, l->remote); }
    bool onData(const LinkP& l, const Header& h, const std::string& body, std::uint32_t id, int session)
    {
        if (!l->selected) { control(l, 7, 4, id, session, 0); return true; } Message m; m.header = h; m.stream = h[2] & 0x7F; m.wait = (h[2] & 0x80) != 0; m.function = h[3]; m.system = id; m.from = l; const bool primary = (m.function & 1) == 1;
        if (conf()->checkDeviceId && (session & 0x7FFF) != conf()->deviceId && m.stream != 9) { say("장비 번호가 다름: " + str(session & 0x7FFF)); if (primary) sendS9(l, 1, h); return true; }
        try { m.body = Item::decode(body); }
        catch (const FormatError& e) { say(m.name() + " 본문 해석 실패: " + e.what()); if (m.stream != 9) sendS9(l, 7, h); if (!primary) pending.fail(id, RequestError(Fail::Rejected, "응답 본문 해석 실패")); return true; }
        tell("RECV", m); if (m.stream == 9 && m.body && m.body.type() == Fmt::B && m.body.raw().size() == 10) { Header bad; std::memcpy(bad.data(), m.body.raw().data(), 10); pending.fail(systemBytes(bad.data()), RequestError(Fail::Rejected, "상대가 " + m.name() + " 로 거부", bad)); }
        if (primary) { if (!inbox.put(m, 5000)) throw Error("처리하지 못한 메시지가 너무 많음"); return true; }
        auto p = pending.find(id); if (!p || (p->stream != m.stream && m.function != 0)) { say("짝이 없는 응답 " + m.name() + " (늦게 도착했을 수 있음)"); return true; }
        if (m.function == 0) pending.fail(id, RequestError(Fail::Aborted, "상대가 거래 취소(" + m.name() + ")", p->header)); else if (m.function != p->function + 1) say("예상과 다른 응답 " + m.name()); else if (pending.remove(id)) { p->reply = m; p->done.set(); } return true;
    }
    void dispatchLoop()
    {
        Message m; while (inbox.take(m)) { if (std::static_pointer_cast<Link>(m.from)->closed || !onPrimary) continue; try { onPrimary(m); } catch (const std::exception& e) { say(m.name() + " 처리 오류: " + e.what()); } }
    }
    void monitorLoop()
    {
        while (!stopped.wait(100))
        {
            LinkP l = current(); if (!l) continue; const int64 now = monotonicMs();
            try
            {
                if (!l->selected && now - l->connectedAt > conf()->t7) { close(l, "T7 시간 초과(Select 없음)"); continue; } bool late, idle; { std::lock_guard<std::mutex> g(l->control); late = now > l->controlDue && now - l->lastByte > conf()->t6; idle = l->controlDue == NEVER; } if (late) { close(l, "T6 시간 초과(응답 없음)"); continue; }
                if (l->selected && idle && (l->probe || (conf()->linktest > 0 && now - l->lastLinktest > conf()->linktest))) { l->probe = false; l->lastLinktest = now; std::uint32_t id = ++sys; { std::lock_guard<std::mutex> g(l->control); l->controlSys = id; l->controlDue = now + conf()->t6; } control(l, 5, 0, id, 0xFFFF); std::lock_guard<std::mutex> g(l->control); if (l->controlDue != NEVER) l->controlDue = monotonicMs() + conf()->t6; } // 큰 메시지를 보내는 중이면 그것이 끝난 뒤에 나간다. 나간 때부터 잰다
            }
            catch (const std::exception& e) { say(std::string("감시 오류: ") + e.what()); }
        }
    }

    static Header head(int session, int b2, int b3, int type, std::uint32_t id) { Header h = { { (byte)(session >> 8), (byte)session, (byte)b2, (byte)b3, 0, (byte)type, (byte)(id >> 24), (byte)(id >> 16), (byte)(id >> 8), (byte)id } }; return h; }
    void control(const LinkP& l, int type, int b3, std::uint32_t id, int session, int b2 = 0) { write(l, head(session, b2, b3, type, id), ""); }
    void write(const LinkP& l, const Header& h, const std::string& body)
    {
        std::uint32_t n = (std::uint32_t)(10 + body.size()); std::string f; f.reserve(4 + n); for (int shift = 24; shift >= 0; shift -= 8) f.push_back((char)(n >> shift)); f.append((const char*)h.data(), 10); f += body; std::string why;
        { std::lock_guard<std::mutex> g(l->sending); for (std::size_t p = 0; p < f.size();) { int k = l->closed ? 0 : ::send(l->sock, f.data() + p, (int)std::min(f.size() - p, (std::size_t)1 << 20), 0); if (k <= 0) { why = "전송 실패: " + (l->closed ? std::string("연결이 닫힘") : socketError(WSAGetLastError())); break; } p += k; } }
        if (!why.empty()) { close(l, why); throw RequestError(Fail::Disconnected, why, h); }
    }
    void post(const LinkP& l, int s, int f, bool w, std::uint32_t id, const Item& body)
    {
        Message m; m.header = head(conf()->deviceId, s | (w ? 0x80 : 0), f, 0, id); m.stream = s; m.function = f; m.wait = w; m.system = id; m.body = body; m.from = l; std::string bytes = Item::encode(body); tell("SEND", m); write(l, m.header, bytes);
    }
    void sendS9(const LinkP& l, int f, const Header& h) { try { post(l, 9, f, false, ++sys, Item::B(std::string((const char*)h.data(), 10))); } catch (const RequestError&) {} }
};

} // namespace

std::shared_ptr<SecsLink> makeHsms(const HsmsSettings& s, Threads& t) { return std::make_shared<Hsms>(s, t); }

} // namespace gem
