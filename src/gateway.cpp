#include "gateway.hpp"
#include "strip.hpp"

namespace gem {

struct Gateway::Client
{
    SOCKET sock; Queue<std::string> out{ 5000 }; std::mutex m; std::vector<std::string> early; bool greeted = false; std::atomic<bool> closed{ false }; // early: 인사(hello)를 보내기 전에 생긴 알림
    explicit Client(SOCKET s) : sock(s) { BOOL yes = TRUE; setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (char*)&yes, sizeof yes); DWORD t = 5000; setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (char*)&t, sizeof t); } ~Client() { closesocket(sock); } Client(const Client&) = delete; Client& operator=(const Client&) = delete;
};

Gateway::Gateway(Equipment& g, int port, FileLog& l) : gem(g), log(l)
{
    listener = listenOn("127.0.0.1", port, bound); gem.onNotify = [this](const std::string& what, const Json& d) { Json j = d; broadcast(j.set("evt", what)); }; gem.onHostRequest = [this](const HostRequestP& q) { onHost(q); }; gem.hasProgram = [this] { std::lock_guard<std::mutex> l2(m); return !clients.empty(); };
}
void Gateway::start() { background([this] { acceptLoop(); }); }
void Gateway::stop() { stopping = true; for (const auto& c : all()) drop(c); }
std::vector<Gateway::ClientP> Gateway::all() { std::lock_guard<std::mutex> l(m); return clients; }
void Gateway::acceptLoop()
{
    while (!stopping)
    {
        if (!waitReadable(listener, 200)) continue; SOCKET s = accept(listener, 0, 0); if (s == INVALID_SOCKET) { Sleep(200); continue; } if (all().size() >= 64) { log.write("장비 프로그램 접속이 너무 많아 거절"); closesocket(s); continue; } auto c = std::make_shared<Client>(s); std::size_t n; { std::lock_guard<std::mutex> l(m); clients.push_back(c); n = clients.size(); } log.write("장비 프로그램 접속 (" + str(n) + ")");
        Json hello = gem.status(); const std::string first = hello.set("evt", "hello").dump(); { std::lock_guard<std::mutex> l(c->m); put(c, first); for (const auto& x : c->early) put(c, x); c->early.clear(); c->greeted = true; } // 인사가 항상 첫 줄
        background([this, c] { readLoop(c); }); background([this, c] { writeLoop(c); });
    }
    closesocket(listener);
}
void Gateway::post(const ClientP& c, const std::string& s) { std::lock_guard<std::mutex> l(c->m); if (!c->greeted) c->early.push_back(s); else put(c, s); }
void Gateway::put(const ClientP& c, const std::string& s) { if (!c->closed && !c->out.put(s) && !c->closed) { log.write("장비 프로그램이 읽지 않아 접속을 끊음"); drop(c); } }
void Gateway::broadcast(const Json& j) { const auto v = all(); if (v.empty()) return; const std::string s = j.dump(); for (const auto& c : v) post(c, s); }
void Gateway::drop(const ClientP& c)
{
    std::size_t n; { std::lock_guard<std::mutex> l(m); auto i = std::find(clients.begin(), clients.end(), c); if (i == clients.end()) return; clients.erase(i); n = clients.size(); } c->closed = true; c->out.close(); shutdown(c->sock, SD_BOTH); log.write("장비 프로그램 접속 종료 (" + str(n) + ")");
}
void Gateway::writeLoop(const ClientP& c)
{
    std::string s; while (c->out.take(s)) { s.push_back('\n'); for (std::size_t p = 0; p < s.size();) { const int k = c->closed ? 0 : ::send(c->sock, s.data() + p, (int)std::min(s.size() - p, (std::size_t)1 << 20), 0); if (k <= 0) { drop(c); return; } p += k; } } drop(c);
}
void Gateway::readLoop(const ClientP& c)
{
    std::string line, buf(65536, 0);
    while (!c->closed)
    {
        if (!waitReadable(c->sock, 200)) continue; const int n = recv(c->sock, &buf[0], (int)buf.size(), 0); if (n <= 0) break; std::size_t st = 0;
        for (std::size_t e; (e = buf.find('\n', st)) < (std::size_t)n; st = e + 1) { line.append(buf, st, e - st); const std::string t = trim(line); line.clear(); if (!t.empty()) handle(c, t); } line.append(buf, st, n - st); if (line.size() > 32 * 1024 * 1024) { log.write("API 읽기 오류: 한 줄이 너무 김"); break; }
    }
    drop(c);
}
void Gateway::onHost(const HostRequestP& q)
{
    int64 t; bool none; { std::lock_guard<std::mutex> l(m); none = clients.empty(); t = ++token; if (!none) { waiting[t] = q; while (!waiting.empty() && waiting.begin()->first < t - 1000) waiting.erase(waiting.begin()); } } if (none) { log.write(q->name + ": 접속한 장비 프로그램이 없어 거절"); q->reply(2); return; }
    if (q->kind == HostRequest::Command) { Json p = Json::array(); for (const auto& x : q->params) p.add(Json::object({ { "name", x.first }, { "value", x.second.isList() ? x.second.toJson() : Json(x.second.text()) } })); broadcast(Json::object({ { "evt", "command" }, { "token", t }, { "name", q->name }, { "params", p } })); }
    else if (q->kind == HostRequest::Ask) { Json d = q->data; broadcast(d.set("evt", q->name).set("token", t)); } else broadcast(Json::object({ { "evt", "message" }, { "token", t }, { "name", q->name }, { "body", q->message.body ? q->message.body.toJson() : Json() } }));
}

// ---- 요청 처리 ----
static const Json& get(const Json& d, const char* k) { const Json* v = d.find(k); if (!v) throw Error(std::string("'") + k + "' 값이 필요합니다"); return *v; }
static std::string text(const Json& d, const char* k, const char* def) { const Json* v = d.find(k); return v ? v->text() : def; }
static int64 number(const Json& d, const char* k, int64 def) { const Json* v = d.find(k); return v ? v->integer() : def; }
static bool yes(const Json& d, const char* k, bool def) { const Json* v = d.find(k); return v ? v->truth() : def; }
static int small(const Json& d, const char* k) { const int64 n = get(d, k).integer(); if (n < 0 || n > 255) throw Error(std::string("'") + k + "' 값은 0~255"); return (int)n; }
static Values values(const Json* o) { Values r; if (o) for (const auto& m : o->members()) { int64 id; if (!parseInt(m.first, id)) throw Error("변수 번호가 아님: " + m.first); r.push_back({ id, Val(m.second) }); } return r; }

void Gateway::handle(const ClientP& c, const std::string& line)
{
    Json id;
    try
    {
        const Json d = Json::parse(line); if (!d.isObject()) throw Error("JSON 객체가 아님"); if (const Json* i = d.find("id")) id = *i; const std::string cmd = get(d, "cmd").text(); bool wait = false; for (const char* x : { "send", "lotInfo", "mapDownload", "mapUpload", "terminal", "recipeUpload", "recipeRequest" }) wait = wait || cmd == x;
        if (wait) { const int64 at = monotonicMs(); if (!workers.run([this, c, id, cmd, d, at] { if (!c->closed || monotonicMs() - at < 2000) finish(c, id, [&] { return slow(cmd, d); }); })) throw Error("서버의 답을 기다리는 요청이 너무 많습니다"); } else finish(c, id, [&] { return quick(cmd, d); }); // 서버의 답을 기다리는 요청은 따로 돌려서 다른 요청을 막지 않는다. 보내고 바로 끊은 프로그램의 요청도 처리하되, 오래 밀린 것은 버린다
    }
    catch (const std::exception& e) { post(c, Json::object({ { "id", id }, { "ok", false }, { "error", e.what() } }).dump()); }
}
void Gateway::finish(const ClientP& c, const Json& id, const std::function<Json()>& f)
{
    Json r = Json::object({ { "id", id } }); try { const Json v = f(); r.set("result", v).set("ok", true); } catch (const RequestError& e) { r.set("ok", false).set("error", e.what()).set("kind", nameOf(e.kind)); } catch (const std::exception& e) { r.set("ok", false).set("error", e.what()); } post(c, r.dump());
}
Json Gateway::quick(const std::string& cmd, const Json& d)
{
    if (cmd == "status") return gem.status();
    if (cmd == "set") { for (const auto& kv : values(&get(d, "values"))) gem.setValue(kv.first, kv.second); return Json(); }
    if (cmd == "get") return gem.getValue(get(d, "vid").integer()).toJson();
    if (cmd == "event") return gem.sendEvent(get(d, "ceid").integer(), values(d.find("values")));                                   // true = 서버로 보냄
    if (cmd == "alarm") { const std::string t = text(d, "text", ""); return gem.setAlarm(get(d, "alid").integer(), get(d, "on").truth(), d.find("text") ? &t : 0); }
    if (cmd == "online") { gem.goOnline(); return Json(); }
    if (cmd == "offline") { gem.goOffline(); return Json(); }
    if (cmd == "remote") { gem.setRemote(true); return Json(); }
    if (cmd == "local") { gem.setRemote(false); return Json(); }
    if (cmd == "recipes") return gem.recipeNames();
    if (cmd == "reply")
    {
        const Json* e = d.find("errors"); const Json* b = d.find("body"); Item body; if (b) body = Item::fromJson(*b); const int code = (int)number(d, "code", 0); HostRequestP q; { std::lock_guard<std::mutex> l(m); auto i = waiting.find(get(d, "token").integer()); if (i == waiting.end()) return false; q = i->second; waiting.erase(i); }
        q->text = text(d, "text", ""); if (e) q->errors = e->items(); return q->reply(code, body);                                    // false = 이미 답했거나 시간 초과
    }
    if (cmd == "constant") { gem.changeConstant(get(d, "ecid").integer(), get(d, "value")); return Json(); }                           // 장비 화면에서 설정값을 바꿨을 때
    if (cmd == "recipeSave") { gem.saveFormattedLocal(get(d, "ppid").text(), get(d, "commands")); return Json(); }
    if (cmd == "recipeChanged") { gem.recipeChanged(get(d, "ppid").text(), (int)get(d, "status").integer()); return Json(); }          // 1 만듦, 2 고침, 3 지움
    if (!Gem300::knows(cmd)) throw Error("모르는 명령 " + cmd); if (!gem.g300) throw Error("설정에서 gem300.enabled가 꺼져 있습니다"); return gem.g300->api(cmd, d);
}
Json Gateway::slow(const std::string& cmd, const Json& d)
{
    if (cmd == "send")
    {
        if (const Json* t = d.find("sml")) { const SmlMessage x = parseSmlMessage(t->text()); if (!yes(d, "wait", x.wait)) { gem.send(x.stream, x.function, x.body); return Json(); } const Message r = gem.request(x.stream, x.function, x.body); return "S" + str(r.stream) + "F" + str(r.function) + (r.body ? "\n" + writeSml(r.body) : "\n") + "."; } // SML로 보내면 답도 SML
        const int s = small(d, "s"), f = small(d, "f"); if (s > 127) throw Error("'s' 값은 0~127"); const Json* b = d.find("body"); const Item body = b ? Item::fromJson(*b) : Item(); if (!yes(d, "wait", true)) { gem.send(s, f, body); return Json(); } const Message r = gem.request(s, f, body); return r.body ? r.body.toJson() : Json();
    }
    if (cmd == "lotInfo") return strip::parse(gem.request(14, 1, strip::lotInfoRequest(get(d, "strip").text())).body);
    if (cmd == "mapDownload") return strip::parse(gem.request(14, 1, strip::mapRequest(get(d, "strip").text())).body);
    if (cmd == "mapUpload")
    {
        const Json& map = get(d, "map"); std::vector<std::string> codes; if (map.isString()) { for (wchar_t w : wide(map.text())) codes.push_back(narrow(std::wstring(1, w))); } else for (const auto& x : map.items()) codes.push_back(x.text());
        return strip::parse(gem.request(14, 3, strip::mapUpload(get(d, "strip").text(), get(d, "operation").text(), small(d, "origin"), get(d, "rows").integer(), get(d, "cols").integer(), get(d, "block").integer(), codes)).body);
    }
    if (cmd == "terminal") return gem.request(10, 1, Item::L(Item::B((int)number(d, "tid", 0)), Item::A(get(d, "text").text()))).body.integer();
    if (cmd == "recipeRequest") return gem.requestRecipe(get(d, "ppid").text(), yes(d, "formatted", false));
    return yes(d, "formatted", false) ? gem.uploadFormatted(get(d, "ppid").text()) : gem.uploadRecipe(get(d, "ppid").text());
}

} // namespace gem
