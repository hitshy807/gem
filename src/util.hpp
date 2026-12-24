// 여러 곳에서 쓰는 작은 도구: 오류, 글자, 시각, 파일, 스레드
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace gem {

typedef std::int64_t int64;
typedef std::uint8_t byte;
typedef std::lock_guard<std::recursive_mutex> Lock;

struct Error : std::runtime_error { explicit Error(const std::string& m) : std::runtime_error(m) {} };
struct FormatError : Error { explicit FormatError(const std::string& m) : Error(m) {} }; // SECS 본문이 규격이나 약속한 모양과 다름

// ---- 글자. 프로그램 안의 문자열은 모두 UTF-8 ----
std::wstring wide(const std::string& utf8);
std::string narrow(const std::wstring& w);
std::string toLatin1(const std::string& utf8, bool strict); // SECS의 ASCII 항목에 넣을 바이트. strict면 넣을 수 없는 글자에서 오류, 아니면 '?'
std::string fromLatin1(const std::string& bytes);
std::string upper(std::string s);
std::string trim(const std::string& s);
bool same(const std::string& a, const std::string& b);       // 대소문자 무시
bool starts(const std::string& s, const std::string& head);
bool ends(const std::string& s, const std::string& tail);
std::vector<std::string> split(const std::string& s, char c);
std::string join(const std::vector<std::string>& v, const std::string& sep);
bool parseInt(const std::string& s, int64& out);             // 부호 있는 정수 전체가 맞아야 true
bool parseReal(const std::string& s, double& out);
std::string hex2(unsigned v, bool capital);
std::string base64(const std::string& bytes);
std::string unbase64(const std::string& text);
std::string system(DWORD code);                              // Windows 오류 번호의 설명
template<class T> std::string str(T v) { return std::to_string(v); }

// ---- 시각. 100나노초 단위의 현지 시각 ----
struct Stamp { int y, mo, d, h, mi, s, ms; };
int64 localTicks();
Stamp toStamp(int64 ticks);
bool toTicks(const Stamp& s, int64& ticks);                  // 없는 날짜면 false
std::string formatTime(int64 ticks, const std::string& pattern); // yyyy yy MM dd HH mm ss f..fff K 등
bool parseClock(const std::string& text, int64& ticks);      // S2F31이 쓰는 여러 형식
int64 monotonicMs();

// ---- 파일 ----
std::string combine(const std::string& dir, const std::string& name);
std::string fullPath(const std::string& p);
std::string folderOf(const std::string& p);
std::string exeFolder();
bool exists(const std::string& file);
void makeFolders(const std::string& dir);
std::string readFile(const std::string& file);
void writeFile(const std::string& file, const std::string& bytes, const std::string& backup = ""); // 옆에 다 쓴 뒤 바꿔치기. 도중에 꺼져도 옛 내용이 남는다
void moveFile(const std::string& from, const std::string& to);
bool removeFile(const std::string& file);
std::vector<std::string> listFiles(const std::string& dir, const std::string& pattern); // 이름만

// ---- 스레드 ----
/// 드라이버 한 벌이 쓰는 스레드 묶음. DLL은 장비 프로그램 안에서 돌기 때문에, 끝낼 때 스레드가 남지 않았는지 확인할 수 있어야 한다
class Threads {
    std::mutex m; std::vector<HANDLE> v; bool joining = false;
public:
    std::function<void(const std::string&)> onError;         // 스레드 안에서 아무도 처리하지 않은 오류를 받는다. 처음에 정한다
    Threads() {} ~Threads(); Threads(const Threads&) = delete; Threads& operator=(const Threads&) = delete;
    void run(const std::function<void()>& f);
    bool join(int64 ms, DWORD (*wait)(HANDLE, DWORD) = 0);   // 모두 끝날 때까지 기다린다. 시간 안에 끝나지 않으면 false. wait: WaitForSingleObject 대신 쓸 함수
};

/// 한 번 켜면 켜진 채로 있는 신호
class Signal {
    std::mutex m; std::condition_variable c; bool on = false;
public:
    void set() { { std::lock_guard<std::mutex> l(m); on = true; } c.notify_all(); }
    bool isSet() { std::lock_guard<std::mutex> l(m); return on; }
    bool wait(int64 ms) { std::unique_lock<std::mutex> l(m); return c.wait_for(l, std::chrono::milliseconds(ms < 0 ? 0 : ms), [this] { return on; }); }
    void wait() { std::unique_lock<std::mutex> l(m); c.wait(l, [this] { return on; }); }
};

/// 크기가 정해진 대기열
template<class T> class Queue {
    std::mutex m; std::condition_variable got, room; std::deque<T> q; const std::size_t max; bool closed = false;
public:
    explicit Queue(std::size_t n) : max(n) {}
    bool put(T v, int64 ms = 0)
    {
        std::unique_lock<std::mutex> l(m); if (!closed && q.size() >= max && ms > 0) room.wait_for(l, std::chrono::milliseconds(ms), [this] { return closed || q.size() < max; });
        if (closed || q.size() >= max) return false; q.push_back(std::move(v)); l.unlock(); got.notify_one(); return true;
    }
    bool take(T& v) { std::unique_lock<std::mutex> l(m); got.wait(l, [this] { return closed || !q.empty(); }); if (q.empty()) return false; v = std::move(q.front()); q.pop_front(); l.unlock(); room.notify_one(); return true; } // 닫히고 비었으면 false
    std::size_t size() { std::lock_guard<std::mutex> l(m); return q.size(); }
    void close() { { std::lock_guard<std::mutex> l(m); closed = true; } got.notify_all(); room.notify_all(); }
};

/// 오래 걸리는 일을 나눠 맡는 스레드 묶음. 스레드는 필요할 때 max개까지만 만들고, 그 이상은 줄을 세운다. 줄이 가득 차면 받지 않는다(false)
class Workers {
    Threads& threads; std::mutex m; std::condition_variable c; std::deque<std::function<void()> > q; int idle = 0, count = 0; bool closed = false; const int max; const std::size_t limit; void loop();
public:
    Workers(Threads& t, int n, std::size_t queue) : threads(t), max(n), limit(queue) {}
    Workers(const Workers&) = delete; Workers& operator=(const Workers&) = delete;
    bool run(const std::function<void()>& f);
    void close();                                            // 하던 일까지만 하고 끝낸다. 줄 서 있던 일은 버린다
};

/// 정한 시간 뒤에 한 번, 또는 되풀이해서 부른다
class Timers {
    struct Job { int64 every; std::function<void()> f; };
    Threads& threads; std::mutex m; std::condition_variable c; std::map<std::pair<int64, int64>, Job> jobs; std::map<int64, int64> due; int64 last = 0; bool started = false, closed = false;
    void loop();
public:
    explicit Timers(Threads& t) : threads(t) {} Timers(const Timers&) = delete; Timers& operator=(const Timers&) = delete;
    int64 add(int64 ms, int64 every, const std::function<void()>& f); // 돌려준 번호로 취소한다
    void cancel(int64 id);
    void close();
};

} // namespace gem
