// SECS-I (직렬 통신, RS-232). 한 번에 한쪽만 보낸다: ENQ → EOT → 블록(본문 최대 244바이트) → ACK
#include "link.hpp"

#include <cstring>

namespace gem {
namespace {

/// 글자가 오가는 길: 직렬 포트 또는 TCP
struct Wire { virtual ~Wire() {} virtual int read(byte* b, int n) = 0; virtual void write(const byte* b, int n) = 0; virtual void close() = 0; }; // read: 받은 수, 0이면 아직 없음, 끊기면 Error
struct TcpWire : Wire
{
    SOCKET s; std::atomic<bool> closed{ false }; explicit TcpWire(SOCKET x) : s(x) { BOOL yes = TRUE; setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (char*)&yes, sizeof yes); DWORD t = 5000; setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (char*)&t, sizeof t); } ~TcpWire() { closesocket(s); } TcpWire(const TcpWire&) = delete; TcpWire& operator=(const TcpWire&) = delete;
    int read(byte* b, int n) override { if (closed) throw Error("포트 닫힘"); if (!waitReadable(s, 200)) return 0; int r = recv(s, (char*)b, n, 0); if (r > 0) return r; throw Error(r == 0 ? "상대가 연결을 닫음" : socketError(WSAGetLastError())); }
    void write(const byte* b, int n) override { while (n > 0) { int k = closed ? 0 : ::send(s, (const char*)b, n, 0); if (k <= 0) throw Error("쓰기 실패"); b += k; n -= k; } }
    void close() override { if (!closed.exchange(true)) cutOff(s); }
};
struct ComWire : Wire
{
    HANDLE h, re, we; std::atomic<bool> closed{ false };
    ComWire(const std::string& port, int baud)
    {
        h = CreateFileW(wide("\\\\.\\" + port).c_str(), GENERIC_READ | GENERIC_WRITE, 0, 0, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, 0); if (h == INVALID_HANDLE_VALUE) throw Error(system(GetLastError()));
        DCB d; std::memset(&d, 0, sizeof d); d.DCBlength = sizeof d; COMMTIMEOUTS t = { MAXDWORD, MAXDWORD, 200, 0, 5000 }; bool ok = GetCommState(h, &d) != 0; // 8비트, 패리티 없음, 정지 1비트, 흐름 제어 없음. 글자가 오면 바로, 없으면 0.2초 뒤에 돌아온다
        if (ok) { d.BaudRate = (DWORD)baud; d.ByteSize = 8; d.Parity = NOPARITY; d.StopBits = ONESTOPBIT; d.fBinary = TRUE; d.fParity = d.fOutxCtsFlow = d.fOutxDsrFlow = d.fDsrSensitivity = d.fOutX = d.fInX = d.fErrorChar = d.fNull = d.fAbortOnError = FALSE; d.fDtrControl = DTR_CONTROL_ENABLE; d.fRtsControl = RTS_CONTROL_ENABLE; ok = SetCommState(h, &d) && SetCommTimeouts(h, &t); }
        if (!ok) { std::string e = system(GetLastError()); CloseHandle(h); throw Error(e); } PurgeComm(h, PURGE_RXCLEAR | PURGE_TXCLEAR); re = CreateEventW(0, TRUE, FALSE, 0); we = CreateEventW(0, TRUE, FALSE, 0);
    }
    ~ComWire() { CloseHandle(h); CloseHandle(re); CloseHandle(we); } ComWire(const ComWire&) = delete; ComWire& operator=(const ComWire&) = delete;
    int read(byte* b, int n) override { if (closed) throw Error("포트 닫힘"); OVERLAPPED o; std::memset(&o, 0, sizeof o); o.hEvent = re; DWORD k = 0; if (!ReadFile(h, b, (DWORD)n, 0, &o) && GetLastError() != ERROR_IO_PENDING) throw Error(system(GetLastError())); if (!GetOverlappedResult(h, &o, &k, TRUE)) throw Error(system(GetLastError())); return (int)k; }
    void write(const byte* b, int n) override { OVERLAPPED o; std::memset(&o, 0, sizeof o); o.hEvent = we; DWORD k = 0; if (closed || (!WriteFile(h, b, (DWORD)n, 0, &o) && GetLastError() != ERROR_IO_PENDING) || !GetOverlappedResult(h, &o, &k, TRUE) || (int)k != n) throw Error("쓰기 실패"); }
    void close() override { if (!closed.exchange(true)) CancelIoEx(h, 0); }
};
struct Broken : Error { Broken() : Error("포트 닫힘") {} };

class SecsI : public SecsLink, public std::enable_shared_from_this<SecsI>
{
    enum { ENQ = 5, EOT = 4, ACK = 6, NAK = 21, BlockData = 244 };
    struct Job { std::vector<std::string> blocks; std::size_t next = 0; std::atomic<bool> failed{ false }; Signal sent; };
    struct Part { std::string data; int block = 0; int64 at = 0; };

    const SecsISettings cfg; Threads& threads; std::mutex io; std::condition_variable moved; std::deque<byte> rx; std::deque<std::shared_ptr<Job> > tx; PendingTable pending; Queue<Message> inbox{ 20000 }; std::map<std::string, Part> parts;
    std::shared_ptr<Wire> wire; std::string last; int64 lastAt = 0; std::atomic<std::uint32_t> sys{ (std::uint32_t)GetTickCount64() & 0xFFFFF }; bool broken = true, faulted = false; std::atomic<bool> stopping{ false }, wanted{ true }; std::atomic<int> now{ (int)LinkState::NotConnected }; Signal stopped;

public:
    SecsI(const SecsISettings& s, Threads& t) : cfg(s), threads(t) {}
    LinkState state() override { return (LinkState)now.load(); }
    int boundPort() override { return 0; }
    void start() override { auto me = shared_from_this(); threads.run([me] { me->portLoop(); }); threads.run([me] { me->dispatchLoop(); }); }
    void enable(bool on) override { wanted = on; if (!on) breakWire(); }
    Message request(int s, int f, const Item& body) override
    {
        if (state() != LinkState::Selected) throw RequestError(Fail::NotSelected, "연결되지 않음"); std::uint32_t id = ++sys; auto p = std::make_shared<Pending>(); p->stream = s; p->function = f; p->header = head(s, f, true, id); pending.add(id, p); struct Remove { PendingTable& t; std::uint32_t id; ~Remove() { t.remove(id); } } remove = { pending, id };
        auto j = post(s, f, true, id, body); j->sent.wait(); if (j->failed) { if (p->done.isSet() && p->error) throw *p->error; throw RequestError(Fail::Disconnected, "전송 실패: 상대가 응답하지 않음", p->header); }
        if (!p->done.wait(cfg.t3)) { if (pending.remove(id)) throw RequestError(Fail::T3Timeout, "S" + str(s) + "F" + str(f) + " 응답 없음(T3)", p->header); p->done.wait(1000); } if (p->error) throw *p->error; return p->reply;
    }
    void giveUp(int s, int f) override { pending.giveUp(s, f); }
    void send(int s, int f, const Item& body) override { if (state() != LinkState::Selected) throw RequestError(Fail::NotSelected, "연결되지 않음"); auto j = post(s, f, false, ++sys, body); j->sent.wait(); if (j->failed) throw RequestError(Fail::Disconnected, "전송 실패: 상대가 응답하지 않음"); }
    void reply(const Message& m, int function, const Item& body) override { if (m.wait) try { post(m.stream, function, false, m.system, body); } catch (const RequestError&) {} }
    void sendError(int function, const Header& h) override { s9(function, h); }
    void sendErrorFor(const Message& m, int function) override { s9(function, m.header); }
    void drain(int64 ms) override { std::shared_ptr<Job> j; { std::lock_guard<std::mutex> l(io); if (tx.empty()) return; j = tx.back(); } j->sent.wait(ms); }
    void stop() override { if (stopping.exchange(true)) return; stopped.set(); breakWire(); inbox.close(); }

private:
    // ---------------- 포트 ----------------
    std::shared_ptr<Wire> open()
    {
        if (!same(cfg.port.substr(0, 4), "tcp:")) return std::make_shared<ComWire>(cfg.port, cfg.baud); auto a = split(cfg.port, ':'); int64 port; if (a.size() != 3 || !parseInt(a[2], port)) throw Error("tcp:주소:포트 형식이어야 합니다"); return std::make_shared<TcpWire>(connectTo(a[1], (int)port, 5000, stopping));
    }
    void portLoop()
    {
        std::string said; auto me = shared_from_this();
        while (!stopping)
        {
            if (!wanted) { if (stopped.wait(50)) return; continue; } std::shared_ptr<Wire> w; try { w = open(); said.clear(); } catch (const std::exception& e) { if (said != e.what()) say("포트를 열 수 없음(" + cfg.port + "): " + e.what()); said = e.what(); if (stopped.wait(cfg.reopen)) return; continue; }
            { std::lock_guard<std::mutex> l(io); if (stopping) return; if (!wanted) continue; rx.clear(); broken = false; wire = w; } // stop()이나 enable(false)이 이미 지나갔으면 이 포트를 닫아 줄 곳이 없다
            last.clear(); parts.clear(); faulted = false; std::thread line; try { line = std::thread([me] { me->lineLoop(); }); } catch (const std::exception& e) { say(std::string("직렬 통신을 시작하지 못함: ") + e.what()); breakWire(); if (stopped.wait(1000)) return; continue; } now = (int)LinkState::Selected; changed(LinkState::Selected, cfg.port); std::string why;
            try { byte b[512]; while (true) { int n = w->read(b, sizeof b); std::lock_guard<std::mutex> l(io); if (broken) throw Broken(); if (n > 0) { rx.insert(rx.end(), b, b + n); moved.notify_all(); } } } catch (const std::exception& e) { why = e.what(); }
            breakWire(); line.join(); dropAll(why); now = (int)LinkState::NotConnected; changed(LinkState::NotConnected, why); if (stopped.wait(1000)) return;
        }
    }
    void breakWire() { std::shared_ptr<Wire> w; { std::lock_guard<std::mutex> l(io); broken = true; w.swap(wire); } moved.notify_all(); if (w) w->close(); }
    void dropAll(const std::string& why) { { std::lock_guard<std::mutex> l(io); while (!tx.empty()) { tx.front()->failed = true; tx.front()->sent.set(); tx.pop_front(); } } pending.failAll(0, "연결 끊김: " + why); }

    // ---------------- 한 줄을 번갈아 쓰기 ----------------
    int receive(int64 ms) // 한 글자 받기. 시간이 지나면 -1
    {
        std::unique_lock<std::mutex> l(io); if (!moved.wait_for(l, std::chrono::milliseconds(ms < 0 ? 0 : ms), [this] { return broken || !rx.empty(); })) return -1; if (rx.empty()) throw Broken(); byte b = rx.front(); rx.pop_front(); return b;
    }
    void put(const std::string& b) { std::shared_ptr<Wire> w; { std::lock_guard<std::mutex> l(io); w = wire; } if (!w) throw Broken(); w->write((const byte*)b.data(), (int)b.size()); }
    void put(int b) { put(std::string(1, (char)b)); }
    void lineLoop()
    {
        try
        {
            while (true)
            {
                int b = -1; std::shared_ptr<Job> j; { std::unique_lock<std::mutex> l(io); if (!broken && rx.empty() && tx.empty()) moved.wait_for(l, std::chrono::milliseconds(200)); if (broken) return; if (!rx.empty()) { b = rx.front(); rx.pop_front(); } else if (!tx.empty()) j = tx.front(); }
                const int64 t = monotonicMs(); for (auto i = parts.begin(); i != parts.end();) if (t - i->second.at > cfg.t4) { i = parts.erase(i); say("T4 시간 초과: 다음 블록이 오지 않아 메시지를 버림"); } else ++i;
                if (b == ENQ) receiveBlock(); else if (j) sendNext(j); // ENQ가 아닌 글자는 잡음으로 보고 버린다
            }
        }
        catch (const std::exception& e) { if (!stopping) say(std::string("직렬 통신 오류: ") + e.what()); breakWire(); }
    }
    void sendNext(const std::shared_ptr<Job>& j)
    {
        const bool ok = sendBlock(j->blocks[j->next]); if (ok && ++j->next < j->blocks.size()) return; // 블록 사이에는 상대가 끼어들 수 있다
        { std::lock_guard<std::mutex> l(io); tx.pop_front(); } j->failed = !ok; if (ok) faulted = false; j->sent.set(); if (ok || faulted) return;
        faulted = true; std::string why = "상대가 응답하지 않음(재시도 " + str(cfg.retry) + "회)"; pending.failAll(0, why); now = (int)LinkState::NotConnected; changed(LinkState::NotConnected, why); now = (int)LinkState::Selected; changed(LinkState::Selected, cfg.port); // 포트는 열려 있으므로 통신 확립(S1F13)부터 다시 한다
    }
    bool sendBlock(const std::string& frame) // 장비 쪽이 우선권을 가지므로, 상대도 보내겠다고 하면(ENQ) 상대가 양보한다
    {
        for (int n = 0; n <= cfg.retry; n++)
        {
            put(ENQ); bool go = false; const int64 due = monotonicMs() + cfg.t2; while (!go) { int b = receive(due - monotonicMs()); if (b < 0) break; if (b == EOT) go = true; } if (!go) continue; put(frame); if (receive(cfg.t2) == ACK) return true;
        }
        return false;
    }
    void receiveBlock()
    {
        put(EOT); int len = receive(cfg.t2); if (len < 0) { put(NAK); return; } if (len < 10 || len > 254) { quiet(); put(NAK); say("잘못된 블록 길이 " + str(len)); return; }
        std::string b; for (int i = 0; i < len + 2; i++) { int x = receive(cfg.t1); if (x < 0) { put(NAK); say("T1 시간 초과: 블록이 중간에 끊김"); return; } b.push_back((char)x); }
        int sum = 0; for (int i = 0; i < len; i++) sum += (byte)b[i]; if ((sum & 0xFFFF) != ((byte)b[len] << 8 | (byte)b[len + 1])) { quiet(); put(NAK); say("블록 검사값이 맞지 않아 다시 요청함"); return; } put(ACK); faulted = false; b.resize(len); onBlock(b);
    }
    void quiet() { while (receive(cfg.t1) >= 0) {} } // 상대가 다 보낼 때까지 기다린다

    // ---------------- 블록 → 메시지 ----------------
    void onBlock(const std::string& b)
    {
        const int64 t = monotonicMs(); std::string h = b.substr(0, 10); if (last == h && t - lastAt < (int64)(cfg.retry + 2) * cfg.t2) { lastAt = t; say("같은 블록이 다시 와서 무시함"); return; } last = h; lastAt = t; if (h[0] & 0x80) { say("방향이 반대인 블록 무시"); return; }
        Header head; std::memcpy(head.data(), h.data(), 10); const int no = (head[4] & 0x7F) << 8 | head[5]; const std::string key = h.substr(0, 4) + h.substr(6, 4); auto p = parts.find(key);
        if (no == 0 || (no == 1 && (p == parts.end() || p->second.block != 0))) { parts[key] = Part(); p = parts.find(key); } else if (p == parts.end() || p->second.block + 1 != no) { if (p != parts.end()) parts.erase(p); say("순서가 맞지 않는 블록 " + str(no) + " 버림"); return; }
        p->second.block = no; p->second.at = t; p->second.data.append(b, 10, std::string::npos); if (p->second.data.size() > cfg.maxBytes) { parts.erase(p); s9(11, head); return; } if (head[4] & 0x80) { std::string body; body.swap(p->second.data); parts.erase(p); onMessage(head, body); }
    }
    void onMessage(const Header& h, const std::string& body)
    {
        Message m; m.header = h; m.stream = h[2] & 0x7F; m.wait = (h[2] & 0x80) != 0; m.function = h[3]; m.system = systemBytes(h.data()); const bool primary = (m.function & 1) == 1; const int dev = (h[0] & 0x7F) << 8 | h[1];
        if (cfg.checkDeviceId && dev != cfg.deviceId && m.stream != 9) { say("장비 번호가 다름: " + str(dev)); if (primary) s9(1, h); return; }
        try { m.body = Item::decode(body); }
        catch (const FormatError& e) { say(m.name() + " 본문 해석 실패: " + e.what()); if (m.stream != 9) s9(7, h); if (!primary) pending.fail(m.system, RequestError(Fail::Rejected, "응답 본문 해석 실패")); return; }
        tell("RECV", m); if (m.stream == 9 && m.body && m.body.type() == Fmt::B && m.body.raw().size() == 10) { Header bad; std::memcpy(bad.data(), m.body.raw().data(), 10); pending.fail(systemBytes(bad.data()), RequestError(Fail::Rejected, "상대가 " + m.name() + " 로 거부", bad)); }
        if (primary) { if (!inbox.put(m)) say(m.name() + " 버림: 처리하지 못한 메시지가 너무 많음"); return; }
        auto p = pending.find(m.system); if (!p || (p->stream != m.stream && m.function != 0)) { say("짝이 없는 응답 " + m.name() + " (늦게 도착했을 수 있음)"); return; }
        if (m.function == 0) pending.fail(m.system, RequestError(Fail::Aborted, "상대가 거래 취소(" + m.name() + ")", p->header)); else if (m.function != p->function + 1) say("예상과 다른 응답 " + m.name()); else if (pending.remove(m.system)) { p->reply = m; p->done.set(); }
    }
    void dispatchLoop() { Message m; while (inbox.take(m)) if (onPrimary) try { onPrimary(m); } catch (const std::exception& e) { say(m.name() + " 처리 오류: " + e.what()); } }

    // ---------------- 보내기 ----------------
    Header head(int s, int f, bool w, std::uint32_t id) const { Header h = { { (byte)(0x80 | (cfg.deviceId >> 8 & 0x7F)), (byte)cfg.deviceId, (byte)(s | (w ? 0x80 : 0)), (byte)f, 0x80, 1, (byte)(id >> 24), (byte)(id >> 16), (byte)(id >> 8), (byte)id } }; return h; }
    std::shared_ptr<Job> post(int s, int f, bool w, std::uint32_t id, const Item& body)
    {
        std::string data = Item::encode(body); Header h = head(s, f, w, id); const std::size_t n = std::max<std::size_t>(1, (data.size() + BlockData - 1) / BlockData); if (n > 32767) throw FormatError("SECS-I로 보내기에는 메시지가 너무 큼"); auto j = std::make_shared<Job>();
        for (std::size_t i = 0; i < n; i++)
        {
            std::string part = data.substr(i * BlockData, BlockData), b; b.push_back((char)(10 + part.size())); h[4] = (byte)((i == n - 1 ? 0x80 : 0) | (i + 1) >> 8); h[5] = (byte)(i + 1); b.append((const char*)h.data(), 10); b += part;
            int sum = 0; for (std::size_t x = 1; x < b.size(); x++) sum += (byte)b[x]; b.push_back((char)(sum >> 8)); b.push_back((char)sum); j->blocks.push_back(b);
        }
        Message m; m.header = head(s, f, w, id); m.stream = s; m.function = f; m.wait = w; m.system = id; m.body = body; tell("SEND", m); { std::lock_guard<std::mutex> l(io); if (broken) throw RequestError(Fail::Disconnected, "연결되지 않음", m.header); tx.push_back(j); } moved.notify_all(); return j;
    }
    void s9(int f, const Header& h) { try { post(9, f, false, ++sys, Item::B(std::string((const char*)h.data(), 10))); } catch (const RequestError&) {} }
};

} // namespace

std::shared_ptr<SecsLink> makeSecsI(const SecsISettings& s, Threads& t) { return std::make_shared<SecsI>(s, t); }

} // namespace gem
