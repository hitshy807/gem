// XGEM과 이름이 같은 함수. xgem\XGemNet.cs(C#)와 xgem\XGem.h(C++)가 부른다. 이름과 인자 순서는 xgem\api.txt에 있다.
// 여기서는 이름과 번호, 부르는 순서를 맞추기만 한다. 통신과 상태 관리는 src의 드라이버가 그대로 한다.
// 밖으로 내놓는 함수는 셋이다. 인자와 돌려주는 값은 JSON 배열, 글자는 UTF-8, 바이트는 base64.
//   xgem_create(콜백, 사용자 값)          콜백(x, 이벤트 이름, 인자 배열, 사용자 값)은 한 스레드에서 생긴 순서대로 부른다
//   xgem_call(x, 함수 이름, 인자 배열)    {"ret":0,"out":[돌려받는 값, ...]}. 다 쓰면 gem_free로 지운다
//   xgem_destroy(x)
#include "driver.hpp"

#include <cstdlib>
#include <cstring>

using namespace gem;

namespace {

typedef void(__cdecl* Callback)(void* x, const char* event, const char* args, void* user); typedef std::vector<std::string> Names; typedef std::vector<int64> Numbers;
enum { AlreadyOpen = -10001, BadArgument = -10007, NotRunning = -10008, NotOpen = -10009, NotStarted = -10010, CannotRead = -10012, BadFile = -10013, NoItem = -10015, WrongType = -10016, WrongCount = -10017, BadMessage = -10018, BadName = -10020, StartFailed = -10034, NotSupported = -10999,
    NotOnline = -30010, CannotSwitch = -30011, NoFile = -30023, BadVariable = -30251, BadAlarm = -30252, BadEvent = -30253, BadConstant = -30263, BadFormat = -30264, BadPort = -30267, BadRecipe = -30270, BadState = -30271, BadValue = -30274 };
struct Refusal : Error { int code; Refusal(int c, const std::string& m) : Error(m), code(c) {} };
template<class F> auto core(int code, F f) -> decltype(f()) { try { return f(); } catch (const Refusal&) { throw; } catch (const RequestError& e) { throw Refusal(NotOnline, e.what()); } catch (const std::exception& e) { throw Refusal(code, e.what()); } } // 드라이버가 거절하면 이 번호로 알린다

// ---------------- 글자와 항목 ----------------
bool plain(const std::string& s) { return std::all_of(s.begin(), s.end(), [](char c) { return (byte)c < 0x80; }); }
std::string readable(const std::string& bytes) // SECS 문자열의 바이트 → UTF-8. 영문이 아니면 이 PC의 문자 코드(한글 Windows면 완성형)로 읽는다
{
    if (plain(bytes)) return bytes; const int n = MultiByteToWideChar(CP_ACP, MB_ERR_INVALID_CHARS, bytes.data(), (int)bytes.size(), 0, 0); if (n <= 0) return fromLatin1(bytes); std::wstring w(n, 0); MultiByteToWideChar(CP_ACP, 0, bytes.data(), (int)bytes.size(), &w[0], n); return narrow(w);
}
Item asc(const std::string& s)
{
    if (plain(s)) return Item::A(s); const std::wstring w = wide(s); const int n = WideCharToMultiByte(CP_ACP, 0, w.data(), (int)w.size(), 0, 0, 0, 0); std::string b(n, 0); WideCharToMultiByte(CP_ACP, 0, w.data(), (int)w.size(), &b[0], n, 0, 0); return Item::raw(Fmt::A, b);
}
std::string coded(const std::string& s) { return plain(s) ? s : fromLatin1(asc(s).raw()); } // 설정 파일의 한글도 이 PC의 문자 코드로 서버에 가도록 미리 바꿔 둔다. textOf(Json)이 되돌린다
bool untouched(const Json& j) { const Json* t = j.find("t"); return (t && t->text() == "W") || j.find("sml"); }                           // 유니코드(W) 항목에는 글자를 바꾸지 않고 넣는다
Json coded(const Json& j) // 안에 든 글자를 모두
{
    if (j.isString()) return Json(coded(j.text())); if (j.isArray()) { Json r = Json::array(); for (const auto& x : j.items()) r.add(coded(x)); return r; } if (!j.isObject() || untouched(j)) return j; Json r = Json::object(); for (const auto& m : j.members()) r.set(m.first, coded(m.second)); return r;
}
std::string textOf(const Json& j);
Json uncoded(const Json& j) // coded를 되돌린다
{
    if (j.isString()) return Json(textOf(j)); if (j.isArray()) { Json r = Json::array(); for (const auto& x : j.items()) r.add(uncoded(x)); return r; } if (!j.isObject() || untouched(j)) return j; Json r = Json::object(); for (const auto& m : j.members()) r.set(m.first, uncoded(m.second)); return r;
}
std::string textOf(const Item& i) // 값 하나를 글자로. 숫자가 여럿이면 빈칸으로 잇고, 목록이면 JSON
{
    if (!i) return ""; if (i.isList()) return uncoded(i.toJson()).dump(); if (i.type() == Fmt::A || i.type() == Fmt::J) return readable(i.raw()); if (i.type() == Fmt::W || i.count() < 2) return i.text(); Names v; for (int k = 0; k < i.count(); k++) v.push_back(i.value(k).text()); return join(v, " ");
}
std::string textOf(const Json& j) // 드라이버가 알림에 담아 준 값
{
    if (j.isObject() || j.isArray()) return uncoded(j).dump(); if (j.isNull()) return ""; const std::string s = j.text(); if (plain(s)) return s; const std::wstring w = wide(s); return std::any_of(w.begin(), w.end(), [](wchar_t c) { return c > 255; }) ? s : readable(toLatin1(s, false)); // 바꾼 적이 있으면 모두 255 이하다
}
int widthOf(Fmt f) { return f == Fmt::I2 || f == Fmt::U2 ? 2 : f == Fmt::I4 || f == Fmt::U4 || f == Fmt::F4 ? 4 : f == Fmt::I8 || f == Fmt::U8 || f == Fmt::F8 ? 8 : 1; }
std::string swapped(std::string b, int w) { if (w > 1) for (std::size_t i = 0; i + w <= b.size(); i += w) std::reverse(b.begin() + i, b.begin() + i + w); return b; } // PC와 SECS는 숫자의 바이트 순서가 반대다
Json field(const Json& j, const char* k) { const Json* v = j.find(k); return v ? *v : Json(); }
std::string text(const Json& j, const char* k) { return textOf(field(j, k)); }
int num(const Json& j, const char* k) { const Json* v = j.find(k); return v ? (int)v->integer() : 0; }
std::vector<Json> list(const Json& j, const char* k) { const Json* v = j.find(k); return v ? v->items() : std::vector<Json>(); }
Names texts(const Json& j, const char* k) { Names r; for (const auto& x : list(j, k)) r.push_back(textOf(x)); return r; }
std::string digits(const std::vector<Json>& map) { std::string s; for (const auto& x : map) s += x.text(); return s; }                           // [3,3,1] → "331"
Json slotsOf(const std::string& s) { Json r = Json::array(); for (std::size_t i = 0; i < s.size(); i++) if (s[i] == '3' || s[i] == '2') r.add((int)i + 1); return r; } // "3313" → [1,2,4]
int swapType(int t) { return t == 1 ? 2 : t == 2 ? 1 : t; }                                                                                     // 기판 종류의 번호가 서로 다르다: 여기서는 1 평판, 2 디스크

struct Node { Item leaf; int count = -1; };                                                                                                      // count가 0 이상이면 목록이고, 그 뒤의 count개가 그 안에 든 것이다
struct Object { std::vector<Node> nodes; std::size_t at = 0; std::vector<Json> rows; std::map<std::string, Item> attrs; }; typedef std::shared_ptr<Object> ObjectP; // 만들거나 읽는 중인 메시지, 또는 Get...으로 읽을 목록(rows), 또는 개체 하나(attrs)
void spread(const Item& i, std::vector<Node>& to) { Node n; if (!i.isList()) { n.leaf = i; to.push_back(n); return; } n.count = i.count(); to.push_back(n); for (const auto& x : i.items()) spread(x, to); }
Item gather(const std::vector<Node>& v, std::size_t& p)
{
    if (p >= v.size()) throw Refusal(WrongCount, "SetListItem에 적은 개수보다 적게 넣었습니다"); const Node& n = v[p++]; if (n.count < 0) return n.leaf; std::vector<Item> r; for (int i = 0; i < n.count; i++) r.push_back(gather(v, p)); return Item::List(std::move(r));
}
Item whole(const Object& o) { if (o.nodes.empty()) return Item(); std::size_t p = 0; const Item r = gather(o.nodes, p); if (p != o.nodes.size()) throw Refusal(WrongCount, "SetListItem에 적은 개수보다 많이 넣었습니다"); return r; }
Item asNumbers(const Item& i) { if (i.isList()) { std::vector<Item> r; for (const auto& x : i.items()) r.push_back(asNumbers(x)); return Item::List(std::move(r)); } return i.type() == Fmt::B || i.type() == Fmt::BL ? Item::raw(Fmt::U1, i.raw()) : i; }

struct In // 함수가 받은 인자
{
    const std::vector<Json>& a;
    const Json& at(std::size_t n) const { if (n >= a.size()) throw Refusal(BadArgument, "인자가 모자랍니다"); return a[n]; }
    std::string s(std::size_t n) const { return at(n).isNull() ? "" : at(n).text(); }
    int64 i(std::size_t n) const { return core(BadArgument, [&] { return at(n).integer(); }); }
    Names ss(std::size_t n) const { Names r; if (!at(n).isNull()) for (const auto& x : at(n).items()) r.push_back(x.isNull() ? "" : x.text()); return r; }
    Numbers is(std::size_t n) const { return core(BadArgument, [&] { Numbers r; if (!at(n).isNull()) for (const auto& x : at(n).items()) r.push_back(x.integer()); return r; }); }
    std::string bytes(std::size_t n) const { return core(BadArgument, [&] { return unbase64(s(n)); }); }
    std::vector<Json> errors(std::size_t codes, std::size_t texts) const { std::vector<Json> r; const Numbers c = is(codes); const Names t = ss(texts); for (std::size_t k = 0; k < c.size(); k++) r.push_back(Json::object({ { "code", c[k] }, { "text", k < t.size() ? t[k] : "" } })); return r; } // 거절한 이유들
};

class XGem : public std::enable_shared_from_this<XGem>
{
    struct Event { std::string name, args; }; struct Place { std::string loc; int transfer = 0, automatic = 0, reserved = 0, associated = 0; std::string carrier; }; struct Piece { std::string loc; int where = 0, process = 0, reading = 0, type = 0; }; typedef std::function<void(XGem&, const In&, Json&)> Function;
    const Callback cb; void* const user; const std::intptr_t handle; Queue<Event> out{ 100000 }; Threads caller; std::atomic<DWORD> callerId{ 0 }; std::atomic<bool> closed{ false }, lost{ false };
    std::mutex life; std::atomic<int> state{ 0 }; std::string project; XgemConfig opt; std::map<std::string, std::string> params; bool changed = false; // life: 시작과 끝을 한 번에 하나씩. params: GEMSetParam으로 바꾼 값
    std::mutex m; DriverP d; std::shared_ptr<Workers> jobs, replies; std::string error; int64 last = 0; std::map<int64, HostRequestP> asking; std::map<int64, std::string> starts; std::map<int64, ObjectP> objects;                      // m: 아래의 것들. starts: 서버가 아니라 드라이버가 물어본 잡 시작
    bool network = false, linked = false, talking = false; int comm = 1, control = 1; std::map<int, Place> ports; std::map<std::string, std::string> bound, maps; std::set<std::string> inbound, batches; std::map<std::string, int> pjs, cjs, ended; std::map<std::string, Piece> pieces; // 마지막으로 알린 상태
    std::map<std::string, Json> revived; std::map<std::string, int64> byName; std::map<int64, Fmt> variables; std::set<int64> constants, events, alarms;
    std::mutex scope; std::atomic<DWORD> scoped{ 0 }; std::function<bool(const std::string&)> drop; bool holding = false; std::vector<Event> held;       // 어떤 함수가 도는 동안 그 스레드에서 난 이벤트를 버리거나, 결과를 알린 뒤로 미룬다

    // ================ 이벤트 보내기 ================
    void push(const char* name, const std::vector<Json>& args) { Event e = { name, Json(args).dump() }; if (scoped == GetCurrentThreadId()) { if (drop && drop(e.name)) return; if (holding) { held.push_back(e); return; } } if (!out.put(e)) lost = true; }
    struct Scope // 이 안에서 난 이벤트를 다르게 다룬다
    {
        XGem& x; std::lock_guard<std::mutex> l;
        Scope(XGem& g, const std::function<bool(const std::string&)>& skip, bool hold) : x(g), l(g.scope) { x.drop = skip; x.holding = hold; x.held.clear(); x.scoped = GetCurrentThreadId(); }
        void release() { x.scoped = 0; for (const auto& e : x.held) if (!x.out.put(e)) x.lost = true; x.held.clear(); } ~Scope() { release(); }
    };
    static std::function<bool(const std::string&)> skip(const Names& heads) { return [heads](const std::string& n) { return std::any_of(heads.begin(), heads.end(), [&n](const std::string& h) { return starts_(n, h); }); }; }
    static bool starts_(const std::string& s, const std::string& h) { return gem::starts(s, h); }
    void loop()
    {
        callerId = GetCurrentThreadId(); Event e; auto log = [this](const std::string& s) { if (const DriverP x = driver()) x->log->write(s); };
        while (out.take(e)) { if (closed) return; try { cb((void*)handle, e.name.c_str(), e.args.c_str(), user); } catch (...) { log("이벤트 처리 함수에서 오류가 남: " + e.name); } if (lost.exchange(false)) log("장비 프로그램이 이벤트를 처리하지 않아 일부를 버림"); }
    }
    void setState(int s) { state = s; push("OnXGemStateEvent", { s }); }
    void commNow() { const int c = !network ? 1 : !linked ? 3 : !talking ? 4 : 5; if (c != comm) { comm = c; push("OnGEMCommStateChanged", { c }); } } // m을 쥐고 부른다
    void failed(const char* function, int code, const std::string& why) { note(function, why); push("OnGEMErrorEvent", { function, code }); }
    void note(const std::string& function, const std::string& why) { DriverP x; { std::lock_guard<std::mutex> l(m); error = why; x = d; } if (x) x->log->write(function + " 실패: " + why); }

    // ================ 드라이버의 알림 → 이벤트 ================
    void told(const std::string& w, const Json& j)
    {
        std::lock_guard<std::mutex> l(m);
        if (w == "link") { linked = text(j, "state") == nameOf(LinkState::Selected); if (!linked) talking = false; commNow(); } else if (w == "communicating") { talking = linked = true; commNow(); }
        else if (w == "control") { control = num(j, "code"); push("OnGEMControlStateChanged", { control }); }
        else if (w == "terminal") { const Names t = texts(j, "text"); if (num(j, "multi")) push("OnGEMTerminalMultiMessage", { num(j, "tid"), (int)t.size(), t }); else push("OnGEMTerminalMessage", { num(j, "tid"), t.empty() ? "" : t[0] }); }
        else if (w == "spool") push("OnGEMSpoolStateChanged", { num(j, "active"), num(j, "full"), num(j, "unloading"), text(j, "fullTime"), num(j, "maxTransmit"), num(j, "count"), num(j, "total"), num(j, "failed") });
        else if (w == "constant") { if (scopedConstants == GetCurrentThreadId()) { changedIds.push_back(field(j, "id")); changedValues.push_back(constantText(field(j, "value"))); } }
        else if (w == "port") portTold(j); else if (w == "carrier") carrierTold(j); else if (w == "job") { if (text(j, "kind") == "pj") pjTold(j); else cjTold(j); } else if (w == "substrate") pieceTold(j);
    }
    std::atomic<DWORD> scopedConstants{ 0 }; std::vector<Json> changedIds, changedValues; static std::string constantText(const Json& v) { return textOf(Item::fromJson(v)); } // 서버가 한 번에 바꾼 설정값들을 모은다
    void portTold(const Json& j)
    {
        Place& p = ports[num(j, "port")]; const Place old = p; p.loc = text(j, "location"); p.transfer = num(j, "transfer"); p.automatic = num(j, "auto"); p.reserved = num(j, "reserved"); p.associated = num(j, "associated"); p.carrier = text(j, "carrier");
        if (p.transfer != old.transfer) push("OnCMSTransferStateChanged", { p.loc, p.transfer }); if (p.automatic != old.automatic) push("OnCMSAccessModeStateChanged", { p.loc, p.automatic }); if (p.reserved != old.reserved) push("OnCMSReservationStateChanged", { p.loc, p.reserved }); if (p.associated != old.associated) push("OnCMSAssociationStateChanged", { p.loc, p.associated });
    }
    void carrierTold(const Json& j)
    {
        const std::string a = text(j, "action"), id = text(j, "carrier"); std::string loc = text(j, "location"); if (loc.empty()) { const auto b = bound.find(id); if (b != bound.end()) loc = b->second; else if (const auto p = ports.find(num(j, "port")); p != ports.end()) loc = p->second.loc; } if (a == "expected" || a == "idWaiting") maps.erase(id); else if (!list(j, "slotMap").empty()) maps[id] = digits(list(j, "slotMap"));
        const bool remote = control == 5; const Names lots = texts(j, "lots"), subs = texts(j, "substrates"); const std::string map = digits(list(j, "slotMap")), given = digits(list(j, "hostSlotMap")), usage = text(j, "usage"); const std::size_t n = std::max(lots.size(), subs.size()); Names lots2 = lots, subs2 = subs; lots2.resize(n); subs2.resize(n);
        auto id_ = [&] { push("OnCMSCarrierIDStatusChanged", { loc, num(j, "idStatus"), id }); }; auto map_ = [&] { push("OnCMSSlotMapStatusChanged", { loc, num(j, "slotMapStatus"), id }); }; auto good = [&](int type) { push("OnCMSCarrierVerifySucceeded", { type, loc, id, map.empty() ? given : map, (int)n, lots2, subs2, usage }); };
        if (a == "expected") id_(); else if (a == "idWaiting") { id_(); if (!remote) push("OnCMSCarrierIDVerifyDisplay", { loc, id, 1, 0 }); } else if (a == "idOk") { id_(); good(0); } else if (a == "idFailed") { id_(); push("OnCMSCarrierVerifyFailed", { 0, loc, id, 0 }); }
        else if (a == "slotMapWaiting") { map_(); if (!remote) push("OnCMSSlotMapVerifyDisplay", { loc, id, 1, given, map, map.empty() ? -1 : 0 }); } else if (a == "slotMapOk") { map_(); good(1); } else if (a == "slotMapFailed") { map_(); push("OnCMSCarrierVerifyFailed", { 1, loc, id, 0 }); }
        else if (a == "access") push("OnCMSCarrierAccessStatusChanged", { loc, num(j, "access"), id }); else if (a == "deleted") { bound.erase(id); maps.erase(id); inbound.erase(id); push("OnCMSCarrierDeleted", { id }); } else if (a == "recreate") push("OnCMSCarrierReCreated", { loc, id });
        else if (a == "in") { inbound.insert(id); push("OnCMSCarrierInStart", { loc, id }); } else if (a == "cancelAllOut") push("OnCMSCancelAllCarrierOut", {}); else if (a == "count") push("OnCMSSubstrateCountChanged", { id, num(j, "count") }); else if (a == "usage") push("OnCMSUsageChanged", { id, usage });
    }
    std::string slotText(const Json& mat) // 쓸 칸은 3, 쓰지 않을 칸은 1. 칸을 정하지 않았으면 캐리어에 든 것 전부
    {
        const auto s = list(mat, "slots"); const auto k = maps.find(text(mat, "id")); std::string r(k != maps.end() ? k->second.size() : (std::size_t)slots, '1'); if (s.empty()) { if (k == maps.end()) return std::string(slots, '3'); for (std::size_t i = 0; i < r.size(); i++) if (k->second[i] == '3' || k->second[i] == '2') r[i] = '3'; return r; }
        for (const auto& x : s) { const int64 n = x.integer(); if (n < 1 || n > 255) continue; if ((std::size_t)n > r.size()) r.resize((std::size_t)n, '1'); r[(std::size_t)n - 1] = '3'; } return r;
    }
    int slots = 25; struct Job { Names materials, slots, names, values; }; Job partsOf(const Json& j) { Job r; const bool carrier = num(j, "format") == 13; for (const auto& x : list(j, "materials")) { r.materials.push_back(text(x, "id")); r.slots.push_back(carrier ? slotText(x) : ""); } for (const auto& x : list(j, "params")) { r.names.push_back(text(x, "name")); r.values.push_back(text(x, "value")); } return r; }
    std::vector<Json> pjArgs(const Json& j) { const Job p = partsOf(j); return { text(j, "job"), num(j, "format"), num(j, "auto"), num(j, "order"), (int)p.materials.size(), p.materials, p.slots, num(j, "method"), text(j, "recipe"), (int)p.names.size(), p.names, p.values }; }
    void pjTold(const Json& j)
    {
        const std::string a = text(j, "action"), id = text(j, "job"); const int s = num(j, "state");
        if (a == "created" || a == "removed") revived.erase(id); if (a == "created") { ended.erase(id); pjs[id] = 0; push("OnPJCreated", pjArgs(j)); push("OnPJStateChanged", { id, 0 }); } else if (a == "restored") { ended.erase(id); pjs[id] = s; } else if (a == "params" || a == "slotEmpty") {}
        else if (a == "setupReady") push("OnPJSettingUpStart", { id }); else if (a == "startReady") { starts[++last] = id; while (starts.size() > 1000) starts.erase(starts.begin()); push("OnPJReqCommand", { last, id, 1 }); } // 시작할 차례라고 서버의 명령과 같은 모양으로 묻는다. 받아들이면 PJSetState(3)이 온다
        else if (a == "removed") { const int end = s == 0 ? 12 : s == 4 ? 17 : s; pjs.erase(id); if (ended.size() > 1000) ended.clear(); ended[id] = end; push("OnPJStateChanged", { id, end }); push("OnPJDeleted", { id }); }
        else { if (pjs[id] != s) { pjs[id] = s; push("OnPJStateChanged", { id, s }); } if (a == "waiting" && control != 5) push("OnPJManualStartDisplay", { id }); }
    }
    void cjTold(const Json& j)
    {
        const std::string a = text(j, "action"), id = text(j, "job"); const int s = num(j, "state"), end = num(j, "ending"); auto now = [&](int c) { push("OnCJStateChanged", { id, c }); };
        if (a == "removed") { const bool waiting = cjs[id] == 0; cjs.erase(id); if (waiting) now(6); push("OnCJDeleted", { id }); return; } if (a == "headOfQueue") { push("OnCJHOQJobChanged", { id }); return; } const bool known = cjs.count(id) != 0; const int old = known ? cjs[id] : -1; cjs[id] = s; if (a == "restored") return;
        if (a == "queued") { if (!known) { const Names p = texts(j, "jobs"); push("OnCJCreated", { id, num(j, "auto"), (int)p.size(), p }); } else now(7); now(0); } else if (a == "executing") { if (old == 4) now(13); now(3); } else if (a == "completed") now(end == 6 ? 8 : end == 7 ? 9 : 5); else { now(s); if (a == "waiting" && control != 5) push("OnCJManualStartDisplay", { id }); }
    }
    void spot(const std::string& loc, int on) { push(batches.count(loc) ? "OnSTSBatchLocStateChanged" : "OnSTSSubstLocStateChanged", { loc, on }); }
    void pieceTold(const Json& j)
    {
        const std::string a = text(j, "action"), id = text(j, "substrate"); if (a == "removed") { push("OnSTSSubstrateDeleted", { id }); spot(text(j, "location"), 0); pieces.erase(id); return; } if (a != "created" && a != "restored" && !pieces.count(id)) for (auto i = pieces.begin(); i != pieces.end(); ++i) if (i->second.loc == text(j, "location")) { const Piece was = i->second; pieces.erase(i); pieces[id] = was; break; } Piece& p = pieces[id]; const Piece old = p; p.loc = text(j, "location"); p.where = num(j, "where"); p.process = num(j, "process"); p.reading = num(j, "idStatus"); p.type = swapType(num(j, "type")); if (a == "restored") return;
        if (a == "created") { push("OnSTSSubstrateCreated", { p.loc, id, p.type, p.where, p.process }); spot(p.loc, 1); return; } if (p.loc != old.loc) { spot(old.loc, 0); spot(p.loc, 1); } if (p.loc != old.loc || p.where != old.where) push("OnSTSTransportChanged", { p.loc, id, p.where }); if (p.process != old.process) push("OnSTSProcessingChanged", { p.loc, id, p.process });
        if (p.reading == old.reading) return; if (a == "idOk" && old.reading == 1) push("OnSTSConfirmSucceeded", { p.loc, id, text(j, "read") }); if (a == "idFailed") push("OnSTSConfirmFailed", { p.loc, id }); push("OnSTSReadingChanged", { p.loc, id, p.reading }); if (a == "idWaiting" && control != 5) push("OnSTSConfirmDisplay", { p.loc, id, text(j, "read") });
    }

    // ================ 서버의 요청 → 이벤트 ================
    int64 keep(const HostRequestP& q) { std::lock_guard<std::mutex> l(m); asking[++last] = q; while (asking.size() > 1000) asking.erase(asking.begin()); return last; }
    int64 hold(const ObjectP& o) { std::lock_guard<std::mutex> l(m); objects[++last] = o; while (objects.size() > 1000) objects.erase(objects.begin()); return last; }
    int64 hold(const Item& i) { auto o = std::make_shared<Object>(); if (i) spread(i, o->nodes); return hold(o); }
    static std::string bodyOf(const Item& i) { return i.isList() ? Item::encode(i) : i.raw(); }
    std::pair<std::string, std::string> cut(const std::string& id) { const std::size_t p = id.rfind(opt.recipeSeparator); return p == std::string::npos ? std::make_pair(std::string(), id) : std::make_pair(id.substr(0, p), id.substr(p + opt.recipeSeparator.size())); } // "폴더\이름" → 폴더, 이름
    std::string whole_(const std::string& path, const std::string& id) { return path.empty() ? id : path + opt.recipeSeparator + id; }
    std::string recipeFile(const std::string& id) { if (!Equipment::nameOk(id)) throw Refusal(BadRecipe, "쓸 수 없는 레시피 이름: " + id); return combine(opt.recipeFolder, id); }
    struct Steps { Names codes, names, values; Numbers counts; };
    Steps stepsOf(const Item& b) const { Steps r; for (const auto& c : b.needList().items()) { c.needList(2); r.codes.push_back(textOf(c[0])); r.counts.push_back(c[1].needList().count()); for (const auto& x : c[1].items()) { const bool pair = opt.namedParameters && x.isList() && x.count() == 2; r.names.push_back(pair ? textOf(x[0]) : opt.namedParameters ? "" : textOf(x)); r.values.push_back(pair ? textOf(x[1]) : opt.namedParameters ? textOf(x) : ""); } } return r; }
    std::vector<Json> formatted(const Item& b) const { b.needList(4); const Steps s = stepsOf(b[3]); std::vector<Json> r = { textOf(b[0]), textOf(b[1]), textOf(b[2]), (int)s.codes.size(), s.codes, s.counts, s.names }; if (opt.namedParameters) r.push_back(s.values); return r; }
    static std::vector<Json> with(int64 token, std::vector<Json> v) { v.insert(v.begin(), Json(token)); return v; }
    void asked(const HostRequestP& q)
    {
        const std::string& n = q->name; const Json& j = q->data;
        if (q->kind == HostRequest::Command) { Names a, b; for (const auto& x : q->params) { a.push_back(textOf(Json(x.first))); b.push_back(textOf(x.second)); } push("OnGEMReqRemoteCommand", { keep(q), textOf(Json(n)), (int)a.size(), a, b }); return; }
        if (q->kind == HostRequest::Passthrough)
        {
            const Message& p = q->message; const Item& b = p.body; if (std::find(opt.messages.begin(), opt.messages.end(), n) != opt.messages.end()) { const int64 o = hold(b); push("OnSECSMessageReceived", { o, p.stream, p.function, keep(q) }); return; }
            switch (p.stream * 1000 + p.function)
            {
                case 2017: push("OnGEMReqGetDateTime", { keep(q) }); return; case 2031: { const std::string t = textOf(b); push("OnGEMReqDateTime", { keep(q), t }); return; }
                case 7001: { b.needList(2); const std::string id = textOf(b[0]); const int64 len = b[1].integer(); push("OnGEMReqPPLoadInquire", { keep(q), id, len }); return; }
                case 7003:
                {
                    b.needList(2); const std::string id = textOf(b[0]), body = bodyOf(b[1]); if (!opt.recipeFiles) { push("OnGEMReqPPSend", { keep(q), id, (int64)body.size(), base64(body) }); return; }
                    const auto c = cut(id); if (!Equipment::nameOk(c.second)) { q->reply(0, Item::B(4)); return; } makeFolders(opt.recipeFolder); writeFile(recipeFile(c.second), body); push("OnGEMReqPPSendEx", { keep(q), c.second, c.first }); return;
                }
                case 7005: { const std::string id = textOf(b); if (!opt.recipeFiles) push("OnGEMReqPP", { keep(q), id }); else { const auto c = cut(id); push("OnGEMReqPPEx", { keep(q), c.second, c.first }); } return; }
                case 7017: { Names v; for (const auto& x : b.needList().items()) v.push_back(textOf(x)); push("OnGEMReqPPDelete", { keep(q), (int)v.size(), v }); return; } case 7019: push("OnGEMReqPPList", { keep(q) }); return;
                case 7023: { const auto v = formatted(b); push(opt.namedParameters ? "OnGEMReqPPFmtSend2" : "OnGEMReqPPFmtSend", with(keep(q), v)); return; } case 7025: { const std::string id = textOf(b); push("OnGEMReqPPFmt", { keep(q), id }); return; }
                default: q->reply(2); return;
            }
        }
        if (n == "constantRequest") { Numbers id; Names v; for (const auto& x : list(j, "values")) { id.push_back(num(x, "id")); v.push_back(text(x, "value")); } push("OnGEMReqChangeECV", { keep(q), (int)id.size(), id, v }); }
        else if (n == "offlineRequest" || n == "onlineRequest") push(n == "offlineRequest" ? "OnGEMReqOffline" : "OnGEMReqOnline", { keep(q), num(j, "from"), num(j, "to") });
        else if (n == "processJobCreate")
        {
            Names ids, mats, slot, recipes, names, values; Numbers formats, autos, orders, matCounts, methods, parCounts; { std::lock_guard<std::mutex> l(m); for (const auto& x : list(j, "jobs")) { const Job p = partsOf(x); ids.push_back(text(x, "job")); formats.push_back(num(x, "format")); autos.push_back(num(x, "auto")); orders.push_back(num(x, "order")); matCounts.push_back((int64)p.materials.size()); methods.push_back(num(x, "method")); recipes.push_back(text(x, "recipe")); parCounts.push_back((int64)p.names.size()); mats.insert(mats.end(), p.materials.begin(), p.materials.end()); slot.insert(slot.end(), p.slots.begin(), p.slots.end()); names.insert(names.end(), p.names.begin(), p.names.end()); values.insert(values.end(), p.values.begin(), p.values.end()); } }
            push("OnPJReqVerify", { keep(q), (int)ids.size(), ids, formats, autos, orders, matCounts, mats, slot, methods, recipes, parCounts, names, values });
        }
        else if (n == "controlJobCreate" && opt.verifyControlJobs) { const Names c = texts(j, "carriers"), p = texts(j, "jobs"); push("OnCJReqVerify", { keep(q), text(j, "job"), (int)c.size(), c, (int)p.size(), p, num(j, "order"), num(j, "auto") }); }
        else if (n == "jobCommand")
        {
            static const Names pj = { "START", "PAUSE", "RESUME", "STOP", "ABORT", "CANCEL" }, cj = { "start", "pause", "resume", "cancel", "deselect", "stop", "abort", "hoq" }; const bool p = text(j, "kind") == "pj"; const Names& all = p ? pj : cj; std::string c = text(j, "command"); if (c == "STARTPROCESS") c = "START"; const int k = (int)(std::find(all.begin(), all.end(), c) - all.begin()) + 1;
            if (p) push("OnPJReqCommand", { keep(q), text(j, "job"), k }); else if (opt.verifyControlJobs) push("OnCJReqCommand", { keep(q), text(j, "job"), k }); else q->reply(0);
        }
        else if (n == "jobParams") { Names a, b; for (const auto& x : list(j, "params")) { a.push_back(text(x, "name")); b.push_back(text(x, "value")); } push("OnPJReqSetRecipeVariable", { keep(q), text(j, "job"), (int)a.size(), a, b }); }
        else if (n == "jobStart") { const Names v = texts(j, "jobs"); push("OnPJReqSetStartMethod", { keep(q), (int)v.size(), v, num(j, "auto") }); } else if (n == "jobOrder") push("OnPJReqSetMtrlOrder", { keep(q), num(j, "order") });
        else if (n == "carrierRequest") carrierAsked(q, j);
        else if (n == "portRequest" && text(j, "action") == "service") push("OnCMSReqChangeServiceStatus", { keep(q), text(j, "location"), num(j, "on") });
        else if (n == "accessRequest") { const Names v = texts(j, "locations"); push("OnCMSReqChangeAccess", { keep(q), num(j, "auto"), (int)v.size(), v }); }
        else if (n == "carrierTagRead") push("OnCMSReqCarrierTagReadData", { keep(q), text(j, "location"), text(j, "carrier"), text(j, "segment"), num(j, "length") }); else if (n == "carrierTagWrite") push("OnCMSReqCarrierTagWriteData", { keep(q), text(j, "location"), text(j, "carrier"), text(j, "segment"), num(j, "length"), text(j, "data") });
        else if (n == "substrateCreate") push("OnSTSReqCreateSubstrate", { keep(q), text(j, "location"), text(j, "substrate") }); else if (n == "substrateDelete") push("OnSTSReqDeleteSubstrate", { keep(q), text(j, "location"), text(j, "substrate") });
        else if (n == "substrateService" && text(j, "service") == "cancel") push("OnSTSReqCancelSubstrate", { keep(q), text(j, "location"), text(j, "substrate") });
        else if (n == "substrateUpdate")
        {
            const std::string id = text(j, "substrate"); Piece p; { std::lock_guard<std::mutex> l(m); const auto k = pieces.find(id); if (k != pieces.end()) p = k->second; } for (const auto& x : list(j, "params")) { const std::string k = upper(text(x, "name")); if (k == "SUBSTTYPE") p.type = swapType(num(x, "value")); else if (k == "SUBSTSTATE") p.where = num(x, "value"); else if (k == "SUBSTPROCSTATE") p.process = num(x, "value"); }
            push("OnSTSReqUpdateSubstrate", { keep(q), text(j, "location"), id, p.type, p.where, p.process });
        }
        else q->reply(0); // XGEM이 장비 프로그램에 묻지 않는 요청
    }
    void carrierAsked(const HostRequestP& q, const Json& j)
    {
        const std::string a = upper(text(j, "action")), id = text(j, "carrier"), loc = text(j, "location"); auto ask = [&](const char* e) { push(e, { keep(q), loc, id }); };
        if (a == "CANCELCARRIER") ask("OnCMSReqCancelCarrier"); else if (a == "CANCELCARRIERATPORT") push("OnCMSReqCancelCarrierAtPort", { keep(q), loc }); else if (a == "CARRIERIN") ask("OnCMSReqCarrierIn"); else if (a == "CARRIEROUT") ask("OnCMSReqCarrierOut"); else if (a == "CARRIERRELEASE") ask("OnCMSReqCarrierRelease"); else if (a == "CANCELCARRIEROUT") push("OnCMSReqCancelCarrierOut", { keep(q), id });
        else
        {
            const int service = a == "BIND" ? 1 : a == "CARRIERNOTIFICATION" ? 8 : 0; if (service == 1) { std::lock_guard<std::mutex> l(m); bound[id] = loc; }
            if (service != 0) { Names lots = texts(j, "lots"), subs = texts(j, "substrates"); const std::size_t n = std::max(lots.size(), subs.size()); lots.resize(n); subs.resize(n); push("OnCMSServiceReceived", { service, loc, id, digits(list(j, "slotMap")), (int)n, lots, subs, text(j, "usage") }); } q->reply(0);
        }
    }
    /// 서버에 답한다. 보내기가 막혀도 장비 프로그램이 멈추지 않도록 다른 스레드에서 보내고 잠깐만 기다린다
    void answer(const DriverP& x, int64 token, int code, const std::vector<Json>& errors = {}, const std::string& text = "", const Item& body = Item())
    {
        HostRequestP q; std::shared_ptr<Workers> w; { std::lock_guard<std::mutex> l(m); const auto i = asking.find(token); if (i != asking.end()) { q = i->second; asking.erase(i); } w = replies; } if (!q || q->done || !w) throw Refusal(BadMessage, "이미 답했거나 답할 시간이 지났습니다"); q->errors = errors; q->text = text;
        auto done = std::make_shared<Signal>(); FileLog* log = x->log.get(); auto me = shared_from_this();
        if (!w->run([me, q, code, body, done, log]
        {
            struct Set { Signal& s; ~Set() { s.set(); } } set = { *done }; const bool constant = q->name == "constantRequest"; if (constant) { { std::lock_guard<std::mutex> l(me->m); me->changedIds.clear(); me->changedValues.clear(); } me->scopedConstants = GetCurrentThreadId(); }
            try { q->reply(code, body); } catch (const std::exception& e) { log->write(q->name + " 응답 오류: " + e.what()); } if (constant) { me->scopedConstants = 0; std::vector<Json> a, b; { std::lock_guard<std::mutex> l(me->m); a.swap(me->changedIds); b.swap(me->changedValues); } if (!a.empty()) me->push("OnGEMECVChanged", { (int)a.size(), a, b }); }
        })) throw Refusal(BadState, "보내지 못한 답이 너무 많습니다"); done->wait(3000);
    }
    /// 서버에 묻고, 답이 오면 done을 부른다. 답이 없으면 OnGEMErrorEvent로 알린다
    void toHost(const char* function, int s, int f, const Item& body, const std::function<void(const Item&)>& done)
    {
        const DriverP x = on(); if (!x->eq->online()) throw Refusal(NotOnline, "온라인이 아닙니다"); std::shared_ptr<Workers> w; { std::lock_guard<std::mutex> l(m); w = jobs; } Equipment* eq = x->eq.get(); auto me = shared_from_this();
        if (!w || !w->run([me, eq, function, s, f, body, done] { try { done(eq->request(s, f, body).body); } catch (const RequestError& e) { me->failed(function, e.kind == gem::Fail::NotSelected || e.kind == gem::Fail::Disconnected ? NotOnline : BadState, e.what()); } catch (const std::exception& e) { me->failed(function, BadFormat, e.what()); } })) throw Refusal(BadState, "서버의 답을 기다리는 요청이 너무 많습니다");
    }

    // ================ 함수 ================
    DriverP driver() { std::lock_guard<std::mutex> l(m); return d; }
    void needGem300(const std::string& f) { const DriverP x = driver(); if (x && !x->eq->g300) for (const char* k : { "CMS", "PJ", "CJ", "STS", "EPT" }) if (f.find(k) == 0) throw Refusal(NotSupported, "설정에서 gem300.enabled가 꺼져 있습니다"); } // 켜지 않고 부르면 성공(0)처럼 보이거나 엉뚱한 까닭이 나오는 함수가 있어 먼저 막는다
    DriverP on() { const DriverP x = driver(); if (!x) throw Refusal(state == 0 ? NotOpen : NotRunning, state == 0 ? "Initialize를 먼저 부르세요" : "Start를 먼저 부르세요"); return x; }
    ObjectP object(int64 id) { std::lock_guard<std::mutex> l(m); const auto i = objects.find(id); if (i == objects.end()) throw Refusal(BadMessage, "없는 번호 " + str(id)); return i->second; }
    void release(int64 id) { std::lock_guard<std::mutex> l(m); objects.erase(id); }
    Json g300(const std::string& cmd, const Json& j = Json::object()) { const DriverP x = on(); if (!x->eq->g300) throw Refusal(NotSupported, "설정에서 gem300.enabled가 꺼져 있습니다"); return core(BadState, [&] { return x->eq->g300->api(cmd, coded(j)); }); }
    std::pair<int, Place> portOf(const std::string& loc) { std::lock_guard<std::mutex> l(m); for (const auto& p : ports) if (p.second.loc == loc) return p; int64 n; if (parseInt(loc, n)) { const auto p = ports.find((int)n); if (p != ports.end()) return *p; } return std::make_pair(0, Place()); }
    std::pair<int, Place> needPort(const std::string& loc) { on(); const auto p = portOf(loc); if (p.first == 0) throw Refusal(BadPort, "없는 로드포트: " + loc); return p; }
    std::string placeOf(const std::string& loc) { const auto p = portOf(loc); return p.first ? p.second.loc : loc; }
    void toPort(const char* cmd, const std::string& loc) { g300(cmd, Json::object({ { "port", needPort(loc).first } })); }
    /// 결과를 이벤트로 알리는 함수. 상태가 바뀌어 난 이벤트는 결과보다 뒤에 간다. after가 false면 그대로 앞에 간다
    void request(const char* function, bool after, const std::function<void()>& act, const std::function<void(int)>& tell) { on(); Scope s(*this, 0, after); int r = 0; std::string why; try { act(); } catch (const Refusal& e) { r = e.code; why = e.what(); } if (r) note(function, why); s.x.holding = false; tell(r); }
    void quietly(const Names& heads, const std::function<void()>& act) { on(); Scope s(*this, skip(heads), false); act(); }
    static std::string named(const std::string& n) { std::string r; for (char c : upper(n)) if (c != ' ' && c != '_') r.push_back(c); return r; }

    // ---- 시작과 끝 ----
    static std::string projectOf(const std::string& given) // 설정 파일(JSON)의 위치. XGEM에서 쓰던 .cfg를 주면 [XGEM]의 ProjectPath가 가리키는 파일, 그것이 XGEM의 프로젝트 파일이면 같은 폴더의 gem_config.json
    {
        const std::string p = locate(given.c_str()); if (!exists(p)) throw Refusal(CannotRead, "설정 파일이 없습니다: " + p); std::string t; try { t = decoded(readFile(p)); } catch (const std::exception& e) { throw Refusal(CannotRead, e.what()); }
        if (t.compare(0, 3, "\xEF\xBB\xBF") == 0) t.erase(0, 3); const std::size_t k = t.find_first_not_of(" \t\r\n"); if (k != std::string::npos && t[k] == '{') return p;
        std::string section, found; for (const auto& raw : split(t, '\n')) { const std::string l = trim(raw); if (l.size() > 1 && l[0] == '[' && l.back() == ']') section = upper(trim(l.substr(1, l.size() - 2))); else { const std::size_t e = l.find('='); if (e != std::string::npos && section == "XGEM" && same(trim(l.substr(0, e)), "ProjectPath")) found = trim(l.substr(e + 1)); } } if (found.empty()) throw Refusal(BadFile, "gem_config.json이 아니고, [XGEM]에 ProjectPath도 없습니다: " + p);
        const bool whole = found.size() > 1 && (found[1] == ':' || (found[0] == '\\' && found[1] == '\\')); const std::string q = whole ? fullPath(found) : fullPath(combine(folderOf(p), found)); if (ends(upper(q), ".JSON")) { if (!exists(q)) throw Refusal(CannotRead, "ProjectPath가 가리키는 파일이 없습니다: " + q); return q; }
        const DWORD a = GetFileAttributesW(wide(q).c_str()); const std::string beside = combine(a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) ? q : folderOf(q), "gem_config.json"); if (!exists(beside)) throw Refusal(CannotRead, "ProjectPath가 가리키는 폴더에 gem_config.json이 없습니다: " + beside); return beside;
    }
    static std::string paramOf(const Config& c, const std::string& n)
    {
        return n == "DEVICEID" ? str(c.deviceId) : n == "IP" ? c.ip : n == "PORT" ? str(c.port) : n == "ACTIVE" ? c.mode == "active" ? "true" : "false" : n == "T3" ? str(c.t3) : n == "T5" ? str(c.t5) : n == "T6" ? str(c.t6) : n == "T7" ? str(c.t7) : n == "T8" ? str(c.t8) : n == "LINKTESTINTERVAL" ? str(c.linktest) : n == "RETRYLIMIT" ? str(c.retry) : throw Refusal(BadName, "모르는 이름: " + n);
    }
    static void applyParam(Config& c, const std::string& n, const std::string& v)
    {
        paramOf(c, n); int64 i = 0; if (n == "IP") { if (v.empty()) throw Refusal(BadArgument, "IP가 비어 있음"); c.ip = v; return; } if (n == "ACTIVE") { if (!same(v, "true") && !same(v, "false") && v != "1" && v != "0") throw Refusal(BadArgument, "Active는 true나 false"); c.mode = same(v, "true") || v == "1" ? "active" : "passive"; return; }
        const int64 high = n == "DEVICEID" ? 32767 : n == "PORT" ? 65535 : n == "RETRYLIMIT" ? 31 : n == "LINKTESTINTERVAL" ? 86400 : 600, low = n == "DEVICEID" || n == "RETRYLIMIT" || n == "LINKTESTINTERVAL" ? 0 : 1; if (!parseInt(trim(v), i) || i < low || i > high) throw Refusal(BadArgument, n + "에 쓸 수 없는 값: " + v + " (" + str(low) + "~" + str(high) + ")");
        (n == "DEVICEID" ? c.deviceId : n == "PORT" ? c.port : n == "T3" ? c.t3 : n == "T5" ? c.t5 : n == "T6" ? c.t6 : n == "T7" ? c.t7 : n == "T8" ? c.t8 : n == "LINKTESTINTERVAL" ? c.linktest : c.retry) = (int)i;
    }
    void applyParams(Config& c) { for (const auto& p : params) applyParam(c, p.first, p.second); if (params.count("IP") && c.mode != "active") c.ip = "0.0.0.0"; } // 서버의 연결을 기다릴 때는 이 PC의 모든 주소에서 받는다. 적어 준 주소가 이 PC의 것이 아니어도 된다
    static std::string paramFile(const Config& c) { return combine(c.dataDir, "xgem_param.json"); }
    void loadParams(const Config& c) // 지난번에 GEMSetParam으로 바꾼 값. 그 뒤에 설정 파일을 고쳤으면 설정 파일을 따른다
    {
        params.clear(); const std::string f = paramFile(c); if (!exists(f)) return; try { const Json saved = Json::parse(readFile(f)); for (const auto& p : saved.members()) if (paramOf(c, p.first) == text(p.second, "file")) { Config probe = c; applyParam(probe, p.first, text(p.second, "value")); params[p.first] = text(p.second, "value"); } } catch (const std::exception&) {}
    }
    void saveParams(const Config& file) { Json j = Json::object(); for (const auto& p : params) j.set(p.first, Json::object({ { "file", paramOf(file, p.first) }, { "value", p.second } })); makeFolders(file.dataDir); writeFile(paramFile(file), j.dump()); }
    std::shared_ptr<Config> read(XgemConfig& o) { std::shared_ptr<Config> c; try { c = loadConfig(project); o = c->xgem; } catch (const std::exception& e) { throw Refusal(BadFile, e.what()); } o.recipeFolder = combine(folderOf(project), o.recipeFolder); return c; }
    void initialize(const std::string& given) { std::lock_guard<std::mutex> l(life); if (state != 0) throw Refusal(AlreadyOpen, "이미 Initialize를 불렀습니다"); project = projectOf(given); XgemConfig o; const auto c = read(o); loadParams(*c); opt = o; setState(1); }
    void start()
    {
        std::lock_guard<std::mutex> l(life); if (state == 0) throw Refusal(NotOpen, "Initialize를 먼저 부르세요"); if (state == 4) return; XgemConfig o; const auto c = read(o); applyParams(*c); opt = o; // Stop한 사이에 설정 파일을 고쳤을 수 있으므로 다시 읽는다
        for (const char* x : { "S2F17", "S2F31", "S7F1", "S7F3", "S7F5", "S7F17", "S7F19", "S7F23", "S7F25" }) c->passthrough.push_back(x); c->passthrough.insert(c->passthrough.end(), o.messages.begin(), o.messages.end()); c->askFirst = { "S2F15", "S3F17", "S3F25", "S3F27", "S14F19", "S16F5", "S16F23", "S16F25", "S16F27", "S16F29" }; if (o.askOffline) c->askFirst.push_back("S1F15"); if (o.askOnline) c->askFirst.push_back("S1F17");
        std::map<std::string, int64> names; for (auto& v : c->variables) { if (v.fmt == Fmt::W && (v.builtin == "model" || v.builtin == "softwareRevision")) { v.value = Json(v.builtin == "model" ? c->model : c->softwareRevision); v.builtin.clear(); } names.insert({ v.name, v.id }); v.name = coded(v.name); v.unit = coded(v.unit); } for (auto& v : c->constants) { names.insert({ v.name, v.id }); v.name = coded(v.name); v.unit = coded(v.unit); } for (auto& v : c->events) v.name = coded(v.name); for (auto& v : c->alarms) v.text = coded(v.text); c->model = coded(c->model); c->softwareRevision = coded(c->softwareRevision); for (auto& v : c->commands) { v.name = coded(v.name); for (auto& q : v.parameters) q = coded(q); } for (auto& v : c->gem300.loadPorts) v.location = coded(v.location); for (auto& v : c->gem300.locations) v = coded(v); for (auto& v : c->gem300.eptModules) v = coded(v); for (auto& v : c->gem300.buffers) v.id = coded(v.id);
        Gem300Config& g = c->gem300; g.confirmJobs = true; g.checkRecipe = false; g.programSelects = !o.autoSelect; g.programStarts = true; g.startBeforeSlotMap = !g.buffers.empty(); DriverP x; try { x = boot(c); } catch (const std::exception& e) { throw Refusal(StartFailed, e.what()); }
        {
            std::lock_guard<std::mutex> k(m); network = o.connectAtStart; linked = talking = false; comm = 1; control = (int)x->eq->control(); asking.clear(); starts.clear(); ports.clear(); bound.clear(); maps.clear(); inbound.clear(); batches.clear(); pjs.clear(); cjs.clear(); ended.clear(); pieces.clear(); revived.clear(); byName.clear(); variables.clear(); constants.clear(); events.clear(); alarms.clear(); slots = g.slots; changed = false;
            byName = names; for (const auto& v : c->variables) variables[v.id] = v.fmt; for (const auto& v : c->constants) constants.insert(v.id); for (const auto& v : c->events) events.insert(v.id); for (const auto& v : c->alarms) alarms.insert(v.id);
        }
        if (x->eq->g300) for (const auto& p : list(x->eq->g300->api("gem300", Json::object()), "ports")) { std::lock_guard<std::mutex> k(m); Place& w = ports[num(p, "port")]; w.loc = text(p, "location"); w.transfer = num(p, "transfer"); w.automatic = num(p, "auto"); }
        const auto me = shared_from_this(); const auto j = std::make_shared<Workers>(x->threads, 8, 1000), r = std::make_shared<Workers>(x->threads, 1, 1000); x->closing = [j, r] { j->close(); r->close(); }; x->eq->hasProgram = [] { return true; };
        x->eq->onNotify = [me](const std::string& w, const Json& n) { me->told(w, n); }; x->eq->onHostRequest = [me](const HostRequestP& q) { me->asked(q); }; { std::lock_guard<std::mutex> k(m); d = x; jobs = j; replies = r; } setState(2); setState(3); std::string why;
        try { x->eq->useNetwork(o.connectAtStart); x->eq->start(); } catch (const std::exception& e) { why = e.what(); } if (!why.empty()) { x->log->write("시작 실패: " + why); { std::lock_guard<std::mutex> k(m); d = 0; } halt(x); setState(1); throw Refusal(StartFailed, why); }
        started(x, project); setState(4); std::lock_guard<std::mutex> k(m); push("OnGEMControlStateChanged", { control }); commNow();
    }
    void halt(DriverP& x) { const auto q = std::make_pair(jobs, replies); shut(x); std::lock_guard<std::mutex> l(m); jobs = replies = 0; }
    void stop() { std::lock_guard<std::mutex> l(life); stopNow(); }
    void stopNow() // life를 쥐고 부른다
    {
        if (state != 4) throw Refusal(state == 0 ? NotOpen : NotStarted, "Start하지 않았습니다"); DriverP x; { std::lock_guard<std::mutex> k(m); x = d; } x->eq->flush(3000); { std::lock_guard<std::mutex> k(m); d = 0; } halt(x); x = 0;
        { std::lock_guard<std::mutex> k(m); asking.clear(); starts.clear(); network = linked = talking = false; commNow(); } setState(1);
    }
    void close() { std::lock_guard<std::mutex> l(life); if (state == 4) stopNow(); if (state == 0) return; setState(0); std::lock_guard<std::mutex> k(m); objects.clear(); }
    void establish(bool yes)
    {
        std::lock_guard<std::mutex> l(life); const DriverP x = on(); if (yes == x->eq->networkOn()) return; { std::lock_guard<std::mutex> k(m); network = yes; if (!yes) linked = talking = false; }
        try { if (yes && changed) { x->eq->changeNetwork([this](Config& c) { applyParams(c); }); changed = false; } x->eq->useNetwork(yes); } catch (const std::exception& e) { std::lock_guard<std::mutex> k(m); network = !yes; throw Refusal(BadState, e.what()); } std::lock_guard<std::mutex> k(m); commNow();
    }
    void setParam(const std::string& name, const std::string& v) { if (state == 0) throw Refusal(NotOpen, "Initialize를 먼저 부르세요"); std::lock_guard<std::mutex> l(life); XgemConfig o; const auto c = read(o); Config probe = *c; const std::string n = named(name); applyParam(probe, n, v); params[n] = n == "ACTIVE" ? probe.mode == "active" ? "true" : "false" : trim(v); saveParams(*c); changed = true; } // 통신을 다음에 켤 때 쓴다
    std::string getParam(const std::string& name) { if (state == 0) throw Refusal(NotOpen, "Initialize를 먼저 부르세요"); const std::string n = named(name); if (n == "VERSION") return "GemDriver"; if (n == "LICENSEKEY") return "GemDriver"; std::lock_guard<std::mutex> l(life); const auto p = params.find(n); if (p != params.end()) return p->second; XgemConfig o; return paramOf(*read(o), n); }

    // ---- 변수 ----
    static void constant(const DriverP& x, int64 id, const std::string& v, bool dry) { core(BadValue, [&] { const auto& k = x->cfg->constants; const auto e = std::find_if(k.begin(), k.end(), [id](const EcDef& d) { return d.id == id; }); x->eq->changeConstant(id, Json(e != k.end() && e->fmt == Fmt::W ? v : coded(v)), dry); }); } // dry: 넣을 수 있는 값인지만 본다
    void setValues(const Numbers& ids, const Names& v)
    {
        const DriverP x = on(); std::vector<Item> ready; for (std::size_t i = 0; i < ids.size(); i++)
        {
            Fmt f = Fmt::A; const auto k = variables.find(ids[i]); if (k != variables.end()) f = k->second; else if (!constants.count(ids[i])) throw Refusal(BadVariable, "없는 변수: " + str(ids[i])); else { constant(x, ids[i], v.at(i), true); ready.push_back(Item()); continue; }
            ready.push_back(core(BadFormat, [&] { return f == Fmt::A || f == Fmt::J ? asc(v.at(i)) : f == Fmt::L ? Item::fromJson(coded(Json::parse(v.at(i)))) : v.at(i).empty() ? Item::raw(f, "") : Item::make(f, Json(v[i])); }));
        }
        for (std::size_t i = 0; i < ids.size(); i++) if (ready[i]) core(BadValue, [&] { x->eq->setValue(ids[i], ready[i]); }); else constant(x, ids[i], v.at(i), false); // 하나라도 틀리면 아무것도 바꾸지 않는다
    }
    Item fitted(int64 id, const Item& i) // 설정에 적은 형식으로 맞춘다. 목록과 목록이 아닌 것은 서로 바꿀 수 없다
    {
        const auto k = variables.find(id); if (k == variables.end()) throw Refusal(BadVariable, "없는 변수: " + str(id)); const Fmt f = k->second, g = i.type(); if (f == g) return i; if (f == Fmt::L || g == Fmt::L) throw Refusal(BadFormat, "변수 " + str(id) + "의 형식은 설정에 " + nameOf(f) + "로 되어 있는데 " + nameOf(g) + "를 넣으려고 함");
        return core(BadFormat, [&] { if (isText(f)) return Item::make(f, Json(textOf(i))); if (isText(g)) return Item::make(f, Json(i.text())); Json v = Json::array(); for (int n = 0; n < i.count(); n++) v.add(i.value(n)); return Item::make(f, v); });
    }
    Item getValue(int64 id) { const DriverP x = on(); if (!variables.count(id) && !constants.count(id)) throw Refusal(BadVariable, "없는 변수: " + str(id)); return x->eq->getValue(id); }
    Numbers idsOf(const Names& n) { on(); Numbers r; for (const auto& x : n) { const auto i = byName.find(x); if (i == byName.end()) throw Refusal(BadVariable, "없는 변수 이름: " + x); r.push_back(i->second); } return r; }
    static std::vector<Json> pick(const Json& all, const Numbers& ids, const char* key, int code) { std::vector<Json> r; const auto v = all.items(); for (int64 i : ids) { const auto f = std::find_if(v.begin(), v.end(), [i](const Json& x) { return x.find("id")->integer() == i; }); if (f == v.end()) throw Refusal(code, "없는 번호: " + str(i)); r.push_back(field(*f, key)); } return r; }
    static std::vector<Json> asText(const std::vector<Json>& v) { std::vector<Json> r; for (const auto& x : v) r.push_back(textOf(x)); return r; }

    // ---- 레시피 ----
    Item recipeItem(const DriverP& x, const std::string& body) { Fmt f = Fmt::B; parseFmt(x->cfg->recipeBodyFormat, f); return Item::raw(f, body); }
    Item steps(const Names& codes, const Numbers& counts, const Names& names, const Names* values)
    {
        Fmt f = Fmt::U2; parseFmt(opt.codeType, f); std::vector<Item> r; std::size_t at = 0; for (std::size_t i = 0; i < codes.size(); i++) { std::vector<Item> p; for (int64 k = 0; k < counts.at(i); k++, at++) p.push_back(values ? Item::L(asc(names.at(at)), asc(values->at(at))) : asc(names.at(at))); Item c; try { c = f == Fmt::A ? asc(codes[i]) : Item::make(f, Json(codes[i])); } catch (const std::exception&) { c = asc(codes[i]); } r.push_back(Item::L(c, Item::List(std::move(p)))); } return Item::List(std::move(r));
    }

    // ---- 잡 ----
    int stateOf(const std::string& job) { std::lock_guard<std::mutex> l(m); const auto i = pjs.find(job); return i == pjs.end() ? -1 : i->second; }
    void pj(const char* cmd, const std::string& job, const char* key, const std::string& v) { g300(cmd, Json::object({ { "job", job }, { key, v } })); }
    void setJob(const std::string& job, int to)
    {
        on(); const int s = stateOf(job); if (s < 0) { std::lock_guard<std::mutex> l(m); const auto i = ended.find(job); if (i != ended.end() && (i->second == to || (to == 4 && i->second == 17))) return; throw Refusal(BadState, "없는 프로세스 잡: " + job); } Json old; { std::lock_guard<std::mutex> l(m); const auto i = revived.find(job); if (i != revived.end()) { old = i->second; revived.erase(i); } } if (old && s == 0 && (to == 1 || to == 2 || to == 3 || (to >= 6 && to <= 9))) { g300("restore", restoring(old, to)); push("OnPJStateChanged", { job, to }); return; } // 되살린 뒤 처음 정하는 상태
        if (s == to && to != 4) return; auto say = [&](const char* st) { pj("pjState", job, "state", st); }; auto command = [&](const char* c) { pj("pjCommand", job, "command", c); };
        switch (to)
        {
            case 1: say("settingUp"); return; case 3: if (s == 6 || s == 7) command("RESUME"); else say("processing"); return; case 4: say("complete"); return; case 6: command("PAUSE"); return; case 7: if (s != 6) command("PAUSE"); say("paused"); return;
            case 8: command("STOP"); return; case 9: command("ABORT"); return; case 10: if (s != 8) command("STOP"); if (stateOf(job) >= 0) say("stopped"); return; case 11: if (s != 9) command("ABORT"); if (stateOf(job) >= 0) say("aborted"); return; case 12: command("CANCEL"); return; default: throw Refusal(BadArgument, "PJSetState에 쓸 수 없는 상태: " + str(to));
        }
    }
    static Json restoring(Json j, int state) { j.set("format", *j.find("kind")); return j.set("kind", "pj").set("state", state); }
    static Json jobOf(const In& a) { Json mats = Json::array(), pars = Json::array(); const Names id = a.ss(5), slot = a.ss(6), n = a.ss(10), v = a.ss(11); const int kind = (int)a.i(1); for (std::size_t i = 0; i < id.size(); i++) mats.add(Json::object({ { "id", id[i] }, { "slots", kind == 13 ? slotsOf(slot.at(i)) : Json::array() } })); for (std::size_t i = 0; i < n.size(); i++) pars.add(Json::object({ { "name", n[i] }, { "value", v.at(i) } })); return Json::object({ { "job", a.s(0) }, { "kind", kind }, { "auto", a.i(2) != 0 }, { "materials", mats }, { "method", a.i(7) }, { "recipe", a.s(8) }, { "params", pars } }); }
    Json find(const char* what, const char* key, const std::string& id) { for (const auto& x : list(g300("gem300"), what)) if (text(x, key) == id) return x; return Json(); }
    void open(const char* what, Json& r) { auto o = std::make_shared<Object>(); o->rows = list(g300("gem300"), what); const int n = (int)o->rows.size(); r.add(hold(o)); r.add(n); }
    Json row(const In& a) { const ObjectP o = object(a.i(0)); const int64 i = a.i(1); if (i < 0 || i >= (int64)o->rows.size()) throw Refusal(BadArgument, "번째가 범위를 벗어남: " + str(i)); return o->rows[(std::size_t)i]; }
    static void upTo(Json& r, const Names& v, int64 n) { Names x = v; x.resize((std::size_t)std::max<int64>(0, std::min<int64>(n, 100000))); r.add(x); } // 달라고 한 개수만큼
    void newPlace(const std::string& loc, bool carrier) { g300("restore", Json::object({ { "kind", "location" }, { "location", loc }, { "forCarrier", carrier } })); }
    Json carrierAt(const std::string& loc) { for (const auto& x : list(g300("gem300"), "carriers")) if (text(x, "location") == loc) return x; return Json(); }
    std::string carrierIn(const std::string& loc, const std::string& id) { if (!id.empty()) return id; const Json c = carrierAt(placeOf(loc)); if (!c) throw Refusal(BadState, "이 자리에 캐리어가 없습니다: " + loc); return text(c, "carrier"); } // 번호를 주지 않으면 그 자리에 있는 것
    Json pieceAt(const std::string& loc) { for (const auto& x : list(g300("gem300"), "substrates")) if (text(x, "location") == loc) return x; return Json(); }
    void moveTo(const std::string& loc, const std::string& id, int64 to) { if (to < 0 || to > 2) throw Refusal(BadArgument, "0~2가 아님: " + str(to)); g300("substState", Json::object({ { "substrate", id }, { "location", loc }, { "where", to }, { "newLocation", true } })); }
    void carrierDo(const char* action, const std::string& loc, const std::string& id, Json more = Json::object()) { const int p = needPort(loc).first; g300("carrierAction", more.set("action", action).set("carrier", id).set("port", p)); }
    static const std::map<std::string, Function>& table();

public:
    XGem(Callback c, void* u, std::intptr_t h) : cb(c), user(u), handle(h) {}
    void run() { const auto me = shared_from_this(); caller.run([me] { me->loop(); }); }
    bool end() // 콜백까지 끝났으면 true
    {
        try { close(); } catch (const std::exception&) {} closed = true; out.close(); return callerId != GetCurrentThreadId() && caller.join(5000, waitServing);
    }
    Json call(const std::string& f, const std::string& args)
    {
        Json r = Json::array(); int code = 0; std::string why;
        try { if (f == "LastError") { std::lock_guard<std::mutex> l(m); r.add(error); } else { const auto i = table().find(f); if (i == table().end()) throw Refusal(NotSupported, "지원하지 않는 함수"); needGem300(f); const Json a = Json::parse(args.empty() ? "[]" : args); const std::vector<Json> v = a.items(); const In in = { v }; i->second(*this, in, r); } }
        catch (const Refusal& e) { code = e.code; why = e.what(); } catch (const std::exception& e) { code = BadArgument; why = e.what(); } if (code != 0) { r = Json::array(); note(f, why); } return Json::object({ { "ret", code }, { "out", r } });
    }
};

#define F(name, ...) t[#name] = [](XGem& x, const In& a, Json& r) { (void)x; (void)a; (void)r; __VA_ARGS__; };
const std::map<std::string, XGem::Function>& XGem::table()
{
    static const std::map<std::string, Function>* made = []
    {
        auto* p = new std::map<std::string, Function>(); auto& t = *p;
        // ---- 시작과 끝, 제어 상태 ----
        F(Initialize, x.initialize(a.s(0))) F(Start, x.start()) F(Stop, x.stop()) F(Close, x.close()) F(GEMSetEstablish, x.establish(a.i(0) != 0)) F(GEMSetParam, x.setParam(a.s(0), a.s(1))) F(GEMGetParam, r.add(x.getParam(a.s(0))))
        F(GEMReqOffline, x.on()->eq->goOffline()) F(GEMReqHostOffline, const DriverP g = x.on(); if (g->eq->control() == Control::AttemptOnline) throw Refusal(CannotSwitch, "온라인으로 바꾸는 중입니다"); g->eq->goHostOffline())
        F(GEMReqLocal, const DriverP g = x.on(); g->eq->setRemote(false); g->eq->goOnline()) F(GEMReqRemote, const DriverP g = x.on(); g->eq->setRemote(true); g->eq->goOnline())
        F(GEMRspOffline, x.answer(x.on(), a.i(0), a.i(1) == 0 ? 0 : 1)) F(GEMRspOnline, x.answer(x.on(), a.i(0), a.i(1) == 0 ? 0 : 1))
        // ---- 변수, 이벤트, 알람 ----
        F(GEMSetVariable, x.setValues(a.is(1), a.ss(2))) F(GEMSetVarName, x.setValues(x.idsOf(a.ss(1)), a.ss(2)))
        F(GEMGetVariable, x.on(); Names v; for (int64 i : a.is(1)) v.push_back(textOf(x.getValue(i))); r.add(v)) F(GEMGetVarName, Names v; for (int64 i : x.idsOf(a.ss(1))) v.push_back(textOf(x.getValue(i))); r.add(v))
        const Function set = [](XGem& x, const In& a, Json&) { const DriverP g = x.on(); const Item i = whole(*x.object(a.i(0))), v = x.fitted(a.i(1), i ? i : Item::L()); core(BadFormat, [&] { g->eq->setValue(a.i(1), v); }); x.release(a.i(0)); }; t["GEMSetVariables"] = t["GEMSetVariableEx"] = set;
        F(GEMGetVariables, r.add(x.hold(x.getValue(a.i(0)))))
        F(GEMSetEvent, const DriverP g = x.on(); if (!x.events.count(a.i(0))) throw Refusal(BadEvent, "없는 이벤트: " + a.s(0)); core(BadFormat, [&] { g->eq->sendEvent(a.i(0), Values()); }))
        F(GEMSetAlarm, const DriverP g = x.on(); if (!x.alarms.count(a.i(0))) throw Refusal(BadAlarm, "없는 알람: " + a.s(0)); core(BadFormat, [&] { g->eq->setAlarm(a.i(0), a.i(1) != 0); }))
        F(GEMSetEventEnable, if (x.on()->eq->switchEvents(a.is(1), a.i(2) != 0) != 0) throw Refusal(BadEvent, "없는 이벤트가 있음")) F(GEMSetAlarmEnable, if (x.on()->eq->switchAlarms(a.is(1), a.i(2) != 0) != 0) throw Refusal(BadAlarm, "없는 알람이 있음"))
        F(GEMGetEventEnable, Numbers v; for (const auto& i : pick(field(x.on()->eq->describe(), "events"), a.is(1), "enabled", BadEvent)) v.push_back(i.integer()); r.add(v)) F(GEMGetAlarmEnable, Numbers v; for (const auto& i : pick(field(x.on()->eq->describe(), "alarms"), a.is(1), "enabled", BadAlarm)) v.push_back(i.integer()); r.add(v))
        F(GEMGetAlarmInfo, const Json all = field(x.on()->eq->describe(), "alarms"); r.add(pick(all, a.is(1), "category", BadAlarm)); r.add(asText(pick(all, a.is(1), "text", BadAlarm)))) F(GEMGetSVInfo, const Json all = field(x.on()->eq->describe(), "variables"); r.add(asText(pick(all, a.is(1), "min", BadVariable))); r.add(asText(pick(all, a.is(1), "max", BadVariable))))
        for (const char* n : { "GEMSetSpecificMessage", "GEMGetSpecificMessage", "GEMReqStartPolling", "GEMReqStopPolling" }) t[n] = [](XGem&, const In&, Json&) { throw Refusal(NotSupported, "지원하지 않는 함수"); };
        // ---- 설정값 ----
        F(GEMRspChangeECV, const int64 c = a.i(1); x.answer(x.on(), a.i(0), c == 0 ? 0 : c > 0 && c < 4 ? (int)c : 2)) F(GEMSetECVChanged, const DriverP g = x.on(); const Numbers id = a.is(1); const Names v = a.ss(2); for (int64 i : id) if (!x.constants.count(i)) throw Refusal(BadConstant, "없는 설정값: " + str(i)); for (const bool dry : { true, false }) for (std::size_t i = 0; i < id.size(); i++) constant(g, id[i], v.at(i), dry))
        F(GEMGetECVInfo, const Json all = field(x.on()->eq->describe(), "constants"); for (const char* k : { "name", "default", "min", "max", "unit" }) r.add(asText(pick(all, a.is(1), k, BadConstant))))
        F(GEMReqAllECInfo, const auto all = list(x.on()->eq->describe(), "constants"); Numbers id; std::vector<Json> v[7]; const char* const keys[] = { "name", "value", "default", "min", "max", "unit" }; for (const auto& c : all) { id.push_back(num(c, "id")); for (int k = 0; k < 6; k++) v[k].push_back(text(c, keys[k])); } x.push("OnGEMRspAllECInfo", { (int)id.size(), id, v[0], v[1], v[2], v[3], v[4], v[5] }))
        // ---- 원격 명령, 화면 메시지, 시각 ----
        F(GEMRspRemoteCommand, const Names n = a.ss(4); const Numbers c = a.is(5); std::vector<Item> v; for (std::size_t i = 0; i < n.size(); i++) v.push_back(Item::L(asc(n[i]), Item::B((int)c.at(i)))); x.answer(x.on(), a.i(0), (int)a.i(2), {}, "", v.empty() ? Item() : Item::List(v)))
        F(GEMSetTerminalMessage, x.toHost("GEMSetTerminalMessage", 10, 1, Item::L(Item::B((int)a.i(0)), asc(a.s(1))), [](const Item&) {})) F(GEMReqGetDateTime, auto me = x.shared_from_this(); x.toHost("GEMReqGetDateTime", 2, 17, Item(), [me](const Item& b) { me->push("OnGEMRspGetDateTime", { textOf(b) }); }))
        F(GEMRspGetDateTime, x.answer(x.on(), a.i(0), 0, {}, "", asc(a.s(1)))) F(GEMRspDateTime, x.answer(x.on(), a.i(0), 0, {}, "", Item::B((int)a.i(1))))
        F(GEMReqLoopback, auto me = x.shared_from_this(); std::string b; for (int64 i : a.is(1)) b.push_back((char)i); x.toHost("GEMReqLoopback", 2, 25, Item::B(b), [me](const Item& i) { Numbers v; if (i) for (int k = 0; k < i.count(); k++) v.push_back(i.integer(k)); me->push("OnGEMRspLoopback", { (int)v.size(), v }); }))
        // ---- 레시피 ----
        const Function changed = [](XGem& x, const In& a, Json&) { const DriverP g = x.on(); const int64 k = a.i(0); if (k < 1 || k > 3) throw Refusal(BadArgument, "1~3이 아님"); core(BadFormat, [&] { g->eq->recipeChanged(coded(a.s(1)), (int)k, a.s(1)); }); }; t["GEMSetPPChanged"] = t["GEMSetPPFmtChanged"] = changed;
        F(GEMReqPPLoadInquire, auto me = x.shared_from_this(); const std::string id = a.s(0); x.toHost("GEMReqPPLoadInquire", 7, 1, Item::L(asc(id), Item::U4(a.i(1))), [me, id](const Item& b) { me->push("OnGEMRspPPLoadInquire", { id, b.integer() }); }))
        F(GEMReqPPSend, auto me = x.shared_from_this(); const std::string id = a.s(0); x.toHost("GEMReqPPSend", 7, 3, Item::L(asc(id), x.recipeItem(x.on(), a.bytes(2))), [me, id](const Item& b) { me->push("OnGEMRspPPSend", { id, b.integer() }); }))
        F(GEMReqPP, auto me = x.shared_from_this(); const std::string id = a.s(0); x.toHost("GEMReqPP", 7, 5, asc(id), [me, id](const Item& b) { const std::string v = b && b.count() == 2 ? bodyOf(b[1]) : ""; me->push("OnGEMRspPP", { id, (int64)v.size(), base64(v) }); }))
        F(GEMReqPPFmt, auto me = x.shared_from_this(); const std::string id = a.s(0); x.toHost("GEMReqPPFmt", 7, 25, asc(id), [me, id](const Item& b) { me->push(me->opt.namedParameters ? "OnGEMRspPPFmt2" : "OnGEMRspPPFmt", me->formatted(b && b.count() == 4 ? b : Item::L(asc(id), asc(""), asc(""), Item::L()))); }))
        const Function sendSteps = [](XGem& x, const In& a, Json&) { auto me = x.shared_from_this(); const std::string id = a.s(0); const Names v = a.a.size() > 7 ? a.ss(7) : Names(); x.toHost("GEMReqPPFmtSend", 7, 23, Item::L(asc(id), asc(a.s(1)), asc(a.s(2)), x.steps(a.ss(4), a.is(5), a.ss(6), a.a.size() > 7 ? &v : 0)), [me, id](const Item& b) { me->push("OnGEMRspPPFmtSend", { id, b.integer() }); }); }; t["GEMReqPPFmtSend"] = t["GEMReqPPFmtSend2"] = sendSteps;
        const Function giveSteps = [](XGem& x, const In& a, Json&) { const Names v = a.a.size() > 8 ? a.ss(8) : Names(); const Item b = a.s(1).empty() ? Item::L() : Item::L(asc(a.s(1)), asc(a.s(2)), asc(a.s(3)), x.steps(a.ss(5), a.is(6), a.ss(7), a.a.size() > 8 ? &v : 0)); x.answer(x.on(), a.i(0), 0, {}, "", b); }; t["GEMRspPPFmt"] = t["GEMRspPPFmt2"] = giveSteps;
        F(GEMReqPPFmtVerification, auto me = x.shared_from_this(); const std::string id = a.s(0); const Numbers c = a.is(2); const Names s = a.ss(3), w = a.ss(4); std::vector<Item> v; for (std::size_t i = 0; i < c.size(); i++) { int64 n = 0; parseInt(s.at(i), n); v.push_back(Item::L(Item::U1(c[i]), Item::U4(n), asc(w.at(i)))); } x.toHost("GEMReqPPFmtVerification", 7, 27, Item::L(asc(id), Item::List(v)), [me, id](const Item&) { me->push("OnGEMRspPPFmtVerification", { id, 0 }); }))
        const Function ack = [](XGem& x, const In& a, Json&) { x.answer(x.on(), a.i(0), 0, {}, "", Item::B((int)a.i(2))); }; t["GEMRspPPLoadInquire"] = t["GEMRspPPSend"] = t["GEMRspPPFmtSend"] = ack; F(GEMRspPPDelete, x.answer(x.on(), a.i(0), 0, {}, "", Item::B((int)a.i(3)))) F(GEMRspPPSendEx, x.answer(x.on(), a.i(0), 0, {}, "", Item::B((int)a.i(3))))
        F(GEMRspPP, const std::string b = a.bytes(3); const DriverP g = x.on(); x.answer(g, a.i(0), 0, {}, "", b.empty() ? Item::L() : Item::L(asc(a.s(1)), x.recipeItem(g, b)))) F(GEMRspPPList, std::vector<Item> v; for (const auto& n : a.ss(2)) v.push_back(asc(n)); x.answer(x.on(), a.i(0), 0, {}, "", Item::List(v)))
        F(GEMReqPPSendEx, auto me = x.shared_from_this(); const std::string id = a.s(0); const std::string path = a.s(1); const std::string f = x.recipeFile(id); if (!exists(f)) throw Refusal(NoFile, "레시피 파일이 없습니다: " + f); x.toHost("GEMReqPPSendEx", 7, 3, Item::L(asc(x.whole_(path, id)), x.recipeItem(x.on(), readFile(f))), [me, id, path](const Item& b) { me->push("OnGEMRspPPSendEx", { id, path, b.integer() }); }))
        F(GEMReqPPEx, auto me = x.shared_from_this(); const std::string id = a.s(0); const std::string path = a.s(1); const std::string f = x.recipeFile(id); x.toHost("GEMReqPPEx", 7, 5, asc(x.whole_(path, id)), [me, id, path, f](const Item& b) { if (!b || b.count() != 2) { me->failed("GEMReqPPEx", BadRecipe, "서버에 없는 레시피: " + id); return; } makeFolders(folderOf(f)); writeFile(f, bodyOf(b[1])); me->push("OnGEMRspPPEx", { id, path }); }))
        F(GEMRspPPEx, const DriverP g = x.on(); const std::string f = x.recipeFile(a.s(1)); if (!exists(f)) throw Refusal(NoFile, "레시피 파일이 없습니다: " + f); x.answer(g, a.i(0), 0, {}, "", Item::L(asc(x.whole_(a.s(2), a.s(1))), x.recipeItem(g, readFile(f)))); removeFile(f))
        // ---- 메시지 ----
        F(MakeObject, r.add(x.hold(std::make_shared<Object>()))) F(CloseObject, if (!a.a.empty()) x.release(a.i(0))) F(SetListItem, const ObjectP o = x.object(a.i(0)); const int64 n = a.i(1); if (n < 0 || n > 1000000) throw Refusal(BadArgument, "목록의 개수가 틀림: " + str(n)); Node k; k.count = (int)n; o->nodes.push_back(k))
        F(SetItem, Fmt f; const ObjectP o = x.object(a.i(0)); if (!parseFmt(a.s(1), f) || f == Fmt::L) throw Refusal(BadArgument, "모르는 형식"); const std::string b = a.bytes(2); if (b.size() % widthOf(f) != 0) throw Refusal(BadArgument, "길이가 맞지 않음"); Node k; k.leaf = Item::raw(f, swapped(b, widthOf(f))); o->nodes.push_back(k)) F(SetText, const ObjectP o = x.object(a.i(0)); Node k; k.leaf = asc(a.s(1)); o->nodes.push_back(k))
        const auto now = [](XGem& x, const In& a) -> std::pair<ObjectP, const Node*> { const ObjectP o = x.object(a.i(0)); if (o->at >= o->nodes.size()) throw Refusal(NoItem, "더 읽을 항목이 없습니다"); return std::make_pair(o, &o->nodes[o->at]); };
        t["GetListItem"] = [now](XGem& x, const In& a, Json& r) { const auto k = now(x, a); if (k.second->count < 0) throw Refusal(WrongType, "목록이 아니라 " + std::string(nameOf(k.second->leaf.type())) + " 항목입니다"); r.add(k.second->count); k.first->at++; };
        t["GetItem"] = [now](XGem& x, const In& a, Json& r) { const auto k = now(x, a); Fmt f; if (!parseFmt(a.s(1), f)) throw Refusal(BadArgument, "모르는 형식"); if (k.second->count >= 0 || k.second->leaf.type() != f) throw Refusal(WrongType, a.s(1) + "가 아니라 " + (k.second->count >= 0 ? "목록" : std::string(nameOf(k.second->leaf.type())) + " 항목") + "입니다"); if (a.a.size() > 2 && k.second->leaf.count() > a.i(2)) throw Refusal(WrongCount, "값이 " + str(k.second->leaf.count()) + "개인데 받을 자리가 모자랍니다"); r.add(base64(swapped(k.second->leaf.raw(), widthOf(f)))); k.first->at++; };
        t["GetText"] = [now](XGem& x, const In& a, Json& r) { const auto k = now(x, a); if (k.second->count >= 0 || !isText(k.second->leaf.type())) throw Refusal(WrongType, "글자가 아니라 " + (k.second->count >= 0 ? std::string("목록") : std::string(nameOf(k.second->leaf.type())) + " 항목") + "입니다"); r.add(textOf(k.second->leaf)); k.first->at++; };
        t["GetCurrentItemInfo"] = [now](XGem& x, const In& a, Json& r) { const auto k = now(x, a); r.add(k.second->count >= 0 ? 0 : (int)k.second->leaf.type()); r.add(k.second->count >= 0 ? k.second->count : k.second->leaf.count()); };
        F(GetAllStringItem, const Item i = whole(*x.object(a.i(0))); r.add(i ? uncoded(i.toJson()).dump() : "")) F(SetAllStringItem, const ObjectP o = x.object(a.i(0)); const Item i = core(BadFormat, [&] { return Item::fromJson(coded(Json::parse(a.s(1)))); }); o->nodes.clear(); o->at = 0; spread(i, o->nodes))
        F(SendSECSMessage, const DriverP g = x.on(); const Item b = whole(*x.object(a.i(0))); const int s = (int)a.i(1); const int f = (int)a.i(2); if (s < 1 || s > 127 || f < 0 || f > 255) throw Refusal(BadArgument, "없는 메시지 번호");
            if (f % 2 == 0) { x.answer(g, a.i(3), f == 0 ? 2 : 0, {}, "", f == 0 ? Item() : b ? b : Item::raw(Fmt::L, "")); x.release(a.i(0)); return; } const std::string n = "S" + str(s) + "F" + str(f); if (!g->eq->online()) throw Refusal(NotOnline, "온라인이 아닙니다"); if (s == 9 || std::find(x.opt.oneWay.begin(), x.opt.oneWay.end(), n) != x.opt.oneWay.end()) core(NotOnline, [&] { g->eq->send(s, f, b); });
            else { auto me = x.shared_from_this(); const int64 sys = a.i(3); x.toHost("SendSECSMessage", s, f, b, [me, s, f, sys](const Item& i) { me->push("OnSECSMessageReceived", { me->hold(i), s, f + 1, sys }); }); } x.release(a.i(0)))
        F(OpenGEMObject, const std::string type = a.s(0); const std::string id = a.s(1); auto o = std::make_shared<Object>(); const Json all = x.g300("object", Json::object({ { "type", type }, { "name", id } })); for (const auto& k : all.items()) o->attrs[text(k, "name")] = asNumbers(Item::fromJson(field(k, "value")));
            if (type == "ProcessJob") { std::vector<Item> v; for (const auto& k : list(x.find("processJobs", "job", id), "materials")) { std::vector<Item> s; for (const auto& n : list(k, "slots")) s.push_back(Item::U1(n.integer())); v.push_back(Item::L(asc(text(k, "id")), Item::List(s))); } o->attrs["PRMtlNameList"] = Item::List(v); } r.add(x.hold(o)))
        F(GetAttrData, const ObjectP o = x.object(a.i(0)); const auto i = o->attrs.find(a.s(1)); if (i == o->attrs.end()) throw Refusal(BadName, "없는 속성: " + a.s(1)); r.add(x.hold(i->second))) F(CloseGEMObject, x.release(a.i(0)))
        // ---- 가동 상태 ----
        F(EPTSetModuleState, x.on(); if (a.i(1) != 3) x.g300("ept", Json::object({ { "module", a.s(0) }, { "state", a.i(1) }, { "task", a.s(2) }, { "reason", a.i(3) }, { "text", a.s(4) } }))) F(EPTSetEquipmentState, x.on(); if (a.i(0) != 3) x.g300("ept", Json::object({ { "state", a.i(0) }, { "reason", a.i(1) }, { "text", a.s(2) } })))
        // ---- 로드포트와 캐리어 ----
        F(CMSSetLPInfo, const int p = x.needPort(a.s(0)).first; x.quietly({ "OnCMSCarrierIDStatusChanged" }, [&] { x.g300("restore", Json::object({ { "kind", "port" }, { "port", p }, { "transfer", a.i(1) }, { "auto", a.i(2) != 0 }, { "reserved", a.i(3) != 0 }, { "carrier", a.i(4) != 0 ? a.s(5) : "" } })); }))
        F(CMSSetCarrierLocationInfo, const auto p = x.portOf(a.s(0)); const std::string id = a.s(1); x.quietly({ "OnCMS", "OnSTS" }, [&] { if (p.first == 0) x.newPlace(a.s(0), true); const std::string loc = x.placeOf(a.s(0)); const Json old = x.carrierAt(loc); if (old && text(old, "carrier") != id) x.g300("forget", Json::object({ { "kind", "carrier" }, { "name", text(old, "carrier") } })); if (!id.empty()) x.g300("restore", Json::object({ { "kind", "carrier" }, { "carrier", id }, { "location", loc } })); }))
        F(CMSSetCarrierInfo, x.quietly({ "OnCMS", "OnSTS" }, [&] { x.g300("restore", Json::object({ { "kind", "carrier" }, { "carrier", a.s(0) }, { "location", x.placeOf(a.s(1)) }, { "idStatus", a.i(2) }, { "slotMapStatus", a.i(3) }, { "access", a.i(4) }, { "slotMap", a.s(5) }, { "lots", a.ss(7) }, { "substrates", a.ss(8) }, { "usage", a.s(9) } })); }))
        F(CMSDelCarrierInfo, if (a.s(0).empty()) throw Refusal(BadArgument, "캐리어 번호가 비어 있음"); x.g300("forget", Json::object({ { "kind", "carrier" }, { "name", a.s(0) } }))) F(CMSDelAllCarrierInfo, x.g300("forget", Json::object({ { "kind", "carrier" } }))) F(CMSGetAllCarrierInfo, x.open("carriers", r))
        F(CMSSetPresenceSensor, const auto p = x.needPort(a.s(0)); if (p.second.transfer >= 2) x.g300("carrierComing", Json::object({ { "port", p.first } }))) // 켜지면 놓는 중, 꺼지면 가져가는 중. 어느 쪽이든 로드포트를 막는다
        F(CMSSetPIOSignalState, const auto p = x.needPort(a.s(0)); if (p.second.automatic && a.i(1) == 7 && p.second.transfer == (a.i(2) != 0 ? 2 : 3)) x.g300("carrierComing", Json::object({ { "port", p.first } })))
        F(CMSSetCarrierOnOff, const auto p = x.needPort(a.s(0)); if (a.i(1) != 0) { x.toPort("carrierPlaced", a.s(0)); return; } { std::lock_guard<std::mutex> l(x.m); if (!p.second.carrier.empty() && x.inbound.count(p.second.carrier)) return; } Json now; for (const auto& k : list(x.g300("gem300"), "ports")) if (num(k, "port") == p.first) now = k; if (num(now, "present")) x.g300("carrierRemoved", Json::object({ { "port", p.first }, { "ready", false } }))) // 보관 칸으로 옮기는 중이거나 이미 비어 있으면 할 일이 없다
        F(CMSSetReadyToLoad, if (x.needPort(a.s(0)).second.transfer != 2) x.toPort("readyToLoad", a.s(0))) F(CMSSetReadyToUnload, if (x.needPort(a.s(0)).second.transfer != 3) x.toPort("readyToUnload", a.s(0)))
        F(CMSSetCarrierMovement, const std::string loc = x.placeOf(a.s(0)); if (x.portOf(loc).first == 0) x.newPlace(loc, true); { std::lock_guard<std::mutex> l(x.m); x.inbound.erase(a.s(1)); } x.g300("carrierMoved", Json::object({ { "carrier", a.s(1) }, { "location", loc }, { "ready", false } })))
        F(CMSSetCarrierAccessing, const std::string id = x.carrierIn(a.s(0), a.s(2)); const Json c = x.find("carriers", "carrier", id); if (!c) throw Refusal(BadState, "없는 캐리어: " + id); if (num(c, "access") != a.i(1)) x.g300("carrierAccess", Json::object({ { "carrier", text(c, "carrier") }, { "state", a.i(1) } })))
        F(CMSSetCarrierID, x.g300("carrierId", Json::object({ { "port", x.needPort(a.s(0)).first }, { "carrier", a.i(2) == 0 ? a.s(1) : "" } })))
        F(CMSSetSlotMap, Json q = Json::object({ { "carrier", x.carrierIn(a.s(0), a.s(2)) } }); if (a.i(3) == 0) q.set("map", a.s(1)); x.g300("slotMap", q))
        F(CMSSetCarrierIDStatus, x.g300("carrierStatus", Json::object({ { "carrier", a.s(0) }, { "id", a.i(1) } }))) F(CMSSetSlotMapStatus, x.g300("carrierStatus", Json::object({ { "carrier", a.s(0) }, { "slotMap", a.i(1) } })))
        F(CMSSetSubstrateCount, x.g300("carrierUsage", Json::object({ { "carrier", a.s(0) }, { "count", a.i(1) } }))) F(CMSSetUsage, x.g300("carrierUsage", Json::object({ { "carrier", a.s(0) }, { "usage", a.s(1) } })))
        F(CMSSetCarrierOutStart, x.g300("carrierOutStart", Json::object({ { "port", x.needPort(a.s(0)).first }, { "carrier", a.s(1) } }))) F(CMSSetBufferCapacityChanged, x.on())
        const Function arrived = [](XGem& x, const In& a, Json&) { x.g300("materialArrived", Json::object({ { "material", a.s(0) } })); }; t["CMSSetMaterialArrived"] = t["STSSetMaterialArrived"] = arrived;
        F(CMSReqBind, x.request("CMSReqBind", false, [&] { Json q = Json::object(); if (!a.s(2).empty()) q.set("slotMap", a.s(2)); { const std::string loc = x.needPort(a.s(0)).second.loc; std::lock_guard<std::mutex> l(x.m); x.bound[a.s(1)] = loc; } x.carrierDo("Bind", a.s(0), a.s(1), q); }, [&](int c) { x.push("OnCMSRspBind", { a.s(0), a.s(1), c }); }))
        F(CMSReqCancelBind, x.request("CMSReqCancelBind", false, [&] { x.carrierDo("CancelBind", a.s(0), a.s(1)); }, [&](int c) { x.push("OnCMSRspCancelBind", { a.s(0), a.s(1), c }); }))
        F(CMSReqProceedCarrier, x.request("CMSReqProceedCarrier", true, [&] { Json q = Json::object(); if (!a.s(2).empty()) q.set("slotMap", a.s(2)); if (a.i(3) > 0) q.set("lots", a.ss(4)).set("substrates", a.ss(5)); if (!a.s(6).empty()) q.set("usage", a.s(6)); x.carrierDo("ProceedWithCarrier", a.s(0), a.s(1), q); }, [&](int c) { x.push("OnCMSRspProceedCarrier", { a.s(0), a.s(1), a.i(3), a.ss(4), a.ss(5), a.s(6), c }); }))
        F(CMSReqCancelCarrier, x.request("CMSReqCancelCarrier", true, [&] { x.carrierDo("CancelCarrier", a.s(0), a.s(1)); }, [&](int c) { x.push("OnCMSRspCancelCarrier", { a.s(0), a.s(1), c }); }))
        F(CMSReqCarrierIn, x.request("CMSReqCarrierIn", true, [&] { const auto k = x.needPort(a.s(0)); x.carrierDo("CarrierIn", a.s(0), a.s(1)); if (k.second.transfer >= 2) x.g300("carrierComing", Json::object({ { "port", k.first } })); }, [&](int c) { x.push("OnCMSRspCarrierIn", { a.s(0), a.s(1), c }); }))
        F(CMSReqCarrierReCreate, x.request("CMSReqCarrierReCreate", true, [&] { x.carrierDo("CarrierReCreate", a.s(0), a.s(1)); }, [&](int c) { x.push("OnCMSRspCarrierReCreate", { a.s(0), a.s(1), c }); }))
        F(CMSReqChangeServiceStatus, x.request("CMSReqChangeServiceStatus", true, [&] { const auto k = x.needPort(a.s(0)); const int64 to = a.i(1); if (to < 0 || to > 3) throw Refusal(BadArgument, "0~3이 아님"); x.g300("portService", Json::object({ { "port", k.first }, { "on", to != 0 } })); const int now = x.needPort(a.s(0)).second.transfer; if (to == 0 || now == to) return; if (to == 1) x.g300("carrierComing", Json::object({ { "port", k.first } })); else { if (now != 1) x.g300("carrierComing", Json::object({ { "port", k.first } })); x.toPort(to == 2 ? "readyToLoad" : "readyToUnload", a.s(0)); } }, [&](int c) { x.push("OnCMSRspChangeServiceStatus", { a.s(0), a.i(1), c }); }))
        F(CMSReqChangeAccess, x.request("CMSReqChangeAccess", false, [&] { const auto k = x.needPort(a.s(1)); if (k.second.transfer == 0) throw Refusal(BadState, "쓰지 않는 로드포트입니다"); x.g300("portAccess", Json::object({ { "port", k.first }, { "auto", a.i(0) != 0 } })); }, [&](int c) { x.push("OnCMSRspChangeAccess", { a.i(0), a.s(1), c }); }))
        const auto rsp = [&t](const char* n, std::size_t result, std::size_t codes, int good) { t[n] = [=](XGem& x, const In& a, Json&) { const int c = (int)a.i(result); x.answer(x.on(), a.i(0), good == 1 ? c == 1 ? 0 : 1 : c, codes ? a.errors(codes, codes + 1) : std::vector<Json>()); }; }; // result: 결과가 몇 번째 인자인지, codes: 이유의 번호가 몇 번째 인자인지, good: 받아들임을 뜻하는 값
        rsp("CMSRspCancelCarrier", 3, 5, 0); rsp("CMSRspCancelCarrierAtPort", 2, 4, 0); rsp("CMSRspCancelCarrierOut", 2, 4, 0); rsp("CMSRspCarrierIn", 3, 5, 0); rsp("CMSRspCarrierOut", 3, 5, 0); rsp("CMSRspCarrierRelease", 3, 5, 0); rsp("CMSRspChangeServiceStatus", 3, 5, 0); rsp("CMSRspCarrierTagWriteData", 3, 5, 0);
        F(CMSRspCarrierTagReadData, x.answer(x.on(), a.i(0), (int)a.i(4), a.errors(6, 7), coded(a.s(3)))) F(CMSRspChangeAccess, auto e = a.errors(5, 6); const Names loc = a.ss(4); for (std::size_t i = 0; i < e.size(); i++) e[i].set("port", x.portOf(loc.at(i)).first); x.answer(x.on(), a.i(0), (int)a.i(2), e))
        F(GetCarrierID, r.add(text(x.row(a), "carrier"))) F(GetCarrierLocID, r.add(text(x.row(a), "location"))) F(GetCarrierIDStatus, r.add(num(x.row(a), "idStatus"))) F(GetCarrierSlotMapStatus, r.add(num(x.row(a), "slotMapStatus"))) F(GetCarrierAccessingStatus, r.add(num(x.row(a), "access"))) F(GetCarrierSlotMap, r.add(digits(list(x.row(a), "slotMap")))) F(GetCarrierUsage, r.add(text(x.row(a), "usage")))
        F(GetCarrierContentsMapCount, const Json k = x.row(a); r.add((int)std::max(list(k, "lots").size(), list(k, "substrates").size()))) F(GetCarrierContentsMap, const Json k = x.row(a); upTo(r, texts(k, "lots"), a.i(2)); upTo(r, texts(k, "substrates"), a.i(2)))
        const Function release = [](XGem& x, const In& a, Json&) { x.release(a.i(0)); }; t["GetCarrierClose"] = t["GetPRJobClose"] = t["GetCtrlJobClose"] = t["GetSubstrateClose"] = release;
        // ---- 프로세스 잡 ----
        F(PJReqCreate, x.request("PJReqCreate", true, [&] { x.g300("pjCreate", jobOf(a)); }, [&](int c) { x.push("OnPJRspCreate", { a.s(0), c }); }))
        F(PJReqCommand, static const char* const names[] = { "START", "PAUSE", "RESUME", "STOP", "ABORT", "CANCEL" }; const int64 c = a.i(0); if (c < 1 || c > 6) throw Refusal(BadArgument, "1~6이 아님"); x.request("PJReqCommand", true, [&] { x.pj("pjCommand", a.s(1), "command", names[c - 1]); }, [&](int k) { x.push("OnPJRspCommand", { a.s(1), c, k }); }))
        F(PJReqGetJob, const Json j = x.find("processJobs", "job", a.s(0)); if (!j) throw Refusal(BadState, "없는 프로세스 잡: " + a.s(0)); std::vector<Json> v; { std::lock_guard<std::mutex> l(x.m); v = x.pjArgs(j); } x.push("OnPJRspGetJob", v)) F(PJReqGetAllJobID, Names v; for (const auto& k : list(x.g300("gem300"), "processJobs")) v.push_back(text(k, "job")); x.push("OnPJRspGetAllJobID", { (int)v.size(), v }))
        F(PJSettingUpStart, { std::lock_guard<std::mutex> l(x.m); x.revived.erase(a.s(0)); } x.setJob(a.s(0), 1)) F(PJSettingUpCompt, x.pj("pjState", a.s(0), "state", "setupDone")) F(PJSetState, x.setJob(a.s(0), (int)a.i(1))) F(PJSetJobInfo, const Json j = jobOf(a); x.g300("restore", restoring(j, 0)); std::lock_guard<std::mutex> l(x.m); x.revived[a.s(0)] = j)
        F(PJDelJobInfo, if (a.s(0).empty()) throw Refusal(BadArgument, "잡 번호가 비어 있음"); x.quietly({ "OnPJStateChanged", "OnCJStateChanged" }, [&] { x.g300("forget", Json::object({ { "kind", "pj" }, { "name", a.s(0) } })); })) F(PJDelAllJobInfo, x.quietly({ "OnPJStateChanged", "OnCJStateChanged" }, [&] { x.g300("forget", Json::object({ { "kind", "pj" } })); })) F(PJGetAllJobInfo, x.open("processJobs", r))
        rsp("PJRspVerify", 3, 5, 0); rsp("PJRspSetRcpVariable", 2, 4, 1); rsp("PJRspSetStartMethod", 3, 5, 1); rsp("PJRspSetMtrlOrder", 1, 0, 1);
        F(PJRspCommand, { std::lock_guard<std::mutex> l(x.m); if (x.starts.erase(a.i(0))) return; } x.answer(x.on(), a.i(0), a.i(3) == 1 ? 0 : 1, a.errors(5, 6)))
        F(GetPRJobID, r.add(text(x.row(a), "job"))) F(GetPRJobState, r.add(num(x.row(a), "state"))) F(GetPRJobAutoStart, r.add(num(x.row(a), "auto"))) F(GetPRJobMtrlOrder, r.add(num(x.row(a), "order"))) F(GetPRJobMtrlFormat, r.add(num(x.row(a), "format"))) F(GetPRJobCarrierCount, r.add((int)list(x.row(a), "materials").size())) F(GetPRJobRcpID, r.add(text(x.row(a), "recipe"))) F(GetPRJobRcpParamCount, r.add((int)list(x.row(a), "params").size()))
        F(GetPRJobCarrier, const Json k = x.row(a); std::lock_guard<std::mutex> l(x.m); const Job p = x.partsOf(k); upTo(r, p.materials, a.i(2)); upTo(r, p.slots, a.i(2))) F(GetPRJobRcpParam, const Json k = x.row(a); std::lock_guard<std::mutex> l(x.m); const Job p = x.partsOf(k); upTo(r, p.names, a.i(2)); upTo(r, p.values, a.i(2)))
        // ---- 컨트롤 잡 ----
        F(CJReqCreate, x.request("CJReqCreate", true, [&] { x.g300("cjCreate", Json::object({ { "job", a.s(0) }, { "auto", a.i(1) != 0 }, { "jobs", a.ss(3) } })); }, [&](int c) { x.push("OnCJRspCreate", { a.s(0), c }); }))
        F(CJReqCommand, static const char* const names[] = { "start", "pause", "resume", "cancel", "deselect", "stop", "abort", "hoq" }; const int64 c = a.i(1); if (c < 1 || c > 8) throw Refusal(BadArgument, "1~8이 아님"); const std::string v = upper(a.s(3)); x.request("CJReqCommand", true, [&] { x.g300("cjCommand", Json::object({ { "job", a.s(0) }, { "command", names[c - 1] }, { "removeJobs", v == "1" || gem::starts(v, "REMOVE") } })); }, [&](int k) { x.push("OnCJRspCommand", { a.s(0), c, k }); }))
        F(CJReqSelect, x.request("CJReqSelect", true, [&] { x.pj("cjCommand", a.s(0), "command", "select"); }, [&](int c) { x.push("OnCJRspSelect", { a.s(0), c }); })) F(CJReqHOQJob, x.request("CJReqHOQJob", true, [&] { x.pj("cjCommand", a.s(0), "command", "hoq"); }, [&](int c) { x.push("OnCJRspHOQJob", { a.s(0), c }); }))
        F(CJGetHOQJob, std::string id; for (const auto& k : list(x.g300("gem300"), "controlJobs")) if (id.empty() && num(k, "state") == 0) id = text(k, "job"); x.push("OnCJGetHOQJob", { id })) F(CJReqGetAllJobID, Names v; for (const auto& k : list(x.g300("gem300"), "controlJobs")) v.push_back(text(k, "job")); x.push("OnCJRspGetAllJobID", { (int)v.size(), v }))
        F(CJReqGetJob, const Json j = x.find("controlJobs", "job", a.s(0)); const Names v = texts(j ? j : Json::object(), "jobs"); x.push("OnCJRspGetJob", { a.s(0), j ? num(j, "auto") : 0, (int)v.size(), v, j ? 0 : BadState })) F(CJSetJobInfo, x.g300("restore", Json::object({ { "kind", "cj" }, { "job", a.s(0) }, { "state", a.i(1) }, { "auto", a.i(2) != 0 }, { "jobs", a.ss(4) } })))
        F(CJDelJobInfo, if (a.s(0).empty()) throw Refusal(BadArgument, "잡 번호가 비어 있음"); x.quietly({ "OnCJStateChanged" }, [&] { x.g300("forget", Json::object({ { "kind", "cj" }, { "name", a.s(0) } })); })) F(CJDelAllJobInfo, x.quietly({ "OnCJStateChanged" }, [&] { x.g300("forget", Json::object({ { "kind", "cj" } })); })) F(CJGetAllJobInfo, x.open("controlJobs", r)) rsp("CJRspVerify", 2, 4, 0); rsp("CJRspCommand", 2, 4, 1);
        F(GetCtrlJobID, r.add(text(x.row(a), "job"))) F(GetCtrlJobState, r.add(num(x.row(a), "state"))) F(GetCtrlJobStartMethod, r.add(num(x.row(a), "auto"))) F(GetCtrlJobPRJobCount, r.add((int)list(x.row(a), "jobs").size())) F(GetCtrlJobPRJobIDs, upTo(r, texts(x.row(a), "jobs"), a.i(2)))
        // ---- 기판 ----
        const auto spotInfo = [](XGem& x, const std::string& loc, const std::string& id) { x.quietly({ "OnSTS" }, [&] { x.newPlace(loc, false); const Json old = x.pieceAt(loc); if (old && text(old, "substrate") != id) x.g300("forget", Json::object({ { "kind", "substrate" }, { "name", text(old, "substrate") } })); if (!id.empty()) x.g300("restore", Json::object({ { "kind", "substrate" }, { "substrate", id }, { "location", loc } })); }); };
        t["STSSetSubstLocationInfo"] = [spotInfo](XGem& x, const In& a, Json&) { spotInfo(x, a.s(0), a.s(1)); }; t["STSSetBatchLocationInfo"] = [spotInfo](XGem& x, const In& a, Json&) { x.on(); { std::lock_guard<std::mutex> l(x.m); x.batches.insert(a.s(0)); } spotInfo(x, a.s(0), a.s(1)); };
        F(STSSetSubstrateInfo, x.quietly({ "OnSTS" }, [&] { x.g300("restore", Json::object({ { "kind", "substrate" }, { "substrate", a.s(1) }, { "location", a.s(0) }, { "where", a.i(2) }, { "process", a.i(3) }, { "idStatus", a.i(4) } })); }))
        F(STSDelSubstrateInfo, if (a.s(0).empty()) throw Refusal(BadArgument, "기판 번호가 비어 있음"); x.g300("forget", Json::object({ { "kind", "substrate" }, { "name", a.s(0) } }))) F(STSDelAllSubstrateInfo, x.g300("forget", Json::object({ { "kind", "substrate" } }))) F(STSGetAllSubstrateInfo, x.open("substrates", r))
        F(STSSetTransport, x.moveTo(a.s(0), a.s(1), a.i(2))) F(STSSetBatchTransport, x.on(); const Names loc = a.ss(1); const Names id = a.ss(2); std::vector<std::size_t> left; if (id.size() != loc.size()) throw Refusal(BadArgument, "자리와 기판의 개수가 다릅니다"); for (std::size_t i = 0; i < loc.size(); i++) left.push_back(i); while (!left.empty()) { std::size_t k = 0; for (std::size_t i = 0; i < left.size(); i++) { const Json at = x.pieceAt(loc[left[i]]); if (!at || text(at, "substrate") == id[left[i]]) { k = i; break; } } x.moveTo(loc[left[k]], id[left[k]], a.i(3)); left.erase(left.begin() + k); }) /* 빈 자리로 가는 것부터 옮긴다 */ F(STSSetProcessing, x.g300("substProcess", Json::object({ { "substrate", a.s(1) }, { "state", a.i(2) } }))) F(STSSetBatchProcessing, x.on(); for (const auto& id : a.ss(2)) x.g300("substProcess", Json::object({ { "substrate", id }, { "state", a.i(3) } })))
        F(STSSetSubstrateID, x.g300("substId", Json::object({ { "substrate", a.s(1) }, { "read", a.i(3) == 0 ? a.s(2) : "" } })))
        F(STSReqCreateSubstrate, x.request("STSReqCreateSubstrate", true, [&] { const Json old = x.pieceAt(a.s(0)); if (old && text(old, "substrate") == a.s(1)) return; x.newPlace(a.s(0), false); x.g300("substCreate", Json::object({ { "substrate", a.s(1) }, { "location", a.s(0) } })); }, [&](int c) { x.push("OnSTSRspCreateSubstrate", { a.s(0), a.s(1), c }); })) F(STSReqDeleteSubstrate, x.request("STSReqDeleteSubstrate", true, [&] { x.g300("substRemove", Json::object({ { "substrate", a.s(1) } })); }, [&](int c) { x.push("OnSTSRspDeleteSubstrate", { a.s(0), a.s(1), c }); }))
        F(STSReqProceedSubstrate, x.g300("substConfirm", Json::object({ { "substrate", a.s(1) }, { "ok", true } }))) F(STSReqCancelSubstrate, x.request("STSReqCancelSubstrate", true, [&] { x.g300("substConfirm", Json::object({ { "substrate", a.s(1) }, { "ok", false } })); }, [&](int c) { x.push("OnSTSRspCancelSubstrate", { a.s(0), a.s(1), c }); }))
        rsp("STSRspCreateSubstrate", 3, 5, 0); rsp("STSRspCancelSubstrate", 3, 5, 0); rsp("STSRspUpdateSubstrate", 3, 5, 0); rsp("STSRspDeleteSubstrate", 3, 0, 0);
        F(GetSubstrateID, r.add(text(x.row(a), "substrate"))) F(GetSubstrateState, const Json k = x.row(a); r.add(num(k, "where")); r.add(num(k, "process")); r.add(num(k, "idStatus"))) F(GetSubstrateLocID, r.add(text(x.row(a), "location")))
        return p;
    }();
    return *made;
}
#undef F

// 이 표도 일부러 지우지 않는다(dll.cpp의 table 참고)
struct All { std::mutex m; std::map<std::intptr_t, std::shared_ptr<XGem> > all; std::intptr_t last = 0; }; All& all() { static All* a = new All(); return *a; }
std::shared_ptr<XGem> at(void* h) { All& a = all(); std::lock_guard<std::mutex> l(a.m); const auto i = a.all.find((std::intptr_t)h); return i == a.all.end() ? nullptr : i->second; }

} // namespace

extern "C" {

void* __cdecl xgem_create(Callback cb, void* user)
{
    try { if (!cb) return 0; All& a = all(); std::lock_guard<std::mutex> l(a.m); const auto x = std::make_shared<XGem>(cb, user, ++a.last); x->run(); a.all[a.last] = x; return (void*)a.last; } catch (const std::exception&) { return 0; }
}
char* __cdecl xgem_call(void* h, const char* function, const char* args)
{
    try { const auto x = at(h); const std::string s = (x ? x->call(function ? function : "", args ? args : "") : Json::object({ { "ret", NotOpen }, { "out", Json::array() } })).dump(); char* p = (char*)std::malloc(s.size() + 1); if (p) std::memcpy(p, s.c_str(), s.size() + 1); return p; } catch (const std::exception&) { return 0; }
}
void __cdecl xgem_destroy(void* h)
{
    std::shared_ptr<XGem> x; { All& a = all(); std::lock_guard<std::mutex> l(a.m); const auto i = a.all.find((std::intptr_t)h); if (i == a.all.end()) return; x = i->second; a.all.erase(i); } if (!x->end()) stay(); // 콜백이 아직 돌고 있으면 그 스레드가 끝날 때 지워진다
}

} // extern "C"
