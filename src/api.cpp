#include "api.hpp"
#include "strip.hpp"

namespace gem {

Api::Api(Equipment& g, FileLog& l, Threads& t, bool apart) : gem(g), log(l), workers(t, 16, 1000), replier(apart ? new Workers(t, 1, 1000) : 0)
{
    gem.onNotify = [this](const std::string& what, const Json& d) { Json j = d; tell(j.set("evt", what)); }; gem.onHostRequest = [this](const HostRequestP& q) { onHost(q); }; gem.hasProgram = [this] { return hasProgram(); };
}
void Api::onHost(const HostRequestP& q)
{
    if (!hasProgram()) { log.write(q->name + ": 접속한 장비 프로그램이 없어 거절"); q->reply(2); return; } int64 t; { std::lock_guard<std::mutex> l(m); t = ++token; waiting[t] = q; while (waiting.begin()->first < t - 1000) waiting.erase(waiting.begin()); }
    if (q->kind == HostRequest::Command) { Json p = Json::array(); for (const auto& x : q->params) p.add(Json::object({ { "name", x.first }, { "value", x.second.isList() ? x.second.toJson() : Json(x.second.text()) } })); tell(Json::object({ { "evt", "command" }, { "token", t }, { "name", q->name }, { "params", p } })); }
    else if (q->kind == HostRequest::Ask) { Json d = q->data; tell(d.set("evt", q->name).set("token", t)); } else tell(Json::object({ { "evt", "message" }, { "token", t }, { "name", q->name }, { "body", q->message.body ? q->message.body.toJson() : Json() } }));
}

// ---- 요청 처리 ----
static const Json& get(const Json& d, const char* k) { const Json* v = d.find(k); if (!v) throw Error(std::string("'") + k + "' 값이 필요합니다"); return *v; }
static std::string text(const Json& d, const char* k, const char* def) { const Json* v = d.find(k); return v ? v->text() : def; }
static int64 number(const Json& d, const char* k, int64 def) { const Json* v = d.find(k); return v ? v->integer() : def; }
static bool yes(const Json& d, const char* k, bool def) { const Json* v = d.find(k); return v ? v->truth() : def; }
static std::string plain(const Json& d, const char* k) { const std::string s = get(d, k).text(); toLatin1(s, true); return s; } // 영문 자리: 넣을 수 없는 글자가 있으면 오류
static int small(const Json& d, const char* k) { const int64 n = get(d, k).integer(); if (n < 0 || n > 255) throw Error(std::string("'") + k + "' 값은 0~255"); return (int)n; }
static Values values(const Json* o) { Values r; if (o) for (const auto& m : o->members()) { int64 id; if (!parseInt(m.first, id)) throw Error("변수 번호가 아님: " + m.first); r.push_back({ id, Val(m.second) }); } return r; }

void Api::handle(const std::string& line, const std::function<void(const Json&)>& answer, const std::function<bool()>& wanted)
{
    Json id;
    try
    {
        const Json d = Json::parse(line); if (!d.isObject()) throw Error("JSON 객체가 아님"); if (const Json* i = d.find("id")) id = *i; const std::string cmd = get(d, "cmd").text(); bool wait = false; for (const char* x : { "send", "lotInfo", "mapDownload", "mapUpload", "terminal", "recipeUpload", "recipeRequest" }) wait = wait || cmd == x;
        if (cmd == "reply" && replier) { if (!replier->run([this, id, cmd, d, answer] { answer(result(id, [&] { return quick(cmd, d); })); })) throw Error("보내지 못한 답이 너무 많습니다"); return; }
        if (!wait) { answer(result(id, [&] { return quick(cmd, d); })); return; }
        if (!workers.run([this, id, cmd, d, answer, wanted] { if (wanted()) answer(result(id, [&] { return slow(cmd, d); })); })) throw Error("서버의 답을 기다리는 요청이 너무 많습니다"); // 서버의 답을 기다리는 요청은 따로 돌려서 다른 요청을 막지 않는다
    }
    catch (const std::exception& e) { answer(Json::object({ { "id", id }, { "ok", false }, { "error", e.what() } })); }
}
Json Api::result(const Json& id, const std::function<Json()>& f)
{
    Json r = Json::object({ { "id", id } }); try { const Json v = f(); r.set("result", v).set("ok", true); } catch (const RequestError& e) { r.set("ok", false).set("error", e.what()).set("kind", nameOf(e.kind)); } catch (const std::exception& e) { r.set("ok", false).set("error", e.what()); } return r;
}
Json Api::quick(const std::string& cmd, const Json& d)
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
    if (cmd == "hostOffline") { gem.goHostOffline(); return Json(); }
    if (cmd == "network") { gem.useNetwork(get(d, "on").truth()); return Json(); }                                                    // 통신을 켜고 끈다
    if (cmd == "describe") return gem.describe();
    if (cmd == "eventEnable" || cmd == "alarmEnable") { std::vector<int64> ids; if (const Json* l = d.find("ids")) for (const auto& x : l->items()) ids.push_back(x.integer()); const bool on = get(d, "on").truth(); if ((cmd[0] == 'e' ? gem.switchEvents(ids, on) : gem.switchAlarms(ids, on)) != 0) throw Error("없는 번호가 있음"); return Json(); }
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
Json Api::slow(const std::string& cmd, const Json& d)
{
    if (cmd == "send")
    {
        if (const Json* t = d.find("sml")) { const SmlMessage x = parseSmlMessage(t->text()); if (!yes(d, "wait", x.wait)) { gem.send(x.stream, x.function, x.body); return Json(); } const Message r = gem.request(x.stream, x.function, x.body); return "S" + str(r.stream) + "F" + str(r.function) + (r.body ? "\n" + writeSml(r.body) : "\n") + "."; } // SML로 보내면 답도 SML
        const int s = small(d, "s"), f = small(d, "f"); if (s > 127) throw Error("'s' 값은 0~127"); const Json* b = d.find("body"); const Item body = b ? Item::fromJson(*b) : Item(); if (!yes(d, "wait", true)) { gem.send(s, f, body); return Json(); } const Message r = gem.request(s, f, body); return r.body ? r.body.toJson() : Json();
    }
    if (cmd == "lotInfo") return strip::parse(gem.request(14, 1, strip::lotInfoRequest(plain(d, "strip"))).body);
    if (cmd == "mapDownload") return strip::parse(gem.request(14, 1, strip::mapRequest(plain(d, "strip"))).body);
    if (cmd == "mapUpload")
    {
        const Json& map = get(d, "map"); std::vector<std::string> codes; if (map.isString()) { for (wchar_t w : wide(map.text())) codes.push_back(narrow(std::wstring(1, w))); } else for (const auto& x : map.items()) codes.push_back(x.text()); for (const auto& x : codes) toLatin1(x, true); const int64 block = get(d, "block").integer(); if (block < 0 || block > 0xFFFFFFFFLL) throw Error("'block' 값은 0~4294967295");
        return strip::parse(gem.request(14, 3, strip::mapUpload(plain(d, "strip"), plain(d, "operation"), small(d, "origin"), get(d, "rows").integer(), get(d, "cols").integer(), block, codes)).body);
    }
    if (cmd == "terminal") return gem.request(10, 1, Item::L(Item::B((int)number(d, "tid", 0)), Item::A(plain(d, "text")))).body.integer();
    if (cmd == "recipeRequest") return gem.requestRecipe(plain(d, "ppid"), yes(d, "formatted", false));
    return yes(d, "formatted", false) ? gem.uploadFormatted(plain(d, "ppid")) : gem.uploadRecipe(plain(d, "ppid"));
}

} // namespace gem
