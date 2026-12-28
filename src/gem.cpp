#include "gem.hpp"

namespace gem {

const char* nameOf(Control c) { switch (c) { case Control::EquipmentOffline: return "EquipmentOffline"; case Control::AttemptOnline: return "AttemptOnline"; case Control::HostOffline: return "HostOffline"; case Control::OnlineLocal: return "OnlineLocal"; case Control::OnlineRemote: return "OnlineRemote"; default: return "0"; } }
static bool isOnline(Control c) { return (int)c >= 4; }
static std::vector<int64> list(const std::set<int64>& s) { return std::vector<int64>(s.begin(), s.end()); }
static bool contains(const std::vector<std::string>& v, const std::string& s) { return std::find(v.begin(), v.end(), s) != v.end(); }

static HsmsSettings hsms(const Config& c) { HsmsSettings s; s.active = c.mode == "active"; s.ip = c.ip; s.port = c.port; s.deviceId = c.deviceId; s.checkDeviceId = c.checkDeviceId; s.t3 = c.t3 * 1000; s.t5 = c.t5 * 1000; s.t6 = c.t6 * 1000; s.t7 = c.t7 * 1000; s.t8 = c.t8 * 1000; s.linktest = c.linktest * 1000; return s; }

Equipment::Equipment(const std::shared_ptr<Config>& c, FileLog& l, Threads& t) : cfg(c), log(l), threads(t), stateFile(combine(c->dataDir, "state.json"))
{
    makeFolders(c->dataDir); makeFolders(c->recipeDir); auto say = [this](const std::string& s) { log.write(s); };
    for (const auto& v : c->variables) { vars[v.id] = &v; values[v.id] = Item::make(v.fmt, v.value ? v.value : isText(v.fmt) || v.fmt == Fmt::L ? Json() : Json(0)); }
    for (const auto& v : c->constants) { ecs[v.id] = &v; values[v.id] = Item::make(v.fmt, v.value); } for (const auto& v : c->events) evs[v.id] = &v; for (const auto& v : c->alarms) als[v.id] = &v;
    saved = SavedState::load(stateFile, say); for (const auto& kv : saved.constants) { auto e = ecs.find(kv.first); if (e != ecs.end()) try { Item i = Item::decode(kv.second); if (i && i.type() == e->second->fmt) values[kv.first] = i; } catch (const FormatError&) {} }
    // 설정에서 사라진 번호는 버린다
    for (auto i = saved.reports.begin(); i != saved.reports.end();) { const auto gone = std::find_if(i->second.begin(), i->second.end(), [this](int64 v) { return !hasVar(v); }); if (gone == i->second.end()) { ++i; continue; } log.write("설정에 없는 변수 " + str(*gone) + "이 든 보고 " + str(i->first) + "의 정의를 지움. 서버가 다시 정해야 함(S2F33)"); i = saved.reports.erase(i); }
    for (auto i = saved.links.begin(); i != saved.links.end();) if (!evs.count(i->first)) i = saved.links.erase(i); else { auto& r = i->second; r.erase(std::remove_if(r.begin(), r.end(), [this](int64 x) { return !saved.reports.count(x); }), r.end()); ++i; }
    for (int64 i : saved.events) if (evs.count(i)) evOn.insert(i); if (saved.alarmsInitialized) { for (int64 i : saved.alarms) if (als.count(i)) alOn.insert(i); } else for (const auto& a : c->alarms) if (a.enabled) alOn.insert(a.id);
    spool.reset(new Spool(combine(c->dataDir, "spool.dat"), c->spoolMax, c->spoolOverwrite, say)); spoolTotal = spool->count(); state = c->initialControl == "offline" ? Control::EquipmentOffline : Control::AttemptOnline;
    if (c->gem300.enabled) g300.reset(new Gem300(*this, *c)); startZones();
    if (c->transport == "secs1") { SecsISettings s; s.port = c->comPort; s.baud = c->baud; s.deviceId = c->deviceId; s.checkDeviceId = c->checkDeviceId; s.t1 = c->t1Ms; s.t2 = (int)(c->t2 * 1000); s.t3 = c->t3 * 1000; s.t4 = c->t4 * 1000; s.retry = c->retry; link = makeSecsI(s, threads); }
    else link = makeHsms(hsms(*c), threads);
    link->onLog = say; link->onState = [this](LinkState s, const std::string& why) { onLink(s, why); }; link->onPrimary = [this](const Message& m) { onPrimary(m); };
    link->onTraffic = [this](const char* d, const Message& m) { std::string s = std::string(d) + " " + m.name() + (m.wait ? " W" : "") + " sys=" + str(m.system); if (m.body) { s += "\r\n" + m.body.toSml(cfg->logMaxLines); s.resize(s.size() - 2); } log.write(s); };
}
Equipment::~Equipment() {}
void Equipment::start() { link->start(); threads.run([this] { commLoop(); }); threads.run([this] { sendLoop(); }); }
void Equipment::stop() { if (stopping.exchange(true)) return; stopped.set(); kickComm(); stopTraces(); link->stop(); outbox.close(); timers.close(); replies.close(); reports.close(); Lock l(sync); save(); }

// ---------------- 상태 ----------------
Control Equipment::control() { Lock l(sync); return state; }
bool Equipment::online() { return isOnline(control()); }
int Equipment::port() { return link->boundPort(); }
Json Equipment::status()
{
    Lock l(sync); return Json::object({ { "link", nameOf(link->state()) }, { "port", link->boundPort() }, { "network", network.load() }, { "communicating", communicating.load() }, { "control", nameOf(state) }, { "controlCode", (int)state }, { "spooled", spool->count() }, { "queued", (int)(outbox.size() + held.size()) }, { "dropped", dropped.load() }, { "eventsEnabled", list(evOn) }, { "alarmsSet", list(alarmSet) } });
}
void Equipment::notify(const std::string& what, const Json& d) { if (onNotify) try { onNotify(what, d); } catch (const std::exception& e) { log.write(std::string("알림 오류: ") + e.what()); } }
void Equipment::kickComm() { { std::lock_guard<std::mutex> l(kickLock); kick = true; } kicked.notify_all(); }
void Equipment::onLink(LinkState s, const std::string& why)
{
    if (s != LinkState::Selected) { communicating = false; commEpoch++; stopTraces(); } if (s == LinkState::Selected) kickComm(); notify("link", Json::object({ { "state", nameOf(s) }, { "reason", why } }));
}
void Equipment::commLoop()
{
    // 연결되면 장비가 먼저 S1F13을 보내 통신을 연다. 실패하면 commDelay 뒤 다시 한다.
    while (true)
    {
        { std::unique_lock<std::mutex> l(kickLock); kicked.wait_for(l, std::chrono::seconds(cfg->commDelay), [this] { return kick; }); kick = false; } if (stopping) return; if (link->state() != LinkState::Selected) continue;
        commPending = true; // communicating보다 먼저 켠다. 서버의 S1F13을 처리하는 쪽은 반대 순서로 본다
        if (!communicating)
        {
            settleDue = monotonicMs() + 2000;
            try { int epoch = commEpoch; Message r = link->request(1, 13, Item::L(Item::A(cfg->model), Item::A(cfg->softwareRevision))); if (r.body[0].integer() == 0) { if (epoch == commEpoch) setCommunicating(); } else log.write("서버가 통신 요청을 거절함(S1F14)"); }
            catch (const RequestError& e) { if (!communicating) { noReply(e); log.write(std::string("S1F13 실패: ") + e.what()); } }
            catch (const std::exception& e) { log.write(std::string("S1F14 형식 오류: ") + e.what()); }
        }
        commPending = false;
        try { if (communicating && control() == Control::AttemptOnline) tryOnline(); } catch (const std::exception& e) { log.write(std::string("온라인 전환 오류: ") + e.what()); }
    }
}
void Equipment::setCommunicating()
{
    settleDue = monotonicMs() + 2000; if (communicating.exchange(true)) return; log.write("통신 상태: COMMUNICATING"); notify("communicating", Json::object());
    if (!cfg->onlineCheck && control() == Control::AttemptOnline) enterOnline(); kickComm();
}
/// 서버는 S1F14를 받자마자 다음 메시지를 보낸다. 상태 전환이 끝나기 전에 온 것을 거절하지 않도록 잠깐 기다린다.
void Equipment::settle() { while (monotonicMs() < settleDue && ((!communicating && commPending) || (communicating && control() == Control::AttemptOnline))) Sleep(10); }
void Equipment::noReply(const RequestError& e) { if (e.kind == Fail::T3Timeout && e.sent) link->sendError(9, e.header); }
void Equipment::tryOnline()
{
    try { link->request(1, 1, Item()); { Lock l(sync); if (state != Control::AttemptOnline) return; } enterOnline(); }
    catch (const RequestError& e) { noReply(e); log.write(std::string("온라인 전환 실패(S1F1): ") + e.what()); if (e.kind == Fail::Aborted) { { Lock l(sync); if (state != Control::AttemptOnline) return; } setControl(Control::HostOffline); } } // 그 외에는 다음 주기에 다시 시도
}
void Equipment::setControl(Control s)
{
    Control old; { Lock l(sync); old = state; if (old == s) return; } const bool goingOff = !isOnline(s) && isOnline(old); if (goingOff) fireBuiltin("offline"); // 오프라인 보고는 온라인일 때 넣어야 나간다
    { Lock l(sync); previous = old; state = s; } log.write(std::string("제어 상태: ") + nameOf(old) + " -> " + nameOf(s)); if (goingOff) stopTraces();
    if (s == Control::OnlineLocal) fireBuiltin("local"); if (s == Control::OnlineRemote) fireBuiltin("remote"); notify("control", Json::object({ { "state", nameOf(s) }, { "code", (int)s } }));
}
/// 그 사이에 장비 프로그램이 Local/Remote를 바꿨으면 그 값을 따른다
void Equipment::enterOnline() { setControl(onlineState()); if (online() && control() != onlineState()) setControl(onlineState()); }
void Equipment::goOnline() { if (online()) return; settleDue = monotonicMs() + 2000; setControl(Control::AttemptOnline); kickComm(); }
void Equipment::goOffline() { setControl(Control::EquipmentOffline); }
void Equipment::goHostOffline() { setControl(Control::HostOffline); }
void Equipment::useNetwork(bool on) { if (on == network) return; link->enable(on); network = on; log.write(on ? "통신 켬" : "통신 끔"); }
void Equipment::changeNetwork(const std::function<void(Config&)>& edit) { if (cfg->transport != "hsms") throw Error("이더넷(HSMS)일 때만 바꿀 수 있습니다"); if (network) throw Error("통신을 끈 뒤에 바꿀 수 있습니다"); Lock l(sync); edit(*cfg); link->change(hsms(*cfg)); }
Json Equipment::describe()
{
    Lock l(sync); Json v = Json::array(), c = v, e = v, a = v; auto val = [this](int64 id) { const Item i = values[id]; return i ? i.isList() ? i.toJson() : Json(i.text()) : Json(); };
    for (const auto& x : vars) v.add(Json::object({ { "id", x.first }, { "name", x.second->name }, { "type", x.second->type }, { "unit", x.second->unit }, { "min", x.second->limitMin }, { "max", x.second->limitMax } }));
    for (const auto& x : ecs) c.add(Json::object({ { "id", x.first }, { "name", x.second->name }, { "type", x.second->type }, { "unit", x.second->unit }, { "min", x.second->min }, { "max", x.second->max }, { "default", x.second->value }, { "value", val(x.first) } }));
    for (const auto& x : evs) e.add(Json::object({ { "id", x.first }, { "name", x.second->name }, { "enabled", evOn.count(x.first) != 0 } })); for (const auto& x : als) a.add(Json::object({ { "id", x.first }, { "text", x.second->text }, { "category", x.second->category }, { "enabled", alOn.count(x.first) != 0 }, { "on", alarmSet.count(x.first) != 0 } })); return Json::object({ { "variables", v }, { "constants", c }, { "events", e }, { "alarms", a } });
}
void Equipment::setRemote(bool remote) { { Lock l(sync); cfg->onlineMode = remote ? "remote" : "local"; } if (online()) setControl(remote ? Control::OnlineRemote : Control::OnlineLocal); }

// ---------------- 변수 ----------------
std::string Equipment::clockText() { return formatTime(nowTicks(), cfg->clockFormat); }
void Equipment::setValue(int64 id, const Val& v) { auto d = vars.find(id); if (d == vars.end()) throw Error("변수 " + str(id) + " 없음"); Item i = v.as(d->second->fmt); Lock l(sync); values[id] = i; checkLimits(id, i); }
Item Equipment::getValue(int64 id)
{
    Lock l(sync); auto d = vars.find(id);
    if (d != vars.end() && !d->second->builtin.empty())
    {
        const std::string& b = d->second->builtin; Json v; auto ids = [this](const std::set<int64>& s) { std::vector<Item> r; for (int64 x : s) r.push_back(idItem(x)); return Item::List(r); };
        if (starts(b, "g300:")) return g300 ? g300->value(b.substr(5)) : Item::make(d->second->fmt, Json());
        if (b == "clock") v = clockText(); else if (b == "controlState") v = (int)state; else if (b == "previousControlState") v = (int)previous; else if (b == "model") v = cfg->model; else if (b == "softwareRevision") v = cfg->softwareRevision;
        else if (b == "spoolCount") v = spool->count(); else if (b == "spoolTotal") v = spoolTotal; else if (b == "spoolStart") v = spoolStart; else if (b == "spoolFull") v = spoolFull; else if (b == "eventsEnabled") return ids(evOn); else if (b == "alarmsEnabled") return ids(alOn); else if (b == "alarmsSet") return ids(alarmSet);
        if (v) return Item::make(d->second->fmt, v);
    }
    auto i = values.find(id); return i != values.end() ? i->second : Item::L();
}

// ---------------- 보고 ----------------
void Equipment::fireBuiltin(const std::string& b) { for (const auto& e : cfg->events) if (e.builtin == b) sendEvent(e.id, Values()); }
Item Equipment::reportValues(int64 r, const std::map<int64, Item>* dv) { std::vector<Item> v; for (int64 id : saved.reports[r]) { if (dv) { auto i = dv->find(id); if (i != dv->end()) { v.push_back(i->second); continue; } } v.push_back(getValue(id)); } return Item::List(v); }
std::vector<Item> Equipment::reportItems(int64 ceid, const std::map<int64, Item>* dv)
{
    Lock l(sync); std::vector<Item> r; auto i = saved.links.find(ceid); if (i != saved.links.end()) for (int64 x : i->second) if (saved.reports.count(x)) r.push_back(Item::L(idItem(x), reportValues(x, dv))); return r;
}
bool Equipment::sendEvent(int64 ceid, const Values& given)
{
    if (!evs.count(ceid)) throw Error("이벤트 " + str(ceid) + " 없음"); std::map<int64, Item> dv; for (const auto& kv : given) { auto d = vars.find(kv.first); if (d == vars.end()) throw Error("변수 " + str(kv.first) + " 없음"); dv[kv.first] = kv.second.as(d->second->fmt); }
    Lock l(sync); for (const auto& kv : dv) values[kv.first] = kv.second; const bool sent = evOn.count(ceid) && isOnline(state) && queue(6, 11, Item::L(Item::U4(nextId()), idItem(ceid), Item::List(reportItems(ceid, &dv))), "이벤트 " + str(ceid));
    for (const auto& kv : dv) checkLimits(kv.first, kv.second); if (g300) g300->onEvent(ceid); return sent;
}
bool Equipment::setAlarm(int64 id, bool on, const std::string* text)
{
    auto a = als.find(id); if (a == als.end()) throw Error("알람 " + str(id) + " 없음"); Lock l(sync); if (on ? !alarmSet.insert(id).second : alarmSet.erase(id) == 0) return false;
    const bool sent = alOn.count(id) && isOnline(state) && queue(5, 1, alarmItem(*a->second, on, text), "알람 " + str(id)); const int64 ce = on ? a->second->setEvent : a->second->clearEvent;
    if (ce != 0) { Values d; for (const auto& v : cfg->variables) if (v.builtin == "alarmId") d.push_back({ v.id, Val(id) }); sendEvent(ce, d); } return sent;
}
Item Equipment::alarmItem(const AlarmDef& a, bool on, const std::string* text) { return Item::L(Item::B((a.category & 0x7F) | (on ? 0x80 : 0)), idItem(a.id), Item::raw(Fmt::A, toLatin1(text ? *text : a.text, false).substr(0, 120))); }
bool Equipment::queue(int s, int f, const Item& body, const std::string& what) { Outgoing o; o.s = s; o.f = f; o.body = body; o.what = what; if (holds > 0) { held.push_back(o); return true; } return enqueue(o); } // sync 안에서만 부른다
bool Equipment::enqueue(const Outgoing& o) { queued++; if (outbox.put(o)) return true; queued--; if (stopping) return !o.unload && keep(o); dropped++; log.write("보고 버림(대기열 가득): " + o.what); return false; }
void Equipment::flush(int64 ms) { const int64 last = queued, until = monotonicMs() + ms; while (handled < last && communicating && monotonicMs() < until) Sleep(10); if (communicating) link->drain(until - monotonicMs()); } // 기다리는 동안 새로 들어온 것까지는 기다리지 않는다
void Equipment::hold() { Lock l(sync); holds++; }
void Equipment::release() { Lock l(sync); if (--holds > 0) return; for (const auto& o : held) enqueue(o); held.clear(); }
bool Equipment::spoolable(int s, int f)
{
    if (!cfg->spoolEnabled || s == 1) return false; Lock l(sync); if (!saved.spoolDefined) return s == 5 || s == 6; auto i = saved.spool.find(s); return i != saved.spool.end() && (i->second.empty() || std::find(i->second.begin(), i->second.end(), f) != i->second.end());
}
void Equipment::sendLoop()
{
    Outgoing o; struct Done { std::atomic<int64>& n; ~Done() { n++; } };
    while (outbox.take(o))
    {
        Done done = { handled };
        try
        {
            if (stopping) { if (!o.unload) keep(o); continue; } // 끝내는 중이면 남은 것을 저장만 한다
            if (o.unload) { unload(o.f != 0); continue; } if (!online() && o.s != 6 && o.s != 5) continue; if (spool->count() > 0 && spoolable(o.s, o.f)) { keep(o); continue; } if (!communicating) { keep(o); continue; } // 저장분이 있으면 순서를 지키려고 그 뒤에 붙인다
            try { if (granted(o.s, o.f, o.body)) link->request(o.s, o.f, o.body); else dropped++; }
            catch (const RequestError& e) { noReply(e); const bool silent = e.kind == Fail::T3Timeout && communicating, once = silent && !spoolable(o.s, o.f); log.write(o.what + " 전송 실패: " + e.what() + (once ? ". 다시 보내지 않음(서버가 받았는지는 알 수 없음)" : "")); if (once) { dropped++; notify("dropped", Json::object({ { "what", o.what } })); } else if (e.kind == Fail::Disconnected || e.kind == Fail::NotSelected || e.kind == Fail::T3Timeout) { if (keep(o) && silent) retryLater(); } else dropped++; }
        }
        catch (const std::exception& e) { log.write(std::string("전송 처리 오류: ") + e.what()); }
    }
    spool->settle();
}
bool Equipment::keep(const Outgoing& o) // 저장했으면 true
{
    const bool wanted = spoolable(o.s, o.f); if (wanted) { Lock l(sync); if (spool->count() == 0) { spoolTotal = 0; spoolStart = clockText(); spoolFull = ""; } spoolTotal++; if (spoolFull.empty() && spool->count() + 1 >= cfg->spoolMax) spoolFull = clockText(); } // 저장이 시작된 뒤 저장하려 한 개수, 시작한 시각, 가득 찬 시각
    bool stored = false; if (wanted) try { stored = spool->add(o.s, o.f, Item::encode(o.body), !stopping); } catch (const std::exception& e) { log.write(e.what()); } if (stored) { if (spool->count() == 1 || spool->count() == cfg->spoolMax) tellSpool(0); log.write(o.what + " 저장(재전송 대기 " + str(spool->count()) + "건)"); return true; } dropped++; log.write(o.what + (stopping ? " 버림: 보내기 전에 끝냄" : " 버림: 서버와 연결되지 않음")); notify("dropped", Json::object({ { "what", o.what } })); return false;
}
/// 저장 상태가 바뀐 것을 장비 프로그램에 알린다. unloading: 0 아님, 1 보내는 중, 2 지움
void Equipment::tellSpool(int unloading, bool failed)
{
    Json j; { Lock l(sync); const int n = spool->count(); j = Json::object({ { "active", n > 0 }, { "full", n >= cfg->spoolMax }, { "unloading", unloading }, { "count", n }, { "total", spoolTotal }, { "fullTime", spoolFull }, { "maxTransmit", cfg->spoolMaxTransmit }, { "failed", failed } }); } notify("spool", j);
}
/// 연결은 그대로인데 답이 없어 저장했으면 서버는 S6F23을 보낼 까닭을 모른다. 그동안 끊긴 적이 없으면 스스로 다시 보낸다
void Equipment::retryLater()
{
    const int at = commEpoch; if (retryAt.exchange(at) == at) return; timers.add(cfg->commDelay * 1000LL, 0, [this, at] { int k = at; retryAt.compare_exchange_strong(k, -1); if (at != commEpoch || !communicating || stopping || spool->count() == 0) return; Outgoing o; o.unload = true; o.f = 1; o.what = "저장분 다시 보내기"; queued++; if (!outbox.put(o)) { queued--; retryLater(); } });
}
bool Equipment::hostAnswers() { try { link->request(1, 1, Item()); return true; } catch (const RequestError& e) { return e.kind == Fail::Aborted || e.kind == Fail::Rejected; } }
/// 서버가 이 보고에만 답하지 않는 것인지, 지금 아무 보고도 받지 못하는 것인지. 종류가 다른 저장분 하나를 먼저 보내 본다(제 차례에 한 번 더 간다)
bool Equipment::answersOthers(int s, int f, const Item& body)
{
    const auto kind = [](int s1, int f1, const Item& b) { return "S" + str(s1) + "F" + str(f1) + (s1 == 6 && f1 == 11 && b.isList() && b.count() > 1 && !b[1].isList() ? " " + b[1].text() : ""); }; const std::string mine = kind(s, f, body); int s2 = 0, f2 = 0; std::string b;
    for (int i = 1; i < 10000 && spool->peek(s2, f2, b, i); i++) { Item x; try { x = Item::decode(b); if (kind(s2, f2, x) == mine) continue; } catch (const FormatError&) { continue; } try { link->request(s2, f2, x); return true; } catch (const RequestError& e) { noReply(e); return e.kind == Fail::Aborted || e.kind == Fail::Rejected; } }
    return false;
}
void Equipment::unload(bool own)
{
    if (own && spool->count() > 0 && communicating && (!online() || (cfg->onlineCheck && !hostAnswers()))) { retryLater(); return; } // 서버가 아직 답하지 않는 동안 같은 보고를 되풀이해 보내지 않는다
    int n = 0; bool failed = false; if (spool->count() > 0) tellSpool(1);
    while (spool->count() > 0 && communicating && !stopping && (cfg->spoolMaxTransmit <= 0 || n < cfg->spoolMaxTransmit))
    {
        int s, f; std::string b; if (!spool->peek(s, f, b)) break; Item body; try { body = Item::decode(b); } catch (const FormatError& e) { log.write(std::string("저장분 1건이 깨져 있어 건너뜀: ") + e.what()); spool->pop(); dropped++; continue; }
        try { link->request(s, f, body); }
        catch (const RequestError& e) // 답이 없으면 그대로 두고 나중에 다시 보낸다. 세 번 이어서 답이 없고 서버가 다른 보고에는 답할 때만 그 보고를 버린다
        {
            noReply(e); const bool silent = e.kind == Fail::T3Timeout && communicating; if (silent) { tries = b == stuck ? tries + 1 : 1; stuck = b; }
            if (silent && tries > 2 && answersOthers(s, f, body)) { dropped++; log.write("저장분 1건 버림: 서버가 다른 보고에는 답하지만 이 보고에는 답하지 않음"); notify("dropped", Json::object({ { "what", "S" + str(s) + "F" + str(f) } })); } else if (e.kind != Fail::Aborted && e.kind != Fail::Rejected) { log.write(std::string("재전송 중단: ") + e.what()); failed = true; break; }
        }
        spool->pop(); n++;
    }
    tellSpool(0, failed);
    log.write("재전송 " + str(n) + "건, 남은 저장 " + str(spool->count()) + "건"); if ((failed || (own && spool->count() > 0)) && communicating) retryLater();
}
/// 장비가 서버에 직접 요청(스트립 맵 등). 온라인일 때만 가능.
Message Equipment::request(int s, int f, const Item& body) { if (!communicating || !online()) throw RequestError(Fail::NotSelected, "온라인이 아님"); try { return link->request(s, f, body); } catch (const RequestError& e) { noReply(e); throw; } }
void Equipment::send(int s, int f, const Item& body) { if (!communicating || !online()) throw RequestError(Fail::NotSelected, "온라인이 아님"); link->send(s, f, body); }

// ---------------- 서버가 보낸 메시지 ----------------
static std::vector<int64> numbers(const Item& b) { std::vector<int64> r; if (b.isList()) for (const auto& x : b.items()) r.push_back(x.integer()); else for (int i = 0; i < b.count(); i++) r.push_back(b.integer(i)); return r; }
static std::vector<int64> many(const Item& b) { std::vector<int64> r; for (int i = 0; i < b.count(); i++) r.push_back(b.integer(i)); return r; } // 한 항목 안에 번호 여러 개
template<class M> static std::vector<int64> idsOrAll(const Item& b, const M& all) { if (b && b.count() > 0) return numbers(b); std::vector<int64> r; for (const auto& x : all) r.push_back(x.first); return r; }
template<class F> static Item each(const std::vector<int64>& ids, F f) { std::vector<Item> r; for (int64 i : ids) r.push_back(f(i)); return Item::List(r); }

void Equipment::onPrimary(const Message& m)
{
    if (m.stream == 9) { notify("hostError", Json::object({ { "name", m.name() } })); return; } const int sf = m.stream * 1000 + m.function;
    if (sf == 1013) { if (m.body && !m.body.isList()) { link->sendErrorFor(m, 7); return; } link->reply(m, 14, Item::L(Item::B(0), Item::L(Item::A(cfg->model), Item::A(cfg->softwareRevision)))); setCommunicating(); for (int i = 0; i < 30 && commPending; i++) Sleep(10); if (commPending) link->giveUp(1, 13); return; } // 양쪽이 동시에 S1F13을 보냈는데 서버가 우리 것에는 답하지 않는 경우: 통신은 이미 열렸으므로 기다리지 않는다
    settle(); if (!communicating) { log.write(m.name() + " 무시: 통신 확립 전(S1F13 필요)"); return; } if (!online() && sf != 1017) { refuse(m); return; }
    try
    {
        if (contains(cfg->passthrough, m.name())) { auto q = std::make_shared<HostRequest>(); q->kind = HostRequest::Passthrough; q->name = m.name(); q->message = m; ask(q, [this, m](int code, const Item& b) { if (!b && code != 0) refuse(m); else replyTo(m, b); }); return; }
        if (g300 && g300->handle(m, sf)) return; Item r; if (answerFor(m, sf, r)) replyTo(m, r);
    }
    catch (const FormatError& e) { log.write(m.name() + " 형식 오류: " + e.what()); link->sendErrorFor(m, 7); }
    catch (const std::exception& e) { log.write(m.name() + " 처리 실패: " + e.what()); refuse(m); }
}
/// 답할 본문을 r에 담으면 true. 스스로 답했거나 답이 필요 없으면 false.
bool Equipment::answerFor(const Message& m, int sf, Item& r)
{
    const Item& b = m.body; auto named = [this](int64 i) { auto v = vars.find(i); return Item::L(idItem(i), Item::A(v == vars.end() ? "" : v->second->name), Item::A(v == vars.end() ? "" : v->second->unit)); };
    switch (sf)
    {
        case 1001: r = Item::L(Item::A(cfg->model), Item::A(cfg->softwareRevision)); return true;
        case 1003: r = each(idsOrAll(b, vars), [this](int64 i) { return vars.count(i) ? getValue(i) : Item::L(); }); return true;
        case 1011: case 1021: r = each(idsOrAll(b, vars), named); return true;
        case 1015: askFirst(m, "offlineRequest", Json::object({ { "from", (int)control() }, { "to", (int)Control::HostOffline } }), [this, m](int code, HostRequest&) { link->reply(m, 16, Item::B(code == 0 ? 0 : 1)); if (code == 0 && online()) setControl(Control::HostOffline); }); return false;
        case 1017: s1f17(m); return false;
        case 1023: r = eventNames(b); return true;
        case 2013: r = each(idsOrAll(b, ecs), [this](int64 i) { return ecs.count(i) ? getValue(i) : Item::L(); }); return true;
        case 2015:
        {
            std::map<int64, Item> set; const int bad = readConstants(b, set); if (bad != 0) { r = Item::B(bad); return true; } Json v = Json::array(); for (const auto& x : set) v.add(Json::object({ { "id", x.first }, { "value", x.second.isList() ? x.second.toJson() : Json(x.second.text()) } }));
            askFirst(m, "constantRequest", Json::object({ { "values", v } }), [this, m, set](int code, HostRequest&) { if (code == 0) applyConstants(set); replyTo(m, Item::B(code)); }); return false;
        }
        case 2017: r = Item::A(clockText()); return true;
        case 2023: r = Item::B(startTrace(b)); return true;
        case 2025: r = b ? b : Item::B(""); return true;
        case 2029: r = each(idsOrAll(b, ecs), [this](int64 i) { return ecName(i); }); return true;
        case 2031: r = Item::B(setClock(b.text())); return true;
        case 2033: r = Item::B(defineReports(b)); return true;
        case 2035: r = Item::B(linkEvents(b)); return true;
        case 2037: r = Item::B(enableEvents(b)); return true;
        case 2039: case 3015: case 16001: b.needList(2); r = Item::B(b[1].integer() > 64 * 1024 * 1024 ? 2 : 0); return true;
        case 2041: b.needList(2); remoteCommand(m, b[0], b[1]); return false;
        case 2043: r = setSpool(b); return true;
        case 2045: r = setLimits(b); return true;
        case 2047: r = limitList(b); return true;
        case 2049: b.needList(4); remoteCommand(m, b[2], b[3]); return false;
        case 5003: r = Item::B(enableAlarms(b)); return true;
        case 5005: { auto ids = !b || b.count() == 0 ? idsOrAll(Item(), als) : numbers(b); Lock l(sync); r = each(ids, [this](int64 i) { auto a = als.find(i); return a != als.end() ? alarmItem(*a->second, alarmSet.count(i) != 0) : Item::L(Item::B(""), idItem(i), Item::A("")); }); return true; }
        case 5007: { Lock l(sync); r = each(list(alOn), [this](int64 i) { return alarmItem(*als[i], alarmSet.count(i) != 0); }); return true; }
        case 6015: { const int64 ce = b.integer(); Lock l(sync); r = Item::L(Item::U4(nextId()), idItem(ce), Item::List(evs.count(ce) ? reportItems(ce, 0) : std::vector<Item>())); return true; }
        case 6019: { const int64 id = b.integer(); Lock l(sync); r = saved.reports.count(id) ? reportValues(id, 0) : Item::L(); return true; }
        case 6023: s6f23(m); return false;
        case 7001: { b.needList(2); const int64 len = b[1].integer(); r = Item::B(recipePath(b[0].text()).empty() ? 3 : len > cfg->recipeMaxBytes ? 2 : 0); return true; }
        case 7003: r = Item::B(saveRecipe(b)); return true;
        case 7005: { const std::string pp = b.text(), f = recipePath(pp); r = !f.empty() && exists(f) ? Item::L(Item::A(pp), recipeBody(readFile(f))) : Item::L(); return true; }
        case 7017: r = Item::B(deleteRecipes(b)); return true;
        case 7019: { std::vector<Item> v; for (const auto& n : recipeNames()) v.push_back(Item::A(n)); r = Item::List(v); return true; }
        case 7023: { const int a = saveFormatted(b); link->reply(m, 24, Item::B(a)); if (a == 0) { const std::string pp = b[0].text(); notify("recipeReceived", Json::object({ { "ppid", pp }, { "path", formattedPath(pp) }, { "formatted", true } })); verifyFormatted(b); } return false; }
        case 7025: r = loadFormatted(b.text()); return true;
        case 10003: case 10005: // 답 2 = 표시할 곳이 없음
        {
            b.needList(2); Json lines = Json::array(); if (sf == 10003) lines.add(b[1].text()); else for (const auto& x : b[1].needList().items()) lines.add(x.text()); notify("terminal", Json::object({ { "tid", b[0].integer() }, { "text", lines }, { "multi", sf == 10005 } })); r = Item::B(hasProgram() ? 0 : 2); return true;
        }
        default: { const int s = m.stream; link->sendErrorFor(m, s == 1 || s == 2 || s == 5 || s == 6 || s == 7 || s == 10 || (g300 && (s == 3 || s == 14 || s == 16)) ? 5 : 3); return false; }
    }
}
void Equipment::s1f17(const Message& m)
{
    const Control c = control(); if (isOnline(c)) { link->reply(m, 18, Item::B(2)); return; } if (c != Control::HostOffline) { link->reply(m, 18, Item::B(1)); return; } // 작업자가 오프라인으로 둔 상태는 서버가 바꿀 수 없다
    askFirst(m, "onlineRequest", Json::object({ { "from", (int)c }, { "to", (int)onlineState() } }), [this, m](int code, HostRequest&) { const bool ok = code == 0 && control() == Control::HostOffline; link->reply(m, 18, Item::B(ok ? 0 : 1)); if (ok) enterOnline(); });
}
Item Equipment::eventNames(const Item& b)
{
    Lock l(sync); return each(idsOrAll(b, evs), [this](int64 i) { auto e = evs.find(i); std::vector<Item> v; std::set<int64> seen; auto k = saved.links.find(i); if (k != saved.links.end()) for (int64 r : k->second) if (saved.reports.count(r)) for (int64 x : saved.reports[r]) if (seen.insert(x).second) v.push_back(idItem(x)); return Item::L(idItem(i), Item::A(e == evs.end() ? "" : e->second->name), Item::List(v)); });
}
void Equipment::save() { try { saved.events = list(evOn); saved.alarms = list(alOn); saved.save(stateFile); } catch (const std::exception& e) { log.write(std::string("상태 저장 실패: ") + e.what()); } }
void Equipment::saveNow() { Lock l(sync); save(); }

// 보고 설정: 하나라도 틀리면 전체를 적용하지 않는다
typedef std::vector<std::pair<int64, std::vector<int64> > > Pairs;
static Pairs pairsOf(const Item& b) { Pairs r; for (const auto& x : b.needList(2)[1].needList().items()) { x.needList(2); std::vector<int64> v; for (const auto& y : x[1].needList().items()) v.push_back(y.integer()); r.push_back(std::make_pair(x[0].integer(), v)); } return r; }
int Equipment::defineReports(const Item& b)
{
    const Pairs req = pairsOf(b); for (const auto& r : req) try { idItem(r.first); } catch (const FormatError&) { return 2; } Lock l(sync); if (req.empty()) { saved.reports.clear(); saved.links.clear(); save(); return 0; } std::set<int64> removing, adding; for (const auto& r : req) if (r.second.empty()) removing.insert(r.first);
    for (const auto& r : req) if (!r.second.empty() && (!adding.insert(r.first).second || (saved.reports.count(r.first) && !removing.count(r.first)))) return 3; for (const auto& r : req) for (int64 v : r.second) if (!hasVar(v)) return 4;
    for (int64 r : removing) { saved.reports.erase(r); for (auto& k : saved.links) k.second.erase(std::remove(k.second.begin(), k.second.end(), r), k.second.end()); } for (const auto& r : req) if (!r.second.empty()) saved.reports[r.first] = r.second; save(); return 0;
}
int Equipment::linkEvents(const Item& b)
{
    const Pairs req = pairsOf(b); Lock l(sync); for (const auto& r : req) if (!evs.count(r.first)) return 4; for (const auto& r : req) for (int64 v : r.second) if (!saved.reports.count(v)) return 5;
    std::set<int64> seen; for (const auto& r : req) { if (!seen.insert(r.first).second) return 3; auto cur = saved.links.find(r.first); if (!r.second.empty() && cur != saved.links.end() && !cur->second.empty()) return 3; } for (const auto& r : req) if (r.second.empty()) saved.links.erase(r.first); else saved.links[r.first] = r.second; save(); return 0;
}
int Equipment::enableEvents(const Item& b)
{
    b.needList(2); const bool on = b[0].integer() != 0; std::vector<int64> ids; for (const auto& x : b[1].needList().items()) ids.push_back(x.integer()); return switchEvents(ids, on);
}
int Equipment::switchEvents(std::vector<int64> ids, bool on) { Lock l(sync); for (int64 i : ids) if (!evs.count(i)) return 1; if (ids.empty()) ids = idsOrAll(Item(), evs); for (int64 i : ids) if (on) evOn.insert(i); else evOn.erase(i); save(); return 0; }
int Equipment::enableAlarms(const Item& b)
{
    b.needList(2); const bool on = (b[0].integer() & 0x80) != 0; return switchAlarms(b[1].isList() ? numbers(b[1]) : many(b[1]), on);
}
int Equipment::switchAlarms(std::vector<int64> ids, bool on) { Lock l(sync); for (int64 i : ids) if (!als.count(i)) return 1; if (ids.empty()) ids = idsOrAll(Item(), als); for (int64 i : ids) if (on) alOn.insert(i); else alOn.erase(i); saved.alarmsInitialized = true; save(); return 0; }
Item Equipment::ecName(int64 i)
{
    auto e = ecs.find(i); if (e == ecs.end()) return Item::L(idItem(i), Item::A(""), Item::A(""), Item::A(""), Item::A(""), Item::A("")); const EcDef& d = *e->second; auto v = [&d](const Json& x) { return x ? Item::make(d.fmt, x) : Item::A(""); }; return Item::L(idItem(i), Item::A(d.name), v(d.min), v(d.max), v(d.value), Item::A(d.unit));
}
int Equipment::readConstants(const Item& b, std::map<int64, Item>& set) // 0 맞음, 1 없는 번호, 3 허용 범위를 벗어난 값
{
    for (const auto& x : b.needList().items())
    {
        x.needList(2); auto e = ecs.find(x[0].integer()); if (e == ecs.end()) return 1; const EcDef& d = *e->second; const Item& given = x[1]; Item v;
        try { v = given.type() == d.fmt ? given : d.fmt == Fmt::A ? Item::A(given.text()) : Item::make(d.fmt, given.type() == Fmt::A ? Json(given.text()) : given.value(0)); if (!isText(d.fmt) && d.fmt != Fmt::L && d.fmt != Fmt::BL) { if (v.count() != 1) return 3; const double n = v.real(); if ((d.min && n < d.min.real()) || (d.max && n > d.max.real())) return 3; } } catch (const FormatError&) { return 3; } set[d.id] = v;
    }
    return 0;
}
void Equipment::applyConstants(const std::map<int64, Item>& set)
{
    { Lock l(sync); for (const auto& kv : set) { values[kv.first] = kv.second; saved.constants[kv.first] = Item::encode(kv.second); } save(); } for (const auto& kv : set) notify("constant", Json::object({ { "id", kv.first }, { "value", kv.second.toJson() } }));
}

// ---------------- 원격 명령 ----------------
void Equipment::remoteCommand(const Message& m, const Item& name, const Item& pars)
{
    auto q = std::make_shared<HostRequest>(); q->kind = HostRequest::Command; q->name = name.text(); q->message = m; for (const auto& p : pars.needList().items()) { p.needList(2); q->params.push_back(std::make_pair(p[0].text(), p[1])); }
    auto answer = [this, m](int code, const Item& body) { replyTo(m, Item::L(Item::B(code), body ? body : Item::L())); }; const CommandDef* def = 0; for (const auto& c : cfg->commands) if (c.name == q->name && !def) def = &c; if (!def) { answer(1, Item()); return; }
    std::vector<Item> bad; for (const auto& p : q->params) if (!contains(def->parameters, p.first)) bad.push_back(Item::L(Item::A(p.first), Item::B(1))); if (!bad.empty()) { answer(3, Item::List(bad)); return; } if (control() != Control::OnlineRemote) { answer(2, Item()); return; } ask(q, answer);
}
void Equipment::ask(const HostRequestP& q, const std::function<void(int, const Item&)>& answer)
{
    q->answer = answer; if (!onHostRequest) { q->reply(2); return; }
    q->timers = &timers; q->timer = timers.add(cfg->hostReplySeconds * 1000LL, 0, [this, q] { replies.run([this, q] { try { if (q->reply(2)) log.write(q->name + ": 장비 프로그램이 답하지 않아 거절로 응답"); } catch (const std::exception& e) { log.write(std::string("응답 오류: ") + e.what()); } }); }); // 응답 전송이 늦어져도 다른 시간 재기를 막지 않도록 따로 보낸다
    try { onHostRequest(q); } catch (const std::exception& e) { log.write(std::string("명령 전달 오류: ") + e.what()); q->reply(2); }
}
bool Equipment::asks(const Message& m) const { return contains(cfg->askFirst, m.name()); }
void Equipment::askFirst(const Message& m, const std::string& what, const Json& data, const std::function<void(int, HostRequest&)>& next) { if (asks(m)) askProgram(what, data, next); else { HostRequest none; next(0, none); } }
void Equipment::askProgram(const std::string& what, const Json& data, const std::function<void(int, HostRequest&)>& answer) { auto q = std::make_shared<HostRequest>(); q->name = what; q->data = data; HostRequest* raw = q.get(); ask(q, [raw, answer](int code, const Item&) { answer(code, *raw); }); }

// ---------------- 시계 ----------------
int Equipment::setClock(const std::string& s)
{
    int64 t; if (!parseClock(s, t)) return 1;
    if (cfg->setSystemClock) { Stamp a = toStamp(t); SYSTEMTIME x = { (WORD)a.y, (WORD)a.mo, 0, (WORD)a.d, (WORD)a.h, (WORD)a.mi, (WORD)a.s, (WORD)a.ms }; if (!SetLocalTime(&x)) { log.write("Windows 시계 변경 실패(관리자 권한 필요)"); return 1; } clockOffset = 0; } else clockOffset = t - localTicks();
    notify("clock", Json::object({ { "time", formatTime(t, "yyyy-MM-dd HH:mm:ss.fff") } })); return 0;
}

// ---------------- 저장 후 재전송 ----------------
void Equipment::s6f23(const Message& m)
{
    const int64 c = m.body.integer(); if (spool->count() == 0) { link->reply(m, 24, Item::B(2)); return; } if (c == 1) { tellSpool(2); spool->clear(); log.write("서버 요청으로 저장분 삭제"); tellSpool(0); } link->reply(m, 24, Item::B(0)); if (c != 1) { Outgoing o; o.unload = true; o.what = "저장분 보내기"; enqueue(o); }
}
Item Equipment::setSpool(const Item& b)
{
    std::vector<Item> bad; std::map<int, std::vector<int> > d;
    for (const auto& x : b.needList().items()) { x.needList(2); const int64 s = x[0].integer(); std::vector<int> fs; for (const auto& i : x[1].needList().items()) fs.push_back((int)i.integer()); if (s == 1) bad.push_back(Item::L(x[0], Item::B(1), Item::L())); else if (s != 5 && s != 6 && s != 10) bad.push_back(Item::L(x[0], Item::B(2), Item::L())); else d[(int)s] = fs; }
    if (!bad.empty()) return Item::L(Item::B(1), Item::List(bad)); if (!cfg->spoolEnabled && !d.empty()) log.write("서버가 저장할 메시지를 정했지만(S2F43) spoolEnabled가 꺼져 있어 저장하지 않음"); Lock l(sync); saved.spool = d; saved.spoolDefined = true; save(); return Item::L(Item::B(0), Item::L());
}

// ---------------- 주기 보고 ----------------
int Equipment::startTrace(const Item& b)
{
    b.needList(5); const std::string key = b[0].text(), per = b[1].text(); const int64 total = b[2].integer(), group = b[3].integer(); std::vector<int64> ids; for (const auto& x : b[4].needList().items()) ids.push_back(x.integer());
    { Lock l(sync); auto old = traces.find(key); if (old != traces.end()) { timers.cancel(old->second->timer); traces.erase(old); } } if (total == 0) return 0;
    if ((per.size() != 6 && per.size() != 8) || per.find_first_not_of("0123456789") != std::string::npos) return 3; auto two = [&per](int p) { return (int64)(per[p] - '0') * 10 + per[p + 1] - '0'; }; const int64 ms = ((two(0) * 60 + two(2)) * 60 + two(4)) * 1000 + (per.size() == 8 ? two(6) * 10 : 0); if (ms < 100) return 3;
    for (int64 i : ids) if (!vars.count(i)) return 4; if (group < 1 || group > total) return 5; Lock l(sync); if (traces.size() >= 20) return 2;
    auto t = std::make_shared<Trace>(); t->id = b[0]; t->ids = ids; t->total = total; t->group = group; traces[key] = t; std::weak_ptr<Trace> w = t; t->timer = timers.add(ms, ms, [this, key, w] { if (auto x = w.lock()) sample(key, x); }); return 0;
}
void Equipment::sample(const std::string& key, const std::shared_ptr<Trace>& t)
{
    Lock l(sync); auto cur = traces.find(key); if (cur == traces.end() || cur->second != t) return; for (int64 i : t->ids) t->buf.push_back(getValue(i)); t->count++;
    if (t->count % t->group == 0 || t->count >= t->total) { queue(6, 1, Item::L(t->id, Item::U4(t->count), Item::A(clockText()), Item::List(t->buf)), "추적 " + key); t->buf.clear(); } if (t->count >= t->total) { timers.cancel(t->timer); traces.erase(cur); }
}
void Equipment::stopTraces() { Lock l(sync); if (!traces.empty()) log.write("서버가 걸어 둔 주기 보고(S2F23) " + str(traces.size()) + "개를 끝냄. 더 필요하면 서버가 다시 걸어야 함"); for (auto& t : traces) timers.cancel(t.second->timer); traces.clear(); }

// ---------------- 레시피 ----------------
bool Equipment::nameOk(const std::string& n)
{
    if (n.empty() || toLatin1(n, false).size() > 120 || n.find_first_of("\"<>|:*?\\/") != std::string::npos || trim(n) != n || n.back() == '.' || n[0] == '.') return false; for (char c : n) if ((byte)c < 32) return false;
    const std::string head = trim(upper(split(n, '.')[0])); if (head == "CON" || head == "PRN" || head == "AUX" || head == "NUL") return false; return !(head.size() == 4 && (starts(head, "COM") || starts(head, "LPT")) && head[3] >= '1' && head[3] <= '9');
}
std::string Equipment::recipePath(const std::string& n) const { return nameOk(n) ? combine(cfg->recipeDir, n + ".rcp") : ""; }
std::string Equipment::formattedPath(const std::string& n) const { return nameOk(n) ? combine(cfg->recipeDir, n + ".fpp") : ""; }
bool Equipment::recipeExists(const std::string& n) { return nameOk(n) && (exists(recipePath(n)) || exists(formattedPath(n))); }
std::vector<std::string> Equipment::recipeNames() { std::set<std::string> r; for (const char* p : { "*.rcp", "*.fpp" }) for (const auto& f : listFiles(cfg->recipeDir, p)) if (f.size() > 4 && same(f.substr(f.size() - 4), p + 1)) r.insert(f.substr(0, f.size() - 4)); return std::vector<std::string>(r.begin(), r.end()); }
int Equipment::saveRecipe(const Item& b)
{
    b.needList(2); const std::string pp = b[0].text(), f = recipePath(pp); if (f.empty()) return 4; if (b[1].isList()) return 5; const std::string& body = b[1].raw(); if ((int64)body.size() > cfg->recipeMaxBytes) return 2; writeFile(f, body); notify("recipeReceived", Json::object({ { "ppid", pp }, { "path", f }, { "bytes", (int64)body.size() } })); return 0;
}
int Equipment::deleteRecipes(const Item& b)
{
    if (!cfg->allowHostRecipeDelete) return 1; std::vector<std::string> names; if (!b || b.count() == 0) names = recipeNames(); else for (const auto& x : b.needList().items()) names.push_back(x.text()); for (const auto& n : names) if (!recipeExists(n)) return 4;
    const std::string dir = combine(cfg->recipeDir, combine("_deleted", formatTime(localTicks(), "yyyyMMdd_HHmmss_fff"))); if (!names.empty()) makeFolders(dir); for (const auto& n : std::set<std::string>(names.begin(), names.end())) for (const auto& f : { recipePath(n), formattedPath(n) }) if (exists(f)) moveFile(f, combine(dir, f.substr(folderOf(f).size() + 1))); // 지우지 않고 옮겨 둔다
    notify("recipeDeleted", Json::object({ { "ppid", names } })); return 0;
}
/// 장비에 있는 레시피를 서버로 올린다(S7F1 → S7F3). 0이면 성공.
int Equipment::uploadRecipe(const std::string& pp)
{
    const std::string f = recipePath(pp); if (f.empty() || !exists(f)) throw Error("레시피 없음: " + pp); const std::string body = readFile(f); const int g = (int)request(7, 1, Item::L(Item::A(pp), Item::U4((int64)body.size()))).body.integer(); if (g != 0 && g != 1) return g; return (int)request(7, 3, Item::L(Item::A(pp), recipeBody(body))).body.integer();
}

// ---------------- 저장 파일 ----------------
Spool::Spool(const std::string& file, int m, bool o, const std::function<void(const std::string&)>& log) : posFile(file + ".pos"), max(m), overwrite(o)
{
    h = CreateFileW(wide(file).c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, 0, OPEN_ALWAYS, 0, 0); if (h == INVALID_HANDLE_VALUE) throw Error("저장 파일을 열 수 없음 " + file + ": " + system(GetLastError())); const int64 end = length(); if (exists(posFile)) try { if (!parseInt(readFile(posFile), head)) head = 0; } catch (const Error&) { head = 0; } if (head < 0 || head > end) head = 0;
    int64 p = head; char b[6]; while (p + 6 <= end) { read(p, b, 6); const int64 n = (byte)b[0] | (byte)b[1] << 8 | (byte)b[2] << 16 | (int64)(byte)b[3] << 24; if (n > INT32_MAX || p + 6 + n > end || b[4] == 0) break; index.push_back(p); p += 6 + n; }
    if (p < end) { log("저장 파일 끝이 잘려 있어 정리함"); cut(p); } if (!index.empty()) log("이전에 보내지 못한 보고 " + str(index.size()) + "건 있음");
}
Spool::~Spool() { CloseHandle(h); }
int64 Spool::length() { LARGE_INTEGER n; if (!GetFileSizeEx(h, &n)) throw Error("저장 파일 오류: " + system(GetLastError())); return n.QuadPart; }
void Spool::read(int64 at, char* b, std::size_t n) { LARGE_INTEGER p; p.QuadPart = at; DWORD k = 0; if (!SetFilePointerEx(h, p, 0, FILE_BEGIN) || !ReadFile(h, b, (DWORD)n, &k, 0) || k != n) throw Error("저장 파일을 읽을 수 없음"); }
void Spool::write(int64 at, const std::string& b, bool sure) { LARGE_INTEGER p; p.QuadPart = at; DWORD k = 0; if (!SetFilePointerEx(h, p, 0, FILE_BEGIN) || !WriteFile(h, b.data(), (DWORD)b.size(), &k, 0) || k != b.size() || (sure && !FlushFileBuffers(h))) throw Error("저장 파일을 쓸 수 없음: " + system(GetLastError())); }
void Spool::cut(int64 n) { LARGE_INTEGER p; p.QuadPart = n; if (!SetFilePointerEx(h, p, 0, FILE_BEGIN) || !SetEndOfFile(h) || !FlushFileBuffers(h)) throw Error("저장 파일을 줄일 수 없음: " + system(GetLastError())); }
void Spool::savePos(int64 p) // 디스크에 바로 내려쓰지는 않는다. 도중에 꺼져 이 값이 깨지면 처음부터 다시 보낼 뿐 잃는 것은 없다
{
    HANDLE f = CreateFileW(wide(posFile).c_str(), GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0); const std::string s = str(p); DWORD k = 0; const bool ok = f != INVALID_HANDLE_VALUE && WriteFile(f, s.data(), (DWORD)s.size(), &k, 0); if (f != INVALID_HANDLE_VALUE) CloseHandle(f); if (!ok) throw Error("저장 위치를 쓸 수 없음: " + system(GetLastError()));
}
int Spool::count() { Lock l(sync); return (int)index.size(); }
void Spool::settle() { Lock l(sync); FlushFileBuffers(h); }
bool Spool::add(int s, int f, const std::string& body, bool sure) // sure가 false면 디스크에 내려쓰기를 기다리지 않는다. 한꺼번에 많이 넣은 뒤 settle을 부른다
{
    Lock l(sync); if ((int)index.size() >= max) { if (!overwrite) return false; pop(); } const int64 p = length(); const std::uint32_t n = (std::uint32_t)body.size(); std::string b; for (int k = 0; k < 4; k++) b.push_back((char)(n >> (8 * k))); b.push_back((char)s); b.push_back((char)f); b += body; try { write(p, b, sure); } catch (const std::exception&) { try { cut(p); } catch (const std::exception&) {} throw; } index.push_back(p); return true;
}
bool Spool::peek(int& s, int& f, std::string& body, int at) { Lock l(sync); if (at >= (int)index.size()) return false; const int64 from = index[(std::size_t)at]; char b[6]; read(from, b, 6); s = (byte)b[4]; f = (byte)b[5]; body.assign((std::size_t)((byte)b[0] | (byte)b[1] << 8 | (byte)b[2] << 16 | (std::uint32_t)(byte)b[3] << 24), 0); if (!body.empty()) read(from + 6, &body[0], body.size()); return true; }
void Spool::pop() { Lock l(sync); if (index.empty()) return; index.pop_front(); if (index.empty()) { clear(); return; } head = index.front(); if (head > 32 * 1024 * 1024) compact(); savePos(head); }
void Spool::compact() { std::string rest((std::size_t)(length() - head), 0); if (!rest.empty()) read(head, &rest[0], rest.size()); savePos(0); write(0, rest); cut((int64)rest.size()); for (auto& x : index) x -= head; head = 0; }
void Spool::clear() { Lock l(sync); index.clear(); head = 0; savePos(0); cut(0); }

} // namespace gem
