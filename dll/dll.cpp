// GemDriver.dll: 장비 프로그램 안에서 도는 드라이버. 함수 설명은 client_c\gem_client.h.
// 남의 프로그램 안에서 돌기 때문에 지키는 것: 예외를 밖으로 던지지 않는다. 프로그램 전체에 걸리는 설정(오류 처리기, 콘솔 등)을 바꾸지 않는다. gem_close가 끝나면 스레드, 파일, 포트를 남기지 않는다.
#include "driver.hpp"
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

// 이 표는 일부러 지우지 않는다. gem_close 없이 프로그램이 끝날 때, 이미 멈춘 스레드가 쥐고 있던 것을 건드리지 않기 위해서다
struct Table { std::mutex m; std::map<std::intptr_t, DriverP> all; std::intptr_t last = 0; std::string error; };
Table& table() { static Table* t = new Table(); return *t; }
DriverP find(GemClient* g) { Table& t = table(); std::lock_guard<std::mutex> l(t.m); auto i = t.all.find((std::intptr_t)g); return i == t.all.end() ? nullptr : i->second; }
bool forget(GemClient* g) { Table& t = table(); std::lock_guard<std::mutex> l(t.m); return t.all.erase((std::intptr_t)g) != 0; }

const char* const Ended = "드라이버가 시작되지 않았거나 이미 끝났습니다"; const char* const Late = "응답 시간 초과";

void copy(const std::string& s, char* out, int size) // 자를 때 글자 중간에서 끊지 않는다
{
    if (!out || size <= 0) return; std::size_t n = std::min(s.size(), (std::size_t)size - 1); if (n < s.size()) while (n > 0 && ((byte)s[n] & 0xC0) == 0x80) n--; std::memcpy(out, s.data(), n); out[n] = 0;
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
        const std::string path = locate(config); const DriverP d = boot(loadConfig(path)); std::intptr_t id; { std::lock_guard<std::mutex> l(t.m); id = ++t.last; } GemClient* const g = (GemClient*)id;
        FileLog* log = d->log.get(); Equipment* eq = d->eq.get(); const auto box = std::make_shared<Mailbox>(); box->handle = g; box->cb = cb; box->user = user; box->say = [log](const std::string& s) { log->write(s); }; box->hello = [eq] { Json h = eq->status(); return h.set("evt", "hello"); };
        d->closing = [box] { box->closing = true; box->q.close(); }; d->inside = [box] { return box->thread == GetCurrentThreadId(); }; d->api->hasProgram = [cb] { return cb != 0; }; d->api->tell = [box](const Json& j) { box->put(j); }; box->put(Json::object({ { "evt", "connected" } })); box->put(box->hello()); { std::lock_guard<std::mutex> l(t.m); t.all[id] = d; }
        try { eq->start(); if (cb) d->caller.run([box] { box->loop(); }); } catch (const std::exception& e) { why = e.what(); } if (!why.empty()) { log->write("시작 실패: " + why); forget(g); shut(d); throw Error(why); } started(d, path); return g;
    }
    catch (const std::exception& e) { why = e.what(); }
    std::lock_guard<std::mutex> l(t.m); t.error = why; return 0;
}
int GEM_CC gem_close(GemClient* g)
{
    if (!g) return GEM_OK; const DriverP d = find(g); if (!d || d->inside()) return GEM_ERR_STATE;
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
