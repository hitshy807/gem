#include "gem300.hpp"
#include "gem.hpp"

#include <array>
#include <cstdio>
#include <exception>

// 장비 프로그램은 실제로 일어난 일(캐리어가 놓임, 번호를 읽음, 처리 끝남)만 알려 주면 되고, 상태 관리와 서버 응답·이벤트는 여기서 한다.
namespace gem {
namespace {

// ================ 변수와 이벤트 (순서를 바꾸면 번호가 바뀐다. 새 항목은 끝에 추가할 것) ================
const char* const VarList[] = { // *표는 언제 물어도 현재 값을 답하는 상태 변수, 나머지는 이벤트와 함께 나가는 값
    "PortID:U1", "PortTransferState:U1", "PortAccessMode:U1", "PortReservationState:U1", "PortAssociationState:U1",
    "CarrierID:A", "CarrierIDStatus:U1", "CarrierAccessingStatus:U1", "CarrierLocationID:A", "SlotMapStatus:U1", "SlotMap:L", "ContentMap:L", "CarrierReason:U1", "CarrierUsage:A", "BufferPartitionInfo:L",
    "PRJobID:A", "PRJobState:U1", "PRJobPreviousState:U1", "PRRecipeID:A", "PRMtlNameList:L", "CtrlJobID:A", "CtrlJobState:U1",
    "SubstID:A", "SubstLocID:A", "SubstState:U1", "SubstProcState:U1", "SubstIDStatus:U1", "SubstAcquiredID:A", "SubstLotID:A", "SubstSource:A", "SubstDestination:A", "SubstHistory:L", "SubstLocState:U1", "SubstLocSubstID:A",
    "EPTModule:A", "EPTState:U1", "EPTPreviousState:U1", "EPTStateTime:U4", "EPTTaskName:A", "EPTTaskType:U1", "EPTPreviousTaskName:A", "EPTPreviousTaskType:U1", "EPTBlockedReason:U1", "EPTBlockedReasonText:A",
    "*PortStateInfoList:L", "*PortTransferStateList:L", "*PortAssociationStateList:L", "*PortReservationStateList:L", "*PortAccessModeList:L", "*CarrierLocationMatrix:L", "*BufferCapacityList:L",
    "*PRJobList:L", "*PRJobIDList:L", "*PRJobSpace:U2", "*CtrlJobQueue:L", "*CtrlJobSpace:U2", "*EPTStateList:L",
    "PRMtlType:U1", "PRProcessStart:BL", "PRRecipeMethod:U1", "RecVariableList:L", "PRPauseEvent:L", "CarrierInputSpec:L", "CurrentPRJob:L", "DataCollectionPlan:A", "MtrlOutByStatus:L", "MtrlOutSpec:L", "PRJobStatusList:L", "ProcessingCtrlSpec:L", "ProcessOrderMgmt:U1", "StartMethod:BL", "CtrlPauseEvent:L",
    "SubstType:U1", "SubstUsage:U1", "SubstMtrlStatus:U1" };
const char* const EventList[] = {
    "MaterialReceived", "MaterialRemoved",
    "PortOutOfServiceToInService", "PortInServiceToOutOfService", "PortInServiceToTransferReady", "PortInServiceToTransferBlocked", "PortTransferReadyToReadyToLoad", "PortTransferReadyToReadyToUnload",
    "PortReadyToLoadToTransferBlocked", "PortReadyToUnloadToTransferBlocked", "PortTransferBlockedToReadyToLoad", "PortTransferBlockedToReadyToUnload", "PortTransferBlockedToTransferReady",
    "PortManualToAuto", "PortAutoToManual", "PortNotReservedToReserved", "PortReservedToNotReserved", "PortNotAssociatedToAssociated", "PortAssociatedToNotAssociated", "PortAssociatedToAssociated",
    "CarrierNoStateToIDNotRead", "CarrierNoStateToIDWaitingForHost", "CarrierNoStateToIDVerificationOK", "CarrierIDNotReadToIDVerificationOK", "CarrierIDNotReadToIDWaitingForHost", "CarrierIDWaitingForHostToIDVerificationOK", "CarrierIDWaitingForHostToIDVerificationFailed",
    "CarrierSlotMapNotReadToSlotMapVerificationOK", "CarrierSlotMapNotReadToSlotMapWaitingForHost", "CarrierSlotMapWaitingForHostToSlotMapVerificationOK", "CarrierSlotMapWaitingForHostToSlotMapVerificationFailed",
    "CarrierNotAccessedToInAccess", "CarrierInAccessToCarrierComplete", "CarrierInAccessToCarrierStopped", "CarrierDeleted", "CarrierIDReadFail", "CarrierUnknownID", "CarrierDuplicateID", "CarrierLocationChanged", "BufferCapacityChanged",
    "PJNoStateToQueued", "PJQueuedToSettingUp", "PJSettingUpToWaitingForStart", "PJSettingUpToProcessing", "PJWaitingForStartToProcessing", "PJProcessingToProcessComplete", "PJProcessCompleteToNoState", "PJExecutingToPausing", "PJPausingToPaused", "PJPauseToExecuting",
    "PJExecutingToStopping", "PJPauseToStopping", "PJExecutingToAborting", "PJStoppingToAborting", "PJPauseToAborting", "PJAbortingToNoState", "PJStoppingToNoState", "PJQueuedToNoState",
    "CJNoStateToQueued", "CJQueuedToNoState", "CJQueuedToSelected", "CJSelectedToQueued", "CJSelectedToExecuting", "CJSelectedToWaitingForStart", "CJWaitingForStartToExecuting", "CJExecutingToPaused", "CJPausedToExecuting", "CJExecutingToCompleted", "CJActiveToStopped", "CJActiveToAborted", "CJCompletedToNoState",
    "SubstNoStateToAtSource", "SubstAtSourceToAtWork", "SubstAtWorkToAtSource", "SubstAtWorkToAtWork", "SubstAtWorkToAtDestination", "SubstAtDestinationToAtWork", "SubstRemoved",
    "SubstNeedsProcessingToInProcess", "SubstNeedsProcessingToProcessed", "SubstNeedsProcessingToAborted", "SubstNeedsProcessingToStopped", "SubstNeedsProcessingToRejected", "SubstNeedsProcessingToLost", "SubstNeedsProcessingToSkipped",
    "SubstInProcessToNeedsProcessing", "SubstInProcessToProcessed", "SubstInProcessToAborted", "SubstInProcessToStopped", "SubstInProcessToRejected", "SubstInProcessToLost", "SubstInProcessToSkipped",
    "SubstNotConfirmedToConfirmed", "SubstNotConfirmedToWaitingForHost", "SubstWaitingForHostToConfirmed", "SubstWaitingForHostToConfirmationFailed", "SubstLocOccupied", "SubstLocUnoccupied",
    "EPTStateChanged", "CarrierNoStateToIDVerificationFailed", "SubstAtDestinationToAtSource" };

// ================ 상태 ================
typedef std::vector<std::string> Names;
enum { OutOfService, PortBlocked, ToLoad, ToUnload }; const Names TransferName = { "OutOfService", "TransferBlocked", "ReadyToLoad", "ReadyToUnload" };
enum { NotRead, Waiting, Ok, Failed }; const Names IdName = { "IDNotRead", "IDWaitingForHost", "IDVerificationOK", "IDVerificationFailed" }, SlotName = { "SlotMapNotRead", "SlotMapWaitingForHost", "SlotMapVerificationOK", "SlotMapVerificationFailed" }, AccessName = { "NotAccessed", "InAccess", "CarrierComplete", "CarrierStopped" };
enum { Queued, SettingUp, WaitStart, Processing, Complete, Pausing = 6, Paused, Stopping, Aborting }; const Names PjName = { "Queued", "SettingUp", "WaitingForStart", "Processing", "ProcessComplete", "", "Pausing", "Paused", "Stopping", "Aborting", "Stopped", "Aborted" };
enum { CQueued, CSelected, CWaitStart, CExecuting, CPaused, CCompleted }; const Names CjName = { "Queued", "Selected", "WaitingForStart", "Executing", "Paused", "Completed" };
const Names WhereName = { "AtSource", "AtWork", "AtDestination" }, ProcName = { "NeedsProcessing", "InProcess", "Processed", "Aborted", "Stopped", "Rejected", "Lost", "Skipped" }, ReadName = { "NotConfirmed", "WaitingForHost", "Confirmed", "ConfirmationFailed" }, EptName = { "Idle", "Busy", "Blocked" }, UseName = { "PRODUCT", "TEST", "FILLER" };

typedef std::vector<std::pair<std::string, Item> > Attrs; struct Port; struct CJob;
struct Carrier { std::string id, loc, usage; int idStatus = 0, slotStatus = 0, access = 0, reason = 0, capacity = 0, count = -1; Port* port = 0; bool present = false, canceled = false; std::vector<int> map, hostMap; Names lots, substs; int64 at = 0; }; // map: 읽기 전에는 비어 있다. count: 장비가 따로 알려 준 기판 수. at: 도착 순서
typedef std::shared_ptr<Carrier> CarrierP;
struct Port { int id = 0, transfer = ToLoad, before = -1; std::string loc; bool automatic = false, reserved = false, associated = false, present = false, noId = false; std::string twin; CarrierP carrier; }; // twin: 이 포트에서 읽었지만 다른 자리에 이미 있는 번호
struct Material { std::string id; std::vector<int> slots; };
struct PJob { std::string id, recipe; int state = Queued, prev = 0, kind = 13, method = 1, order = 1; bool automatic = true, told = false, asked = false; Names late; std::vector<Material> mat; Attrs vars; std::vector<int64> pause; std::shared_ptr<CJob> ctl; };
typedef std::shared_ptr<PJob> PJobP;
struct CJob { std::string id, plan; int state = CQueued, order = 1, ending = 0; bool automatic = true, held = false; Names carriers, jobs; std::map<std::string, int> done; std::vector<int64> pause; Item spec = Item::L(), out = Item::L(), outByStatus = Item::L(); };
typedef std::shared_ptr<CJob> CJobP;
struct Subst { std::string id, loc, lot, source, dest, read; int where = 0, proc = 0, idStatus = 0, type = 0, use = 0, quality = 0; std::vector<std::array<std::string, 3> > history; }; // type 0 웨이퍼 1 디스크 2 평판 3 마스크, use 0 제품 1 시험 2 채움, quality 품질 구분(뜻은 고객사가 정함)
typedef std::shared_ptr<Subst> SubstP;
struct Ept { int state = 0, type = 0, reason = 0; std::string task, text; int64 since = monotonicMs(); };

/// 이름으로 찾는 목록. 들어온 순서를 지킨다
template<class T> struct Table
{
    std::vector<std::shared_ptr<T> > all;
    std::shared_ptr<T> find(const std::string& id) const { for (const auto& x : all) if (x->id == id) return x; return 0; }
    void remove(const std::shared_ptr<T>& x) { all.erase(std::remove(all.begin(), all.end(), x), all.end()); }
};

// ================ 공통 ================
struct Err { int code, port = 0; std::string text; Err(int c, const std::string& t = ""); };
struct Refuse : Error { Err e; explicit Refuse(const Err& x) : Error(x.text), e(x) {} };
typedef std::vector<Err> Errors;
Err::Err(int c, const std::string& t) : code(c)
{
    static const std::map<int, const char*> names = { { 3, "UNKNOWN OBJECT INSTANCE" }, { 4, "UNKNOWN ATTRIBUTE NAME" }, { 5, "READ-ONLY ATTRIBUTE" }, { 6, "UNKNOWN OBJECT TYPE" }, { 7, "INVALID ATTRIBUTE VALUE" }, { 10, "VALIDATION ERROR" }, { 11, "OBJECT IDENTIFIER IN USE" }, { 12, "PARAMETERS IMPROPERLY SPECIFIED" }, { 13, "INSUFFICIENT PARAMETERS SPECIFIED" }, { 14, "UNSUPPORTED OPTION REQUESTED" }, { 15, "BUSY" }, { 16, "NOT AVAILABLE FOR PROCESSING" }, { 17, "COMMAND NOT VALID FOR CURRENT STATE" }, { 21, "RECIPE SPECIFICATION RELATED ERROR" }, { 24, "FAILED DUE TO LACK OF MATERIAL" }, { 29, "UNKNOWN EVENT" }, { 48, "LOAD PORT DOES NOT EXIST" }, { 49, "LOAD PORT ALREADY IN USE" } };
    auto n = names.find(c); text = Equipment::ascii((n == names.end() ? "ERROR" : n->second) + (t.empty() ? "" : ": " + t));
}
Refuse no(int code, const std::string& text = "") { return Refuse(Err(code, text)); }
int asInt(int64 v) { return v < INT32_MIN || v > INT32_MAX ? -1 : (int)v; } // 너무 큰 수가 잘려서 맞는 값처럼 보이지 않게 한다
int num(const Item& i) { return i.count() == 0 ? 0 : asInt(i.integer()); }
Item n1(int v) { return Item::U1(v); }
template<class C, class F> Item listOf(const C& c, F f) { std::vector<Item> r; for (const auto& x : c) r.push_back(f(x)); return Item::List(std::move(r)); }
Item names(const Names& s) { return listOf(s, [](const std::string& x) { return Item::A(x); }); }
Names textsOf(const Item& l) { Names r; for (const auto& x : l.needList().items()) r.push_back(x.text()); return r; }
std::vector<int> intsOf(const Item& l) { std::vector<int> r; for (const auto& x : l.needList().items()) r.push_back(asInt(x.integer())); return r; }
Item errs(const Errors& e) { return listOf(e, [](const Err& x) { return Item::L(Item::U2(x.code), Item::A(x.text)); }); }
Item ack(const Errors& e) { return Item::L(Item::Bool(e.empty()), errs(e)); }
int caAck(int code) { return code == 14 ? 1 : code == 15 || code == 16 || code == 17 || code == 49 ? 2 : 3; }
int svcAck(int code) { return code == 14 ? 1 : code == 15 || code == 16 || code == 17 ? 2 : code == 10 ? 5 : code == 3 || code == 6 ? 6 : 3; } // S14F20: 0 했음, 1 없는 서비스, 2 지금 불가, 3 값이 틀림, 5 거절, 6 없는 개체
template<class T, class V> bool has(const std::vector<T>& l, const V& v) { return std::find(l.begin(), l.end(), v) != l.end(); }
Errors reasons(const HostRequest& q) // 장비 프로그램이 거절한 이유들. errors: [{ code, text, port }]. 없으면 text 하나
{
    Errors e; for (const auto& x : q.errors) { Err r(10); if (const Json* c = x.find("code")) r.code = asInt(c->integer()); if (const Json* t = x.find("text")) r.text = Equipment::ascii(t->text()); if (const Json* p = x.find("port")) r.port = asInt(p->integer()); e.push_back(r); } if (e.empty()) e.push_back(Err(10, q.text.empty() ? "REJECTED BY EQUIPMENT" : q.text)); return e;
}
template<class F> bool attempt(Errors& e, F f) { try { f(); return true; } catch (const Refuse& r) { e.push_back(r.e); return false; } } // 해 보고 거절되면 이유를 모은다
// E39 개체 이름 규칙: 1~80자, 화면에 보이는 영문·숫자·기호, 일부 기호 제외
const std::string& needName(const std::string& s) { if (s.empty() || s.size() > 80 || s.find_first_of(">:?*~") != std::string::npos || s[0] == ' ' || s.back() == ' ') throw no(7, "OBJID"); for (char c : s) if ((byte)c < 32 || (byte)c > 126) throw no(7, "OBJID"); return s; }

std::string slotLoc(const std::string& carrier, int slot) { char b[16]; std::snprintf(b, sizeof b, ".%02d", slot); return carrier + b; }
bool isSlotOf(const std::string& loc, const Carrier& c) { int64 n; return starts(loc, c.id + ".") && parseInt(loc.substr(c.id.size() + 1), n) && n >= 1 && n <= std::max(c.capacity, 1) && loc == slotLoc(c.id, (int)n); }
int slotsOf(const Carrier& c) { return !c.present || c.slotStatus != Ok ? 0 : !c.map.empty() ? (int)c.map.size() : c.capacity; } // 기판을 넣고 뺄 수 있는 칸 수. 슬롯 확인이 끝나야 쓸 수 있다
bool filled(int slot) { return slot == 2 || slot == 3; }
int countOf(const Carrier& c) { return c.count >= 0 ? c.count : (int)std::count_if(c.map.begin(), c.map.end(), filled); }
std::vector<int> missing(const Carrier& c, const std::vector<int>& slots) { std::vector<int> r; if (!c.map.empty()) for (int s : slots) if (s < 1 || s > (int)c.map.size() || !filled(c.map[s - 1])) r.push_back(s); return r; } // 읽은 결과가 없으면 따지지 않는다
std::string commas(const std::vector<int>& v) { Names s; for (int x : v) s.push_back(str(x)); return join(s, ","); }
bool exec(const PJob& j) { return j.state >= SettingUp && j.state <= Processing; }
bool halted(const PJob& j) { return j.state == Pausing || j.state == Paused; }
Json plain(const Item& i) { return i.isList() ? i.toJson() : Json(i.text()); }
std::vector<int64> eventIds(const Item& l) { std::vector<int64> r; if (l.isList()) for (const auto& x : l.items()) r.push_back(x.integer()); else if (l.count() > 0) r.push_back(l.integer()); return r; } // 목록이 아니라 값 하나로 오는 서버도 받는다

// ---- 장비 프로그램이 준 값 읽기 ----
std::string S(const Json& d, const char* k) { const Json* v = d.find(k); if (!v) throw Error(std::string("'") + k + "' 값이 필요합니다"); return v->text(); }
std::string S(const Json& d, const char* k, const std::string& def) { const Json* v = d.find(k); return v ? v->text() : def; }
int I(const Json& d, const char* k) { int64 n; const std::string s = S(d, k); if (!parseInt(s, n) || n < INT32_MIN || n > INT32_MAX) throw Error(std::string("'") + k + "' 값이 정수가 아님: " + s); return (int)n; }
int I(const Json& d, const char* k, int def) { return d.find(k) ? I(d, k) : def; }
bool yes(const Json& d, const char* k) { const std::string s = S(d, k); return s == "1" || same(s, "true"); }
bool yes(const Json& d, const char* k, bool def) { return d.find(k) ? yes(d, k) : def; }
std::vector<Json> arr(const Json& d, const char* k) { const Json* v = d.find(k); std::vector<Json> r; if (!v) return r; if (!v->isString()) return v->items(); for (const auto& x : split(v->text(), ',')) if (!x.empty()) r.push_back(trim(x)); return r; }
Names textsOf(const Json& d, const char* k) { Names r; for (const auto& x : arr(d, k)) r.push_back(x.text()); return r; }
int pick(const std::string& s, const Names& names) { int64 n; if (parseInt(s, n) && n >= 0 && n < (int64)names.size()) return (int)n; for (std::size_t i = 0; i < names.size(); i++) if (same(names[i], s)) return (int)i; throw Error("모르는 값 '" + s + "'. 가능한 값: " + join(names, ", ")); }
bool mapOf(const Json& d, const char* k, std::vector<int>& map) { const Json* v = d.find(k); if (!v) return false; map.clear(); if (v->isString() && v->text().find(',') == std::string::npos) for (char c : v->text()) map.push_back(c - '0'); else for (const auto& x : arr(d, k)) map.push_back(asInt(x.integer())); return true; } // "3331" 또는 [3,3,3,1]

// ---- 장비 프로그램에 알리는 모양 ----
Json portJson(const Port& p) { return Json::object({ { "port", p.id }, { "location", p.loc }, { "transfer", p.transfer }, { "transferName", TransferName[p.transfer] }, { "auto", p.automatic }, { "reserved", p.reserved }, { "associated", p.associated }, { "present", p.present }, { "carrier", p.carrier ? p.carrier->id : "" } }); }
Json carrierJson(const Carrier& c) { return Json::object({ { "carrier", c.id }, { "port", c.port ? c.port->id : 0 }, { "location", c.loc }, { "present", c.present }, { "idStatus", c.idStatus }, { "slotMapStatus", c.slotStatus }, { "access", c.access }, { "canceled", c.canceled }, { "slotMap", c.map }, { "hostSlotMap", c.hostMap }, { "lots", c.lots }, { "substrates", c.substs }, { "usage", c.usage }, { "count", countOf(c) } }); }
Json jobJson(const PJob& j)
{
    Json mat = Json::array(), pars = Json::array(); for (const auto& x : j.mat) mat.add(Json::object({ { "id", x.id }, { "slots", x.slots } })); for (const auto& x : j.vars) pars.add(Json::object({ { "name", x.first }, { "value", plain(x.second) } }));
    return Json::object({ { "kind", "pj" }, { "job", j.id }, { "state", j.state }, { "stateName", PjName[j.state] }, { "recipe", j.recipe }, { "method", j.method }, { "auto", j.automatic }, { "format", j.kind }, { "order", j.order }, { "materials", mat }, { "params", pars }, { "control", j.ctl ? j.ctl->id : "" } });
}
Json jobJson(const CJob& c) { return Json::object({ { "kind", "cj" }, { "job", c.id }, { "state", c.state }, { "stateName", CjName[c.state] }, { "jobs", c.jobs }, { "carriers", c.carriers }, { "order", c.order }, { "auto", c.automatic }, { "plan", c.plan }, { "outByStatus", c.outByStatus.toJson() }, { "ending", c.ending } }); }
Json substJson(const Subst& s) { return Json::object({ { "substrate", s.id }, { "location", s.loc }, { "lot", s.lot }, { "source", s.source }, { "destination", s.dest }, { "where", s.where }, { "process", s.proc }, { "idStatus", s.idStatus }, { "read", s.read }, { "type", s.type }, { "usage", s.use }, { "quality", s.quality } }); }

Item mapItem(const std::vector<int>& m) { return listOf(m, n1); }
Item content(const Carrier& c) { std::vector<Item> r; for (std::size_t i = 0; i < std::max(c.lots.size(), c.substs.size()); i++) r.push_back(Item::L(Item::A(i < c.lots.size() ? c.lots[i] : ""), Item::A(i < c.substs.size() ? c.substs[i] : ""))); return Item::List(r); }
Item history(const Subst& s) { return listOf(s.history, [](const std::array<std::string, 3>& h) { return Item::L(Item::A(h[0]), Item::A(h[1]), Item::A(h[2])); }); }
Item recipeVars(const PJob& j) { return listOf(j.vars, [](const std::pair<std::string, Item>& v) { return Item::L(Item::A(v.first), v.second); }); }
Item materials(const PJob& j) { return listOf(j.mat, [](const Material& x) { return Item::A(x.id); }); }

void readAttrs(Carrier& c, const Item& list)
{
    for (const auto& a : list.needList().items())
    {
        a.needList(2); const Item& v = a[1]; const std::string k = a[0].text();
        if (k == "Capacity") { const int64 n = v.integer(); if (n < 1 || n > 255) throw no(7, "Capacity"); c.capacity = (int)n; }
        else if (k == "SubstrateCount") {} else if (k == "Usage") c.usage = v.text();
        else if (k == "SlotMap") { if (v.isList()) c.hostMap = intsOf(v); else { c.hostMap.clear(); for (int i = 0; i < v.count(); i++) c.hostMap.push_back(asInt(v.integer(i))); } for (int x : c.hostMap) if (x < 0 || x > 5) throw no(7, "SlotMap"); }
        else if (k == "ContentMap") { c.lots.clear(); c.substs.clear(); std::set<std::string> seen; for (const auto& x : v.needList().items()) { x.needList(2); c.lots.push_back(x[0].text()); c.substs.push_back(x[1].text()); } for (const auto& x : c.substs) if (!x.empty()) { if (!seen.insert(x).second) throw no(7, "ContentMap HAS DUPLICATE SUBSTID"); needName(x); } }
        else throw no(4, k);
    }
}
PJobP readJob(const Item& id, const Item& kind, const Item& mat, const Item& rcp, const Item& start, const Item& pause)
{
    auto j = std::make_shared<PJob>(); j->id = id.text(); j->automatic = start.count() == 0 || start.integer() != 0; j->pause = eventIds(pause); j->kind = kind.type() == Fmt::A && kind.count() == 1 && (kind.raw()[0] < '0' || kind.raw()[0] > '9') ? (byte)kind.raw()[0] : asInt(kind.integer());
    for (const auto& x : mat.needList().items()) { Material y; if (x.isList()) { x.needList(2); y.id = x[0].text(); y.slots = intsOf(x[1]); } else y.id = x.text(); j->mat.push_back(y); }
    rcp.needList(3); j->method = asInt(rcp[0].integer()); j->recipe = rcp[1].text(); for (const auto& x : rcp[2].needList().items()) { x.needList(2); j->vars.push_back({ x[0].text(), x[1] }); } return j;
}
// 조건 검색. 서버가 준 값(want)이 장비 값(v)과 0 같다, 1 다르다, 2 작다, 3 작거나 같다, 4 크다, 5 크거나 같다, 6 장비 값 목록에 들어 있다, 7 들어 있지 않다
bool match(const Item& v, const Item& want, int64 rel)
{
    if (rel == 6 || rel == 7) { bool in = !v.isList() && match(v, want, 0); if (v.isList()) for (const auto& x : v.items()) in = in || match(x, want, 0); return (rel == 6) == in; } int c; double a, b; auto number = [](const Item& i, double& d) { return i.count() == 1 && parseReal(i.text(), d); };
    if (v.isList() || want.isList()) c = Item::encode(v) == Item::encode(want) ? 0 : 1; else if (number(v, a) && number(want, b)) c = a < b ? -1 : a > b ? 1 : 0; else c = v.text().compare(want.text());
    switch (rel) { case 0: return c == 0; case 1: return c != 0; case 2: return c > 0; case 3: return c >= 0; case 4: return c < 0; case 5: return c <= 0; default: throw no(7, "ATTRRELN"); }
}
const Names CjCommand = { "start", "pause", "resume", "cancel", "deselect", "stop", "abort", "hoq", "select" };
const Names Progress = { "settingUp", "setupDone", "processing", "processComplete", "complete", "paused", "stopped", "aborted" };
const Names Cmds = { "carrierComing", "carrierPlaced", "carrierRemoved", "carrierId", "slotMap", "carrierAccess", "carrierMoved", "carrierAction", "readyToLoad", "readyToUnload", "portService", "portAccess", "portReserve", "pjCreate", "pjState", "pjCommand", "cjCreate", "cjCommand", "substCreate", "substMove", "substAtSource", "substProcess", "substId", "substConfirm", "substRemove", "ept", "gem300", "carrierStatus", "carrierUsage", "carrierOutStart", "materialArrived", "substState", "restore", "forget", "object" };
} // namespace

void registerGem300(Config& c)
{
    Gem300Config& g = c.gem300; if (!g.enabled || !g.vars.empty()) return; int64 n = 0; auto number = [&n](const std::map<std::string, int64>& given, const std::string& name, int64 base) { n++; auto i = given.find(name); return i != given.end() ? i->second : base + n; };
    for (const char* x : VarList) { const bool now = *x == '*'; const auto a = split(x + (now ? 1 : 0), ':'); VarDef v; v.id = g.vars[a[0]] = number(g.variableIds, a[0], g.varBase); v.name = a[0]; v.type = a[1]; v.builtin = now ? "g300:" + a[0] : ""; c.variables.push_back(v); } n = 0;
    for (const char* x : EventList) { EventDef v; v.id = g.events[x] = number(g.eventIds, x, g.eventBase); v.name = x; c.events.push_back(v); }
}

struct Gem300::Impl
{
    typedef std::vector<std::pair<const char*, Val> > Named; typedef std::vector<std::pair<std::string, Attrs> > ObjectList;
    Equipment& g; const Gem300Config& cfg; std::vector<std::unique_ptr<Port> > ports; Table<Carrier> carriers; Table<PJob> pjs; Table<CJob> cjs; Table<Subst> substs; Names outs, spots, places; std::set<std::string> came; std::map<std::string, Ept> epts; int64 arrivals = 0; int mtrlOrder = 1; bool busy = false, quiet = false; std::deque<int64> hits; // outs: 내보내기로 한 캐리어, spots: 캐리어 한 개가 놓이는 자리, places: 기판 자리, came: 장비 프로그램이 왔다고 알려 준 자재, quiet: 서버에 알리지 않음, hits: 처리 중에 난 이벤트

    Impl(Equipment& e, const Config& c) : g(e), cfg(c.gem300)
    {
        places = cfg.locations; for (const auto& m : cfg.eptModules) epts[m]; for (const auto& d : cfg.loadPorts) { std::unique_ptr<Port> p(new Port); bool on = d.inService; p->automatic = d.automatic; auto s = g.saved.ports.find(d.id); if (s != g.saved.ports.end()) { on = s->second.first; p->automatic = s->second.second; } p->id = d.id; p->loc = d.location.empty() ? "LP" + str(d.id) : d.location; p->transfer = on ? ToLoad : OutOfService; ports.push_back(std::move(p)); }
    }

    void fire(const std::string& ev, const Named& kv) { if (quiet) return; Values v; for (const auto& x : kv) v.push_back({ cfg.vars.at(x.first), x.second }); g.sendEvent(cfg.events.at(ev), v); }
    void tell(const char* what, Json d, const std::string& action) { g.notify(what, d.set("action", action)); }
    /// 상태를 바꾸는 일은 모두 여기를 거친다. 일이 끝나면 걸려 있던 멈춤을 처리하고, 할 수 있는 만큼 다음 단계로 진행시킨다.
    template<class F> auto work(F act) -> decltype(act())
    {
        Lock l(g.sync); if (busy) return act(); busy = true; struct End { Impl& i; ~End() { i.hits.clear(); i.busy = false; } } end{ *this }; decltype(act()) r{}; std::exception_ptr failed; try { r = act(); } catch (...) { failed = std::current_exception(); }
        while (true) if (!hits.empty()) { const int64 ce = hits.front(); hits.pop_front(); pauseBy(ce); } else if (!step()) break; if (failed) std::rethrow_exception(failed); return r;
    }
    /// 서버 요청 처리. 상태 변경 → 응답 → 이벤트 순서를 지킨다.
    template<class F> void host(const Message& m, F act) { struct Hold { Equipment& g; explicit Hold(Equipment& e) : g(e) { g.hold(); } ~Hold() { g.release(); } } h(g); g.replyTo(m, work(act)); }
    void needRemote() { if (g.control() != Control::OnlineRemote && !cfg.acceptInLocal) throw no(17, "EQUIPMENT IS NOT IN REMOTE"); }
    /// 장비 프로그램에 물어보고 이어서 처리한다. 거절이면 그 이유들, 수락이면 빈 목록.
    void confirm(const Message& m, const std::string& what, const Json& d, const std::function<void(const Errors&)>& next)
    {
        if (!cfg.confirmJobs) { next(Errors()); return; } g.askProgram(what, d, [this, m, next](int code, HostRequest& q) { try { next(code == 0 ? Errors() : reasons(q)); } catch (const std::exception& e) { g.say(m.name() + " 처리 실패: " + e.what()); g.refuse(m); } });
    }

    /// 서버 요청 하나를 처리한다. 설정의 askFirst에 있는 메시지면 맞는지 먼저 보고(check) 장비 프로그램에 물어본 뒤에 실행하고(act), 답은 done(접수 코드, 이유들)으로 만든다.
    void decide(const Message& m, const std::string& what, const std::function<Json(Errors&)>& check, const std::function<int(Errors&)>& act, const std::function<Item(int, const Errors&)>& done)
    {
        auto finish = [this, m, act, done](int code) { host(m, [&] { Errors e; int a = 0; attempt(e, [&] { needRemote(); a = act(e); }); return done(e.empty() && code != 0 ? code : a, e); }); };
        if (!g.asks(m)) { finish(0); return; } Errors e; Json d; { Lock l(g.sync); attempt(e, [&] { needRemote(); d = check(e); }); } if (!e.empty()) { g.replyTo(m, done(0, e)); return; }
        g.askProgram(what, d, [this, m, finish, done](int code, HostRequest& q) { try { if (code == 0 || (code == 4 && m.stream == 3)) finish(code); else g.replyTo(m, done(code, reasons(q))); } catch (const std::exception& x) { g.say(m.name() + " 처리 실패: " + x.what()); g.refuse(m); } });
    }

    // ================ 로드포트 ================
    Port* portAt(int id) { for (const auto& p : ports) if (p->id == id) return p.get(); return 0; }
    Port& needPort(int id) { Port* p = portAt(id); if (!p) throw no(48, str(id)); return *p; }
    void tellPort(const Port& p) { g.notify("port", portJson(p)); }
    static std::string cidOf(const Port& p) { return p.carrier ? p.carrier->id : ""; }
    void setTransfer(Port& p, int to)
    {
        p.before = -1; const int from = p.transfer; if (from == to) return; p.transfer = to; auto f = [&](const std::string& ev) { fire(ev, { { "PortID", p.id }, { "PortTransferState", to }, { "CarrierID", cidOf(p) } }); };
        if (to == OutOfService) f("PortInServiceToOutOfService");
        else if (from == OutOfService) { f("PortOutOfServiceToInService"); if (to == PortBlocked) f("PortInServiceToTransferBlocked"); else { f("PortInServiceToTransferReady"); f("PortTransferReadyTo" + TransferName[to]); } }
        else f("Port" + TransferName[from] + "To" + TransferName[to]); tellPort(p);
    }
    void savePort(const Port& p) { g.saved.ports[p.id] = std::make_pair(p.transfer != OutOfService, p.automatic); g.saveNow(); }
    void setService(Port& p, bool on) { if (on == (p.transfer != OutOfService)) return; setTransfer(p, !on ? OutOfService : p.present ? PortBlocked : ToLoad); savePort(p); }
    void setAccess(Port& p, bool automatic) { if (p.automatic == automatic) return; p.automatic = automatic; fire(automatic ? "PortManualToAuto" : "PortAutoToManual", { { "PortID", p.id }, { "PortAccessMode", automatic ? 1 : 0 } }); savePort(p); tellPort(p); }
    void setReserve(Port& p, bool on) { if (p.reserved == on) return; p.reserved = on; fire(on ? "PortNotReservedToReserved" : "PortReservedToNotReserved", { { "PortID", p.id }, { "PortReservationState", on ? 1 : 0 }, { "CarrierID", cidOf(p) } }); tellPort(p); }
    void attach(Port& p, const CarrierP& c, bool here = true) { const bool had = p.associated; if (here) c->port = &p; if (had && p.carrier == c) return; p.carrier = c; p.associated = true; fire(had ? "PortAssociatedToAssociated" : "PortNotAssociatedToAssociated", { { "PortID", p.id }, { "CarrierID", c->id }, { "PortAssociationState", 1 } }); tellPort(p); } // here=false: 캐리어는 아직 다른 자리에 있고 포트만 잡아 둔다
    void detach(Port& p, const std::string& cid) { if (!p.associated) return; p.associated = false; p.carrier = 0; fire("PortAssociatedToNotAssociated", { { "PortID", p.id }, { "CarrierID", cid }, { "PortAssociationState", 0 } }); tellPort(p); }

    // ================ 캐리어 ================
    CarrierP needCarrier(const std::string& id) { auto c = carriers.find(id); if (!c) throw no(3, id); return c; }
    static Named values(const Carrier& c) { return { { "PortID", c.port ? c.port->id : 0 }, { "CarrierID", c.id }, { "CarrierIDStatus", c.idStatus }, { "CarrierAccessingStatus", c.access }, { "CarrierLocationID", c.loc }, { "SlotMapStatus", c.slotStatus }, { "SlotMap", mapItem(c.map) }, { "ContentMap", content(c) }, { "CarrierReason", c.reason }, { "CarrierUsage", c.usage } }; }
    void tellCarrier(const Carrier& c, const std::string& action) { tell("carrier", carrierJson(c), action); }
    void fireIf(const std::string& ev, const Named& kv) { if (cfg.events.count(ev)) fire(ev, kv); } // 장비 프로그램이 상태를 직접 정하면 표준에 없는 순서로 바뀔 수 있다. 그런 것은 보고하지 않는다
    void setId(Carrier& c, int to, bool created = false) { static const char* const action[] = { "expected", "idWaiting", "idOk", "idFailed" }; const std::string from = created ? "NoState" : IdName[c.idStatus]; c.idStatus = to; fireIf("Carrier" + from + "To" + IdName[to], values(c)); tellCarrier(c, action[to]); }
    void setSlot(Carrier& c, int to, int reason) { static const char* const action[] = { "", "slotMapWaiting", "slotMapOk", "slotMapFailed" }; const std::string from = SlotName[c.slotStatus]; c.slotStatus = to; c.reason = reason; if (to == Ok && c.map.empty()) c.map = c.hostMap; fireIf("Carrier" + from + "To" + SlotName[to], values(c)); if (to == Ok) makeSubsts(c); tellCarrier(c, action[to]); }
    void setCarrierAccess(Carrier& c, int to) { if (to == 1 ? c.access != 0 : c.access != 1 || to == 0) throw no(17, "CARRIER ACCESS " + AccessName[c.access]); const std::string from = AccessName[c.access]; c.access = to; fire("Carrier" + from + "To" + AccessName[to], values(c)); tellCarrier(c, "access"); }
    CarrierP newCarrier(const std::string& id) { needName(id); auto c = std::make_shared<Carrier>(); c->id = id; c->capacity = cfg.slots; c->at = ++arrivals; carriers.all.push_back(c); return c; }
    void drop(const CarrierP& c)
    {
        carriers.remove(c); came.erase(c->id); for (const auto& j : pjs.all) for (const auto& x : j->mat) if (x.id == c->id) j->asked = false; outs.erase(std::remove(outs.begin(), outs.end(), c->id), outs.end()); const auto inside = substs.all; for (const auto& s : inside) if (isSlotOf(s->loc, *c)) removeSubst(s); fire("CarrierDeleted", values(*c)); for (const auto& p : ports) if (p->carrier == c) p->carrier = 0; tellCarrier(*c, "deleted");
    }
    bool here(const std::string& cid) { const auto c = carriers.find(cid); return c && (c->present || (c->port && !c->port->noId)); } // 알리기만 했거나, 예약된 포트에 놓였지만 번호가 정해지지 않은 캐리어는 아직 온 것이 아니다
    CarrierP byIdOrPort(const std::string& cid, int ptn) { return !cid.empty() ? carriers.find(cid) : needPort(ptn).carrier; }

    Json carrierRequest(const std::string& action, const std::string& cid, int ptn, const Item& attrs) // 장비 프로그램에 물어볼 때 보여 주는 내용
    {
        Carrier c; readAttrs(c, attrs); Port* p = portAt(ptn); const CarrierP k = cid.empty() ? p ? p->carrier : CarrierP() : carriers.find(cid); if (!p && k) p = k->port; return Json::object({ { "action", action }, { "carrier", k ? k->id : cid }, { "port", p ? p->id : ptn }, { "location", p ? p->loc : k ? k->loc : "" }, { "slotMap", c.hostMap }, { "lots", c.lots }, { "substrates", c.substs }, { "usage", c.usage } });
    }
    /// 캐리어 요청(S3F17, 또는 작업자가 화면에서 한 것). 돌려주는 값은 CAACK: 0 했음, 4 접수했고 끝나면 이벤트로 알림. dry면 할 수 있는지만 본다.
    int carrierAction(const std::string& action, const std::string& cid, int ptn, const Item& attrs, bool dry = false)
    {
        CarrierP c; Carrier probe; readAttrs(probe, attrs); const std::string a = upper(action); // 속성이 틀렸으면 아무것도 바꾸지 않고 거절
        if (a == "BIND")
        {
            Port& p = needPort(ptn); needName(cid); if (p.transfer == OutOfService) throw no(17, "PORT OUT OF SERVICE"); if (p.associated || p.present) throw no(49); c = carriers.find(cid); if (c && (c->present || c->port)) throw no(11, cid); if (dry) return 0;
            if (!c) { c = newCarrier(cid); readAttrs(*c, attrs); setId(*c, NotRead, true); } else readAttrs(*c, attrs); attach(p, c); setReserve(p, true); return 0;
        }
        if (a == "CANCELBIND") { c = byIdOrPort(cid, ptn); if (!c) throw no(3, cid); if (!c->port || c->present) throw no(17); if (dry) return 0; Port& p = *c->port; drop(c); detach(p, c->id); setReserve(p, false); return 0; }
        if (a == "CARRIERNOTIFICATION") { needName(cid); if (carriers.find(cid)) throw no(11, cid); if (dry) return 0; c = newCarrier(cid); readAttrs(*c, attrs); setId(*c, NotRead, true); return 0; }
        if (a == "CANCELCARRIERNOTIFICATION") { c = needCarrier(cid); if (c->present || c->port) throw no(17); if (dry) return 0; drop(c); return 0; }
        if (a == "PROCEEDWITHCARRIER")
        {
            c = byIdOrPort(cid, ptn); if (!cid.empty() && !here(cid)) { nameByHost(cid, ptn, attrs, Ok, dry); return 0; } if (Port* at = portAt(ptn)) if (c && at->present && c->id == at->twin) throw no(11, cid); if (!c) throw no(3, cid); if (!c->present) throw no(17, "CARRIER NOT AT EQUIPMENT");
            const bool byId = c->idStatus == Waiting; if (!byId && (c->idStatus != Ok || c->slotStatus != Waiting)) throw no(17); if (dry) return 0; readAttrs(*c, attrs); if (byId) setId(*c, Ok); else setSlot(*c, Ok, 0); return 0;
        }
        if (a == "CANCELCARRIER" || a == "CANCELCARRIERATPORT")
        {
            const bool byPort = a == "CANCELCARRIERATPORT"; c = byPort ? needPort(ptn).carrier : byIdOrPort(cid, ptn); if (Port* at = portAt(ptn)) if (c && at->present && (c->id == at->twin || (at->noId && c->port == at && !c->present))) c = 0; if (!byPort && !cid.empty() && !here(cid)) { c = nameByHost(cid, ptn, attrs, Failed, dry); if (dry) return 0; c->canceled = true; tellCarrier(*c, "cancel"); return 0; }
            if (!c) { Port* p = portAt(ptn); if (!p || !p->present || !p->noId) throw no(3, cid); if (dry) return 0; p->noId = false; g.notify("carrier", Json::object({ { "action", "cancel" }, { "carrier", "" }, { "port", p->id } })); return 0; }
            if (!c->present || c->access != 0) throw no(17); if (dry) return 0; if (c->idStatus == Waiting) setId(*c, Failed); else if (c->slotStatus == Waiting) setSlot(*c, Failed, c->reason); c->canceled = true; tellCarrier(*c, "cancel"); return 0;
        }
        if (a == "CARRIERRECREATE") // 내려놓지 않고 같은 캐리어를 다시 처리: 새로 올라온 것처럼 번호 읽기부터 다시
        {
            c = byIdOrPort(cid, ptn); if (!c) throw no(3, cid); if (!c->present || !c->port || c->access == 1 || inUse(*c)) throw no(17); if (dry) return 0; Port& p = *c->port; drop(c); c = newCarrier(c->id); readAttrs(*c, attrs); c->port = &p; setId(*c, NotRead, true); attach(p, c); if (p.transfer != PortBlocked) setTransfer(p, PortBlocked); tellCarrier(*c, "recreate"); return 0;
        }
        if (a == "CARRIERRELEASE") { c = byIdOrPort(cid, ptn); if (!c) throw no(3, cid); if (!c->present || c->access == 1) throw no(17); if (!dry) tellCarrier(*c, "release"); return 4; }
        if (a == "CARRIERIN") { needBuffer(); c = needCarrier(cid); if (!c->present || !c->port || c->idStatus != Ok) throw no(17); if (std::none_of(cfg.buffers.begin(), cfg.buffers.end(), [this](const BufferDef& b) { return room(b) > 0; })) throw no(16, "NO BUFFER SPACE"); if (!dry) tellCarrier(*c, "in"); return 4; }
        if (a == "CARRIEROUT") { needBuffer(); c = needCarrier(cid); if (ptn != 0) needPort(ptn); if (!c->present || c->port) throw no(17); if (has(outs, cid)) throw no(15); if (dry) return 0; outs.push_back(cid); Json d = carrierJson(*c); tell("carrier", d.set("toPort", ptn), "out"); return 4; }
        if (a == "CANCELCARRIEROUT") { needBuffer(); c = needCarrier(cid); if (!has(outs, cid)) throw no(17); if (dry) return 0; outs.erase(std::find(outs.begin(), outs.end(), cid)); for (const auto& p : ports) if (p->carrier == c && c->port != p.get()) { detach(*p, c->id); setReserve(*p, false); } tellCarrier(*c, "cancelOut"); return 0; }
        throw no(14, action);
    }
    /// 장비가 번호를 못 읽었거나 잘못 읽은 캐리어에 서버가 바른 번호를 준 경우. 그 번호로 새로 등록한다.
    CarrierP nameByHost(const std::string& cid, int ptn, const Item& attrs, int state, bool dry)
    {
        Port* p = portAt(ptn); if (!p || !p->present || !(p->noId || (p->carrier && p->carrier->idStatus == Waiting))) throw no(3, cid); needName(cid); CarrierP c = carriers.find(cid); if (c && (c->present || (c->port && c->port != p))) throw no(11, cid); if (dry) return 0; if (p->carrier && p->carrier != c) drop(CarrierP(p->carrier));
        const bool known = (bool)c; if (!known) c = newCarrier(cid); readAttrs(*c, attrs); c->present = true; c->loc = p->loc; c->port = p; c->at = ++arrivals; p->noId = false; p->twin.clear(); if (known && state == Failed) setId(*c, Waiting); setId(*c, state, !known); attach(*p, c); return c;
    }
    void needBuffer() { if (cfg.buffers.empty()) throw no(14, "NO INTERNAL BUFFER"); }
    const BufferDef* bufferOf(const std::string& loc) { for (const auto& b : cfg.buffers) if (loc == b.id || starts(loc, b.id + ".")) return &b; return 0; }
    int room(const BufferDef& b) { int n = b.capacity; for (const auto& c : carriers.all) if (c->present && bufferOf(c->loc) == &b) n--; return n; }
    Item bufferItem(const BufferDef& b) { const int f = room(b); return Item::L(Item::A(b.id), Item::A(b.type), n1(f), n1(b.capacity), n1(f)); }
    bool inUse(const Carrier& c) { for (const auto& j : pjs.all) if (j->state != Queued) for (const auto& m : j->mat) if (m.id == c.id) return true; return false; }

    void placed(Port& p)
    {
        if (p.present) throw no(49); if (p.transfer == OutOfService) throw no(17, "PORT OUT OF SERVICE"); setTransfer(p, PortBlocked); p.before = -1; p.present = true; p.noId = false; p.twin.clear(); fire("MaterialReceived", { { "PortID", p.id }, { "CarrierID", cidOf(p) } }); setReserve(p, false);
    }
    void readId(Port& p, const std::string& id)
    {
        if (!p.present) throw no(24, "NO CARRIER AT PORT"); const CarrierP bound = p.carrier; if (bound && bound->present) throw no(17, "CARRIER ID ALREADY READ"); p.twin.clear();
        if (id.empty()) { fire("CarrierIDReadFail", { { "PortID", p.id }, { "CarrierID", bound ? bound->id : "" } }); if (bound) { p.noId = false; bound->present = true; bound->loc = p.loc; setId(*bound, Waiting); } else { p.noId = true; fire("CarrierUnknownID", { { "PortID", p.id } }); } return; }
        needName(id); CarrierP c = carriers.find(id); if (c && (c->present || (c->port && c->port != &p))) { p.noId = true; p.twin = id; fire("CarrierDuplicateID", { { "PortID", p.id }, { "CarrierID", id } }); throw no(11, id); } if (bound && bound != c) drop(bound); // 예약된 번호와 다른 캐리어가 왔다
        const bool known = (bool)c; if (!known) c = newCarrier(id); c->present = true; c->loc = p.loc; c->port = &p; c->at = ++arrivals; p.noId = false; if (known) setId(*c, Ok); else setId(*c, Waiting, true); if (p.carrier != c) attach(p, c);
    }
    void readMap(Carrier& c, const std::vector<int>* map)
    {
        if (!c.present || c.idStatus != Ok) throw no(17, "CARRIER ID NOT VERIFIED"); if (c.slotStatus != NotRead) throw no(17, SlotName[c.slotStatus]); if (!map) { setSlot(c, Waiting, 2); return; } if (map->empty() || map->size() > 255) throw no(7, "SlotMap"); bool bad = false; for (int x : *map) { if (x < 0 || x > 5) throw no(7, "SlotMap"); bad = bad || x == 4 || x == 5 || x == 0; }
        c.map = *map; c.capacity = (int)map->size(); if (!bad && c.hostMap == *map) setSlot(c, Ok, 0); else setSlot(c, Waiting, bad ? 3 : c.hostMap.empty() ? 0 : 1); // 이유: 0 서버 확인 필요, 1 서버가 준 것과 다름, 2 읽기 실패, 3 비뚤어지거나 겹친 기판
    }
    void removed(Port& p, bool ready)
    {
        if (!p.present) throw no(24, "NO CARRIER AT PORT"); if (p.transfer != OutOfService) setTransfer(p, PortBlocked); p.before = -1; p.present = false; p.noId = false; p.twin.clear(); const CarrierP c = p.carrier; fire("MaterialRemoved", { { "PortID", p.id }, { "CarrierID", cidOf(p) } });
        if (c) { drop(c); detach(p, c->id); } if (ready && p.transfer == PortBlocked) setTransfer(p, ToLoad);
    }
    void moved(const CarrierP& c, const std::string& loc, bool ready)
    {
        if (!c->present) throw no(17, "CARRIER NOT AT EQUIPMENT"); if (c->loc == loc) return; Port* to = 0; for (const auto& p : ports) if (p->loc == loc && !to) to = p.get(); Port* from = c->port; const BufferDef *nb = bufferOf(loc), *ob = bufferOf(c->loc); if (!to && !nb && !has(spots, loc)) throw no(3, loc);
        if (to && to->carrier != c && (to->present || to->associated)) throw no(49); if (nb && nb != ob && room(*nb) < 1) throw no(16, "NO BUFFER SPACE"); if (!to && !nb) for (const auto& x : carriers.all) if (x->present && x->loc == loc) throw no(16, loc); c->loc = loc; c->port = to; fire("CarrierLocationChanged", values(*c)); if (from) { from->present = false; detach(*from, c->id); if (ready && from->transfer == PortBlocked) setTransfer(*from, ToLoad); }
        if (to) { to->present = true; to->noId = false; to->twin.clear(); if (to->transfer != OutOfService) setTransfer(*to, PortBlocked); attach(*to, c); setReserve(*to, false); outs.erase(std::remove(outs.begin(), outs.end(), c->id), outs.end()); } if (ob != nb) for (const BufferDef* b : { ob, nb }) if (b) fire("BufferCapacityChanged", { { "BufferPartitionInfo", bufferItem(*b) } });
    }

    // ================ 프로세스 잡 ================
    PJobP needPj(const std::string& id) { auto j = pjs.find(id); if (!j) throw no(3, id); return j; }
    void tellJob(const PJob& j, const std::string& action) { tell("job", jobJson(j), action); }
    Item idItems(const std::vector<int64>& v) { return listOf(v, [this](int64 x) { return g.idItem(x); }); }
    void firePj(const PJob& j, const std::string& ev, int state, int prev) { fire(ev, { { "PRJobID", j.id }, { "PRJobState", state }, { "PRJobPreviousState", prev }, { "PRRecipeID", j.recipe }, { "PRMtlNameList", materials(j) }, { "CtrlJobID", j.ctl ? j.ctl->id : "" }, { "PRMtlType", j.kind }, { "PRProcessStart", j.automatic }, { "PRRecipeMethod", j.method }, { "RecVariableList", recipeVars(j) }, { "PRPauseEvent", idItems(j.pause) } }); }
    void setPj(PJob& j, int to, const std::string& ev, const std::string& action) { const int from = j.state; j.state = to; firePj(j, ev, to, from); tellJob(j, action); }
    void endPj(const PJobP& j, int final, const std::string& ev) { const int from = j->state; j->state = final; pjs.remove(j); for (const auto& x : j->mat) if (std::none_of(pjs.all.begin(), pjs.all.end(), [&x](const PJobP& k) { return std::any_of(k->mat.begin(), k->mat.end(), [&x](const Material& y) { return y.id == x.id; }); })) came.erase(x.id); if (j->ctl) j->ctl->done[j->id] = final; firePj(*j, ev, final, from); tellJob(*j, "removed"); }
    Errors checkNew(const std::vector<PJobP>& list)
    {
        Errors e; if (list.empty()) e.push_back(Err(13)); if (pjs.all.size() + list.size() > (std::size_t)cfg.maxProcessJobs) e.push_back(Err(15, "NO SPACE FOR PROCESS JOB")); std::map<std::string, int> n; for (const auto& j : list) if (++n[j->id] == 2) e.push_back(Err(11, j->id));
        for (const auto& j : list) attempt(e, [&]
        {
            needName(j->id); if (pjs.find(j->id)) throw no(11, j->id); if (j->kind != 13 && j->kind != 14) throw no(7, "MF"); if (j->method != 1 && j->method != 2) throw no(7, "PRRECIPEMETHOD"); if (j->recipe.empty() || (cfg.checkRecipe && !g.recipeExists(j->recipe))) throw no(21, j->recipe);
            for (int64 ce : j->pause) if (!g.hasEvent(ce)) throw no(29, str(ce)); if (j->mat.empty() && !ports.empty()) throw no(13, "MATERIAL"); if (j->kind != 13) return;
            for (const auto& x : j->mat) { needName(x.id); for (int s : x.slots) if (s < 1 || s > 255) throw no(7, "SLOTID"); auto c = carriers.find(x.id); if (c && c->slotStatus == Ok && !missing(*c, x.slots).empty()) throw no(24, x.id + " SLOT " + commas(missing(*c, x.slots))); }
        }); return e;
    }
    void add(const PJobP& j) { j->order = mtrlOrder; pjs.all.push_back(j); firePj(*j, "PJNoStateToQueued", Queued, Queued); tellJob(*j, "created"); }
    void createJobs(const Message& m, const std::vector<PJobP>& list, const std::function<Item(const Errors&)>& reply)
    {
        Errors e; { Lock l(g.sync); if (attempt(e, [&] { needRemote(); })) e = checkNew(list); } if (!e.empty()) { g.replyTo(m, reply(e)); return; } Json jobs = Json::array(); for (const auto& j : list) jobs.add(jobJson(*j));
        confirm(m, "processJobCreate", Json::object({ { "jobs", jobs } }), [this, m, list, reply](const Errors& why) { host(m, [&] { const Errors f = why.empty() ? checkNew(list) : why; if (f.empty()) for (const auto& j : list) add(j); return reply(f); }); }); // 하나라도 틀리면 모두 만들지 않는다
    }
    void pjCommand(const PJobP& p, const std::string& cmd, bool dry = false, bool agreed = false) // dry: 할 수 있는지만 본다. agreed: 장비 프로그램이 이미 시작을 받아들였다
    {
        PJob& j = *p; const std::string c = upper(cmd), now = PjName[j.state];
        if (c == "START" || c == "STARTPROCESS") { if (j.state != WaitStart) throw no(17, now); if (dry) return; if (!cfg.programStarts) setPj(j, Processing, "PJWaitingForStartToProcessing", "start"); else if (!agreed) tellJob(j, "startReady"); }
        else if (c == "PAUSE") { if (!exec(j)) throw no(17, now); if (dry) return; j.prev = j.state; setPj(j, Pausing, "PJExecutingToPausing", "pause"); }
        else if (c == "RESUME") { if (!halted(j)) throw no(17, now); if (dry) return; setPj(j, j.prev, "PJPauseToExecuting", "resume"); const Names late = j.late; j.late.clear(); for (const auto& s : late) if (pjs.find(j.id) == p) try { pjProgress(p, s); } catch (const Refuse& e) { g.say("멈춘 동안 온 진행 보고 무시 " + j.id + " " + s + ": " + e.what()); } }
        else if (c == "CANCEL" || ((c == "STOP" || c == "ABORT") && j.state == Queued)) { if (j.state != Queued) throw no(17, now); if (dry) return; endPj(p, Queued, "PJQueuedToNoState"); }
        else if (c == "STOP") { if (!exec(j) && !halted(j)) throw no(17, now); if (dry) return; setPj(j, Stopping, exec(j) ? "PJExecutingToStopping" : "PJPauseToStopping", "stop"); }
        else if (c == "ABORT") { if (!exec(j) && !halted(j) && j.state != Stopping) throw no(17, now); if (dry) return; setPj(j, Aborting, exec(j) ? "PJExecutingToAborting" : halted(j) ? "PJPauseToAborting" : "PJStoppingToAborting", "abort"); }
        else throw no(14, cmd);
    }
    void pjProgress(const PJobP& p, const std::string& st) // 장비 프로그램이 알려 주는 진행 상황
    {
        PJob& j = *p; auto need = [&j](int s) { if (j.state != s) throw no(17, PjName[j.state]); }; if (!has(Progress, st)) throw Error("모르는 진행 상황 '" + st + "'. 가능한 값: " + join(Progress, ", "));
        if (j.state == Stopping && (st == "stopped" || st == "complete")) { endPj(p, 10, "PJStoppingToNoState"); return; } if (j.state == Aborting && (st == "aborted" || st == "complete")) { endPj(p, 11, "PJAbortingToNoState"); return; }
        if (j.state == Stopping || j.state == Aborting) return;                                                              // 멈추라고 하기 전에 하던 일의 보고가 늦게 온 것
        if (halted(j) && (st == "setupDone" || st == "processing" || st == "processComplete" || st == "complete")) { if (!has(j.late, st)) j.late.push_back(st); return; } // 멈춤이 풀리면 반영한다
        if (st == "settingUp") { need(Queued); if (cfg.needControlJob && (!j.ctl || j.ctl->state != CExecuting || j.ctl->ending != 0)) throw no(17, "CONTROL JOB NOT EXECUTING"); setup(j); }
        else if (st == "setupDone") { need(SettingUp); if (!j.automatic) setPj(j, WaitStart, "PJSettingUpToWaitingForStart", "waiting"); else if (cfg.programStarts) tellJob(j, "startReady"); else setPj(j, Processing, "PJSettingUpToProcessing", "start"); }
        else if (st == "processing") { if (j.state != SettingUp && j.state != WaitStart) throw no(17, PjName[j.state]); setPj(j, Processing, j.state == SettingUp ? "PJSettingUpToProcessing" : "PJWaitingForStartToProcessing", "start"); }
        else if (st == "processComplete") { need(Processing); setPj(j, Complete, "PJProcessingToProcessComplete", "processComplete"); }
        else if (st == "complete") { if (j.state == Processing) setPj(j, Complete, "PJProcessingToProcessComplete", "processComplete"); need(Complete); endPj(p, Complete, "PJProcessCompleteToNoState"); }
        else if (st == "paused") { need(Pausing); setPj(j, Paused, "PJPausingToPaused", "paused"); } else throw no(17, PjName[j.state]);
    }
    bool ready(PJob& j) // 자재가 와 있고 확인이 끝났는지
    {
        if (j.kind == 14) { for (const auto& x : j.mat) if (!substs.find(x.id) && !came.count(x.id)) return false; return true; } if (ports.empty()) return true;
        for (const auto& x : j.mat)
        {
            auto c = carriers.find(x.id); if (came.count(x.id) && (!c || c->map.empty())) continue; if (!c || !c->present || c->canceled || c->idStatus != Ok || (c->slotStatus != Ok && (!cfg.startBeforeSlotMap || c->slotStatus == Failed)) || c->access > 1) return false; const auto lost = missing(*c, x.slots); if (lost.empty()) continue;
            if (!j.told) { j.told = true; g.say("프로세스 잡 " + j.id + ": " + x.id + "의 빈 칸이 지정되어 시작하지 않음 " + commas(lost)); tellJob(j, "slotEmpty"); } return false;
        } return true;
    }
    bool begin(PJob& j) { if (!cfg.programStarts) { setup(j); return true; } if (!j.asked) { j.asked = true; tellJob(j, "setupReady"); } return false; } // 장비 프로그램이 직접 시작하는 설정이면 준비하라고 알리기만 한다. 준비를 시작하면 pjState settingUp으로 알려 온다
    void setup(PJob& j) { if (j.ctl) destinations(*j.ctl); setPj(j, SettingUp, "PJQueuedToSettingUp", "setup"); }

    // ================ 컨트롤 잡 ================
    CJobP needCj(const std::string& id) { auto c = cjs.find(id); if (!c) throw no(3, id); return c; }
    std::vector<PJobP> jobsOf(const CJob& c) { std::vector<PJobP> r; for (const auto& x : c.jobs) { auto j = pjs.find(x); if (j && j->ctl.get() == &c) r.push_back(j); } return r; }
    int jobState(const CJob& c, const std::string& id) { auto d = c.done.find(id); if (d != c.done.end()) return d->second; auto j = pjs.find(id); return j ? j->state : Queued; }
    Item current(const CJob& c) { std::vector<Item> r; for (const auto& j : jobsOf(c)) if (j->state != Queued) r.push_back(Item::A(j->id)); return Item::List(r); }
    Item states(const CJob& c) { return listOf(c.jobs, [&](const std::string& x) { return Item::L(Item::A(x), n1(jobState(c, x))); }); }
    Named values(const CJob& c) { return { { "CtrlJobID", c.id }, { "CtrlJobState", c.state }, { "CarrierInputSpec", names(c.carriers) }, { "CurrentPRJob", current(c) }, { "DataCollectionPlan", c.plan }, { "MtrlOutByStatus", c.outByStatus }, { "MtrlOutSpec", c.out }, { "PRJobStatusList", states(c) }, { "ProcessingCtrlSpec", c.spec }, { "ProcessOrderMgmt", c.order }, { "StartMethod", c.automatic }, { "CtrlPauseEvent", idItems(c.pause) } }; }
    void setCj(CJob& c, int to, const std::string& ev) { static const char* const action[] = { "queued", "selected", "waiting", "executing", "paused", "completed" }; c.state = to; fire(ev, values(c)); tell("job", jobJson(c), action[to]); }
    void dropCj(const CJobP& c, const std::string& ev) { cjs.remove(c); for (const auto& j : jobsOf(*c)) j->ctl = 0; fire(ev, values(*c)); tell("job", jobJson(*c), "removed"); }
    Errors checkNew(const CJob& c)
    {
        Errors e; try
        {
            needName(c.id); if (cjs.find(c.id)) throw no(11, c.id); if (cjs.all.size() >= (std::size_t)std::max(cfg.maxControlJobs, 0)) throw no(15, "NO SPACE FOR CONTROL JOB"); if (c.jobs.empty()) throw no(13, "ProcessingCtrlSpec"); if (std::set<std::string>(c.jobs.begin(), c.jobs.end()).size() != c.jobs.size()) throw no(7, "ProcessingCtrlSpec");
            if (c.order < 1 || c.order > 3) throw no(7, "ProcessOrderMgmt"); for (int64 ce : c.pause) if (!g.hasEvent(ce)) throw no(29, str(ce)); for (const auto& x : c.jobs) { auto j = needPj(x); if (j->ctl) throw no(16, x + " IS IN " + j->ctl->id); if (j->state != Queued) throw no(17, x); }
            for (const auto& x : c.out.items()) { x.needList(2); for (const auto& y : x.items()) { if (y.needList(2)[0].isList()) throw no(7, "MtrlOutSpec"); for (int z : intsOf(y[1])) if (z < 1 || z > 255) throw no(7, "MtrlOutSpec"); } }
        }
        catch (const Refuse& r) { e.push_back(r.e); } catch (const FormatError&) { e.push_back(Err(7, "MtrlOutSpec")); } return e;
    }
    void add(const CJobP& c) { cjs.all.push_back(c); for (const auto& x : c->jobs) { const auto j = needPj(x); j->ctl = c; j->asked = false; } setCj(*c, CQueued, "CJNoStateToQueued"); }
    void cjCommand(const CJobP& p, int cmd, bool removeJobs, bool dry = false) // dry: 할 수 있는지만 본다
    {
        CJob& c = *p; auto need = [&c](int s) { if (c.state != s || c.ending != 0) throw no(17, CjName[c.state]); };
        if (dry) { static const int from[] = { -1, CWaitStart, CExecuting, CPaused, CQueued, CSelected }; if (cmd < 1 || cmd > 9) throw no(14, str(cmd)); if (cmd < 6) need(from[cmd]); else if (cmd > 7) need(CQueued); else if (c.state == CCompleted || c.ending == 7 || c.ending == cmd) throw no(17, CjName[c.state]); return; }
        auto release = [&] { for (const auto& j : jobsOf(c)) if (j->state == Queued) { if (removeJobs) endPj(j, Queued, "PJQueuedToNoState"); else { j->ctl = 0; c.done[j->id] = Queued; } } }; // 남기기를 고르면 잡은 대기 상태로 남아 다른 컨트롤 잡에 쓸 수 있다
        switch (cmd)
        {
            case 1: need(CWaitStart); setCj(c, CExecuting, "CJWaitingForStartToExecuting"); break;
            case 2: need(CExecuting); setCj(c, CPaused, "CJExecutingToPaused"); break; // 진행 중인 프로세스 잡은 끝까지 가고, 새 잡만 시작하지 않는다
            case 3: need(CPaused); for (const auto& j : jobsOf(c)) j->asked = false; setCj(c, CExecuting, "CJPausedToExecuting"); break;
            case 4: need(CQueued); release(); dropCj(p, "CJQueuedToNoState"); break;
            case 5: need(CSelected); c.held = true; setCj(c, CQueued, "CJSelectedToQueued"); break;
            case 6: case 7:
                if (c.state == CQueued) { release(); dropCj(p, "CJQueuedToNoState"); break; } if (c.state == CCompleted || c.ending == 7 || c.ending == cmd) throw no(17, CjName[c.state]); c.ending = cmd; release();
                for (const auto& j : jobsOf(c)) if (exec(*j) || halted(*j) || (cmd == 7 && j->state == Stopping)) pjCommand(j, cmd == 6 ? "STOP" : "ABORT"); break;
            case 8: need(CQueued); cjs.remove(p); cjs.all.insert(cjs.all.begin(), p); c.held = false; tell("job", jobJson(c), "headOfQueue"); break;
            case 9: need(CQueued); if (!cfg.programSelects && activeJobs() >= cfg.activeControlJobs) throw no(17, "ANOTHER CONTROL JOB IS ACTIVE"); c.held = false; setCj(c, CSelected, "CJQueuedToSelected"); break;
            default: throw no(14, str(cmd));
        }
    }
    int activeJobs() { int n = 0; for (const auto& c : cjs.all) if (c->state >= CSelected && c->state <= CPaused) n++; return n; }
    PJobP next(const std::vector<PJobP>& jobs, int order)
    {
        PJobP best; int64 at = 0; bool first = true; auto arrived = [this](const PJob& j) { int64 t = 0; for (const auto& x : j.mat) { auto c = carriers.find(x.id); if (c) t = std::max(t, c->at); } return t; };
        for (const auto& j : jobs) { if (j->state != Queued) continue; if (order == cfg.listOrder) return ready(*j) ? j : 0; if (!ready(*j)) continue; const int64 t = arrived(*j); if (first || t < at) { best = j; at = t; first = false; } } return best; // 적힌 순서대로, 또는 먼저 도착한 자재부터
    }
    /// 한 단계만 진행시킨다: 대기 중인 컨트롤 잡 선택 → 자재가 오면 실행 → 다음 프로세스 잡 준비 → 다 끝나면 완료. 할 일이 없으면 false.
    bool step()
    {
        const auto all = cjs.all; if (!cfg.programSelects && activeJobs() < cfg.activeControlJobs) for (const auto& c : all) if (c->state == CQueued && !c->held) { for (const auto& o : all) o->held = false; setCj(*c, CSelected, "CJQueuedToSelected"); return true; }
        for (const auto& c : all)
        {
            const auto jobs = jobsOf(*c); if (c->state == CSelected && c->ending == 0 && (jobs.empty() || next(jobs, c->order))) { setCj(*c, c->automatic ? CExecuting : CWaitStart, c->automatic ? "CJSelectedToExecuting" : "CJSelectedToWaitingForStart"); return true; }
            if (std::any_of(jobs.begin(), jobs.end(), [](const PJobP& j) { return j->state != Queued; })) continue;
            if (c->state == CExecuting && c->ending == 0) { auto j = next(jobs, c->order); if (j && begin(*j)) return true; if (!jobs.empty()) continue; } else if (c->ending == 0) continue;
            setCj(*c, CCompleted, c->ending == 0 ? "CJExecutingToCompleted" : c->ending == 6 ? "CJActiveToStopped" : "CJActiveToAborted"); dropCj(c, "CJCompletedToNoState"); return true;
        }
        if (!cfg.needControlJob && std::all_of(pjs.all.begin(), pjs.all.end(), [](const PJobP& j) { return j->state == Queued; })) { std::vector<PJobP> loose; for (const auto& j : pjs.all) if (!j->ctl) loose.push_back(j); auto j = next(loose, mtrlOrder); if (j && begin(*j)) return true; }
        return false;
    }
    /// 잡에 "이 이벤트가 나면 멈춤"이 걸려 있으면 멈춘다.
    void onEvent(int64 ceid) { if (busy) hits.push_back(ceid); else if (!pjs.all.empty() || !cjs.all.empty()) work([&] { pauseBy(ceid); return 0; }); }
    void pauseBy(int64 ceid)
    {
        const auto js = pjs.all; for (const auto& j : js) if (exec(*j) && has(j->pause, ceid)) pjCommand(j, "PAUSE"); const auto cs = cjs.all; for (const auto& c : cs) if (c->state == CExecuting && c->ending == 0 && has(c->pause, ceid)) cjCommand(c, 2, false);
    }

    // ================ 기판 ================
    bool isSlot(const std::string& loc) { for (const auto& c : carriers.all) if (slotsOf(*c) > 0 && isSlotOf(loc, *c)) return true; return false; }
    SubstP needSubst(const std::string& id) { auto s = substs.find(id); if (!s) throw no(3, id); return s; }
    SubstP substAt(const std::string& loc) { for (const auto& s : substs.all) if (s->loc == loc) return s; return 0; }
    static Named values(const Subst& s) { return { { "SubstID", s.id }, { "SubstLocID", s.loc }, { "SubstState", s.where }, { "SubstProcState", s.proc }, { "SubstIDStatus", s.idStatus }, { "SubstAcquiredID", s.read }, { "SubstLotID", s.lot }, { "SubstSource", s.source }, { "SubstDestination", s.dest }, { "SubstHistory", history(s) }, { "SubstType", s.type }, { "SubstUsage", s.use }, { "SubstMtrlStatus", s.quality } }; }
    void tellSubst(const Subst& s, const std::string& action) { tell("substrate", substJson(s), action); }
    void occupy(const std::string& loc, const std::string& id) { fire(id.empty() ? "SubstLocUnoccupied" : "SubstLocOccupied", { { "SubstLocID", loc }, { "SubstLocState", id.empty() ? 0 : 1 }, { "SubstLocSubstID", id } }); }
    SubstP newSubst(const std::string& id, const std::string& loc, const std::string& lot, const std::string& source, const std::string& dest, int type = 0, int use = 0)
    {
        if (substs.find(id)) throw no(11, id); if (substAt(loc)) throw no(15, loc); auto s = std::make_shared<Subst>(); s->id = id; s->loc = loc; s->lot = lot; s->source = source; s->dest = dest; s->type = type; s->use = use; s->where = loc == source ? 0 : 1; substs.all.push_back(s);
        s->history.push_back({ { loc, g.clockText(), "" } }); occupy(loc, id); if (s->where == 0) fire("SubstNoStateToAtSource", values(*s)); tellSubst(*s, "created"); return s;
    }
    void removeSubst(const SubstP& s) { substs.remove(s); came.erase(s->id); occupy(s->loc, ""); fire("SubstRemoved", values(*s)); tellSubst(*s, "removed"); }
    void makeSubsts(const Carrier& c)
    {
        for (std::size_t i = 0; i < c.map.size(); i++)
        {
            if (!filled(c.map[i])) continue; const std::string loc = slotLoc(c.id, (int)i + 1), id = i < c.substs.size() && !c.substs[i].empty() ? c.substs[i] : loc;
            if (substs.find(id) || substAt(loc)) g.say("같은 번호나 같은 자리의 기판이 이미 있어 만들지 않음: " + id); else newSubst(id, loc, i < c.lots.size() ? c.lots[i] : "", loc, loc);
        }
    }
    void destinations(const CJob& c) // MtrlOutSpec: [ [ [원래 캐리어, [칸..]], [놓을 캐리어, [칸..]] ], .. ]
    {
        for (const auto& x : c.out.items())
        {
            const std::string a = x[0][0].text(), b = x[1][0].text(); std::vector<int> from = intsOf(x[0][1]), to = intsOf(x[1][1]); if (from.empty()) for (int i = 1; i <= 255; i++) from.push_back(i);
            for (std::size_t i = 0; i < from.size() && (to.empty() || i < to.size()); i++) { const std::string src = slotLoc(a, from[i]); for (const auto& s : substs.all) if (s->source == src) s->dest = slotLoc(b, to.empty() ? from[i] : to[i]); }
        }
    }
    void move(Subst& s, const std::string& loc)
    {
        const bool slot = isSlot(loc); if (!slot && !has(places, loc)) throw no(3, loc); if (loc != s.loc) carry(s, loc, !slot ? 1 : loc == s.source && (s.dest != s.source || s.proc == 0) ? 0 : 2);
    }
    void carry(Subst& s, const std::string& loc, int to) // 자리를 옮기고 0 출발지, 1 작업 중, 2 목적지로 바꾼다
    {
        const bool away = loc != s.loc; if (!away && to == s.where) return; if (away) { if (substAt(loc)) throw no(15, loc); const std::string old = s.loc, now = g.clockText(); s.history.back()[2] = now; s.history.push_back({ { loc, now, "" } }); s.loc = loc; occupy(old, ""); occupy(loc, s.id); }
        if (to == 2) s.dest = loc; if (to == 0) s.source = loc; if (away ? s.where != 1 || to == 1 : s.where != 1 && (s.where != 2 || to != 0)) setWhere(s, 1); if (to != s.where) setWhere(s, to); tellSubst(s, "moved"); // 출발지와 목적지 사이는 항상 작업 중을 거친다
    }
    void setWhere(Subst& s, int to) { const std::string ev = "Subst" + WhereName[s.where] + "To" + WhereName[to]; s.where = to; fire(ev, values(s)); }
    static void canProc(const Subst& s, int to) { if (to != s.proc && (s.proc > 1 || (to == 0 && s.proc != 1))) throw no(17, ProcName[s.proc]); }
    void setProc(Subst& s, int to) { canProc(s, to); if (to == s.proc) return; const std::string ev = "Subst" + ProcName[s.proc] + "To" + ProcName[to]; s.proc = to; fire(ev, values(s)); tellSubst(s, "process"); }
    void setRead(Subst& s, int to) { static const char* const action[] = { "", "idWaiting", "idOk", "idFailed" }; const std::string ev = "Subst" + ReadName[s.idStatus] + "To" + ReadName[to]; s.idStatus = to; fire(ev, values(s)); tellSubst(s, action[to]); }
    void readSubst(Subst& s, const std::string& id) { if (s.idStatus != 0) throw no(17, ReadName[s.idStatus]); s.read = id; setRead(s, !id.empty() && id == s.id ? Ok : Waiting); }
    void confirmSubst(Subst& s, const std::string& id, bool ok) { if (s.idStatus != Waiting) throw no(17, ReadName[s.idStatus]); if (ok && !id.empty() && id != s.id) { needName(id); if (substs.find(id)) throw no(11, id); s.id = id; } setRead(s, ok ? Ok : Failed); }
    /// 서버가 준 값으로 기판 정보를 고친다. apply가 false면 값과 상태가 맞는지만 본다.
    void updateSubst(Subst& s, const Attrs& set, bool apply)
    {
        if (set.empty()) throw no(13); std::set<std::string> seen; for (const auto& x : set) if (!seen.insert(upper(x.first)).second) throw no(12, "DUPLICATE"); // 같은 항목이 두 번 오면 앞의 것만 반영된 채 거절될 수 있다
        for (const auto& x : set)
        {
            const std::string key = upper(x.first); const Item& v = x.second; auto number = [&](int max) { const int64 i = v.integer(); if (i < 0 || i > max) throw no(7, x.first); return (int)i; };
            if (key == "SUBSTTYPE") { const int n = number(3); if (apply) s.type = n; }
            else if (key == "SUBSTUSAGE") { int n; if (v.type() == Fmt::A) { const auto i = std::find(UseName.begin(), UseName.end(), upper(v.text())); if (i == UseName.end()) throw no(7, x.first); n = (int)(i - UseName.begin()); } else n = number(2); if (apply) s.use = n; }
            else if (key == "MATERIALSTATUS") { const int n = number(255); if (apply) s.quality = n; }
            else if (key == "LOTID") { const std::string t = v.text(); if (apply) s.lot = t; } else if (key == "SUBSTDESTINATION") { const std::string t = v.text(); if (apply) s.dest = t; }
            else if (key == "SUBSTPROCSTATE") { const int n = number(7); canProc(s, n); if (apply) setProc(s, n); }
            else if (key == "SUBSTSTATE") { const int n = number(2); if (n != s.where && (n != 0 || s.where != 2)) throw no(17, WhereName[s.where]); if (apply && n != s.where) { s.source = s.loc; setWhere(s, 0); } } // 실제 위치와 다르게 바꿀 수는 없다. 목적지에 놓인 것을 새 출발지로 바꾸는 것만 된다
            else throw no(4, x.first);
        }
        if (apply) tellSubst(s, "updated");
    }

    // ================ 가동 추적 ================
    bool setEpt(const std::string& module, int state, std::string task, int type, int reason, std::string text)
    {
        auto i = epts.find(module); if (i == epts.end()) throw Error("모르는 단위: " + module); if (type < 0 || type > 255 || reason < 0 || reason > 255) throw Error("가동 상태 값 오류"); if (state != 2) { reason = 0; text = ""; } if (state == 0) { task = ""; type = 0; }
        const Ept old = i->second; if (old.state == state && old.task == task && old.type == type && old.reason == reason && old.text == text) return false; Ept e; e.state = state; e.task = task; e.type = type; e.reason = reason; e.text = text; i->second = e;
        fire("EPTStateChanged", { { "EPTModule", module }, { "EPTState", state }, { "EPTPreviousState", old.state }, { "EPTStateTime", (e.since - old.since) / 1000 }, { "EPTTaskName", task }, { "EPTTaskType", type }, { "EPTPreviousTaskName", old.task }, { "EPTPreviousTaskType", old.type }, { "EPTBlockedReason", reason }, { "EPTBlockedReasonText", text } }); return true;
    }

    // ================ 상태 변수와 개체 조회 ================
    Item value(const std::string& n)
    {
        Lock l(g.sync); typedef std::unique_ptr<Port> P;
        if (n == "PortStateInfoList") return listOf(ports, [](const P& p) { return Item::L(n1(p->associated), n1(p->transfer)); }); if (n == "PortTransferStateList") return listOf(ports, [](const P& p) { return n1(p->transfer); }); if (n == "PortAssociationStateList") return listOf(ports, [](const P& p) { return n1(p->associated); });
        if (n == "PortReservationStateList") return listOf(ports, [](const P& p) { return n1(p->reserved); }); if (n == "PortAccessModeList") return listOf(ports, [](const P& p) { return n1(p->automatic); });
        if (n == "CarrierLocationMatrix")
        {
            std::vector<Item> r; std::multimap<std::string, std::string> inside; for (const auto& p : ports) r.push_back(Item::L(Item::A(p->loc), Item::A(p->carrier && p->carrier->present ? p->carrier->id : ""))); for (const auto& c : carriers.all) if (c->present && !c->port) inside.insert({ c->loc, c->id }); for (const auto& x : inside) r.push_back(Item::L(Item::A(x.first), Item::A(x.second))); return Item::List(r);
        }
        if (n == "BufferCapacityList") return listOf(cfg.buffers, [this](const BufferDef& b) { return bufferItem(b); }); if (n == "PRJobList") return listOf(pjs.all, [](const PJobP& j) { return Item::L(Item::A(j->id), n1(j->state)); }); if (n == "PRJobIDList") return listOf(pjs.all, [](const PJobP& j) { return Item::A(j->id); });
        if (n == "PRJobSpace") return Item::U2(cfg.maxProcessJobs - (int64)pjs.all.size()); if (n == "CtrlJobQueue") { Names r; for (const auto& c : cjs.all) if (c->state == CQueued) r.push_back(c->id); return names(r); } if (n == "CtrlJobSpace") return Item::U2(cfg.maxControlJobs - (int64)cjs.all.size());
        if (n == "EPTStateList") return listOf(cfg.eptModules, [this](const std::string& m) { return Item::L(Item::A(m), n1(epts[m].state)); }); return Item::L();
    }
    bool objects(const std::string& type, ObjectList& r)
    {
        auto put = [&](const std::string& id, const Attrs& a) { Attrs l = { { "ObjType", Item::A(type) }, { "ObjID", Item::A(id) } }; l.insert(l.end(), a.begin(), a.end()); for (auto& x : r) if (x.first == id) { x.second = l; return; } r.push_back({ id, l }); };
        if (type == "Carrier") for (const auto& c : carriers.all) put(c->id, { { "Capacity", n1(c->capacity) }, { "SubstrateCount", n1(countOf(*c)) }, { "CarrierIDStatus", n1(c->idStatus) }, { "CarrierAccessingStatus", n1(c->access) }, { "ContentMap", content(*c) }, { "LocationID", Item::A(c->loc) }, { "SlotMap", mapItem(c->map) }, { "SlotMapStatus", n1(c->slotStatus) }, { "Usage", Item::A(c->usage) } });
        else if (type == "ProcessJob") for (const auto& j : pjs.all) put(j->id, { { "PauseEvent", idItems(j->pause) }, { "PRJobState", n1(j->state) }, { "PRMtlNameList", materials(*j) }, { "PRMtlType", Item::B(j->kind) }, { "PRProcessStart", Item::Bool(j->automatic) }, { "PRRecipeMethod", n1(j->method) }, { "RecID", Item::A(j->recipe) }, { "RecVariableList", recipeVars(*j) } });
        else if (type == "ControlJob") for (const auto& c : cjs.all) put(c->id, { { "CarrierInputSpec", names(c->carriers) }, { "CurrentPRJob", current(*c) }, { "DataCollectionPlan", Item::A(c->plan) }, { "MtrlOutByStatus", c->outByStatus }, { "MtrlOutSpec", c->out }, { "PauseEvent", idItems(c->pause) }, { "PRJobStatusList", states(*c) }, { "ProcessingCtrlSpec", c->spec }, { "ProcessOrderMgmt", n1(c->order) }, { "StartMethod", Item::Bool(c->automatic) }, { "State", n1(c->state) } });
        else if (type == "Substrate") for (const auto& s : substs.all) put(s->id, { { "AcquiredID", Item::A(s->read) }, { "LotID", Item::A(s->lot) }, { "MaterialStatus", n1(s->quality) }, { "SubstDestination", Item::A(s->dest) }, { "SubstHistory", history(*s) }, { "SubstIDStatus", n1(s->idStatus) }, { "SubstLocID", Item::A(s->loc) }, { "SubstProcState", n1(s->proc) }, { "SubstSource", Item::A(s->source) }, { "SubstState", n1(s->where) }, { "SubstType", n1(s->type) }, { "SubstUsage", n1(s->use) } });
        else if (type == "SubstLoc") { Names at = places; for (const auto& c : carriers.all) for (int i = 1; i <= slotsOf(*c); i++) at.push_back(slotLoc(c->id, i)); for (const auto& l : at) { auto s = substAt(l); put(l, { { "SubstID", Item::A(s ? s->id : "") }, { "SubstLocState", n1(s ? 1 : 0) } }); } }
        else return false; return true;
    }
    Item getAttr(const Item& b)
    {
        b.needList(5); Names ids = textsOf(b[2]); const Names want = textsOf(b[4]); Errors e; std::vector<Item> found; ObjectList o;
        if (!objects(b[1].text(), o)) e.push_back(Err(6, b[1].text()));
        else if (!attempt(e, [&]
        {
            if (ids.empty()) for (const auto& x : o) ids.push_back(x.first);
            for (const auto& id : ids)
            {
                const auto i = std::find_if(o.begin(), o.end(), [&](const std::pair<std::string, Attrs>& x) { return x.first == id; }); if (i == o.end()) { e.push_back(Err(3, id)); continue; } auto get = [&](const std::string& n) { for (const auto& x : i->second) if (x.first == n) return x.second; throw no(4, n); };
                bool ok = true; for (const auto& q : b[3].needList().items()) { q.needList(3); if (!match(get(q[0].text()), q[1], q[2].integer())) { ok = false; break; } } if (!ok) continue; std::vector<Item> a; if (want.empty()) for (const auto& x : i->second) a.push_back(Item::L(Item::A(x.first), x.second)); else for (const auto& n : want) a.push_back(Item::L(Item::A(n), get(n))); found.push_back(Item::L(Item::A(id), Item::List(a)));
            }
        })) found.clear();
        return Item::L(Item::List(found), Item::L(n1(e.empty() ? 0 : 1), errs(e)));
    }

    // ================ 서버가 보낸 메시지 ================
    bool handle(const Message& m, int sf)
    {
        const Item b = m.body; Errors e; auto carrierAck = [](int a, const Errors& x) { return Item::L(n1(a != 0 || x.empty() ? a : caAck(x[0].code)), errs(x)); };
        switch (sf)
        {
            case 3017: { b.needList(5); const std::string act = b[1].text(), cid = b[2].text(); const int ptn = num(b[3]); const Item more = b[4].needList(); decide(m, "carrierRequest", [=](Errors&) { carrierAction(act, cid, ptn, more, true); return carrierRequest(act, cid, ptn, more); }, [=](Errors&) { return carrierAction(act, cid, ptn, more); }, carrierAck); return true; }
            case 3019: host(m, [&] { attempt(e, [&] { needRemote(); needBuffer(); for (const auto& x : Names(outs)) carrierAction("CancelCarrierOut", x, 0, Item::L()); g.notify("carrier", Json::object({ { "action", "cancelAllOut" }, { "carrier", "" }, { "port", 0 } })); }); return carrierAck(0, e); }); return true;
            case 3025: { b.needList(3); const std::string act = b[0].text(); const int ptn = num(b[1]); const Item pars = b[2].needList(); decide(m, "portRequest", [=](Errors&) { return portAction(act, ptn, pars, true); }, [=](Errors&) { portAction(act, ptn, pars, false); return 0; }, carrierAck); return true; }
            case 3027:
            {
                b.needList(2); const int mode = num(b[0]); std::vector<int> ids; for (const auto& x : b[1].needList().items()) ids.push_back(num(x)); if (ids.empty()) for (const auto& p : ports) ids.push_back(p->id); auto known = [mode] { if (mode < 0 || mode > 1) throw no(7, "ACCESSMODE"); };
                decide(m, "accessRequest", [=](Errors&) { known(); std::vector<int> at; Names where; for (int id : ids) if (Port* p = portAt(id)) { at.push_back(id); where.push_back(p->loc); } return Json::object({ { "auto", mode == 1 }, { "ports", at }, { "locations", where } }); },
                    [=](Errors& x) { known(); for (int id : ids) if (!attempt(x, [&] { setAccess(needPort(id), mode == 1); })) x.back().port = id; return 0; }, // 틀린 포트가 있어도 나머지는 바꾼다
                    [](int a, const Errors& x) { std::vector<Item> bad; for (const auto& y : x) if (y.port != 0) bad.push_back(Item::L(n1(y.port), Item::U2(y.code), Item::A(y.text))); return Item::L(n1(a != 0 || x.empty() ? a : caAck(x[0].code)), Item::List(bad)); }); return true;
            }
            case 3029: case 3031: b.needList(sf == 3029 ? 4 : 5); tag(m, b, sf == 3031); return true;
            case 14001: { Item r; { Lock l(g.sync); r = getAttr(b); } g.replyTo(m, r); return true; }
            case 14009: b.needList(3); if (same(b[1].text(), "Substrate")) createSubst(m, b); else createControl(m, b); return true;
            case 14011: b.needList(2); b[1].needList(); deleteSubst(m, b[0].text()); return true;
            case 14019: b.needList(5); for (const auto& x : b[4].needList().items()) x.needList(2); service(m, b[2].text(), b[3].text(), b[4]); return true;
            case 16005:
            {
                b.needList(4); const std::string id = b[1].text(), cmd = b[2].text(); const bool asked = g.asks(m); decide(m, "jobCommand", [=](Errors&) { pjCommand(needPj(id), cmd, true); return Json::object({ { "kind", "pj" }, { "job", id }, { "command", upper(cmd) } }); }, [=](Errors&) { pjCommand(needPj(id), cmd, false, asked); return 0; }, [b](int, const Errors& x) { return Item::L(b[1], ack(x)); }); return true;
            }
            case 16011: b.needList(7); createJobs(m, { readJob(b[1], b[2], b[3], b[4], b[5], b[6]) }, [b](const Errors& x) { return Item::L(b[1], ack(x)); }); return true;
            case 16015: { std::vector<PJobP> list; Names ids; for (const auto& x : b.needList(2)[1].needList().items()) { x.needList(6); list.push_back(readJob(x[0], x[1], x[2], x[3], x[4], x[5])); ids.push_back(list.back()->id); } createJobs(m, list, [ids](const Errors& x) { return Item::L(names(x.empty() ? ids : Names()), ack(x)); }); return true; }
            case 16017: { Names ids = textsOf(b), gone; host(m, [&] { if (attempt(e, [&] { needRemote(); })) { if (ids.empty()) for (const auto& j : pjs.all) if (j->state == Queued && !j->ctl) ids.push_back(j->id); for (const auto& id : ids) if (attempt(e, [&] { auto j = needPj(id); if (j->ctl) throw no(17, id + " IS IN " + j->ctl->id); pjCommand(j, "CANCEL"); })) gone.push_back(id); } return Item::L(names(gone), ack(e)); }); return true; }
            case 16019: g.replyTo(m, value("PRJobList")); return true;
            case 16021: g.replyTo(m, value("PRJobSpace")); return true;
            case 16023:
            {
                b.needList(2); const std::string id = b[0].text(); for (const auto& x : b[1].needList().items()) x.needList(2); auto find = [this, id] { auto j = needPj(id); if (j->state > WaitStart) throw no(17, PjName[j->state]); if (j->method != 2) throw no(14, "PRRECIPEMETHOD IS NOT 2"); return j; };
                decide(m, "jobParams", [=](Errors&) { find(); Json p = Json::array(); for (const auto& x : b[1].items()) p.add(Json::object({ { "name", x[0].text() }, { "value", plain(x[1]) } })); return Json::object({ { "job", id }, { "params", p } }); },
                    [=](Errors&) { auto j = find(); for (const auto& x : b[1].items()) { const std::string k = x[0].text(); j->vars.erase(std::remove_if(j->vars.begin(), j->vars.end(), [&k](const std::pair<std::string, Item>& v) { return v.first == k; }), j->vars.end()); j->vars.push_back({ k, x[1] }); } tellJob(*j, "params"); return 0; }, [](int, const Errors& x) { return ack(x); }); return true;
            }
            case 16025:
            {
                const Names ids = textsOf(b.needList(2)[0]); const bool automatic = b[1].integer() != 0; auto done = std::make_shared<Names>(); auto find = [this](const std::string& id) { auto j = needPj(id); if (j->state > WaitStart) throw no(17, PjName[j->state]); return j; };
                decide(m, "jobStart", [=](Errors& x) { for (const auto& id : ids) attempt(x, [&] { find(id); }); return Json::object({ { "jobs", ids }, { "auto", automatic } }); },
                    [=](Errors& x) { for (const auto& id : ids) if (attempt(x, [&] { auto j = find(id); j->automatic = automatic; if (automatic && j->state == WaitStart) pjCommand(j, "START"); })) done->push_back(id); return 0; }, [done](int, const Errors& x) { return Item::L(names(*done), ack(x)); }); return true;
            }
            case 16027:
            {
                b.needList(3); b[2].needList(); const std::string id = b[0].text(); const int cmd = num(b[1]); const std::string p = b[2].count() == 2 ? upper(b[2][0].text() + " " + b[2][1].text()) : ""; const bool remove = p.find("REMOVE") != std::string::npos || (p.find("SAVE") == std::string::npos && ends(p, " 1"));
                auto known = [cmd] { if (cmd < 1 || cmd > 8) throw no(14, str(cmd)); }; // 9(고르기)는 장비 프로그램만 쓴다
                decide(m, "jobCommand", [=](Errors&) { known(); cjCommand(needCj(id), cmd, remove, true); return Json::object({ { "kind", "cj" }, { "job", id }, { "command", CjCommand[cmd - 1] }, { "removeJobs", remove } }); }, [=](Errors&) { known(); cjCommand(needCj(id), cmd, remove); return 0; }, [](int, const Errors& x) { return Item::L(Item::Bool(x.empty()), Item::L(Item::U2(x.empty() ? 0 : x[0].code), Item::A(x.empty() ? "" : x[0].text))); }); return true;
            }
            case 16029: // 컨트롤 잡 없이 돌 때 처리할 순서: 1 먼저 온 자재부터, 2 장비가 정함, 3 적힌 순서대로
            {
                const int order = num(b.isList() ? b.needList(1)[0] : b); auto known = [order] { if (order < 1 || order > 3) throw no(7, "PRMTRLORDER"); };
                decide(m, "jobOrder", [=](Errors&) { known(); return Json::object({ { "order", order } }); }, [=](Errors&) { known(); mtrlOrder = order; for (const auto& j : pjs.all) j->order = order; return 0; }, [](int, const Errors& x) { return ack(x); }); return true;
            }
            default: return false;
        }
    }
    Json portAction(const std::string& act, int ptn, const Item& pars, bool dry)
    {
        Port& p = needPort(ptn); const std::string a = upper(act); auto info = [&p](const char* what, bool on) { return Json::object({ { "action", what }, { "on", on }, { "port", p.id }, { "location", p.loc } }); };
        if (a == "CHANGESERVICESTATUS") { std::string t; bool given = false; for (const auto& x : pars.items()) { x.needList(2); if (!given && same(x[0].text(), "ServiceStatus")) { given = true; for (char c : upper(x[1].text())) if (c != ' ') t.push_back(c); } } if (!given) throw no(13, "ServiceStatus"); if (t != "0" && t != "1" && t != "INSERVICE" && t != "OUTOFSERVICE") throw no(7, "ServiceStatus"); const bool on = t == "1" || t == "INSERVICE"; if (!dry) setService(p, on); return info("service", on); }
        if (a == "RESERVEATPORT") { if (p.transfer != ToLoad || p.reserved) throw no(17); if (!dry) setReserve(p, true); return info("reserve", true); }
        if (a == "CANCELRESERVATIONATPORT") { if (!p.reserved || p.associated) throw no(17); if (!dry) setReserve(p, false); return info("reserve", false); }
        throw no(14, act);
    }
    void tag(const Message& m, const Item& b, bool write) // 캐리어 꼬리표(RFID 등) 읽기·쓰기는 장비 프로그램이 한다
    {
        auto reply = [write](int a, const std::string& data, const Errors& e) { return write ? Item::L(n1(a), errs(e)) : Item::L(Item::A(data), Item::L(n1(a), errs(e))); }; const std::string loc = b[0].text(), cid = b[1].text(); Errors e;
        { Lock l(g.sync); attempt(e, [&] { needRemote(); if (!cid.empty() ? !carriers.find(cid) : std::none_of(ports.begin(), ports.end(), [&](const std::unique_ptr<Port>& p) { return p->loc == loc; })) throw no(3, cid.empty() ? loc : cid); }); } if (!e.empty()) { g.replyTo(m, reply(caAck(e[0].code), "", e)); return; }
        Json d = Json::object({ { "location", loc }, { "carrier", cid }, { "segment", b[2].text() }, { "length", num(b[3]) } }); if (write) d.set("data", b[4].text()); g.askProgram(write ? "carrierTagWrite" : "carrierTagRead", d, [this, m, reply](int code, HostRequest& q) { g.replyTo(m, code == 0 ? reply(0, q.text, {}) : reply(!q.errors.empty() && code > 0 && code < 7 ? code : 2, "", reasons(q))); });
    }
    void createControl(const Message& m, const Item& b)
    {
        auto c = std::make_shared<CJob>(); Errors e; const std::string type = b[1].text(); const Item attrs = b[2]; attrs.needList(); if (type != "ControlJob") e.push_back(Err(type == "ProcessJob" ? 14 : 6, type));
        else for (const auto& a : attrs.items())
        {
            a.needList(2); const Item& v = a[1]; const std::string k = a[0].text();
            if (k == "ObjID") c->id = v.text(); else if (k == "ObjType") {} else if (k == "CarrierInputSpec") c->carriers = textsOf(v); else if (k == "MtrlOutSpec") c->out = v.needList(); else if (k == "MtrlOutByStatus") c->outByStatus = v.needList();
            else if (k == "ProcessingCtrlSpec") { c->spec = v.needList(); c->jobs.clear(); for (const auto& x : v.items()) c->jobs.push_back(x.isList() ? x[0].text() : x.text()); } else if (k == "ProcessOrderMgmt") c->order = num(v); else if (k == "StartMethod") c->automatic = num(v) != 0; else if (k == "PauseEvent") c->pause = eventIds(v); else if (k == "DataCollectionPlan") c->plan = v.text();
            else e.push_back(Err(k == "CurrentPRJob" || k == "PRJobStatusList" || k == "State" ? 5 : 4, k));
        }
        auto reply = [c, attrs](const Errors& x) { return Item::L(Item::A(x.empty() ? "ControlJob:" + c->id + ">" : ""), attrs, Item::L(n1(x.empty() ? 0 : 1), errs(x))); };
        { Lock l(g.sync); if (e.empty()) { if (c->id.empty()) c->id = "CJ-" + g.clockText(); if (attempt(e, [&] { needRemote(); })) e = checkNew(*c); } } if (!e.empty()) { g.replyTo(m, reply(e)); return; }
        confirm(m, "controlJobCreate", jobJson(*c), [this, m, c, reply](const Errors& why) { host(m, [&] { const Errors f = why.empty() ? checkNew(*c) : why; if (f.empty()) add(c); return reply(f); }); });
    }
    static std::string idIn(const std::string& spec) { const std::size_t k = spec.find(':'); std::string id = k == std::string::npos ? "" : spec.substr(k + 1); while (!id.empty() && id.back() == '>') id.pop_back(); return id; } // "Substrate:W1>" → W1
    void createSubst(const Message& m, const Item& b) // S14F9: 서버가 기판을 등록
    {
        auto s = std::make_shared<Subst>(); Errors e; const Item attrs = b[2].needList(); for (const auto& a : attrs.items())
        {
            const std::string k = upper(a.needList(2)[0].text()); const Item& v = a[1];
            if (k == "OBJID") s->id = v.text(); else if (k == "OBJTYPE") {} else if (k == "SUBSTLOCID") s->loc = v.text(); else if (k == "LOTID") s->lot = v.text(); else if (k == "SUBSTSOURCE") s->source = v.text(); else if (k == "SUBSTDESTINATION") s->dest = v.text(); else if (k == "SUBSTTYPE") s->type = num(v); else if (k == "SUBSTUSAGE") s->use = num(v); else e.push_back(Err(4, a[0].text()));
        }
        if (s->source.empty()) s->source = s->loc; if (s->dest.empty()) s->dest = s->loc; auto check = [this, s] { needRemote(); needName(s->id); if (s->type < 0 || s->type > 3 || s->use < 0 || s->use > 2) throw no(7); if (substs.find(s->id)) throw no(11, s->id); if (!isSlot(s->loc) && !has(places, s->loc)) throw no(3, s->loc); if (substAt(s->loc)) throw no(15, s->loc); };
        auto reply = [s, attrs](const Errors& x) { return Item::L(Item::A(x.empty() ? "Substrate:" + s->id + ">" : ""), attrs, Item::L(n1(x.empty() ? 0 : 1), errs(x))); }; if (e.empty()) { Lock l(g.sync); attempt(e, check); } if (!e.empty()) { g.replyTo(m, reply(e)); return; }
        confirm(m, "substrateCreate", substJson(*s), [this, m, s, check, reply](const Errors& why) { host(m, [&] { Errors x = why; if (x.empty()) attempt(x, [&] { check(); newSubst(s->id, s->loc, s->lot, s->source, s->dest, s->type, s->use); }); return reply(x); }); });
    }
    void deleteSubst(const Message& m, const std::string& spec) // S14F11: 서버가 기판 등록을 지움
    {
        const std::string id = idIn(spec); auto find = [this, spec, id] { needRemote(); if (!same(spec.substr(0, spec.find(':')), "Substrate")) throw no(14, spec); return needSubst(id); }; auto reply = [](const Errors& x) { return Item::L(Item::L(), Item::L(n1(x.empty() ? 0 : 1), errs(x))); };
        Errors e; Json d; { Lock l(g.sync); attempt(e, [&] { d = substJson(*find()); }); } if (!e.empty()) { g.replyTo(m, reply(e)); return; }
        confirm(m, "substrateDelete", d, [this, m, find, reply](const Errors& why) { host(m, [&] { Errors x = why; if (x.empty()) attempt(x, [&] { removeSubst(find()); }); return reply(x); }); });
    }
    void service(const Message& m, const std::string& spec, const std::string& svc, const Item& pars) // S14F19: 기판 번호 확인(ProceedWithSubstrate)·취소(CancelSubstrate), 기판 정보 고치기(UpdateSubstrateObject)
    {
        std::string id, loc; const std::string act = upper(svc); Attrs set; const std::size_t k = spec.find(':'); const std::string type = spec.substr(0, k); for (const auto& x : pars.items()) { const std::string n = upper(x[0].text()); if (n == "SUBSTID" || n == "SUBSTRATEID") id = x[1].text(); else if (n == "SUBSTLOCID" || n == "SUBSTRATELOCATIONID") loc = x[1].text(); else set.push_back({ x[0].text(), x[1] }); }
        if (id.empty()) id = idIn(spec);
        auto reply = [](const Errors& e) { return Item::L(Item::B(e.empty() ? 0 : svcAck(e[0].code)), Item::U4(0), Item::L(), Item::L(n1(e.empty() ? 0 : 1), errs(e))); };
        auto find = [this, act, svc, type, id, loc] { needRemote(); if (!type.empty() && !same(type, "Substrate")) throw no(6, type); if (act != "PROCEEDWITHSUBSTRATE" && act != "CANCELSUBSTRATE" && act != "UPDATESUBSTRATEOBJECT") throw no(14, svc); auto s = loc.empty() ? SubstP() : substAt(loc); return s ? s : needSubst(id); };
        if (act != "UPDATESUBSTRATEOBJECT") 
        {
            const bool go = act[0] == 'P'; decide(m, "substrateService", [=](Errors&) { auto s = find(); if (s->idStatus != Waiting) throw no(17, ReadName[s->idStatus]); return Json::object({ { "service", go ? "proceed" : "cancel" }, { "substrate", s->id }, { "location", s->loc }, { "read", s->read } }); }, [=](Errors&) { confirmSubst(*find(), id, go); return 0; }, [reply](int, const Errors& x) { return reply(x); }); return;
        }
        Errors bad; Json d; { Lock l(g.sync); attempt(bad, [&] { auto s = find(); updateSubst(*s, set, false); Json p = Json::array(); for (const auto& x : set) p.add(Json::object({ { "name", x.first }, { "value", plain(x.second) } })); d = Json::object({ { "substrate", s->id }, { "location", s->loc }, { "params", p } }); }); } if (!bad.empty()) { g.replyTo(m, reply(bad)); return; }
        confirm(m, "substrateUpdate", d, [this, m, set, find, reply](const Errors& why) { host(m, [&] { Errors e = why; if (e.empty()) attempt(e, [&] { auto s = find(); updateSubst(*s, set, false); updateSubst(*s, set, true); }); return reply(e); }); });
    }

    // ================ 장비 프로그램이 부르는 명령 ================
    CarrierP carrierOf(const Json& d) { const std::string id = S(d, "carrier", ""); if (!id.empty()) return needCarrier(id); auto c = needPort(I(d, "port")).carrier; if (!c) throw no(24, "NO CARRIER AT PORT"); return c; }
    SubstP substOf(const Json& d) { const std::string id = S(d, "substrate", ""); if (!id.empty()) return needSubst(id); const std::string at = S(d, "at"); auto s = substAt(at); if (!s) throw no(24, "NO SUBSTRATE AT " + at); return s; }
    PJobP pjOf(const Json& d)
    {
        auto j = std::make_shared<PJob>(); j->id = S(d, "job"); j->recipe = S(d, "recipe"); j->method = I(d, "method", 1); j->automatic = yes(d, "auto", true); j->kind = d.find("format") ? I(d, "format") : S(d, "kind", "") == "pj" ? 13 : I(d, "kind", 13); for (const auto& x : arr(d, "pauseEvents")) j->pause.push_back(x.integer());
        for (const auto& x : arr(d, "materials")) { Material y; if (x.isObject()) { y.id = S(x, "id"); for (const auto& s : arr(x, "slots")) y.slots.push_back(asInt(s.integer())); } else y.id = x.text(); j->mat.push_back(y); } for (const auto& x : arr(d, "params")) j->vars.push_back({ S(x, "name"), Item::A(S(x, "value", "")) }); return j;
    }
    static CJobP cjOf(const Json& d) { auto c = std::make_shared<CJob>(); c->id = S(d, "job"); c->order = I(d, "order", 1); c->automatic = yes(d, "auto", true); c->jobs = textsOf(d, "jobs"); c->carriers = textsOf(d, "carriers"); c->spec = listOf(c->jobs, [](const std::string& x) { return Item::L(Item::A(x), Item::L(), Item::L()); }); return c; }
    struct Quiet { bool& q; explicit Quiet(bool& x) : q(x) { q = true; } ~Quiet() { q = false; } };
    /// 드라이버를 다시 켰을 때 장비 안에 남아 있던 것을 되살리거나 고쳐 적는다. 서버에는 보고하지 않는다
    Json restore(const std::string& kind, const Json& d)
    {
        Quiet hush(quiet);
        if (kind == "port")
        {
            Port& p = needPort(I(d, "port")); const std::string cid = S(d, "carrier", ""); const int to = d.find("transfer") ? pick(S(d, "transfer"), TransferName) : p.transfer; if (!cid.empty()) needName(cid);
            if (p.carrier && p.carrier->id != cid) { const CarrierP old = p.carrier; if (old->port == &p) { old->port = 0; old->present = false; old->loc.clear(); } detach(p, old->id); } p.noId = false; p.twin.clear(); p.present = yes(d, "present", !cid.empty() && to != ToLoad);
            if (!cid.empty()) { auto c = carriers.find(cid); if (!c) { c = newCarrier(cid); tellCarrier(*c, "expected"); } c->present = p.present; c->loc = p.present ? p.loc : ""; attach(p, c); } setTransfer(p, to); setAccess(p, yes(d, "auto", p.automatic)); setReserve(p, yes(d, "reserved", p.reserved)); savePort(p); return portJson(p);
        }
        if (kind == "carrier")
        {
            const std::string id = S(d, "carrier"); std::vector<int> map; const bool given = mapOf(d, "slotMap", map); for (int x : map) if (x < 0 || x > 5) throw no(7, "SlotMap"); auto c = carriers.find(id); if (!c) c = newCarrier(id); const std::string loc = S(d, "location", c->loc); Port* to = 0; for (const auto& p : ports) if (p->loc == loc && !to) to = p.get(); if (to && to->carrier && to->carrier != c) throw no(49);
            c->idStatus = pick(S(d, "idStatus", str(c->idStatus)), IdName); c->slotStatus = pick(S(d, "slotMapStatus", str(c->slotStatus)), SlotName); c->access = pick(S(d, "access", str(c->access)), AccessName); if (given && !map.empty()) { c->map = map; c->capacity = (int)map.size(); } if (d.find("lots")) c->lots = textsOf(d, "lots"); if (d.find("substrates")) c->substs = textsOf(d, "substrates"); c->usage = S(d, "usage", c->usage);
            if (c->port && c->port != to) { Port& old = *c->port; old.present = false; c->port = 0; detach(old, id); } c->loc = loc; c->present = !loc.empty(); if (to) { to->present = true; to->noId = false; to->twin.clear(); if (to->transfer == ToLoad) setTransfer(*to, PortBlocked); attach(*to, c); } else if (!loc.empty() && !bufferOf(loc) && !has(spots, loc)) spots.push_back(loc);
            if (c->slotStatus == Ok) makeSubsts(*c); tellCarrier(*c, "restored"); return carrierJson(*c);
        }
        if (kind == "pj")
        {
            auto j = pjOf(d); needName(j->id); const int to = pick(S(d, "state", "0"), PjName); if (to == 5 || to > Aborting) throw no(7, "state"); j->state = to; j->prev = Processing; j->order = mtrlOrder; if (auto old = pjs.find(j->id)) { j->ctl = old->ctl; *old = *j; j = old; } else pjs.all.push_back(j); tellJob(*j, "restored"); return jobJson(*j);
        }
        if (kind == "cj")
        {
            auto c = cjOf(d); needName(c->id); const int to = pick(S(d, "state", "0"), CjName); if (to == CCompleted) throw no(7, "state"); for (const auto& x : c->jobs) { auto j = needPj(x); if (j->ctl && j->ctl->id != c->id) throw no(16, x + " IS IN " + j->ctl->id); } c->state = to; if (auto old = cjs.find(c->id)) { for (const auto& j : jobsOf(*old)) j->ctl = 0; *old = *c; c = old; } else cjs.all.push_back(c);
            for (const auto& x : c->jobs) needPj(x)->ctl = c; tell("job", jobJson(*c), "restored"); return jobJson(*c);
        }
        if (kind == "substrate")
        {
            const std::string id = S(d, "substrate"); auto s = substs.find(id); const std::string loc = S(d, "location", s ? s->loc : ""); if (loc.empty()) throw no(13, "location"); if (!isSlot(loc) && !has(places, loc)) places.push_back(loc); if (!s) s = newSubst(needName(id), loc, S(d, "lot", ""), S(d, "source", loc), S(d, "destination", loc), I(d, "type", 0), I(d, "usage", 0)); else if (loc != s->loc) { if (substAt(loc)) throw no(15, loc); s->loc = loc; s->history.push_back({ { loc, g.clockText(), "" } }); }
            s->where = pick(S(d, "where", str(s->where)), WhereName); s->proc = pick(S(d, "process", str(s->proc)), ProcName); s->idStatus = pick(S(d, "idStatus", str(s->idStatus)), ReadName); tellSubst(*s, "restored"); return substJson(*s);
        }
        if (kind == "location") { const std::string loc = S(d, "location"); if (yes(d, "forCarrier", false)) { if (!bufferOf(loc) && !has(spots, loc) && std::none_of(ports.begin(), ports.end(), [&loc](const std::unique_ptr<Port>& p) { return p->loc == loc; })) spots.push_back(loc); } else if (!loc.empty() && !isSlot(loc) && !has(places, loc)) places.push_back(loc); return Json(); }
        throw Error("모르는 종류 '" + kind + "'. 가능한 값: port, carrier, pj, cj, substrate, location");
    }
    /// 등록을 지운다. 서버에는 보고하지 않는다. 이름이 비어 있으면 그 종류를 모두 지운다
    Json forget(const std::string& kind, const std::string& id)
    {
        Quiet hush(quiet); int n = 0;
        if (kind == "carrier") { std::vector<CarrierP> l; if (id.empty()) l = carriers.all; else l.push_back(needCarrier(id)); for (const auto& c : l) { std::vector<Port*> at; for (const auto& p : ports) if (p->carrier == c) at.push_back(p.get()); drop(c); for (Port* p : at) { if (c->port == p) p->present = false; detach(*p, c->id); } n++; } return n; }
        if (kind == "pj") { std::vector<PJobP> l; if (id.empty()) l = pjs.all; else l.push_back(needPj(id)); for (const auto& j : l) { const CJobP c = j->ctl; pjs.remove(j); tellJob(*j, "removed"); if (c && jobsOf(*c).empty()) dropCj(c, "CJCompletedToNoState"); n++; } return n; } // 남은 잡이 없는 컨트롤 잡도 같이 지운다
        if (kind == "cj") { std::vector<CJobP> l; if (id.empty()) l = cjs.all; else l.push_back(needCj(id)); for (const auto& c : l) { dropCj(c, "CJCompletedToNoState"); n++; } return n; }
        if (kind == "substrate") { std::vector<SubstP> l; if (id.empty()) l = substs.all; else l.push_back(needSubst(id)); for (const auto& s : l) { removeSubst(s); n++; } return n; }
        throw Error("모르는 종류 '" + kind + "'. 가능한 값: carrier, pj, cj, substrate");
    }
    Json run(const std::string& cmd, const Json& d)
    {
        if (cmd == "carrierComing")
        {
            Port& p = needPort(I(d, "port")); if (yes(d, "on", true)) { if (p.transfer < ToLoad) throw no(17, TransferName[p.transfer]); const int was = p.transfer; setTransfer(p, PortBlocked); p.before = was; return Json(); } if (p.transfer != PortBlocked || p.before < 0) throw no(17, TransferName[p.transfer]);
            p.transfer = p.before; p.before = -1; fire("PortTransferBlockedToTransferReady", { { "PortID", p.id }, { "PortTransferState", p.transfer } }); fire("PortTransferReadyTo" + TransferName[p.transfer], { { "PortID", p.id }, { "PortTransferState", p.transfer } }); tellPort(p); return Json();
        }
        if (cmd == "carrierPlaced") { placed(needPort(I(d, "port"))); return Json(); }
        if (cmd == "carrierRemoved") { removed(needPort(I(d, "port")), yes(d, "ready", true)); return Json(); }
        if (cmd == "carrierId") { Port& p = needPort(I(d, "port")); readId(p, S(d, "carrier", "")); return p.carrier ? carrierJson(*p.carrier) : Json(); }
        if (cmd == "slotMap") { auto c = carrierOf(d); std::vector<int> map; const bool given = mapOf(d, "map", map); readMap(*c, given ? &map : 0); return carrierJson(*c); }
        if (cmd == "carrierAccess") { setCarrierAccess(*carrierOf(d), pick(S(d, "state"), AccessName)); return Json(); }
        if (cmd == "carrierMoved") { moved(needCarrier(S(d, "carrier")), S(d, "location"), yes(d, "ready", true)); return Json(); }
        if (cmd == "carrierAction")
        {
            std::vector<Item> a; std::vector<int> map; if (d.find("usage")) a.push_back(Item::L(Item::A("Usage"), Item::A(S(d, "usage")))); if (mapOf(d, "slotMap", map)) a.push_back(Item::L(Item::A("SlotMap"), mapItem(map)));
            if (d.find("substrates")) { const Names lots = textsOf(d, "lots"), ids = textsOf(d, "substrates"); std::vector<Item> v; for (std::size_t i = 0; i < ids.size(); i++) v.push_back(Item::L(Item::A(i < lots.size() ? lots[i] : ""), Item::A(ids[i]))); a.push_back(Item::L(Item::A("ContentMap"), Item::List(v))); } return carrierAction(S(d, "action"), S(d, "carrier", ""), I(d, "port", 0), Item::List(a));
        }
        if (cmd == "readyToLoad") { Port& p = needPort(I(d, "port")); if (p.transfer != PortBlocked || p.present) throw no(17, TransferName[p.transfer]); setTransfer(p, ToLoad); return Json(); }
        if (cmd == "readyToUnload") { Port& p = needPort(I(d, "port")); if (p.transfer != PortBlocked || !p.present || (p.carrier && p.carrier->access == 1)) throw no(17, TransferName[p.transfer]); setTransfer(p, ToUnload); return Json(); }
        if (cmd == "portService") { setService(needPort(I(d, "port")), yes(d, "on")); return Json(); }
        if (cmd == "portAccess") { setAccess(needPort(I(d, "port")), yes(d, "auto")); return Json(); }
        if (cmd == "portReserve") { Port& p = needPort(I(d, "port")); const bool on = yes(d, "on"); if (on ? p.transfer != ToLoad : p.associated) throw no(17); setReserve(p, on); return Json(); }
        if (cmd == "pjCreate")
        {
            auto j = pjOf(d); const Errors e = checkNew(std::vector<PJobP>{ j }); if (!e.empty()) throw Refuse(e[0]); add(j); return Json();
        }
        if (cmd == "pjState") { auto j = needPj(S(d, "job")); pjProgress(j, S(d, "state")); return PjName[j->state]; }
        if (cmd == "pjCommand") { auto j = needPj(S(d, "job")); pjCommand(j, S(d, "command")); return PjName[j->state]; }
        if (cmd == "cjCreate") { auto c = cjOf(d); const Errors e = checkNew(*c); if (!e.empty()) throw Refuse(e[0]); add(c); return Json(); }
        if (cmd == "cjCommand") { cjCommand(needCj(S(d, "job")), 1 + pick(S(d, "command"), CjCommand), yes(d, "removeJobs", false)); return Json(); }
        if (cmd == "substCreate") { const std::string loc = S(d, "location"); if (!isSlot(loc) && !has(places, loc)) throw no(3, loc); return substJson(*newSubst(needName(S(d, "substrate")), loc, S(d, "lot", ""), S(d, "source", loc), S(d, "destination", loc), I(d, "type", 0), I(d, "usage", 0))); }
        if (cmd == "substMove") { auto s = substOf(d); move(*s, S(d, "location")); return substJson(*s); }
        if (cmd == "substProcess") { auto s = substOf(d); const int to = pick(S(d, "state"), ProcName), q = I(d, "quality", s->quality); canProc(*s, to); if (q < 0 || q > 255) throw no(7, "quality"); s->quality = q; setProc(*s, to); return Json(); }
        if (cmd == "substId") { auto s = substOf(d); readSubst(*s, S(d, "read", "")); return substJson(*s); }
        if (cmd == "substConfirm") { confirmSubst(*substOf(d), S(d, "newId", ""), yes(d, "ok")); return Json(); }
        if (cmd == "substAtSource") { auto s = substOf(d); if (s->where != 2) throw no(17, WhereName[s->where]); s->source = s->loc; setWhere(*s, 0); tellSubst(*s, "atSource"); return substJson(*s); } // 그 자리에서 다시 처리할 때: 목적지를 새 출발지로
        if (cmd == "substRemove") { removeSubst(substOf(d)); return Json(); }
        if (cmd == "carrierStatus") // 번호와 슬롯을 확인한 상태를 장비 쪽에서 직접 정한다
        {
            auto c = carrierOf(d); const int id = pick(S(d, "id", str(c->idStatus)), IdName), slot = pick(S(d, "slotMap", str(c->slotStatus)), SlotName); if (id != c->idStatus) setId(*c, id); if (slot != c->slotStatus) setSlot(*c, slot, c->reason); return carrierJson(*c);
        }
        if (cmd == "carrierUsage") { auto c = carrierOf(d); if (d.find("count")) { c->count = I(d, "count"); tellCarrier(*c, "count"); } if (d.find("usage")) { c->usage = S(d, "usage"); tellCarrier(*c, "usage"); } return Json(); }
        if (cmd == "carrierOutStart") // 보관 칸에서 로드포트로 내보내기 시작: 포트를 잡아 둔다. 옮긴 뒤에 carrierMoved로 알린다
        {
            Port& p = needPort(I(d, "port")); auto c = needCarrier(S(d, "carrier")); if (!c->present || c->port) throw no(17); if (p.transfer == OutOfService) throw no(17, "PORT OUT OF SERVICE"); if (p.present || (p.associated && p.carrier != c)) throw no(49); setTransfer(p, PortBlocked); setReserve(p, true); attach(p, c, false); return Json();
        }
        if (cmd == "materialArrived") { const std::string id = needName(S(d, "material")); came.insert(id); const auto c = carriers.find(id); if (!c || !c->present) fire("MaterialReceived", { { "CarrierID", id } }); return Json(); } // 캐리어·기판을 따로 등록하지 않는 장비가 자재가 왔다고 알릴 때
        if (cmd == "substState") // 기판이 옮겨 간 자리와 상태(0 출발지, 1 작업 중, 2 목적지)를 함께 알릴 때
        {
            auto s = substOf(d); const std::string loc = S(d, "location", s->loc); if (!isSlot(loc) && !has(places, loc)) { if (!yes(d, "newLocation", false)) throw no(3, loc); places.push_back(loc); g.say("처음 나온 기판 자리를 등록함: " + loc); } carry(*s, loc, pick(S(d, "where"), WhereName)); return substJson(*s);
        }
        if (cmd == "restore") return restore(S(d, "kind"), d);
        if (cmd == "forget") return forget(S(d, "kind"), S(d, "name", ""));
        if (cmd == "object") // 개체의 속성. 이름이 없으면 이름 목록
        {
            ObjectList o; const std::string type = S(d, "type"), id = S(d, "name", ""); if (!objects(type, o)) throw no(6, type); Json r = Json::array(); for (const auto& x : o) { if (id.empty()) r.add(x.first); else if (x.first == id) { for (const auto& a : x.second) r.add(Json::object({ { "name", a.first }, { "value", a.second.toJson() } })); return r; } } if (!id.empty()) throw no(3, id); return r;
        }
        if (cmd == "ept") return setEpt(S(d, "module", cfg.eptModules[0]), pick(S(d, "state"), EptName), S(d, "task", ""), I(d, "taskType", 0), I(d, "reason", 0), S(d, "text", ""));
        std::vector<Json> p, c, j, k, s, e; for (const auto& x : ports) p.push_back(portJson(*x)); for (const auto& x : carriers.all) c.push_back(carrierJson(*x)); for (const auto& x : pjs.all) j.push_back(jobJson(*x)); for (const auto& x : cjs.all) k.push_back(jobJson(*x)); for (const auto& x : substs.all) s.push_back(substJson(*x)); for (const auto& m : cfg.eptModules) e.push_back(Json::object({ { "module", m }, { "state", epts[m].state }, { "stateName", EptName[epts[m].state] }, { "task", epts[m].task } }));
        return Json::object({ { "ports", p }, { "carriers", c }, { "processJobs", j }, { "controlJobs", k }, { "substrates", s }, { "ept", e } });
    }
    Json api(const std::string& cmd, const Json& d) { try { return work([&] { return run(cmd, d); }); } catch (const Refuse& e) { throw Error(std::string(e.what()) + " (코드 " + str(e.e.code) + ")"); } }
};

Gem300::Gem300(Equipment& e, const Config& c) : impl(new Impl(e, c)) {}
Gem300::~Gem300() {}
bool Gem300::handle(const Message& m, int sf) { return impl->handle(m, sf); }
void Gem300::onEvent(int64 ceid) { impl->onEvent(ceid); }
Item Gem300::value(const std::string& name) { return impl->value(name); }
bool Gem300::knows(const std::string& cmd) { return has(Cmds, cmd); }
Json Gem300::api(const std::string& cmd, const Json& d) { return impl->api(cmd, d); }

} // namespace gem
