// GemDriver.dll이 장비 프로그램 안에서 도는 데 필요한 일을 시험한다: 시작과 끝, 끝내는 시간, 되풀이, 콜백, 잘못 쓴 경우.
// GemDllTest.exe [묶음 이름]   묶음: basic close keep again callback load race. 안 주면 전부. 서버 역할도 이 프로그램이 한다.
#include "../src/link.hpp"
#include "../client_c/gem_client.h"

#include <cfloat>
#include <cstdio>
#include <iostream>
#include <process.h>
#include <psapi.h>
#include <tlhelp32.h>
#pragma comment(lib, "user32.lib")
using namespace gem;

static int passed = 0, failed = 0; static std::string base;
struct Check { std::string name; bool ok; std::string info; }; // 중괄호로 주면 왼쪽부터 계산되므로, 앞에서 한 일의 결과를 info에 쓸 수 있다
static void ck(const Check& c) { c.ok ? passed++ : failed++; std::cout << (c.ok ? "PASS " : "FAIL ") << c.name << (c.info.empty() ? "" : "  (" + c.info + ")") << std::endl; }
static void ck(const std::string& n, bool ok) { ck({ n, ok, "" }); }
static bool until(const std::function<bool()>& f, int ms = 8000) { const int64 due = monotonicMs() + ms; while (!f()) { if (monotonicMs() > due) return false; Sleep(5); } return true; }
static bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

// ---- 설정과 함수 ----
static std::string config(const std::string& folder, const std::function<void(Json&)>& f = nullptr)
{
    Json j = Json::parse(readFile(combine(exeFolder(), "..\\..\\config\\gem_config.json"))); j.set("ip", "127.0.0.1").set("port", 0).set("commDelay", 1).set("t5", 1).set("t3", 5); if (f) f(j);
    const std::string d = combine(base, folder); makeFolders(d); const std::string p = combine(d, "gem_config.json"); writeFile(p, j.dump()); return p;
}
static int freePort() { int p = 0; closesocket(listenOn("127.0.0.1", 0, p)); return p; }
static std::string why(GemClient* g = 0) { char t[4096]; gem_last_error(g, t, sizeof t); return t; }
static Json call(GemClient* g, const std::string& line, int ms = 5000) { char* a = gem_json_call(g, line.c_str(), ms); const std::string s = a ? a : "{}"; gem_free(a); return Json::parse(s); }
static bool good(const Json& r) { const Json* o = r.find("ok"); return o && o->truth(); }
static int state(GemClient* g, const char* key) { const Json r = call(g, "{\"cmd\":\"status\"}"); const Json* v = r.find("result"); return v && v->find(key) ? (int)v->find(key)->integer() : -1; }
static bool online(GemClient* g) { return until([&] { return state(g, "controlCode") >= 4; }); }

/// 장비 프로그램이 받은 알림
struct Seen
{
    std::mutex m; std::vector<std::pair<std::string, std::string> > v; std::function<void(GemClient*, const std::string&, const std::string&)> on;
    int count(const std::string& type) { std::lock_guard<std::mutex> l(m); return (int)std::count_if(v.begin(), v.end(), [&](const std::pair<std::string, std::string>& x) { return x.first == type; }); }
    std::string at(std::size_t i) { std::lock_guard<std::mutex> l(m); return i < v.size() ? v[i].first : ""; }
    static void GEM_CC notice(GemClient* g, const char* type, const char* json, void* user) { Seen& s = *(Seen*)user; { std::lock_guard<std::mutex> l(s.m); s.v.push_back({ type, json }); } if (s.on) s.on(g, type, json); }
};

/// 고객사 서버 역할
struct Host
{
    Threads threads; std::shared_ptr<SecsLink> link; std::atomic<bool> mute{ false }; std::atomic<int> reports{ 0 }; std::mutex m; std::vector<std::string> values;
    explicit Host(int port)
    {
        HsmsSettings s; s.active = true; s.ip = "127.0.0.1"; s.port = port; s.deviceId = 1; s.t5 = 200; s.t3 = 8000; link = makeHsms(s, threads);
        link->onPrimary = [this](const Message& x)
        {
            if (x.stream == 6 && x.function == 11) { reports++; std::lock_guard<std::mutex> l(m); values.push_back(x.body[2].count() ? x.body[2][0][1][0].text() : ""); } if (mute || !x.wait) return;
            const int sf = x.stream * 1000 + x.function; link->reply(x, x.function + 1, sf == 1013 ? Item::L(Item::B(0), Item::L()) : sf == 1001 ? Item::L() : Item::B(0));
        };
        link->start();
    }
    ~Host() { link->stop(); threads.join(10000); }
    Item ask(int s, int f, const Item& b) { return link->request(s, f, b).body; }
    void watch() { ask(2, 33, Item::L(Item::U4(1), Item::L(Item::L(Item::U4(7), Item::L(Item::U4(1101)))))); ask(2, 35, Item::L(Item::U4(1), Item::L(Item::L(Item::U4(1000), Item::L(Item::U4(7)))))); ask(2, 37, Item::L(Item::Bool(true), Item::L(Item::U4(1000)))); } // 이벤트 1000에 변수 1101을 싣는다
    bool got(const std::string& v) { return until([&] { std::lock_guard<std::mutex> l(m); return std::count(values.begin(), values.end(), v) == 1; }); }
    int command(const std::string& name) { return (int)ask(2, 41, Item::L(Item::A(name), Item::L()))[0].integer(); }
};
static bool event(GemClient* g, const std::string& value) { GemValue v; v.id = 1101; v.value = value.c_str(); return gem_event(g, 1000, &v, 1) >= GEM_OK; }

static const Item Start = Item::L(Item::A("START"), Item::L());

/// 접속만 하고 읽지 않는 서버. 소켓이 차면 장비의 보내기가 막힌다
struct Deaf
{
    SOCKET s;
    explicit Deaf(int port) { std::atomic<bool> no{ false }; s = connectTo("127.0.0.1", port, 3000, no); int tiny = 4096; setsockopt(s, SOL_SOCKET, SO_RCVBUF, (char*)&tiny, sizeof tiny); put(0xFFFF, 0, 0, 1, Item()); put(1, 0x80 | 1, 13, 0, Item::L(Item::A(""), Item::A(""))); }
    ~Deaf() { closesocket(s); } Deaf(const Deaf&) = delete; Deaf& operator=(const Deaf&) = delete;
    void put(int device, int stream, int function, int kind, const Item& x) { const std::string b = x ? Item::encode(x) : ""; const std::size_t n = 10 + b.size(); const byte h[] = { 0, 0, (byte)(n >> 8), (byte)n, (byte)(device >> 8), (byte)device, (byte)stream, (byte)function, 0, (byte)kind, 0, 0, 0, 9 }; ::send(s, (const char*)h, sizeof h, 0); ::send(s, b.data(), (int)b.size(), 0); }
};

/// 직렬 통신(SECS-I)을 하는 서버. 직렬-이더넷 변환기처럼 TCP로 기다린다
struct Serial
{
    int port = 0; SOCKET l, s = INVALID_SOCKET; std::atomic<bool> stop{ false }; std::mutex m; std::vector<std::string> seen; std::deque<std::string> out; std::thread th;
    Serial() { l = listenOn("127.0.0.1", 0, port); th = std::thread([this] { s = acceptFrom(l); if (s != INVALID_SOCKET) loop(); }); }
    ~Serial() { stop = true; closesocket(l); th.join(); closesocket(s); } Serial(const Serial&) = delete; Serial& operator=(const Serial&) = delete;
    int read(int ms) { for (const int64 due = monotonicMs() + ms; !stop && monotonicMs() < due;) if (waitReadable(s, 10)) { char c; if (recv(s, &c, 1, 0) <= 0) { stop = true; break; } return (byte)c; } return -1; }
    void put(const std::string& b) { ::send(s, b.data(), (int)b.size(), 0); }
    void say(int st, int fn, bool w, std::uint32_t id, const Item& body)
    {
        std::string h = { 0, 1, (char)(st | (w ? 0x80 : 0)), (char)fn, '\x80', 1 }; for (int k = 24; k >= 0; k -= 8) h.push_back((char)(id >> k)); h += Item::encode(body); int sum = 0; for (char c : h) sum += (byte)c; std::lock_guard<std::mutex> g(m); out.push_back(std::string(1, (char)h.size()) + h + (char)(sum >> 8) + (char)sum);
    }
    bool saw(const std::string& n) { std::lock_guard<std::mutex> g(m); return std::count(seen.begin(), seen.end(), n) > 0; }
    void take()
    {
        put("\x04"); std::string b; const int n = read(3000); for (int i = 0; i < n + 2; i++) b.push_back((char)read(1000)); if (stop || n < 10) return; put("\x06"); const int st = b[2] & 0x7F, fn = b[3]; { std::lock_guard<std::mutex> g(m); seen.push_back("S" + str(st) + "F" + str(fn)); } if (b[2] & 0x80) say(st, fn + 1, false, systemBytes((const byte*)b.data()), st == 1 && fn == 13 ? Item::L(Item::B(0), Item::L()) : st == 1 ? Item::L() : Item::B(0));
    }
    void loop()
    {
        while (!stop) { if (read(20) == 5) { take(); continue; } std::string b; { std::lock_guard<std::mutex> g(m); if (out.empty()) continue; b = out.front(); } put("\x05"); int c; do c = read(2000); while (c >= 0 && c != 4 && c != 5); if (c == 5) take(); if (c != 4) continue; put(b); if (read(2000) == 6) { std::lock_guard<std::mutex> g(m); out.pop_front(); } }
    }
};

/// 서버의 원격 명령에 아직 답하지 않고 번호만 적어 둔다
struct Token : Seen { std::atomic<long> token{ 0 }; Token() { on = [this](GemClient*, const std::string& type, const std::string& json) { if (type == "command") token = (long)Json::parse(json).find("token")->integer(); }; } bool wait() { return until([this] { return token != 0; }); } };
static std::string logOf(const std::string& p) { std::string log; const std::string d = combine(folderOf(p), "log"); for (const auto& n : listFiles(d, "*.log")) log += readFile(combine(d, n)); return log; }
static int countOf(const std::string& s, const std::string& x) { int n = 0; for (std::size_t i = s.find(x); i != std::string::npos; i = s.find(x, i + 1)) n++; return n; }

// ---- 이 프로그램이 쓰는 자원 ----
static int lent() { int n = 0; for (std::intptr_t h = 4; h < 100000; h += 4) { DWORD f = 0; int type = 0, k = sizeof type; if (GetHandleInformation((HANDLE)h, &f) && (f & HANDLE_FLAG_INHERIT) && !getsockopt((SOCKET)h, SOL_SOCKET, SO_TYPE, (char*)&type, &k)) n++; } return n; } // 실행한 다른 프로그램에 물려주게 되어 있는 소켓의 수
static HANDLE spawn(const std::string& mode, const std::string& p, BOOL lend) // 이 프로그램을 자식으로 하나 더 띄운다
{
    STARTUPINFOW si; std::memset(&si, 0, sizeof si); si.cb = sizeof si; PROCESS_INFORMATION pi; wchar_t me[MAX_PATH]; GetModuleFileNameW(0, me, MAX_PATH); std::wstring c = L"\"" + std::wstring(me) + L"\" --child " + wide(mode) + L" \"" + wide(p) + L"\""; if (!CreateProcessW(0, &c[0], 0, 0, lend, CREATE_NO_WINDOW, 0, 0, &si, &pi)) return 0; CloseHandle(pi.hThread); return pi.hProcess;
}
struct Use { int handles, threads; int64 kb; std::string text() const { return "핸들 " + str(handles) + ", 스레드 " + str(threads) + ", 메모리 " + str(kb) + "KB"; } };
static Use use()
{
    Use u = { 0, 0, 0 }; DWORD n = 0; GetProcessHandleCount(GetCurrentProcess(), &n); u.handles = (int)n; PROCESS_MEMORY_COUNTERS_EX p; std::memset(&p, 0, sizeof p); GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&p, sizeof p); u.kb = (int64)(p.PrivateUsage / 1024);
    const HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0); THREADENTRY32 t; t.dwSize = sizeof t; for (BOOL ok = Thread32First(s, &t); ok; ok = Thread32Next(s, &t)) if (t.th32OwnerProcessID == GetCurrentProcessId()) u.threads++; CloseHandle(s); return u;
}
static bool closes(GemClient* g, int64 limit, int64& took, int want = GEM_OK) { const int64 t = monotonicMs(); const int r = gem_close(g); took = monotonicMs() - t; return r == want && took <= limit; }

// ================ 시작과 기본 동작 ================
static LONG WINAPI myFilter(EXCEPTION_POINTERS*) { return EXCEPTION_CONTINUE_SEARCH; }
static void basic()
{
    ck({ "설정 파일이 없으면 시작하지 않고 이유를 알려 줌", !gem_start("no_such_file.json", 0, 0) && has(why(), "no_such_file.json") && !gem_start(0, 0, 0) && has(why(), "gem_config.json"), why().substr(0, 80) });
    { const std::string p = config("broken"); writeFile(p, "{ \"port\": "); const bool a = !gem_start(p.c_str(), 0, 0); const std::string w = why(); config("broken", [](Json& j) { j.set("mode", "maybe").set("port", 99999); }); ck({ "틀린 설정 파일도", a && has(w, "설정을 읽을 수 없습니다") && !gem_start(p.c_str(), 0, 0) && has(why(), "mode"), why() }); }
    {
        int port = 0; const SOCKET s = listenOn("127.0.0.1", 0, port); const std::string p = config("taken", [&](Json& j) { j.set("port", port); }); const Use a = use(); const bool no = !gem_start(p.c_str(), 0, 0); const std::string w = why(); const Use b = use(); ck({ "서버용 포트를 다른 프로그램이 쓰고 있으면 이유를 알려 줌", no && has(w, "포트 " + str(port)), w });
        ck({ "  시작에 실패해도 남는 것이 없음", b.threads <= a.threads && b.handles <= a.handles + 2, a.text() + " → " + b.text() }); closesocket(s); GemClient* g = gem_start(p.c_str(), 0, 0); ck({ "  비워 주면 시작됨", g != 0, g ? "" : why() }); gem_close(g);
    }
    {
        // 장비 프로그램 전체에 걸리는 설정을 건드리지 않는지
        wchar_t d0[MAX_PATH], d1[MAX_PATH]; SetUnhandledExceptionFilter(myFilter); const UINT mode = GetErrorMode(), page = GetConsoleOutputCP(); GetCurrentDirectoryW(MAX_PATH, d0); unsigned fp = 0, fp2 = 0; _controlfp_s(&fp, 0, 0);
        const std::string p = config("quiet"); GemClient* g = gem_start(p.c_str(), 0, 0); GetCurrentDirectoryW(MAX_PATH, d1); _controlfp_s(&fp2, 0, 0); ck("프로그램 전체 설정(오류 처리기, 작업 폴더, 콘솔, 소수 계산 방식)을 바꾸지 않음", g && SetUnhandledExceptionFilter(myFilter) == myFilter && GetErrorMode() == mode && GetConsoleOutputCP() == page && std::wstring(d0) == d1 && fp2 == fp); gem_close(g);
    }
    {
        const std::string p = config("main", [](Json& j) { j.set("port", freePort()); }); Seen s; s.on = [](GemClient* c, const std::string& type, const std::string& json) { if (type == "command") { const Json j = Json::parse(json); gem_reply(c, (long)j.find("token")->integer(), j.find("name")->text() == "START" ? 0 : 3); } };
        GemClient* g = gem_start(p.c_str(), Seen::notice, &s); ck({ "시작", g && gem_connected(g), g ? "" : why() }); ck({ "같은 설정으로 또 시작하면 거절", !gem_start(p.c_str(), 0, 0) && has(why(), "이미 실행 중"), why() });
        Host h(state(g, "port")); ck("서버와 온라인", online(g)); h.watch(); ck("이벤트 보고", event(g, "STRIP-1") && h.got("STRIP-1")); ck("서버의 원격 명령 → 콜백에서 답함", h.command("START") == 0 && h.command("STOP") == 3);
        ck("서버의 글자 메시지 → 콜백", h.ask(10, 3, Item::L(Item::B(0), Item::A("HI"))).integer() == 0 && until([&] { return s.count("terminal") == 1; })); ck("첫 알림은 connected, 다음은 hello(현재 상태)", s.at(0) == "connected" && s.at(1) == "hello");
        ck("답을 기다리는 명령", [&] { const Json r = call(g, "{\"id\":7,\"cmd\":\"terminal\",\"text\":\"FROM EQP\"}"); return good(r) && r.find("id")->integer() == 7 && r.find("result")->integer() == 0; }()); ck({ "틀린 명령은 이유를 알려 줌", !good(call(g, "{\"cmd\":\"nope\"}")) && !good(call(g, "x")) && !good(call(g, "")) && gem_call(g, "\"cmd\":\"event\",\"ceid\":77777", 0, 0, 1000) == GEM_ERR_REJECTED && has(why(g), "77777"), why(g) });
        int64 t; ck({ "끝내기", closes(g, 2000, t), str(t) + "ms" });
        ck("끝낸 뒤에 부르면 오류 번호만 돌려줌", gem_close(g) == GEM_ERR_STATE && !gem_connected(g) && gem_event(g, 1000, 0, 0) == GEM_ERR_STATE && gem_alarm(g, 10101, 1) == GEM_ERR_STATE && gem_reply(g, 1, 0) == GEM_ERR_STATE && !good(call(g, "{\"cmd\":\"status\"}")) && !why(g).empty());
        bool safe = gem_close(0) == GEM_OK; for (std::intptr_t x : { (std::intptr_t)0, (std::intptr_t)1000000, (std::intptr_t)-1, (std::intptr_t)&s }) safe = safe && gem_online((GemClient*)x, 1) == GEM_ERR_STATE && !gem_connected((GemClient*)x); ck("엉뚱한 핸들도 죽지 않고 오류 번호", safe);
    }
    {
        GemClient* g = gem_start(config("alone").c_str(), 0, 0); Host h(state(g, "port")); online(g); const int64 t = monotonicMs(); const int a = (int)h.ask(10, 3, Item::L(Item::B(0), Item::A("HI"))).integer(), b = h.command("START"); ck({ "콜백을 주지 않으면 서버의 명령을 바로 거절", a == 2 && b == 2 && monotonicMs() - t < 1000, str(a) + ", " + str(b) + ", " + str(monotonicMs() - t) + "ms" }); gem_close(g);
    }
    {
        wchar_t old[MAX_PATH]; GetCurrentDirectoryW(MAX_PATH, old); const std::string p = config("rel"); SetCurrentDirectoryW(wide(folderOf(p)).c_str()); GemClient* g = gem_start("gem_config.json", 0, 0); ck({ "상대 경로: 작업 폴더에서 찾음", g != 0, g ? "" : why() }); gem_close(g); SetCurrentDirectoryW(old);
        const std::string name = "dll_test_" + str(GetCurrentProcessId()) + ".json", beside = combine(exeFolder(), name); Json j = Json::parse(readFile(p)); for (const char* k : { "logDir", "dataDir", "recipeDir" }) j.set(k, combine(folderOf(p), k)); writeFile(beside, j.dump()); g = gem_start(name.c_str(), 0, 0); ck({ "  없으면 실행 파일 옆에서 찾음", g != 0, g ? "" : why() }); gem_close(g); removeFile(beside);
        const std::string k = config("한글 폴더 온도"); g = gem_start(k.c_str(), 0, 0); gem_close(g); ck({ "한글 경로(UTF-8)", g && listFiles(combine(folderOf(k), "log"), "*.log").size() == 1, g ? "" : why() });
        if (GetACP() == 949) { const std::wstring w = wide(k); char a[600] = ""; WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, a, sizeof a, 0, 0); g = gem_start(a, 0, 0); ck({ "한글 경로(윈도우 기본 CP949)", g != 0, g ? "" : why() }); gem_close(g); }
    }
    {
        Seen s[2]; GemClient* g[2]; for (int i = 0; i < 2; i++) g[i] = gem_start(config("two" + str(i)).c_str(), Seen::notice, &s[i]); Host a(state(g[0], "port")), b(state(g[1], "port")); const bool up = online(g[0]) && online(g[1]); a.watch(); b.watch(); event(g[0], "FIRST"); event(g[1], "SECOND"); ck("한 프로그램에서 드라이버 두 개를 따로 씀", up && a.got("FIRST") && b.got("SECOND") && a.reports == 1 && b.reports == 1); gem_close(g[0]); ck("  하나를 끝내도 다른 것은 그대로", event(g[1], "THIRD") && b.got("THIRD")); gem_close(g[1]);
    }
    {
        // GemDriver.exe와 같은 설정
        const std::string exe = combine(exeFolder(), "..\\GemDriver.exe"), p = config("both", [](Json& j) { j.set("port", freePort()).set("apiPort", 0); }); const auto run = [&](const std::string& option, bool wait) { STARTUPINFOW si; std::memset(&si, 0, sizeof si); si.cb = sizeof si; PROCESS_INFORMATION pi; std::wstring c = wide("\"" + exe + "\" " + option + "\"" + p + "\""); DWORD code = 99; if (!CreateProcessW(0, &c[0], 0, 0, FALSE, CREATE_NO_WINDOW, 0, 0, &si, &pi)) return code; if (wait) { WaitForSingleObject(pi.hProcess, 20000); GetExitCodeProcess(pi.hProcess, &code); } CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return code; };
        GemClient* g = gem_start(p.c_str(), 0, 0); const DWORD code = run("", true); ck({ "DLL로 돌고 있으면 같은 설정의 GemDriver.exe는 거절", g && code == 3, "코드 " + str(code) }); gem_close(g);
        run("", false); until([&] { const HANDLE h = OpenMutexW(SYNCHRONIZE, FALSE, wide("Local\\GemDriver_127.0.0.1_" + Json::parse(readFile(p)).find("port")->text()).c_str()); if (h) CloseHandle(h); return h != 0; }); g = gem_start(p.c_str(), 0, 0); ck({ "  반대로도 거절", !g && has(why(), "이미 실행 중"), why() }); const DWORD stop = run("--stop ", true); g = gem_start(p.c_str(), 0, 0); ck({ "  exe를 끝내면 바로 시작됨", stop == 0 && g, g ? "" : why() }); gem_close(g);
    }
}

// ================ 끝내기 ================
static void closing()
{
    int64 t = 0;
    {
        GemClient* g = gem_start(config("flush").c_str(), 0, 0); Host h(state(g, "port")); online(g); h.watch(); for (int i = 0; i < 300; i++) event(g, str(i)); const bool c = closes(g, 3000, t); bool order = h.values.size() == 300; for (std::size_t i = 0; order && i < 300; i++) order = h.values[i] == str(i); ck({ "끝내기 직전에 넣은 보고 300건도 순서대로 다 보내고 끝냄", c && order, str(h.values.size()) + "건, " + str(t) + "ms" });
    }
    {
        const std::string p = config("deaf"); GemClient* g = gem_start(p.c_str(), 0, 0); Host h(state(g, "port")); online(g); h.watch(); h.mute = true; for (int i = 0; i < 5; i++) event(g, "X"); const bool c = closes(g, 4500, t); ck({ "서버가 보고에 답하지 않으면 3초만 기다리고 끝냄", c && t >= 2500, str(t) + "ms" }); const int n = countOf(logOf(p), "버림: 보내기 전에 끝냄"); ck({ "  저장하지 않는 설정이면 버린 보고를 로그에 남김", n == 5, str(n) + "건" });
    }
    for (int kind = 0; kind < 2; kind++)
    {
        GemClient* g = gem_start(config("waiting" + str(kind)).c_str(), 0, 0); Host h(state(g, "port")); online(g); h.mute = true; std::vector<std::thread> v; std::atomic<int> ended{ 0 }, right{ 0 }; const int n = kind ? 40 : 3;
        for (int i = 0; i < n; i++) v.emplace_back([&] { const int r = gem_call(g, "\"cmd\":\"lotInfo\",\"strip\":\"S1\"", 0, 0, -1); ended++; if (r == GEM_ERR_STATE || r == GEM_ERR_REJECTED) right++; }); Sleep(300); const bool c = closes(g, 1500, t); for (auto& x : v) x.join(); ck({ "서버의 답을 기다리는 함수 " + str(n) + "개가 있어도 바로 끝나고, 함수도 모두 오류로 돌아옴", c && ended == n && right == n, str(t) + "ms, " + str(right.load()) });
    }
    const struct { const char* name; std::function<void(Json&)> f; } away[] = {
        { "장비가 먼저 접속하는 방식인데 서버가 꺼져 있을 때", [](Json& j) { j.set("mode", "active").set("port", freePort()); } }, { "직렬 포트가 없을 때", [](Json& j) { j.set("transport", "secs1").set("comPort", "COM" + str(1000 + GetCurrentProcessId() % 9000)); } }, { "직렬-이더넷 변환기가 꺼져 있을 때", [](Json& j) { j.set("transport", "secs1").set("comPort", "tcp:127.0.0.1:" + str(freePort())); } } };
    for (const auto& x : away) { GemClient* g = gem_start(config("away", x.f).c_str(), 0, 0); const bool s = g != 0; Sleep(700); const bool c = closes(g, 700, t); ck({ std::string(x.name) + "도 바로 끝남", s && c, str(t) + "ms" }); }
    {
        int port = 0; const SOCKET l = listenOn("127.0.0.1", 0, port); GemClient* g = gem_start(config("silent", [&](Json& j) { j.set("transport", "secs1").set("comPort", "tcp:127.0.0.1:" + str(port)).set("t2", 10); }).c_str(), 0, 0); Sleep(1500); const bool c = closes(g, 1000, t); closesocket(l); ck({ "직렬 상대가 대답이 없어도 바로 끝남", c, str(t) + "ms" });
    }
    {
        // 서버가 접속만 하고 읽지 않아서 보내기가 막힌 경우
        const std::string p = config("stuffed", [](Json& j) { j.set("port", freePort()).set("onlineCheck", false); }); Token n; GemClient* g = gem_start(p.c_str(), Seen::notice, &n); Deaf h(state(g, "port")); online(g); h.put(1, 0x80 | 2, 41, 0, Start); n.wait();
        const Json body = Json::object({ { "t", "A" }, { "v", std::string(8000000, 'x') } }); std::atomic<int> back{ 0 }; std::vector<std::thread> v; for (int i = 0; i < 3; i++) v.emplace_back([&] { call(g, Json::object({ { "cmd", "send" }, { "s", 1 }, { "f", 1 }, { "wait", false }, { "body", body } }).dump(), 60000); back++; }); const bool stuck = until([&] { const Json r = call(g, "{\"cmd\":\"send\",\"s\":1,\"f\":1,\"wait\":false}", 300); const Json* c = r.find("code"); return c && c->integer() == GEM_ERR_TIMEOUT; }, 20000); // 짧은 메시지도 0.3초 안에 나가지 못하면 막힌 것이다
        const int64 a = monotonicMs(); const int r = gem_reply(g, n.token, 0); const int64 w = monotonicMs() - a; const bool full = stuck && back == 0; ck({ "서버가 읽지 않아 보내기가 막혀도 gem_reply는 5초 뒤에 돌아옴", full && r == GEM_ERR_TIMEOUT && w < 6000, str(r) + ", " + str(w) + "ms, 먼저 돌아온 것 " + str(back.load()) });
        const bool c = closes(g, 1500, t); for (auto& x : v) x.join(); ck({ "  막힌 채로 바로 끝남", full && c, str(t) + "ms" }); g = gem_start(p.c_str(), 0, 0); ck({ "  같은 포트로 바로 다시 시작됨", g != 0, g ? "" : why() }); gem_close(g);
    }
    {
        // 장비 프로그램이 실행한 다른 프로그램이 소켓을 물려받으면, 끝낸 뒤에도 포트가 열려 있고 서버는 끊긴 줄 모른다
        const std::string p = config("lend", [](Json& j) { j.set("port", freePort()); }); GemClient* g = gem_start(p.c_str(), 0, 0); Host h(state(g, "port")); online(g); const HANDLE other = spawn("sleep", p, TRUE); const bool c = closes(g, 3000, t), cut = until([&] { return h.link->state() != LinkState::Selected; }, 1000); g = gem_start(p.c_str(), 0, 0);
        ck({ "다른 프로그램을 실행해 둔 채로 끝내도 서버와 끊기고, 같은 포트로 다시 시작됨", other && c && cut && g && online(g), std::string(cut ? "끊김" : "안 끊김") + ", " + (g ? "시작" : why()) }); gem_close(g); TerminateProcess(other, 0); CloseHandle(other);
        int n[3]; for (int i = 0; i < 3; i++) { int port = 0; const SOCKET l = listenOn("127.0.0.1", 0, port); g = gem_start(config("lent" + str(i), [&](Json& j) { if (i == 1) j.set("mode", "active").set("port", port); if (i == 2) j.set("transport", "secs1").set("comPort", "tcp:127.0.0.1:" + str(port)); }).c_str(), 0, 0); std::unique_ptr<Host> x; SOCKET s = INVALID_SOCKET; if (i) s = acceptFrom(l); else { x.reset(new Host(state(g, "port"))); online(g); } n[i] = lent(); gem_close(g); closesocket(s); closesocket(l); }
        ck({ "  물려주는 소켓이 없음(접속을 기다리는 방식, 접속하는 방식, 직렬-이더넷)", n[0] + n[1] + n[2] == 0, str(n[0]) + ", " + str(n[1]) + ", " + str(n[2]) });
    }
    {
        int got = 0; const int all = 8; for (int i = 0; i < all; i++) { Serial h; Token n; GemClient* g = gem_start(config("line", [&](Json& j) { j.set("transport", "secs1").set("comPort", "tcp:127.0.0.1:" + str(h.port)).set("t2", 3); }).c_str(), Seen::notice, &n); online(g); h.say(2, 41, true, 77, Start); n.wait(); gem_reply(g, n.token, 0); gem_close(g); until([&] { return h.stop.load(); }, 1500); got += h.saw("S2F42"); } ck({ "직렬 통신에서 답하자마자 끝내도 서버가 답을 받음", got == all, str(all) + "번 중 " + str(got) });
    }
    {
        // 같은 번호의 포트로 바로 다시 시작(장비 프로그램을 껐다 켬)
        const std::string p = config("fixed", [](Json& j) { j.set("port", freePort()); }); int ok = 0; Host h((int)Json::parse(readFile(p)).find("port")->integer()); for (int i = 0; i < 10; i++) { GemClient* g = gem_start(p.c_str(), 0, 0); if (g && until([&] { return state(g, "controlCode") >= 4; }, 6000)) ok++; else std::cout << "  " << why() << std::endl; gem_close(g); } ck({ "같은 포트로 끄고 바로 켜기 10번, 매번 서버와 온라인", ok == 10, str(ok) });
        std::atomic<bool> no{ false }; const int port = (int)Json::parse(readFile(p)).find("port")->integer(); h.link->stop(); GemClient* g = gem_start(p.c_str(), 0, 0); const SOCKET s = connectTo("127.0.0.1", port, 3000, no); Sleep(300); gem_close(g); const int64 a = monotonicMs(); g = gem_start(p.c_str(), 0, 0); ck({ "서버가 옛 연결을 아직 닫지 않았어도 바로 다시 시작됨", g != 0, g ? str(monotonicMs() - a) + "ms" : why() }); gem_close(g); closesocket(s);
    }
}

// ================ 못 보낸 보고와 로그 ================
static void keeping()
{
    int64 t = 0; const auto spool = [](Json& j) { j.set("spoolEnabled", true).set("spoolMax", 10000); }; const auto alone = [](GemClient* g) { return until([&] { return state(g, "communicating") == 0; }); };
    {
        const std::string p = config("down", spool); GemClient* g = gem_start(p.c_str(), 0, 0); { Host h(state(g, "port")); online(g); h.watch(); } alone(g); for (int i = 0; i < 300; i++) event(g, str(i)); const bool c = closes(g, 3000, t);
        g = gem_start(p.c_str(), 0, 0); const int n = state(g, "spooled"); ck({ "서버와 끊긴 동안 넣은 보고 300건: 바로 끝내도 저장됨", c && n == 300, str(n) + "건, " + str(t) + "ms" }); Host h(state(g, "port")); online(g); const int64 ack = h.ask(6, 23, Item::U1(0)).integer(); until([&] { return h.reports >= 300; }); Sleep(200); std::lock_guard<std::mutex> l(h.m); bool order = h.values.size() == 300; for (std::size_t i = 0; order && i < 300; i++) order = h.values[i] == str(i); ck({ "  다시 켠 뒤 서버가 달라고 하면(S6F23) 순서대로 보냄", ack == 0 && order, str(h.values.size()) + "건" }); gem_close(g);
    }
    {
        const std::string p = config("mute", spool); GemClient* g = gem_start(p.c_str(), 0, 0); { Host h(state(g, "port")); online(g); h.watch(); h.mute = true; for (int i = 0; i < 100; i++) event(g, str(i)); closes(g, 4500, t); } g = gem_start(p.c_str(), 0, 0); const int n = state(g, "spooled"); ck({ "서버가 답하지 않는 동안 넣은 보고 100건: 끝내도 저장됨", n == 100, str(n) + "건, " + str(t) + "ms" }); gem_close(g);
    }
    {
        int ok = 0; const int all = 15; const std::string p = config("last", spool); for (int i = 0; i < all; i++) { GemClient* g = gem_start(p.c_str(), 0, 0); if (state(g, "spooled") == i) ok++; { Host h(state(g, "port")); online(g); if (!i) h.watch(); } alone(g); event(g, "LAST"); gem_close(g); } ck({ "마지막 보고 하나를 넣고 바로 끝내기 " + str(all) + "번, 매번 저장됨", ok == all, str(ok) });
    }
    {
        // 디스크가 가득 찼거나 다른 프로그램이 로그 파일을 잡고 있는 경우
        const std::string p = config("locked"), d = combine(folderOf(p), "log"); makeFolders(d); const std::string f = combine(d, "GEM_" + formatTime(localTicks(), "yyyyMMdd") + ".log"); const HANDLE x = CreateFileW(wide(f).c_str(), GENERIC_WRITE, 0, 0, OPEN_ALWAYS, 0, 0); GemClient* g = gem_start(p.c_str(), 0, 0);
        { Host h(state(g, "port")); online(g); h.watch(); for (int i = 0; i < 700; i++) event(g, str(i)); const bool all = until([&] { return h.reports == 700; }, 20000), c = closes(g, 1500, t); ck({ "로그 파일을 쓸 수 없어도 통신은 그대로이고 바로 끝남", x != INVALID_HANDLE_VALUE && all && c, str(t) + "ms" }); }
        g = gem_start(p.c_str(), 0, 0); Sleep(300); CloseHandle(x); { Host h(state(g, "port")); online(g); } ck("  다시 쓸 수 있게 되면 밀린 로그부터 씀", until([&] { return has(readFile(f), "시작: 서버용"); })); gem_close(g);
    }
}

// ================ 되풀이 ================
static void again()
{
    const std::string p = config("again"); const auto round = [&](bool host) { GemClient* g = gem_start(p.c_str(), 0, 0); if (!g) return false; bool ok = true; if (host) { Host h(state(g, "port")); ok = online(g); h.watch(); ok = ok && event(g, "A") && h.got("A"); ok = gem_close(g) == GEM_OK && ok; } else ok = gem_close(g) == GEM_OK; return ok; };
    int ok = 0; for (int i = 0; i < 40; i++) ok += round(i % 4 == 0); const Use a = use(); const int64 t = monotonicMs(); for (int i = 0; i < 400; i++) ok += round(false); const int64 each = (monotonicMs() - t) / 400; for (int i = 0; i < 30; i++) ok += round(true); const Use b = use();
    ck({ "시작하고 끝내기 470번", ok == 470, str(ok) + "번, 한 번에 " + str(each) + "ms" }); ck({ "  스레드와 핸들이 쌓이지 않음", b.threads <= a.threads && b.handles <= a.handles + 5, a.text() + " → " + b.text() }); ck("  메모리가 쌓이지 않음", b.kb < a.kb + 1500);
}

// ================ 콜백 ================
static void callback()
{
    int64 t = 0;
    {
        Seen s; std::atomic<int> inside{ 99 }, slow{ 99 }; s.on = [&](GemClient* c, const std::string& type, const std::string&) { if (type == "terminal") { inside = gem_close(c); slow = gem_call(c, "\"cmd\":\"terminal\",\"text\":\"BACK\"", 0, 0, 5000); } }; GemClient* g = gem_start(config("inside").c_str(), Seen::notice, &s); Host h(state(g, "port")); online(g); h.ask(10, 3, Item::L(Item::B(0), Item::A("X")));
        ck("콜백 안에서 gem_close를 부르면 거절", until([&] { return inside != 99; }) && inside == GEM_ERR_STATE); ck("  콜백 안에서 서버의 답을 기다리는 명령도 됨", until([&] { return slow != 99; }) && slow == GEM_OK && gem_connected(g)); ck({ "  밖에서는 정상으로 끝남", closes(g, 2000, t), str(t) + "ms" });
    }
    {
        Seen s; std::atomic<int> after{ 0 }; s.on = [&](GemClient*, const std::string& type, const std::string& json) { if (type == "terminal") { if (has(json, "BAD")) throw std::runtime_error("장비 프로그램의 오류"); if (has(json, "NUM")) throw 5; after++; } }; const std::string p = config("throw"); GemClient* g = gem_start(p.c_str(), Seen::notice, &s); Host h(state(g, "port")); online(g);
        for (const char* x : { "BAD", "NUM", "GOOD" }) h.ask(10, 3, Item::L(Item::B(0), Item::A(x))); ck("콜백에서 예외가 나도 계속 돎", until([&] { return after == 1; }) && gem_close(g) == GEM_OK); std::string log; for (const auto& n : listFiles(combine(folderOf(p), "log"), "*.log")) log += readFile(combine(combine(folderOf(p), "log"), n)); ck("  로그에 남음", has(log, "알림 처리 함수에서 오류가 남: terminal"));
    }
    for (int late : { 0, 300 })
    {
        // 화면 스레드가 gem_close에서 기다리는데 콜백이 그 화면에 글자를 쓰는 경우(SendMessage). late: 끝내기 시작한 뒤에 보냄
        const HWND w = CreateWindowW(L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, 0, 0, 0); Signal in; std::atomic<int> told{ 0 }; Seen s; s.on = [&](GemClient*, const std::string& type, const std::string&) { if (type != "terminal") return; in.set(); Sleep(late); SendMessageW(w, WM_SETTEXT, 0, (LPARAM)L"HI"); told++; };
        GemClient* g = gem_start(config("screen").c_str(), Seen::notice, &s); { Host h(state(g, "port")); online(g); h.ask(10, 3, Item::L(Item::B(0), Item::A("X"))); in.wait(5000); const bool c = closes(g, 1500, t); wchar_t x[9] = L""; GetWindowTextW(w, x, 9); ck({ std::string("콜백이 화면에 글자를 쓰는 중에 화면 스레드가 끝내도 서로 막히지 않음") + (late ? "(끝내기 시작한 뒤)" : ""), c && told == 1 && std::wstring(x) == L"HI", str(t) + "ms" }); } DestroyWindow(w);
    }
    {
        // 콜백이 영영 돌아오지 않는 경우
        Signal in, out; Seen* s = new Seen(); s->on = [&](GemClient*, const std::string& type, const std::string&) { if (type == "terminal") { in.set(); out.wait(); } }; const std::string p = config("stuck", [](Json& j) { j.set("port", freePort()); }); GemClient* g = gem_start(p.c_str(), Seen::notice, s); Host h(state(g, "port")); online(g); h.ask(10, 3, Item::L(Item::B(0), Item::A("X"))); in.wait(5000);
        ck({ "콜백이 돌아오지 않으면 5초 뒤에 GEM_ERR_TIMEOUT으로 끝냄", closes(g, 6500, t, GEM_ERR_TIMEOUT) && t >= 4500, str(t) + "ms" }); g = gem_start(p.c_str(), 0, 0); ck({ "  그래도 같은 설정으로 다시 시작됨", g && online(g), g ? "" : why() }); const Use a = use(); out.set(); const bool left = until([&] { return use().threads < a.threads; }); ck({ "  늦게 돌아온 콜백이 문제를 일으키지 않음", left && gem_connected(g), a.text() + " → " + use().text() }); gem_close(g);
    }
    {
        // 장비 프로그램이 오래 멈춰 있는 동안 알림이 쏟아짐
        Signal in, out; Seen s; std::atomic<bool> first{ true }; s.on = [&](GemClient*, const std::string& type, const std::string&) { if (type == "terminal" && first.exchange(false)) { in.set(); out.wait(); } }; const std::string p = config("flood", [](Json& j) { j.set("logMaxLines", 1); }); GemClient* g = gem_start(p.c_str(), Seen::notice, &s); Host h(state(g, "port")); online(g); const Use a = use(); std::vector<std::thread> v;
        for (int k = 0; k < 4; k++) v.emplace_back([&] { for (int i = 0; i < 1700; i++) h.ask(10, 3, Item::L(Item::B(0), Item::A("T"))); }); for (auto& x : v) x.join(); const Use b = use(); const bool alive = h.ask(1, 1, Item()).count() == 2; out.set(); const bool hello = until([&] { return s.count("hello") == 2; }, 15000); const int got = s.count("terminal");
        ck({ "콜백이 멈춘 동안 알림 6,800건: 서버와의 통신은 그대로", alive && in.isSet(), a.text() + " → " + b.text() }); ck({ "  5,000건까지 쌓았다가 전하고, 그 뒤 현재 상태(hello)를 다시 알림", hello && got >= 5000 && got <= 5002, str(got) + "건" }); gem_close(g);
    }
}

// ================ 불러오고 내리기, 끝내지 않고 종료 ================
struct Dll // 이름을 바꾼 사본을 직접 불러온다. 이 프로그램이 처음부터 쓰는 GemDriver.dll은 내려가지 않기 때문이다
{
    std::string path = combine(base, "GemDriver_copy.dll"); HMODULE h = 0; decltype(&gem_start) start = 0; decltype(&gem_close) close = 0; decltype(&gem_json_call) json = 0; decltype(&gem_free) release = 0;
    Dll() { CopyFileW(wide(combine(exeFolder(), "GemDriver.dll")).c_str(), wide(path).c_str(), FALSE); }
    bool load() { h = LoadLibraryW(wide(path).c_str()); if (!h) return false; start = (decltype(&gem_start))GetProcAddress(h, "gem_start"); close = (decltype(&gem_close))GetProcAddress(h, "gem_close"); json = (decltype(&gem_json_call))GetProcAddress(h, "gem_json_call"); release = (decltype(&gem_free))GetProcAddress(h, "gem_free"); return start && close && json && release; }
    bool loaded() const { return GetModuleHandleW(wide(path).c_str()) != 0; }
};
static DWORD child(const std::string& mode, const std::string& p, int64& took)
{
    DWORD code = 98; const int64 t = monotonicMs(); const HANDLE h = spawn(mode, p, FALSE); if (!h) return 97; if (WaitForSingleObject(h, 15000) != WAIT_OBJECT_0) TerminateProcess(h, 98); WaitForSingleObject(h, 5000); GetExitCodeProcess(h, &code); CloseHandle(h); took = monotonicMs() - t; return code;
}
struct Forgetful { GemClient* g = 0; ~Forgetful() { if (g) gem_close(g); } }; static Forgetful forgetful; // 전역 객체가 지워질 때 끝내는 프로그램
static int asChild(const std::string& mode, const std::string& p)
{
    if (mode == "sleep") { Sleep(30000); return 0; } SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS); static Seen s; GemClient* g = gem_start(p.c_str(), Seen::notice, &s); if (!g) return 50; static std::unique_ptr<Host> h(new Host(state(g, "port"))); if (!online(g)) return 51; h->watch(); if (mode == "return") return 0; if (mode == "global") { forgetful.g = g; h.reset(); return 0; }
    s.on = [](GemClient*, const std::string& type, const std::string&) { if (type == "terminal") Sleep(60000); }; if (mode == "callback") { h->ask(10, 3, Item::L(Item::B(0), Item::A("X"))); Sleep(100); ExitProcess(0); } for (int i = 0; i < 6; i++) std::thread([g] { for (int k = 0;; k++) event(g, str(k)); }).detach(); Sleep(300); ExitProcess(0); // busy
}
static void load()
{
    const std::string p = config("load"); Dll d; int ok = 0, gone = 0; std::string why; const auto number = [&](GemClient* g, const char* key) { char* a = d.json(g, "{\"cmd\":\"status\"}", 5000); const Json j = a ? Json::parse(a) : Json(); if (a) d.release(a); const Json* r = j.isObject() ? j.find("result") : 0; return r && r->find(key) ? (int)r->find(key)->integer() : -1; };
    const auto round = [&](bool host)
    {
        if (!d.load()) { why += " 불러오기"; return; } Seen s; GemClient* g = d.start(p.c_str(), Seen::notice, &s); std::string bad; if (!g) bad += " 시작";
        if (g && host) { Host h(number(g, "port")); if (!until([&] { return number(g, "controlCode") >= 4; })) bad += " 온라인"; else { if (h.ask(10, 3, Item::L(Item::B(0), Item::A("X"))).integer() != 0) bad += " 글자 메시지의 답"; if (!until([&] { return s.count("terminal") == 1; })) bad += " 알림 " + str(s.count("terminal")) + "개"; } /* 알림은 다른 스레드로 온다 */ const int c = d.close(g); if (c != GEM_OK) bad += " 끝내기 " + str(c); }
        else if (g) { if (number(g, "port") <= 0) bad += " 상태"; const int c = d.close(g); if (c != GEM_OK) bad += " 끝내기 " + str(c); }
        if (bad.empty()) ok++; else why += bad; FreeLibrary(d.h); if (!d.loaded()) gone++;
    };
    for (int i = 0; i < 10; i++) round(i % 2 == 0); const Use a = use(); for (int i = 0; i < 90; i++) round(i % 3 == 0); const Use b = use(); ck({ "DLL을 불러와서 쓰고 내리기 100번", ok == 100 && gone == 100, str(ok) + ", " + str(gone) + why }); ck({ "  쌓이는 것이 없음", b.threads <= a.threads && b.handles <= a.handles + 5 && b.kb < a.kb + 2000, a.text() + " → " + b.text() });
    {
        Signal in, out; Seen s; s.on = [&](GemClient*, const std::string& type, const std::string&) { if (type == "hello") { in.set(); out.wait(); } }; d.load(); GemClient* g = d.start(p.c_str(), Seen::notice, &s); in.wait(5000); const int r = d.close(g); FreeLibrary(d.h); const bool kept = d.loaded(); out.set(); Sleep(300); ck("콜백이 돌아오지 않은 채 DLL을 내려도 죽지 않음(DLL이 남아 있음)", r == GEM_ERR_TIMEOUT && kept);
    }
    int64 t = 0; for (const auto& x : { std::make_pair("return", "gem_close 없이 main이 끝남"), std::make_pair("global", "전역 객체가 지워질 때 gem_close"), std::make_pair("callback", "콜백이 도는 중에 ExitProcess"), std::make_pair("busy", "여러 스레드가 보고하는 중에 ExitProcess") }) { const DWORD c = child(x.first, config(std::string("child_") + x.first), t); ck({ std::string("프로그램 종료: ") + x.second, c == 0 && t < 8000, "코드 " + str(c) + ", " + str(t) + "ms" }); }
}

// ================ 동시에 ================
static void race()
{
    const std::string p = config("race"); std::atomic<GemClient*> cur{ 0 }; std::atomic<bool> stop{ false }; std::atomic<int64> calls{ 0 }, odd{ 0 }, sent{ 0 }; std::vector<std::thread> v; Seen s;
    for (int k = 0; k < 8; k++) v.emplace_back([&, k] { char out[4096]; for (int i = 0; !stop; i++) { GemClient* g = cur; int r = 0; switch ((i + k) % 7) { case 0: r = gem_call(g, "\"cmd\":\"status\"", out, sizeof out, 5000); break; case 1: { if (i % 700) break; GemValue x; x.id = 1101; x.value = "R"; r = gem_event(g, 1000, &x, 1); if (r >= GEM_OK) sent++; break; } case 2: r = gem_alarm(g, 10101, i % 2); break; case 3: r = gem_call(g, "\"cmd\":\"terminal\",\"text\":\"T\"", 0, 0, i % 50); break; case 4: r = gem_remote(g, i % 2); break; case 5: gem_last_error(g, out, sizeof out); gem_connected(g); break; default: r = gem_reply(g, i, 0); } calls++; if (r < GEM_OK && r != GEM_ERR_STATE && r != GEM_ERR_REJECTED && r != GEM_ERR_TIMEOUT) odd++; } });
    int rounds = 0, bad = 0; const int64 due = monotonicMs() + 15000; int64 worst = 0; while (monotonicMs() < due) { GemClient* g = gem_start(p.c_str(), Seen::notice, &s); if (!g) { bad++; std::cout << "  " << why() << std::endl; Sleep(100); continue; } cur = g; { std::unique_ptr<Host> h; if (rounds % 2 == 0) h.reset(new Host(state(g, "port"))); Sleep(rounds % 5 * 40); const int64 t = monotonicMs(); if (gem_close(g) != GEM_OK) bad++; worst = std::max(worst, monotonicMs() - t); } rounds++; { std::lock_guard<std::mutex> l(s.m); s.v.clear(); } }
    stop = true; for (auto& x : v) x.join(); ck({ "스레드 8개가 계속 부르는 동안 시작하고 끝내기를 되풀이(15초)", bad == 0 && odd == 0 && rounds > 20 && sent > 0, str(rounds) + "번, 호출 " + str(calls.load()) + "건, 끝내는 데 최대 " + str(worst) + "ms" });
}

static void wipe(const std::string& d) { WIN32_FIND_DATAW f; const HANDLE h = FindFirstFileW(wide(combine(d, "*")).c_str(), &f); if (h == INVALID_HANDLE_VALUE) return; do { const std::string n = narrow(f.cFileName); if (n == "." || n == "..") continue; if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) wipe(combine(d, n)); else removeFile(combine(d, n)); } while (FindNextFileW(h, &f)); FindClose(h); RemoveDirectoryW(wide(d).c_str()); }
/// 지난번 시험이 남긴 폴더를 지운다. 내리지 못하게 한 DLL의 사본은 그 시험이 끝나야 지울 수 있다. 지금 돌고 있는 시험의 것은 두고 간다
static void wipeOld(const std::string& temp)
{
    WIN32_FIND_DATAW f; const HANDLE h = FindFirstFileW(wide(combine(temp, "gemdll_*")).c_str(), &f); if (h == INVALID_HANDLE_VALUE) return;
    do { const std::string n = narrow(f.cFileName); int64 pid = 0; if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || !parseInt(n.substr(7), pid)) continue; const HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)pid); const bool over = p ? WaitForSingleObject(p, 0) == WAIT_OBJECT_0 : GetLastError() == ERROR_INVALID_PARAMETER; if (p) CloseHandle(p); if (over) wipe(combine(temp, n)); } while (FindNextFileW(h, &f)); FindClose(h);
}

int main(int argc, char** argv)
{
    wchar_t w[MAX_PATH + 1]; GetTempPathW(MAX_PATH, w); if (argc > 3 && std::string(argv[1]) == "--child") return asChild(argv[2], fullPath(argv[3])); SetConsoleOutputCP(CP_UTF8); const std::string only = argc > 1 ? argv[1] : ""; wipeOld(fullPath(narrow(w))); base = combine(fullPath(narrow(w)), "gemdll_" + str(GetCurrentProcessId())); makeFolders(base);
    const int64 t = monotonicMs(); const struct { const char* name; void (*f)(); } all[] = { { "basic", basic }, { "close", closing }, { "keep", keeping }, { "again", again }, { "callback", callback }, { "load", load }, { "race", race } };
    for (const auto& x : all) if (only.empty() || only == x.name) try { x.f(); } catch (const std::exception& e) { ck(std::string("예상하지 못한 오류 ") + e.what(), false); }
    wipe(base);
    char sec[16]; std::snprintf(sec, sizeof sec, "%.1f", (monotonicMs() - t) / 1000.0); std::cout << "== dll " << (only.empty() ? "" : only + " ") << sizeof(void*) * 8 << "비트: " << passed << " 통과, " << failed << " 실패, " << sec << "초" << std::endl; std::cout.flush(); return failed != 0;
}
