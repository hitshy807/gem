// GEM 나머지 기능: 한계값 감시(S2F45/47), 긴 메시지 사전 문의(S6F5), 항목형 레시피(S7F23/25/27), 장비 쪽 상수 변경
#include "gem.hpp"

#include <cmath>

namespace gem {

// ---------------- 한계값 감시 ----------------
// 값이 위 한계 이상이면 "위", 아래 한계 이하면 "아래", 그 사이에서는 직전 상태를 유지한다. 위나 아래로 바뀔 때만 보고한다(처음부터 사이에 있다가 넘는 것도 보고).
static const int MaxLimits = 7;
static int limitValue(const Item& i, double& d) // 0이면 정상, 아니면 거절 이유
{
    d = 0; if (i.type() == Fmt::A) return parseReal(i.text(), d) ? 0 : 6; if (i.isList() || i.type() == Fmt::BL || i.type() == Fmt::B || isText(i.type()) || i.count() != 1) return 5; d = i.real(); return 0;
}
Item Equipment::setLimits(const Item& b)
{
    const Item& req = b.needList(2)[1].needList(); std::vector<Item> bad; std::map<int64, std::map<int, std::pair<double, double> > > next; std::set<int64> seen; Lock l(sync);
    for (const auto& x : req.items())
    {
        x.needList(2); const int64 vid = x[0].integer(); auto v = vars.find(vid); const int why = v == vars.end() ? 1 : v->second->limitEvent == 0 ? 2 : !seen.insert(vid).second ? 3 : 0; const Item& set = x[1].needList();
        if (why != 0) { bad.push_back(Item::L(idItem(vid), Item::B(why), Item::L())); continue; } std::map<int, std::pair<double, double> > lim; auto cur = saved.limits.find(vid); if (cur != saved.limits.end() && set.count() > 0) lim = cur->second; std::set<int64> ids; const VarDef& d = *v->second;
        for (const auto& y : set.items())
        {
            y.needList(2); const int64 lid = y[0].integer(); const Item& r = y[1].needList(); double up = 0, lo = 0; int no = lid < 1 || lid > MaxLimits ? 1 : !ids.insert(lid).second ? 7 : 0;
            if (no == 0 && r.count() > 0) { r.needList(2); no = limitValue(r[0], up); if (no == 0) no = limitValue(r[1], lo); if (no == 0) no = d.limitMax && up > d.limitMax.real() ? 2 : d.limitMin && lo < d.limitMin.real() ? 3 : up < lo ? 4 : 0; }
            if (no != 0) { bad.push_back(Item::L(idItem(vid), Item::B(4), Item::L(y[0], Item::B(no)))); break; } if (r.count() == 0) lim.erase((int)lid); else lim[(int)lid] = std::make_pair(up, lo);
        }
        next[vid] = lim;
    }
    if (!bad.empty()) return Item::L(Item::B(1), Item::List(bad)); // 하나라도 틀리면 전체를 적용하지 않는다
    if (req.count() == 0) saved.limits.clear(); for (const auto& kv : next) if (kv.second.empty()) saved.limits.erase(kv.first); else saved.limits[kv.first] = kv.second; save(); zones.clear(); startZones(); return Item::L(Item::B(0), Item::L());
}
void Equipment::startZones() { for (const auto& k : saved.limits) if (vars.count(k.first)) checkLimits(k.first, getValue(k.first)); } // 정한 순간의 위치는 보고하지 않고 기억만 한다
void Equipment::checkLimits(int64 id, const Item& now)
{
    auto k = saved.limits.find(id); double x; auto def = vars.find(id); if (k == saved.limits.end() || def == vars.end() || limitValue(now, x) != 0) return; const auto lim = k->second;
    for (const auto& q : lim)
    {
        const auto key = std::make_pair(id, q.first); auto was = zones.find(key); const bool known = was != zones.end(); const int old = known ? was->second : 0, z = x >= q.second.first ? 1 : x <= q.second.second ? 2 : old; zones[key] = z; if (!known || z == old || def->second->limitEvent == 0) continue;
        Values d; for (const auto& v : cfg->variables) if (v.builtin == "limitVariable") d.push_back({ v.id, Val(id) }); else if (v.builtin == "eventLimit") d.push_back({ v.id, Val(q.first) }); else if (v.builtin == "transitionType") d.push_back({ v.id, Val(z == 1 ? 0 : 1) }); sendEvent(def->second->limitEvent, d); // 0 = 아래에서 위로
    }
}
Item Equipment::limitList(const Item& b)
{
    std::vector<int64> ids; if (!b || b.count() == 0) { for (const auto& v : vars) if (v.second->limitEvent != 0) ids.push_back(v.first); } else for (const auto& x : b.needList().items()) ids.push_back(x.integer()); Lock l(sync); std::vector<Item> r;
    for (int64 i : ids)
    {
        auto v = vars.find(i); if (v == vars.end() || v->second->limitEvent == 0) { r.push_back(Item::L(idItem(i), Item::L())); continue; } const VarDef& d = *v->second; auto mk = [&d](const Json& o) { return o ? Item::make(d.fmt, o) : Item::A(""); }; auto num = [&d](double x) { return Item::make(d.fmt == Fmt::F4 || d.fmt == Fmt::F8 || x == std::floor(x) ? d.fmt : Fmt::F8, Json(x)); };
        std::vector<Item> lim; auto k = saved.limits.find(i); if (k != saved.limits.end()) for (const auto& q : k->second) lim.push_back(Item::L(Item::B(q.first), num(q.second.first), num(q.second.second))); r.push_back(Item::L(idItem(i), Item::L(Item::A(d.unit), mk(d.limitMin), mk(d.limitMax), Item::List(lim))));
    }
    return Item::List(r);
}

// ---------------- 긴 메시지 사전 문의 ----------------
// SECS-I에서 두 블록 이상인 보고는 S6F5로 먼저 물어보고 보낸다. HSMS에서는 묻지 않는다.
bool Equipment::granted(int s, int f, const Item& body)
{
    if (cfg->transport != "secs1" || !cfg->multiBlockInquire || s != 6 || (f != 1 && f != 11)) return true; const std::size_t n = Item::encode(body).size(); if (n <= 244) return true;
    for (int i = 0; i < 3; i++) { Item id; if (f == 11) id = body[0]; else { Lock l(sync); id = Item::U4(nextId()); } const int64 g = link->request(6, 5, Item::L(id, Item::U4((int64)n))).body.integer(); if (g == 0) return true; if (g != 1) break; stopped.wait(1000); } log.write("서버가 긴 메시지를 받지 않겠다고 함(S6F6)"); return false;
}

// ---------------- 항목형 레시피 ----------------
// 명령 코드와 인자의 목록으로 된 레시피. SECS 바이트 그대로 .fpp 파일에 둔다.
int Equipment::saveFormatted(const Item& b)
{
    b.needList(4); if (b[0].isList() || b[1].isList() || b[2].isList()) throw FormatError("PPID, MDLN, SOFTREV 자리에 목록이 있음"); for (const auto& c : b[3].needList().items()) { c.needList(2)[1].needList(); if (c[0].isList()) throw FormatError("명령 코드 자리에 목록이 있음"); }
    const std::string f = formattedPath(b[0].text()); if (f.empty()) return 4; const std::string raw = Item::encode(b); if ((int64)raw.size() > cfg->recipeMaxBytes) return 2; writeFile(f, raw); return 0;
}
static Json plain(const Item& p) { if (p.isList()) return p.toJson(); if (isText(p.type())) return p.text(); if (p.count() == 1) return p.value(0); Json a = Json::array(); for (int i = 0; i < p.count(); i++) a.add(p.value(i)); return a; }
/// 받은 항목형 레시피를 검사하고 결과를 S7F27로 보낸다. 내용 검사는 장비 프로그램이 한다.
void Equipment::verifyFormatted(const Item& b)
{
    const std::string pp = b[0].text(), rev = b[2].text(); std::vector<Item> bad; if (b[1].text() != cfg->model) bad.push_back(Item::L(Item::U1(1), Item::U4(0), Item::A("MDLN IS INCONSISTENT"))); if (!rev.empty() && rev != cfg->softwareRevision) bad.push_back(Item::L(Item::U1(2), Item::U4(0), Item::A("SOFTREV IS INCONSISTENT")));
    auto report = [this, pp](const std::vector<Item>& e) { const Item body = Item::L(Item::A(pp), Item::List(e)); if (!reports.run([this, body] { try { request(7, 27, body); } catch (const std::exception& x) { log.write(std::string("S7F27 전송 실패: ") + x.what()); } })) log.write("S7F27 버림: 기다리는 것이 너무 많음"); }; if (!bad.empty()) { report(bad); return; }
    Json cmds = Json::array(); for (const auto& c : b[3].items()) { Json p = Json::array(); for (const auto& x : c[1].items()) p.add(plain(x)); cmds.add(Json::object({ { "code", c[0].text() }, { "params", p } })); }
    askProgram("recipeVerify", Json::object({ { "ppid", pp }, { "path", formattedPath(pp) }, { "commands", cmds } }), [report](int code, HostRequest& q)
    {
        std::vector<Item> e; if (code == 0) { report(e); return; } auto num = [](const Json& j, const char* k, int64 def) { const Json* x = j.find(k); return x ? x->integer() : def; };
        for (const auto& x : q.errors) if (x.isObject()) e.push_back(Item::L(Item::U1(num(x, "code", 5)), Item::U4(num(x, "seq", 0)), Item::A(ascii(x.find("text") ? x.find("text")->text() : "")))); if (q.errors.empty()) e.push_back(Item::L(Item::U1(5), Item::U4(0), Item::A(q.text.empty() ? "NOT VERIFIED BY EQUIPMENT PROGRAM" : ascii(q.text)))); report(e);
    });
}
std::string Equipment::ascii(const std::string& s) { std::string r; for (wchar_t c : wide(s)) { if (r.size() == 80) break; r.push_back(c < 32 || c > 126 ? '?' : (char)c); } return r; }
Item Equipment::loadFormatted(const std::string& pp) { const std::string f = formattedPath(pp); return !f.empty() && exists(f) ? Item::decode(readFile(f)) : Item::L(); }
static Item guess(const Json& o) // 형식을 적지 않은 값
{
    if (o.isBool()) return Item::Bool(o.truth()); if (o.isNull()) return Item::A(""); if (!o.isNumber()) return Item::fromJson(o); int64 v; if (!parseInt(o.text(), v)) return Item::make(Fmt::F8, o); return Item::make(v >= 0 && v <= 4294967295LL ? Fmt::U4 : v < 0 && v >= INT32_MIN ? Fmt::I4 : Fmt::I8, o);
}
/// 장비에서 만들거나 고친 항목형 레시피를 저장한다. commands: [{code, params:[..]}]. 숫자 형식을 정하려면 {"t":"U2","v":[1]} 로 준다.
void Equipment::saveFormattedLocal(const std::string& pp, const Json& commands)
{
    const std::string f = formattedPath(pp); if (f.empty()) throw Error("쓸 수 없는 레시피 이름: " + pp); const bool had = exists(f); std::vector<Item> c;
    for (const auto& x : commands.items()) { const Json* code = x.find("code"); if (!code) throw Error("'code' 값이 필요합니다"); std::vector<Item> p; if (const Json* a = x.find("params")) for (const auto& y : a->items()) p.push_back(guess(y)); c.push_back(Item::L(guess(*code), Item::List(p))); }
    writeFile(f, Item::encode(Item::L(Item::A(pp), Item::A(cfg->model), Item::A(cfg->softwareRevision), Item::List(c)))); recipeChanged(pp, had ? 2 : 1);
}
/// 장비에서 레시피를 만들거나(1) 고치거나(2) 지웠을 때(3) 서버에 알린다. builtin이 recipeChanged인 이벤트가 있어야 나간다. wide: 유니코드(W) 변수에 넣을 이름. 비워 두면 pp
void Equipment::recipeChanged(const std::string& pp, int status, const std::string& wide) { Values d; for (const auto& v : cfg->variables) if (v.builtin == "recipeName") d.push_back({ v.id, Val(v.fmt == Fmt::W && !wide.empty() ? wide : pp) }); else if (v.builtin == "recipeChange") d.push_back({ v.id, Val(status) }); for (const auto& e : cfg->events) if (e.builtin == "recipeChanged") sendEvent(e.id, d); }
int Equipment::uploadFormatted(const std::string& pp)
{
    const Item b = loadFormatted(pp); if (!b || b.count() == 0) throw Error("항목형 레시피 없음: " + pp); const int g = (int)request(7, 1, Item::L(Item::A(pp), Item::U4((int64)Item::encode(b).size()))).body.integer(); if (g != 0 && g != 1) return g; return (int)request(7, 23, b).body.integer();
}
/// 장비가 서버에 레시피를 달라고 한다(S7F5 또는 S7F25). 서버에 없으면 false.
bool Equipment::requestRecipe(const std::string& pp, bool formatted)
{
    if (recipePath(pp).empty()) throw Error("쓸 수 없는 레시피 이름: " + pp); const Item r = request(7, formatted ? 25 : 5, Item::A(pp)).body; if (!r || r.count() == 0) return false;
    if (r[0].text() != pp) throw Error("서버가 다른 레시피를 보냄: " + r[0].text()); const int a = formatted ? saveFormatted(r) : saveRecipe(r); if (a != 0) throw Error("저장 실패(코드 " + str(a) + ")"); if (formatted) verifyFormatted(r); return true;
}

// ---------------- 장비 쪽에서 바꾼 상수 ----------------
void Equipment::changeConstant(int64 id, const Json& v, bool dry)
{
    auto e = ecs.find(id); if (e == ecs.end()) throw Error("상수 " + str(id) + " 없음"); std::map<int64, Item> set; if (readConstants(Item::L(Item::L(idItem(id), Item::make(e->second->fmt, v))), set) != 0) throw Error("허용 범위를 벗어난 값"); if (dry) return; applyConstants(set);
    Values d; for (const auto& x : cfg->variables) if (x.builtin == "changedConstant") d.push_back({ x.id, Val(id) }); for (const auto& x : cfg->events) if (x.builtin == "constantChanged") sendEvent(x.id, d);
}

} // namespace gem
