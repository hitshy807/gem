// 통신 방식(HSMS, SECS-I)에 상관없이 GEM 동작이 쓰는 기능
#pragma once
#include "item.hpp"

#include <array>
#include <atomic>

namespace gem {

typedef std::array<byte, 10> Header;
inline std::uint32_t systemBytes(const byte* h) { return (std::uint32_t)h[6] << 24 | (std::uint32_t)h[7] << 16 | (std::uint32_t)h[8] << 8 | h[9]; }

struct Message
{
    Header header = {}; int stream = 0, function = 0; bool wait = false; std::uint32_t system = 0; Item body; std::shared_ptr<void> from; // from: 받은 연결
    std::string name() const { return "S" + str(stream) + "F" + str(function); }
};

enum class LinkState { NotConnected, Connected, Selected };
enum class Fail { NotSelected, T3Timeout, Aborted, Rejected, Disconnected };
const char* nameOf(LinkState s);
const char* nameOf(Fail f);
/// 서버에 보낸 요청이 실패함
struct RequestError : Error { Fail kind; bool sent = false; Header header = {}; RequestError(Fail k, const std::string& m) : Error(m), kind(k) {} RequestError(Fail k, const std::string& m, const Header& h) : Error(m), kind(k), sent(true), header(h) {} };

/// 답을 기다리는 요청
struct Pending { int stream, function; Header header; std::shared_ptr<void> link; Message reply; std::shared_ptr<RequestError> error; Signal done; };
class PendingTable
{
    std::mutex m; std::map<std::uint32_t, std::shared_ptr<Pending> > t;
public:
    void add(std::uint32_t id, const std::shared_ptr<Pending>& p) { std::lock_guard<std::mutex> l(m); t[id] = p; }
    std::shared_ptr<Pending> find(std::uint32_t id) { std::lock_guard<std::mutex> l(m); auto i = t.find(id); return i == t.end() ? nullptr : i->second; }
    std::shared_ptr<Pending> remove(std::uint32_t id) { std::lock_guard<std::mutex> l(m); auto i = t.find(id); if (i == t.end()) return nullptr; auto p = i->second; t.erase(i); return p; }
    void fail(std::uint32_t id, const RequestError& e) { auto p = remove(id); if (p) { p->error = std::make_shared<RequestError>(e); p->done.set(); } }
    void giveUp(int stream, int function) // 이 종류의 요청은 답을 더 기다리지 않는다
    {
        std::vector<std::shared_ptr<Pending> > v; { std::lock_guard<std::mutex> l(m); for (auto i = t.begin(); i != t.end();) if (i->second->stream == stream && i->second->function == function) { v.push_back(i->second); i = t.erase(i); } else ++i; }
        for (auto& p : v) { p->error = std::make_shared<RequestError>(Fail::Aborted, "답을 기다리지 않기로 함", p->header); p->done.set(); }
    }
    void failAll(const void* link, const std::string& why) // link가 0이면 전부
    {
        std::vector<std::shared_ptr<Pending> > v; { std::lock_guard<std::mutex> l(m); for (auto i = t.begin(); i != t.end();) if (!link || i->second->link.get() == link) { v.push_back(i->second); i = t.erase(i); } else ++i; }
        for (auto& p : v) { p->error = std::make_shared<RequestError>(Fail::Disconnected, why, p->header); p->done.set(); }
    }
};

struct HsmsSettings;
class SecsLink
{
public:
    std::function<void(LinkState, const std::string&)> onState; std::function<void(const Message&)> onPrimary; std::function<void(const char*, const Message&)> onTraffic; std::function<void(const std::string&)> onLog; // onPrimary는 한 스레드에서 받은 순서대로 부른다
    virtual ~SecsLink() {}
    virtual LinkState state() = 0;
    virtual int boundPort() = 0;
    virtual void start() = 0;
    virtual void enable(bool on) = 0;                                            // 끄면 연결을 끊고 다시 켤 때까지 연결하지도 받지도 않는다. start 전에 불러도 된다. 켤 때 포트를 열 수 없으면 Error
    virtual void change(const HsmsSettings&) {}                                  // 꺼 둔 동안에 주소와 시간 설정을 바꾼다
    virtual Message request(int s, int f, const Item& body) = 0;                 // 답을 기다린다. 실패하면 RequestError
    virtual void giveUp(int s, int f) = 0;                                       // 보낸 요청의 답을 더 기다리지 않는다
    virtual void send(int s, int f, const Item& body) = 0;
    virtual void reply(const Message& m, int function, const Item& body) = 0;    // 그 사이 연결이 바뀌었으면 보내지 않는다
    virtual void sendError(int function, const Header& header) = 0;              // S9
    virtual void sendErrorFor(const Message& m, int function) = 0;
    virtual void drain(int64) {}                                                 // 보내려고 줄 세워 둔 답이 나갈 때까지 정한 시간(ms) 안에서 기다린다. 바로 보내는 통신 방식이면 할 일이 없다
    virtual void stop() = 0;
protected:
    void say(const std::string& s) { if (onLog) onLog(s); }
    void tell(const char* direction, const Message& m) { if (onTraffic) try { onTraffic(direction, m); } catch (const std::exception&) {} }
    void changed(LinkState s, const std::string& why) { say(std::string("연결 상태: ") + nameOf(s) + " (" + why + ")"); if (onState) try { onState(s, why); } catch (const std::exception& e) { say(std::string("상태 알림 오류: ") + e.what()); } }
};

struct HsmsSettings { bool active = false; std::string ip = "0.0.0.0"; int port = 5000, deviceId = 0; bool checkDeviceId = true; int t3 = 45000, t5 = 10000, t6 = 5000, t7 = 10000, t8 = 5000, linktest = 60000, sendTimeout = 15000; std::uint32_t maxBytes = 64 * 1024 * 1024; };
struct SecsISettings { std::string port = "COM1"; int baud = 9600, deviceId = 0; bool checkDeviceId = true; int t1 = 500, t2 = 10000, t3 = 45000, t4 = 45000, retry = 3, reopen = 5000; std::size_t maxBytes = 7990000; }; // port: "COM1", 또는 직렬-이더넷 변환기용 "tcp:주소:포트"
std::shared_ptr<SecsLink> makeHsms(const HsmsSettings& s, Threads& t);
std::shared_ptr<SecsLink> makeSecsI(const SecsISettings& s, Threads& t);

// ---- 소켓. 장비 프로그램이 다른 프로그램을 실행할 때 물려주지 않는다. 물려주면 끝낸 뒤에도 그 프로그램이 꺼질 때까지 포트가 열려 있다 ----
std::string socketError(int code);
SOCKET connectTo(const std::string& ip, int port, int timeoutMs, const std::atomic<bool>& stopping); // 실패하면 Error. stopping이 켜지면 바로 그만둔다
SOCKET listenOn(const std::string& ip, int port, int& boundPort);
SOCKET acceptFrom(SOCKET listener);                                          // 실패하면 INVALID_SOCKET
void cutOff(SOCKET s);                                                       // 연결을 끊는다. 상대가 읽지 않아 막혀 있는 보내기도 바로 오류로 끝난다. 소켓을 닫지는 않는다
bool waitReadable(SOCKET s, int ms);

} // namespace gem
