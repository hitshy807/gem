// GemDriver.dll: 장비 프로그램 안에서 도는 드라이버. 함수 설명은 client_c\gem_client.h.
// 남의 프로그램 안에서 돌기 때문에 지키는 것: 예외를 밖으로 던지지 않는다. 프로그램 전체에 걸리는 설정(오류 처리기, 콘솔 등)을 바꾸지 않는다. gem_close가 끝나면 스레드, 파일, 포트를 남기지 않는다.
#include "../src/api.hpp"
#include "../client_c/gem_client.h"

#include <cstdlib>
#include <cstring>
#include <future>

using namespace gem;

namespace {

/// 장비 프로그램에 알림을 전하는 곳. 알림은 한 스레드에서 생긴 순서대로 전한다. 콜백이 돌아오지 않아도 드라이버를 끝낼 수 있도록 드라이버와 따로 둔다.
struct Mailbox
{
    struct Notice { std::string type, json; };
    GemClient* handle = 0; GemCallback cb = 0; void* user = 0; std::function<Json()> hello; std::function<void(const std::string&)> say; Queue<Notice> q{ 5000 }; std::atomic<bool> closing{ false }; std::atomic<int> lost{ 0 }; std::atomic<DWORD> thread{ 0 };

    void put(const Json& j) { if (cb && !closing && !q.put({ j.find("evt")->text(), j.dump() }) && !closing && lost++ == 0) say("장비 프로그램이 알림을 처리하지 않아 쌓지 못하고 버림"); }
    void call(const std::string& type, const std::string& json) { try { cb(handle, type.c_str(), json.c_str(), user); } catch (...) { if (!closing) say("장비 프로그램의 알림 처리 함수에서 오류가 남: " + type); } }
    void loop()
    {
        thread = GetCurrentThreadId(); Notice n;
        while (q.take(n))
        {
            if (closing) return; call(n.type, n.json);
            if (!closing && lost > 0 && q.size() == 0) { say("버린 알림 " + str(lost.exchange(0)) + "건. 현재 상태를 다시 알림"); call("hello", hello().dump()); } // exe 방식에서 끊었다가 다시 붙을 때와 같다
        }
    }
};

struct Driver // 드라이버 한 벌. 아래에서 위 순서로 지워진다
{
    std::shared_ptr<Config> cfg; HANDLE name = 0; std::unique_ptr<FileLog> log; Threads threads, caller; std::unique_ptr<Equipment> eq; std::unique_ptr<Api> api; std::shared_ptr<Mailbox> box; std::mutex m; std::string error;
    ~Driver() { if (name) CloseHandle(name); }
};
typedef std::shared_ptr<Driver> DriverP;

// 이 표는 일부러 지우지 않는다. gem_close 없이 프로그램이 끝날 때, 이미 멈춘 스레드가 쥐고 있던 것을 건드리지 않기 위해서다
struct Table { std::mutex m; std::map<std::intptr_t, DriverP> all; std::intptr_t last = 0; std::string error; };
Table& table() { static Table* t = new Table(); return *t; }
DriverP find(GemClient* g) { Table& t = table(); std::lock_guard<std::mutex> l(t.m); auto i = t.all.find((std::intptr_t)g); return i == t.all.end() ? nullptr : i->second; }
bool forget(GemClient* g) { Table& t = table(); std::lock_guard<std::mutex> l(t.m); return t.all.erase((std::intptr_t)g) != 0; }

const char* const Ended = "드라이버가 시작되지 않았거나 이미 끝났습니다"; const char* const Late = "응답 시간 초과";

std::string locate(const char* given)
{
    std::string p = given && *given ? given : "gem_config.json"; if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, p.data(), (int)p.size(), 0, 0)) { const int n = MultiByteToWideChar(CP_ACP, 0, p.data(), (int)p.size(), 0, 0); std::wstring w(n, 0); MultiByteToWideChar(CP_ACP, 0, p.data(), (int)p.size(), &w[0], n); p = narrow(w); } // 완성형 한글(CP949)로 준 경로도 받는다
    const std::string here = fullPath(p), beside = fullPath(combine(exeFolder(), p)); return !exists(here) && exists(beside) ? beside : here;
}
void copy(const std::string& s, char* out, int size) // 자를 때 글자 중간에서 끊지 않는다
{
    if (!out || size <= 0) return; std::size_t n = std::min(s.size(), (std::size_t)size - 1); if (n < s.size()) while (n > 0 && ((byte)s[n] & 0xC0) == 0x80) n--; std::memcpy(out, s.data(), n); out[n] = 0;
}
/// 스레드가 끝나기를 기다리면서, 그 스레드가 지금 이 스레드의 화면으로 보낸 SendMessage를 처리해 준다. 그러지 않으면 콜백과 서로 기다리게 된다. 화면이 있는 프로그램이면 user32.dll이 이미 올라와 있다.
DWORD waitServing(HANDLE h, DWORD ms)
{
    typedef DWORD(WINAPI * Wait)(DWORD, const HANDLE*, DWORD, DWORD, DWORD); typedef BOOL(WINAPI * Peek)(MSG*, HWND, UINT, UINT, UINT); const HMODULE u = GetModuleHandleW(L"user32.dll"); const Wait wait = u ? (Wait)GetProcAddress(u, "MsgWaitForMultipleObjectsEx") : 0; const Peek peek = u ? (Peek)GetProcAddress(u, "PeekMessageW") : 0; if (!wait || !peek) return WaitForSingleObject(h, ms);
    for (const int64 until = monotonicMs() + ms;;) { const DWORD r = wait(1, &h, (DWORD)std::max<int64>(0, until - monotonicMs()), QS_SENDMESSAGE, MWMO_INPUTAVAILABLE); if (r != WAIT_OBJECT_0 + 1) return r; MSG m; peek(&m, 0, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE); if (monotonicMs() > until) return WAIT_TIMEOUT; }
}
/// 다 끝나면 true. 끝나지 않은 스레드가 있으면, 그 스레드가 쓰는 것을 지우지 않고 남겨 둔다.
bool shut(const DriverP& d)
{
    d->box->closing = true; d->box->q.close(); d->log->write("종료"); d->api->stop(); d->eq->stop(); bool ended = d->threads.join(20000); const bool called = d->caller.join(5000, waitServing);
    for (int i = 0; i < 1000 && ended && d.use_count() > 1; i++) Sleep(10); if (d.use_count() > 1) ended = false; // 다른 스레드가 부르던 함수가 돌아가기를 기다린다
    ended = ended && d->threads.join(5000); if (ended) { d->api.reset(); d->eq.reset(); } else d->log->write("끝나지 않은 일이 있어 남겨 둠"); ended = d->log->stop() && ended; // 그 함수가 돌아가기 직전에 만든 스레드가 있으면 그것도 기다린다
    if (!ended || !called) { HMODULE self; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&table, &self); } if (!ended) { CloseHandle(d->name); d->name = 0; new DriverP(d); } return ended && called; // 이름은 놓아 준다. 포트와 파일이 닫혀 있으면 같은 설정으로 다시 시작할 수 있다
}
/// 요청 하나를 처리하고 답을 받는다
int ask(GemClient* g, const std::string& line, int ms, Json& reply)
{
    const DriverP d = find(g); if (!d) return GEM_ERR_STATE; auto p = std::make_shared<std::promise<Json> >(); auto wanted = std::make_shared<std::atomic<bool> >(true); std::future<Json> f = p->get_future();
    d->api->handle(line, [p](const Json& j) { p->set_value(j); }, [wanted] { return wanted->load(); }); p.reset();
    if (ms < 0) f.wait(); else if (f.wait_for(std::chrono::milliseconds(ms)) != std::future_status::ready) { *wanted = false; return GEM_ERR_TIMEOUT; }
    try { reply = f.get(); } catch (const std::future_error&) { return GEM_ERR_STATE; } return GEM_OK; // 답 없이 버려졌으면 끝내는 중이다
}
int fail(GemClient* g, int code, const std::string& why) { const DriverP d = find(g); if (d) { std::lock_guard<std::mutex> l(d->m); d->error = why; } return code; }

} // namespace

extern "C" {

GemClient* GEM_CC gem_start(const char* config, GemCallback cb, void* user)
{
    Table& t = table(); std::string why;
    try
    {
        const DriverP d = std::make_shared<Driver>(); const std::string path = locate(config); try { d->cfg = Config::load(path); } catch (const std::exception& e) { throw Error("설정을 읽을 수 없습니다: " + path + "\n" + e.what()); } const Config& c = *d->cfg;
        std::intptr_t id; { std::lock_guard<std::mutex> l(t.m); id = ++t.last; } GemClient* const g = (GemClient*)id; const std::string key = c.transport == "hsms" && c.port == 0 ? "pid_" + str(GetCurrentProcessId()) + "_" + str(id) : c.key();
        d->name = CreateMutexW(0, FALSE, wide("Local\\GemDriver_" + key).c_str()); if (!d->name || GetLastError() == ERROR_ALREADY_EXISTS) throw Error("이미 실행 중입니다. 같은 설정을 쓰는 프로그램이나 GemDriver.exe가 켜져 있는지 확인하세요.");
        FileLog* log = (d->log.reset(new FileLog(c.logDir, c.logDays, false)), d->log.get()); d->threads.onError = d->caller.onError = [log](const std::string& s) { log->write("스레드 오류: " + s); };
        d->eq.reset(new Equipment(d->cfg, *log, d->threads)); d->api.reset(new Api(*d->eq, *log, d->threads, true)); Equipment* eq = d->eq.get(); const auto box = d->box = std::make_shared<Mailbox>();
        box->handle = g; box->cb = cb; box->user = user; box->say = [log](const std::string& s) { log->write(s); }; box->hello = [eq] { Json h = eq->status(); return h.set("evt", "hello"); }; d->api->hasProgram = [cb] { return cb != 0; }; d->api->tell = [box](const Json& j) { box->put(j); };
        box->put(Json::object({ { "evt", "connected" } })); box->put(box->hello()); { std::lock_guard<std::mutex> l(t.m); t.all[id] = d; }
        try { eq->start(); if (cb) d->caller.run([box] { box->loop(); }); } catch (const std::exception& e) { why = e.what(); } if (!why.empty()) { log->write("시작 실패: " + why); forget(g); shut(d); throw Error(why); }
        log->write("시작: 서버용 " + (c.transport == "secs1" ? "직렬 " + c.comPort + " " + str(c.baud) + "bps" : "포트 " + str(eq->port()) + " (" + c.mode + ")") + (c.gem300.enabled ? ", GEM300 사용" : "") + ", 장비 프로그램 안에서 실행(GemDriver.dll), 설정 " + path); return g;
    }
    catch (const std::exception& e) { why = e.what(); }
    std::lock_guard<std::mutex> l(t.m); t.error = why; return 0;
}
int GEM_CC gem_close(GemClient* g)
{
    if (!g) return GEM_OK; const DriverP d = find(g); if (!d || d->box->thread == GetCurrentThreadId()) return GEM_ERR_STATE;
    try { d->eq->flush(3000); if (!forget(g)) return GEM_ERR_STATE; return shut(d) ? GEM_OK : GEM_ERR_TIMEOUT; } catch (const std::exception&) { return GEM_ERR_MEMORY; }
}
int GEM_CC gem_connected(GemClient* g) { return find(g) ? 1 : 0; }
void GEM_CC gem_last_error(GemClient* g, char* out, int size)
{
    try { const DriverP d = find(g); std::string s; if (d) { std::lock_guard<std::mutex> l(d->m); s = d->error; } else if (g) s = Ended; else { std::lock_guard<std::mutex> l(table().m); s = table().error; } copy(s, out, size); } catch (const std::exception&) { copy("", out, size); }
}
int GEM_CC gem_call(GemClient* g, const char* fields, char* out, int size, int timeout_ms)
{
    if (out && size > 0) out[0] = 0;
    try
    {
        Json r; const int code = ask(g, std::string("{") + (fields ? fields : "") + "}", timeout_ms, r); if (code != GEM_OK) return fail(g, code, code == GEM_ERR_TIMEOUT ? Late : Ended); const Json* ok = r.find("ok"); if (!ok || !ok->truth()) return fail(g, GEM_ERR_REJECTED, r.find("error") ? r.find("error")->text() : "");
        if (!out) return GEM_OK; const std::string s = r.find("result") ? r.find("result")->dump() : ""; if ((int64)s.size() >= size) return GEM_ERR_BUFFER; copy(s, out, size); return GEM_OK;
    }
    catch (const std::exception&) { return GEM_ERR_MEMORY; }
}
char* GEM_CC gem_json_call(GemClient* g, const char* request, int timeout_ms)
{
    try
    {
        Json r; const int code = ask(g, request ? request : "", timeout_ms, r); if (code != GEM_OK) r = Json::object({ { "ok", false }, { "error", code == GEM_ERR_TIMEOUT ? Late : Ended }, { "code", code } }); const std::string s = r.dump(); char* p = (char*)std::malloc(s.size() + 1); if (p) std::memcpy(p, s.c_str(), s.size() + 1); return p;
    }
    catch (const std::exception&) { return 0; }
}
void GEM_CC gem_free(char* text) { std::free(text); }

} // extern "C"
