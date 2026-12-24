// 장비 프로그램용 C++ 연결 코드. 헤더 하나만 포함하면 된다(MFC 가능, Visual Studio 2015 이상, 외부 라이브러리 없음). 두 가지 방식이 있고, 시작하는 줄만 다르다.
//   g.Start("config\\gem_config.json");   DLL 방식: GemDriver.dll 을 실행 파일 옆에 둔다. GemDriver.exe 는 필요 없다.
//   g.Start(5100);                         exe 방식: GemDriver.exe 를 따로 켜 둔다.
// 주의: OnEvent 는 별도 스레드에서 불린다. 화면을 바꾸려면 PostMessage 로 넘길 것.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "user32.lib")

namespace gem {

inline std::string Utf8(const std::wstring& w) { if (w.empty()) return ""; int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), 0, 0, 0, 0); std::string s(n, 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, 0, 0); return s; }
inline std::wstring Wide(const std::string& s) { if (s.empty()) return L""; int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), 0, 0); std::wstring w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n); return w; }

// 작은 JSON 값
struct Json {
    enum Kind { Null, Bool, Number, String, Array, Object } kind = Null;
    std::string text; std::vector<Json> items; std::map<std::string, Json> fields;   // text: 숫자는 원문, Bool은 "true"/"false"
    const Json& operator[](const std::string& k) const { static const Json none; auto i = fields.find(k); return i == fields.end() ? none : i->second; }
    long long Int(long long d = 0) const { return kind == Number || kind == String ? _strtoi64(text.c_str(), 0, 10) : d; }
    bool True() const { return kind == Bool && text == "true"; }
    static std::string Quote(const std::string& s) {
        std::string r = "\""; char b[8];
        for (unsigned char c : s) { if (c == '"' || c == '\\') { r += '\\'; r += (char)c; } else if (c < 32) { sprintf_s(b, "\\u%04x", c); r += b; } else r += (char)c; }
        return r + "\"";
    }
    static bool Parse(const std::string& s, Json& out) { size_t p = 0; if (!Read(s, p, out, 0)) return false; Skip(s, p); return p == s.size(); }
private:
    static void Skip(const std::string& s, size_t& p) { while (p < s.size() && (s[p] == ' ' || s[p] == '\t' || s[p] == '\r' || s[p] == '\n')) ++p; }
    static bool Hex(const std::string& s, size_t& p, unsigned& v) { if (p + 4 > s.size()) return false; v = (unsigned)strtoul(s.substr(p, 4).c_str(), 0, 16); p += 4; return true; }
    static bool Str(const std::string& s, size_t& p, std::string& o) {
        if (s[p] != '"') return false; ++p; o.clear();
        while (p < s.size()) {
            char c = s[p++]; if (c == '"') return true; if (c != '\\') { o += c; continue; }
            if (p >= s.size()) return false; c = s[p++];
            switch (c) {
            case 'n': o += '\n'; break; case 't': o += '\t'; break; case 'r': o += '\r'; break; case 'b': o += '\b'; break; case 'f': o += '\f'; break;
            case 'u': { unsigned u, l; if (!Hex(s, p, u)) return false; std::wstring w(1, (wchar_t)u); if (u >= 0xD800 && u < 0xDC00 && p + 6 <= s.size() && s[p] == '\\' && s[p + 1] == 'u') { p += 2; if (!Hex(s, p, l)) return false; w += (wchar_t)l; } o += Utf8(w); break; }
            default: o += c;
            }
        }
        return false;
    }
    static bool Read(const std::string& s, size_t& p, Json& v, int depth) {
        if (depth > 100) return false; Skip(s, p); if (p >= s.size()) return false; char c = s[p];
        if (c == '"') { v.kind = String; return Str(s, p, v.text); }
        if (c == '{') { v.kind = Object; ++p; Skip(s, p); if (p < s.size() && s[p] == '}') { ++p; return true; } for (;;) { std::string k; Skip(s, p); if (p >= s.size() || !Str(s, p, k)) return false; Skip(s, p); if (p >= s.size() || s[p++] != ':') return false; if (!Read(s, p, v.fields[k], depth + 1)) return false; Skip(s, p); if (p >= s.size()) return false; c = s[p++]; if (c == '}') return true; if (c != ',') return false; } }
        if (c == '[') { v.kind = Array; ++p; Skip(s, p); if (p < s.size() && s[p] == ']') { ++p; return true; } for (;;) { v.items.emplace_back(); if (!Read(s, p, v.items.back(), depth + 1)) return false; Skip(s, p); if (p >= s.size()) return false; c = s[p++]; if (c == ']') return true; if (c != ',') return false; } }
        size_t b = p; while (p < s.size() && (isalnum((unsigned char)s[p]) || s[p] == '-' || s[p] == '+' || s[p] == '.')) ++p;
        v.text = s.substr(b, p - b); v.kind = v.text == "null" ? Null : v.text == "true" || v.text == "false" ? Bool : Number; return p > b;
    }
};

struct Result { bool ok = false; std::string error; Json value; };
typedef std::map<long, std::string> Values;    // 변수 번호 → 값(UTF-8 문자열. 숫자 변수도 문자열로 주면 변환된다)

class Client {
public:
    std::function<void(const Json&)> OnEvent;          // evt: hello, link, control, command, terminal, recipeReceived ...
    std::function<void(bool)> OnConnected;             // GemDriver.exe 와의 연결 상태. DLL 방식은 시작할 때 true 한 번
    ~Client() { Stop(); }

    // DLL 방식. 드라이버를 이 프로그램 안에서 시작한다. ok가 false면 error에 이유가 있다. DLL은 이 프로그램과 비트 수(32/64)가 같아야 한다.
    // 설정 파일이 상대 경로면 작업 폴더에서 찾고, 없으면 실행 파일 옆에서 찾는다. 프로그램을 끝내기 전에 Stop을 부른다.
    Result Start(const std::string& configFile, const std::wstring& dll = L"GemDriver.dll") {
        std::lock_guard<std::mutex> only(life_); Result r; if (run_) { r.error = Utf8(L"이미 시작했습니다"); return r; } HMODULE h = LoadLibraryW(dll.c_str()); // 한 번 불러온 DLL은 프로그램이 끝날 때까지 둔다
        if (!h) { DWORD e = GetLastError(); r.error = Utf8(dll + (e == ERROR_BAD_EXE_FORMAT ? L" 의 비트 수가 이 프로그램과 다릅니다" : L" 을 불러올 수 없습니다") + L" (" + std::to_wstring(e) + L")"); return r; }
        typedef void* (__cdecl* StartFn)(const char*, void(__cdecl*)(void*, const char*, const char*, void*), void*); typedef void (__cdecl* ErrorFn)(void*, char*, int); StartFn start = (StartFn)GetProcAddress(h, "gem_start"); ErrorFn why = (ErrorFn)GetProcAddress(h, "gem_last_error");
        close_ = (CloseFn)GetProcAddress(h, "gem_close"); call_ = (CallFn)GetProcAddress(h, "gem_json_call"); free_ = (FreeFn)GetProcAddress(h, "gem_free"); if (!start || !why || !close_ || !call_ || !free_) { r.error = Utf8(dll + L" 이 다른 파일이거나 오래된 것입니다"); return r; }
        run_ = true; void* d = start(configFile.c_str(), &Client::FromDll, this); if (!d) { char t[2048]; why(0, t, sizeof t); r.error = t; run_ = false; return r; } drv_ = d; r.ok = true; return r;
    }
    Result Start(const char* configFile) { return Start(std::string(configFile)); }
    // exe 방식. 한 번만 부르면 된다. 끊기면 1초마다 다시 붙는다.
    void Start(int port = 5100) { std::lock_guard<std::mutex> only(life_); if (run_) return; WSADATA w; WSAStartup(MAKEWORD(2, 2), &w); run_ = true; th_ = std::thread([this, port] { Loop(port); }); }
    // 다 끝나면 true. OnEvent 안에서 부르면 끝내지 않고 false. DLL 방식에서 OnEvent가 5초 넘게 돌아오지 않아도 끝내고 false인데, 이때는 OnEvent가 쓰는 것을 지우면 안 된다.
    bool Stop() {
        const DWORD me = GetCurrentThreadId(); if (me == evId_ || me == netId_) return false; std::lock_guard<std::mutex> only(life_); if (!run_) return true;
        if (void* d = drv_) { const int r = close_(d); drv_ = 0; up_ = false; evId_ = 0; run_ = false; return r == 0; }
        run_ = false; CloseSock(); if (th_.joinable()) { const HANDLE h = (HANDLE)th_.native_handle(); MSG m; while (MsgWaitForMultipleObjectsEx(1, &h, INFINITE, QS_SENDMESSAGE, MWMO_INPUTAVAILABLE) == WAIT_OBJECT_0 + 1) PeekMessageW(&m, 0, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE); th_.join(); } evId_ = netId_ = 0; WSACleanup(); return true;   // OnEvent가 SendMessage로 이 스레드의 화면을 기다리고 있으면 처리해 준다
    }
    bool Connected() const { return up_; }

    Result Event(long ceid, const Values& v = Values()) { return Call("\"cmd\":\"event\",\"ceid\":" + std::to_string(ceid) + ",\"values\":" + Obj(v)); }   // 값과 이벤트를 한 번에 보낸다
    Result Set(const Values& v) { return Call("\"cmd\":\"set\",\"values\":" + Obj(v)); }
    Result Alarm(long id, bool on) { return Call("\"cmd\":\"alarm\",\"alid\":" + std::to_string(id) + ",\"on\":" + (on ? "true" : "false")); }
    Result Reply(long long token, int code, const std::string& text = "") { return Call("\"cmd\":\"reply\",\"token\":" + std::to_string(token) + ",\"code\":" + std::to_string(code) + ",\"text\":" + Json::Quote(text)); }   // command 등에 대한 답. 0=수락 2=지금 불가 4=나중에 완료. text: 거절 이유나 읽은 내용
    // GEM300 명령 등. 이름과 값을 짝으로 준다. 예: Command("carrierId", { { "port", "1" }, { "carrier", "CAR1" } })
    Result Command(const std::string& cmd, const std::vector<std::pair<std::string, std::string>>& a = {}, int timeoutMs = 5000) { std::string f = "\"cmd\":" + Json::Quote(cmd); for (auto& x : a) f += "," + Json::Quote(x.first) + ":" + Json::Quote(x.second); return Call(f, timeoutMs); }
    Result Online(bool on) { return Call(on ? "\"cmd\":\"online\"" : "\"cmd\":\"offline\""); }
    Result Remote(bool on) { return Call(on ? "\"cmd\":\"remote\"" : "\"cmd\":\"local\""); }
    Result Status() { return Call("\"cmd\":\"status\""); }
    Result LotInfo(const std::string& strip) { return Call("\"cmd\":\"lotInfo\",\"strip\":" + Json::Quote(strip), 60000); }
    Result MapDownload(const std::string& strip) { return Call("\"cmd\":\"mapDownload\",\"strip\":" + Json::Quote(strip), 60000); }
    Result MapUpload(const std::string& strip, const std::string& operation, int origin, int rows, int cols, int block, const std::string& map) {
        return Call("\"cmd\":\"mapUpload\",\"strip\":" + Json::Quote(strip) + ",\"operation\":" + Json::Quote(operation) + ",\"origin\":" + std::to_string(origin) + ",\"rows\":" + std::to_string(rows) + ",\"cols\":" + std::to_string(cols) + ",\"block\":" + std::to_string(block) + ",\"map\":" + Json::Quote(map), 60000);
    }
    // 그 밖의 명령. fields 예: "\"cmd\":\"recipes\""   (OnEvent 안에서 불러도 된다)
    Result Call(const std::string& fields, int timeoutMs = 5000) {
        if (void* d = drv_) { Result r; Json j; if (char* a = call_(d, ("{" + fields + "}").c_str(), timeoutMs)) { Json::Parse(a, j); free_(a); } r.ok = j["ok"].True(); r.error = j["error"].text; r.value = j["result"]; return r; }
        long id = ++id_; auto w = std::make_shared<Wait>(); { std::lock_guard<std::mutex> g(m_); waits_[id] = w; }
        Result r; std::string line = "{\"id\":" + std::to_string(id) + "," + fields + "}\n";
        if (!SendAll(line)) r.error = Utf8(L"GemDriver에 연결되지 않음");
        else { std::unique_lock<std::mutex> g(m_); if (!cv_.wait_for(g, std::chrono::milliseconds(timeoutMs), [&] { return w->done; })) r.error = Utf8(L"응답 시간 초과"); else if (w->lost) r.error = Utf8(L"연결 끊김"); else { r.ok = w->v["ok"].True(); r.error = w->v["error"].text; r.value = w->v["result"]; } }
        std::lock_guard<std::mutex> g(m_); waits_.erase(id); return r;
    }
private:
    typedef int (__cdecl* CloseFn)(void*); typedef char* (__cdecl* CallFn)(void*, const char*, int); typedef void (__cdecl* FreeFn)(char*); CloseFn close_ = 0; CallFn call_ = 0; FreeFn free_ = 0; std::atomic<void*> drv_{ 0 };   // DLL 방식에서 쓴다
    static void __cdecl FromDll(void* d, const char* type, const char* json, void* user) {   // 한 스레드에서 차례로 불린다
        Client* c = (Client*)user; c->evId_ = GetCurrentThreadId(); c->drv_ = d; if (std::string(type) == "connected") { c->up_ = true; const auto f = c->OnConnected; if (f) f(true); return; }
        const auto f = c->OnEvent; Json e; if (f && Json::Parse(json, e)) f(e);   // 사본을 부른다. 오래 걸리는 사이에 이 객체가 지워져도, 돌고 있는 함수와 거기에 담긴 값은 남아 있다
    }
    struct Wait { bool done = false, lost = false; Json v; };
    std::mutex life_; std::atomic<DWORD> evId_{ 0 }, netId_{ 0 };   // life_: Start와 Stop을 한 번에 하나씩
    std::atomic<bool> run_{ false }, up_{ false }; std::atomic<long> id_{ 0 }; SOCKET s_ = INVALID_SOCKET; std::thread th_; std::mutex m_, sm_; std::condition_variable cv_; std::map<long, std::shared_ptr<Wait>> waits_;
    std::mutex em_; std::condition_variable ecv_; std::vector<Json> evq_;
    static std::string Obj(const Values& v) { std::string r = "{"; for (auto& k : v) r += (r.size() > 1 ? "," : "") + ("\"" + std::to_string(k.first) + "\":") + Json::Quote(k.second); return r + "}"; }
    void CloseSock() { std::lock_guard<std::mutex> g(sm_); if (s_ != INVALID_SOCKET) { shutdown(s_, SD_BOTH); closesocket(s_); s_ = INVALID_SOCKET; } }
    bool SendAll(const std::string& d) { std::lock_guard<std::mutex> g(sm_); if (s_ == INVALID_SOCKET) return false; size_t p = 0; while (p < d.size()) { int n = send(s_, d.data() + p, (int)std::min<size_t>(d.size() - p, 1 << 20), 0); if (n <= 0) return false; p += n; } return true; }
    void Events() { evId_ = GetCurrentThreadId(); for (;;) { Json e; { std::unique_lock<std::mutex> g(em_); ecv_.wait(g, [&] { return !evq_.empty(); }); e = evq_.front(); evq_.erase(evq_.begin()); } if (e.kind == Json::Null) return; if (OnEvent) OnEvent(e); } }
    void Push(const Json& e) { { std::lock_guard<std::mutex> g(em_); evq_.push_back(e); } ecv_.notify_one(); }
    void Loop(int port) {
        netId_ = GetCurrentThreadId(); std::thread ev([this] { Events(); });
        while (run_) {
            SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); if (s != INVALID_SOCKET) SetHandleInformation((HANDLE)s, HANDLE_FLAG_INHERIT, 0);   // 이 프로그램이 실행하는 다른 프로그램에 물려주지 않는다
            sockaddr_in a = {}; a.sin_family = AF_INET; a.sin_port = htons((u_short)port); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            if (s != INVALID_SOCKET && connect(s, (sockaddr*)&a, sizeof a) == 0) {
                BOOL y = 1; setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (char*)&y, sizeof y); { std::lock_guard<std::mutex> g(sm_); s_ = s; } up_ = true; if (OnConnected) OnConnected(true);
                std::string buf; std::vector<char> t(65536); int n;
                while (run_ && (n = recv(s, t.data(), (int)t.size(), 0)) > 0) {
                    size_t from = buf.size(); buf.append(t.data(), n); size_t b = 0, e;
                    while ((e = buf.find('\n', std::max(b, from))) != std::string::npos) { Json j; if (Json::Parse(buf.substr(b, e - b), j)) Take(j); b = e + 1; from = b; }
                    buf.erase(0, b);
                }
                up_ = false; CloseSock(); { std::lock_guard<std::mutex> g(m_); for (auto& w : waits_) { w.second->done = w.second->lost = true; } } cv_.notify_all(); if (OnConnected) OnConnected(false);
            }
            else if (s != INVALID_SOCKET) closesocket(s);
            for (int i = 0; i < 10 && run_; ++i) Sleep(100);
        }
        Push(Json()); ev.join();
    }
    void Take(const Json& j) { if (j["evt"].kind == Json::String) { Push(j); return; } { std::lock_guard<std::mutex> g(m_); auto i = waits_.find((long)j["id"].Int(-1)); if (i == waits_.end()) return; i->second->v = j; i->second->done = true; } cv_.notify_all(); }
};
}
