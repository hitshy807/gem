// GEM300: 로드포트·캐리어(E87), 프로세스 잡(E40), 컨트롤 잡(E94), 기판 추적(E90), 가동 추적(E116), 개체 조회(E39)
// 장비 프로그램은 실제로 일어난 일(캐리어가 놓임, 번호를 읽음, 처리 끝남)만 알려 주면 되고, 상태 관리와 서버 응답·이벤트는 여기서 한다.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Linq;

namespace GemDriver
{
    public sealed class PortDef { public int id = 0; public bool inService = true, auto = false; public string location = ""; }
    public sealed class BufferDef { public string id = "", type = "Process"; public int capacity = 1; }
    public sealed class Gem300Config
    {
        public bool enabled = false;
        // 변수·이벤트 번호. 따로 정하지 않으면 시작 번호부터 차례로 붙는다. 고객사 사양서 번호로 바꾸려면 이름별로 적는다. 예: "variableIds": { "CarrierID": 5006 }
        public int varBase = 30000, eventBase = 30000; public Dictionary<string, int> variableIds = new Dictionary<string, int>(), eventIds = new Dictionary<string, int>();
        public List<PortDef> loadPorts = new List<PortDef>(); public List<BufferDef> buffers = new List<BufferDef>(); // buffers는 장비 안에 캐리어 보관 칸이 있을 때만
        public string[] locations = new string[0], eptModules = { "EQ" };   // 장비 안에서 기판이 머무는 자리, 가동 상태를 따로 보고할 단위
        public int slots = 25, maxProcessJobs = 50, maxControlJobs = 20, activeControlJobs = 1;
        public int listOrder = 3;            // ProcessOrderMgmt에서 "적힌 순서대로"를 뜻하는 번호. 나머지 번호는 먼저 도착한 순서대로
        public bool needControlJob = true;    // false면 컨트롤 잡 없이 프로세스 잡만으로 진행
        public bool confirmJobs = true;       // 서버가 잡을 만들 때 장비 프로그램에 먼저 물어본다
        public bool checkRecipe = true;       // 레시피가 없으면 잡을 거절한다
        public bool acceptInLocal = false;    // Local 상태에서도 서버의 작업 요청을 받을지
        internal Dictionary<string, long> Vars, Events;

        public void Check(List<string> err)
        {
            if (!enabled) return;
            foreach (var g in loadPorts.GroupBy(p => p.id).Where(g => g.Count() > 1)) err.Add("로드포트 번호 중복: " + g.Key);
            foreach (var p in loadPorts) if (p.id < 1 || p.id > 255) err.Add("로드포트 번호는 1~255: " + p.id);
            foreach (var k in variableIds.Keys.Where(k => !Vars.ContainsKey(k))) err.Add("gem300.variableIds에 모르는 이름: " + k);
            foreach (var k in eventIds.Keys.Where(k => !Events.ContainsKey(k))) err.Add("gem300.eventIds에 모르는 이름: " + k);
            if (slots < 1 || slots > 255) err.Add("gem300.slots는 1~255"); if (listOrder < 1 || listOrder > 3) err.Add("gem300.listOrder는 1~3"); if (activeControlJobs < 1) err.Add("gem300.activeControlJobs는 1 이상"); if (eptModules.Length == 0) err.Add("gem300.eptModules가 비어 있음");
        }
    }

    public sealed class Gem300
    {
        // ================ 변수와 이벤트 (순서를 바꾸면 번호가 바뀐다. 새 항목은 끝에 추가할 것) ================
        static readonly string[] VarList = { // *표는 언제 물어도 현재 값을 답하는 상태 변수, 나머지는 이벤트와 함께 나가는 값
            "PortID:U1", "PortTransferState:U1", "PortAccessMode:U1", "PortReservationState:U1", "PortAssociationState:U1",
            "CarrierID:A", "CarrierIDStatus:U1", "CarrierAccessingStatus:U1", "CarrierLocationID:A", "SlotMapStatus:U1", "SlotMap:L", "ContentMap:L", "CarrierReason:U1", "CarrierUsage:A", "BufferPartitionInfo:L",
            "PRJobID:A", "PRJobState:U1", "PRJobPreviousState:U1", "PRRecipeID:A", "PRMtlNameList:L", "CtrlJobID:A", "CtrlJobState:U1",
            "SubstID:A", "SubstLocID:A", "SubstState:U1", "SubstProcState:U1", "SubstIDStatus:U1", "SubstAcquiredID:A", "SubstLotID:A", "SubstSource:A", "SubstDestination:A", "SubstHistory:L", "SubstLocState:U1", "SubstLocSubstID:A",
            "EPTModule:A", "EPTState:U1", "EPTPreviousState:U1", "EPTStateTime:U4", "EPTTaskName:A", "EPTTaskType:U1", "EPTPreviousTaskName:A", "EPTPreviousTaskType:U1", "EPTBlockedReason:U1", "EPTBlockedReasonText:A",
            "*PortStateInfoList:L", "*PortTransferStateList:L", "*PortAssociationStateList:L", "*PortReservationStateList:L", "*PortAccessModeList:L", "*CarrierLocationMatrix:L", "*BufferCapacityList:L",
            "*PRJobList:L", "*PRJobIDList:L", "*PRJobSpace:U2", "*CtrlJobQueue:L", "*CtrlJobSpace:U2", "*EPTStateList:L",
            "PRMtlType:U1", "PRProcessStart:BL", "PRRecipeMethod:U1", "RecVariableList:L", "PRPauseEvent:L", "CarrierInputSpec:L", "CurrentPRJob:L", "DataCollectionPlan:A", "MtrlOutByStatus:L", "MtrlOutSpec:L", "PRJobStatusList:L", "ProcessingCtrlSpec:L", "ProcessOrderMgmt:U1", "StartMethod:BL", "CtrlPauseEvent:L",
            "SubstType:U1", "SubstUsage:U1", "SubstMtrlStatus:U1" };
        static readonly string[] EventList = {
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

        /// <summary>gem300이 켜져 있으면 필요한 변수와 이벤트를 설정에 더한다. 여러 번 불러도 한 번만 더한다.</summary>
        public static void Register(GemConfig c)
        {
            var g = c.gem300; if (!g.enabled || g.Vars != null) return; g.Vars = new Dictionary<string, long>(); g.Events = new Dictionary<string, long>(); int id;
            for (int i = 0; i < VarList.Length; i++) { bool now = VarList[i][0] == '*'; var a = VarList[i].TrimStart('*').Split(':'); if (!g.variableIds.TryGetValue(a[0], out id)) id = g.varBase + 1 + i; g.Vars[a[0]] = id; c.variables.Add(new VarDef { id = id, name = a[0], type = a[1], builtin = now ? "g300:" + a[0] : "" }); }
            for (int i = 0; i < EventList.Length; i++) { if (!g.eventIds.TryGetValue(EventList[i], out id)) id = g.eventBase + 1 + i; g.Events[EventList[i]] = id; c.events.Add(new EventDef { id = id, name = EventList[i] }); }
        }

        // ================ 상태 ================
        const int OutOfService = 0, Blocked = 1, ToLoad = 2, ToUnload = 3; static readonly string[] TransferName = { "OutOfService", "TransferBlocked", "ReadyToLoad", "ReadyToUnload" };
        const int NotRead = 0, Waiting = 1, Ok = 2, Failed = 3; static readonly string[] IdName = { "IDNotRead", "IDWaitingForHost", "IDVerificationOK", "IDVerificationFailed" }, SlotName = { "SlotMapNotRead", "SlotMapWaitingForHost", "SlotMapVerificationOK", "SlotMapVerificationFailed" }, AccessName = { "NotAccessed", "InAccess", "CarrierComplete", "CarrierStopped" };
        const int Queued = 0, SettingUp = 1, WaitStart = 2, Processing = 3, Complete = 4, Pausing = 6, Paused = 7, Stopping = 8, Aborting = 9; static readonly string[] PjName = { "Queued", "SettingUp", "WaitingForStart", "Processing", "ProcessComplete", "", "Pausing", "Paused", "Stopping", "Aborting", "Stopped", "Aborted" };
        const int CQueued = 0, CSelected = 1, CWaitStart = 2, CExecuting = 3, CPaused = 4, CCompleted = 5; static readonly string[] CjName = { "Queued", "Selected", "WaitingForStart", "Executing", "Paused", "Completed" };
        static readonly string[] WhereName = { "AtSource", "AtWork", "AtDestination" }, ProcName = { "NeedsProcessing", "InProcess", "Processed", "Aborted", "Stopped", "Rejected", "Lost", "Skipped" }, ReadName = { "NotConfirmed", "WaitingForHost", "Confirmed", "ConfirmationFailed" }, EptName = { "Idle", "Busy", "Blocked" };

        sealed class Port { public int Id, Transfer = ToLoad, Before = -1; public string Loc; public bool Auto, Reserved, Associated, Present, NoId; public Carrier Carrier; }
        sealed class Carrier { public string Id, Loc = "", Usage = ""; public int IdStatus, SlotStatus, Access, Reason, Capacity; public Port Port; public bool Present, Canceled; public int[] Map, HostMap; public string[] Lots = new string[0], Substs = new string[0]; public DateTime At; }
        sealed class PJob { public string Id = "", Recipe = ""; public int State, Prev, Kind = 13, Method = 1; public bool Auto = true, Told; public List<string> Late = new List<string>(); public List<KeyValuePair<string, int[]>> Mat = new List<KeyValuePair<string, int[]>>(); public List<KeyValuePair<string, Item>> Vars = new List<KeyValuePair<string, Item>>(); public List<long> Pause = new List<long>(); public CJob Ctl; }
        sealed class CJob { public string Id = "", Plan = ""; public int State, Order = 1, Ending; public bool Auto = true, Held; public List<string> Carriers = new List<string>(), Jobs = new List<string>(); public Dictionary<string, int> Done = new Dictionary<string, int>(); public List<long> Pause = new List<long>(); public Item Spec = Item.L(), Out = Item.L(), OutByStatus = Item.L(); }
        sealed class Subst { public string Id, Loc = "", Lot = "", Source = "", Dest = "", Read = ""; public int Where, Proc, IdStatus, Type, Use, Quality; public List<string[]> History = new List<string[]>(); } // Type 0 웨이퍼 1 디스크 2 평판 3 마스크, Use 0 제품 1 시험 2 채움, Quality 품질 구분(뜻은 고객사가 정함)
        sealed class Ept { public int State, Type, Reason; public string Task = "", Text = ""; public DateTime Since = DateTime.UtcNow; }

        readonly GemEquipment g; readonly GemConfig all; readonly Gem300Config cfg; readonly List<Port> ports; readonly Dictionary<string, Carrier> carriers = new Dictionary<string, Carrier>(); readonly List<string> outs = new List<string>();
        readonly Dictionary<string, PJob> pjs = new Dictionary<string, PJob>(); readonly List<string> pjOrder = new List<string>(); readonly List<CJob> cjs = new List<CJob>(); readonly Dictionary<string, Subst> substs = new Dictionary<string, Subst>(); readonly Dictionary<string, Ept> epts;
        bool busy; readonly Queue<long> hits = new Queue<long>();

        internal Gem300(GemEquipment e, GemConfig c)
        {
            g = e; all = c; cfg = c.gem300; epts = cfg.eptModules.ToDictionary(x => x, x => new Ept());
            ports = cfg.loadPorts.Select(p => { bool[] s; bool on = p.inService, auto = p.auto; if (g.Saved.ports.TryGetValue(p.id.ToString(), out s) && s.Length == 2) { on = s[0]; auto = s[1]; } return new Port { Id = p.id, Loc = p.location == "" ? "LP" + p.id : p.location, Auto = auto, Transfer = on ? ToLoad : OutOfService }; }).ToList();
        }

        // ================ 공통 ================
        sealed class Err { public int Code; public string Text; public Err(int c, string t = null) { Code = c; string n; ErrName.TryGetValue(c, out n); Text = GemEquipment.Ascii(t == null ? n ?? "ERROR" : (n ?? "ERROR") + ": " + t); } }
        sealed class Refuse : Exception { public readonly Err E; public Refuse(Err e) : base(e.Text) { E = e; } }
        static Refuse No(int code, string text = null) { return new Refuse(new Err(code, text)); }
        static readonly Dictionary<int, string> ErrName = new Dictionary<int, string> { { 3, "UNKNOWN OBJECT INSTANCE" }, { 4, "UNKNOWN ATTRIBUTE NAME" }, { 5, "READ-ONLY ATTRIBUTE" }, { 6, "UNKNOWN OBJECT TYPE" }, { 7, "INVALID ATTRIBUTE VALUE" }, { 10, "VALIDATION ERROR" }, { 11, "OBJECT IDENTIFIER IN USE" }, { 12, "PARAMETERS IMPROPERLY SPECIFIED" }, { 13, "INSUFFICIENT PARAMETERS SPECIFIED" }, { 14, "UNSUPPORTED OPTION REQUESTED" }, { 15, "BUSY" }, { 16, "NOT AVAILABLE FOR PROCESSING" }, { 17, "COMMAND NOT VALID FOR CURRENT STATE" }, { 21, "RECIPE SPECIFICATION RELATED ERROR" }, { 24, "FAILED DUE TO LACK OF MATERIAL" }, { 29, "UNKNOWN EVENT" }, { 48, "LOAD PORT DOES NOT EXIST" }, { 49, "LOAD PORT ALREADY IN USE" } };
        static Item N1(int v) { return Item.U1((byte)v); }
        static Item Errs(IEnumerable<Err> e) { return Item.L(e.Select(x => Item.L(Item.U2((ushort)x.Code), Item.A(x.Text)))); }
        static Item Ack(List<Err> e) { return Item.L(Item.Bool(e.Count == 0), Errs(e)); }
        static int CaAck(int code) { return code == 14 ? 1 : code == 15 || code == 16 || code == 17 || code == 49 ? 2 : 3; }
        static Dictionary<string, object> D(params object[] a) { var d = new Dictionary<string, object>(); for (int i = 0; i < a.Length; i += 2) d[(string)a[i]] = a[i + 1]; return d; }
        static Item Names(IEnumerable<string> s) { return Item.L(s.Select(Item.A)); }
        // E39 개체 이름 규칙: 1~80자, 화면에 보이는 영문·숫자·기호, 일부 기호 제외
        static string NeedName(string s) { if (s.Length < 1 || s.Length > 80 || s.Any(c => c < 32 || c > 126 || ">:?*~".IndexOf(c) >= 0) || s.Trim() != s) throw No(7, "OBJID"); return s; }

        void Fire(string ev, params object[] kv)
        {
            long id = cfg.Events[ev]; var d = new Dictionary<long, object>(); for (int i = 0; i < kv.Length; i += 2) d[cfg.Vars[(string)kv[i]]] = kv[i + 1] ?? "";
            g.SendEvent(id, d);
        }
        /// <summary>상태를 바꾸는 일은 모두 여기를 거친다. 일이 끝나면 걸려 있던 멈춤을 처리하고, 할 수 있는 만큼 다음 단계로 진행시킨다.</summary>
        T Work<T>(Func<T> act)
        {
            lock (g.Sync)
            {
                if (busy) return act(); busy = true;
                try { return act(); } finally { try { while (true) if (hits.Count > 0) PauseBy(hits.Dequeue()); else if (!Step()) break; } finally { hits.Clear(); busy = false; } }
            }
        }
        /// <summary>서버 요청 처리. 상태 변경 → 응답 → 이벤트 순서를 지킨다.</summary>
        void Host(Message m, Func<Item> act) { g.Hold(); try { g.ReplyTo(m, Work(act)); } finally { g.Release(); } }
        void NeedRemote() { if (g.Control != ControlState.OnlineRemote && !cfg.acceptInLocal) throw No(17, "EQUIPMENT IS NOT IN REMOTE"); }
        /// <summary>장비 프로그램에 물어보고 이어서 처리한다. 거절이면 이유가 담긴 Err, 수락이면 null.</summary>
        void Confirm(Message m, string what, Dictionary<string, object> d, Action<Err> next)
        {
            if (!cfg.confirmJobs) { next(null); return; }
            g.AskProgram(new HostRequest { Kind = "ask", Command = what, Data = d }, (code, q) => { try { next(code == 0 ? null : new Err(10, q.Text == "" ? "REJECTED BY EQUIPMENT" : q.Text)); } catch (Exception e) { g.Say(m.Name + " 처리 실패: " + e); g.RefuseTo(m); } });
        }

        // ================ 로드포트 ================
        Port NeedPort(int id) { var p = ports.FirstOrDefault(x => x.Id == id); if (p == null) throw No(48, id.ToString()); return p; }
        void TellPort(Port p) { g.Notify("port", PortJson(p)); }
        static Dictionary<string, object> PortJson(Port p) { return D("port", p.Id, "location", p.Loc, "transfer", p.Transfer, "transferName", TransferName[p.Transfer], "auto", p.Auto, "reserved", p.Reserved, "present", p.Present, "carrier", p.Carrier == null ? "" : p.Carrier.Id); }
        void SetTransfer(Port p, int to)
        {
            p.Before = -1; int from = p.Transfer; if (from == to) return; p.Transfer = to; Action<string> f = ev => Fire(ev, "PortID", p.Id, "PortTransferState", to, "CarrierID", p.Carrier == null ? "" : p.Carrier.Id);
            if (to == OutOfService) f("PortInServiceToOutOfService");
            else if (from == OutOfService) { f("PortOutOfServiceToInService"); if (to == Blocked) f("PortInServiceToTransferBlocked"); else { f("PortInServiceToTransferReady"); f("PortTransferReadyTo" + TransferName[to]); } }
            else f("Port" + TransferName[from] + "To" + TransferName[to]);
            TellPort(p);
        }
        void SavePort(Port p) { g.Saved.ports[p.Id.ToString()] = new[] { p.Transfer != OutOfService, p.Auto }; g.SaveNow(); }
        void SetService(Port p, bool on) { if (on == (p.Transfer != OutOfService)) return; SetTransfer(p, !on ? OutOfService : p.Present ? Blocked : ToLoad); SavePort(p); }
        void SetAccess(Port p, bool auto) { if (p.Auto == auto) return; p.Auto = auto; Fire(auto ? "PortManualToAuto" : "PortAutoToManual", "PortID", p.Id, "PortAccessMode", auto ? 1 : 0); SavePort(p); TellPort(p); }
        void SetReserve(Port p, bool on) { if (p.Reserved == on) return; p.Reserved = on; Fire(on ? "PortNotReservedToReserved" : "PortReservedToNotReserved", "PortID", p.Id, "PortReservationState", on ? 1 : 0, "CarrierID", p.Carrier == null ? "" : p.Carrier.Id); TellPort(p); }
        void Attach(Port p, Carrier c) { bool had = p.Associated; p.Carrier = c; p.Associated = true; c.Port = p; Fire(had ? "PortAssociatedToAssociated" : "PortNotAssociatedToAssociated", "PortID", p.Id, "CarrierID", c.Id, "PortAssociationState", 1); }
        void Detach(Port p, string cid) { if (!p.Associated) return; p.Associated = false; p.Carrier = null; Fire("PortAssociatedToNotAssociated", "PortID", p.Id, "CarrierID", cid, "PortAssociationState", 0); }

        // ================ 캐리어 ================
        Carrier NeedCarrier(string id) { Carrier c; if (!carriers.TryGetValue(id, out c)) throw No(3, id); return c; }
        static Item MapItem(int[] m) { return Item.L((m ?? new int[0]).Select(N1)); }
        static Item Content(Carrier c) { return Item.L(Enumerable.Range(0, Math.Max(c.Lots.Length, c.Substs.Length)).Select(i => Item.L(Item.A(i < c.Lots.Length ? c.Lots[i] : ""), Item.A(i < c.Substs.Length ? c.Substs[i] : "")))); }
        static object[] Values(Carrier c) { return new object[] { "PortID", c.Port == null ? 0 : c.Port.Id, "CarrierID", c.Id, "CarrierIDStatus", c.IdStatus, "CarrierAccessingStatus", c.Access, "CarrierLocationID", c.Loc, "SlotMapStatus", c.SlotStatus, "SlotMap", MapItem(c.Map), "ContentMap", Content(c), "CarrierReason", c.Reason, "CarrierUsage", c.Usage }; }
        static Dictionary<string, object> CarrierJson(Carrier c) { return D("carrier", c.Id, "port", c.Port == null ? 0 : c.Port.Id, "location", c.Loc, "present", c.Present, "idStatus", c.IdStatus, "slotMapStatus", c.SlotStatus, "access", c.Access, "canceled", c.Canceled, "slotMap", c.Map ?? new int[0], "lots", c.Lots, "substrates", c.Substs, "usage", c.Usage); }
        void TellCarrier(Carrier c, string action) { var d = CarrierJson(c); d["action"] = action; g.Notify("carrier", d); }
        void SetId(Carrier c, int to, bool created = false) { string from = created ? "NoState" : IdName[c.IdStatus]; c.IdStatus = to; Fire("Carrier" + from + "To" + IdName[to], Values(c)); TellCarrier(c, new[] { "expected", "idWaiting", "idOk", "idFailed" }[to]); }
        void SetSlot(Carrier c, int to, int reason) { string from = SlotName[c.SlotStatus]; c.SlotStatus = to; c.Reason = reason; if (to == Ok && c.Map == null) c.Map = c.HostMap; Fire("Carrier" + from + "To" + SlotName[to], Values(c)); if (to == Ok) MakeSubsts(c); TellCarrier(c, new[] { "", "slotMapWaiting", "slotMapOk", "slotMapFailed" }[to]); }
        void SetCarrierAccess(Carrier c, int to) { if (to == 1 ? c.Access != 0 : c.Access != 1) throw No(17, "CARRIER ACCESS " + AccessName[c.Access]); string from = AccessName[c.Access]; c.Access = to; Fire("Carrier" + from + "To" + AccessName[to], Values(c)); TellCarrier(c, "access"); }
        Carrier NewCarrier(string id) { NeedName(id); return carriers[id] = new Carrier { Id = id, Capacity = cfg.slots, At = DateTime.UtcNow }; }
        void Delete(Carrier c)
        {
            carriers.Remove(c.Id); outs.Remove(c.Id); foreach (var s in substs.Values.Where(s => s.Loc.StartsWith(c.Id + ".", StringComparison.Ordinal) && IsSlot(s.Loc, c)).ToList()) RemoveSubst(s);
            Fire("CarrierDeleted", Values(c)); if (c.Port != null && c.Port.Carrier == c) c.Port.Carrier = null; TellCarrier(c, "deleted");
        }
        void ReadAttrs(Carrier c, Item list)
        {
            foreach (var a in list.NeedList().Items)
            {
                a.NeedList(2); var v = a[1];
                switch (a[0].Text)
                {
                    case "Capacity": { long n = v.Int(); if (n < 1 || n > 255) throw No(7, "Capacity"); c.Capacity = (int)n; break; } case "SubstrateCount": break; case "Usage": c.Usage = v.Text; break;
                    case "SlotMap": c.HostMap = v.Type == Fmt.L ? v.Items.Select(x => (int)x.Int()).ToArray() : Enumerable.Range(0, v.Count).Select(i => (int)v.Int(i)).ToArray(); if (c.HostMap.Length == 0) c.HostMap = null; else if (c.HostMap.Any(x => x < 0 || x > 5)) throw No(7, "SlotMap"); break;
                    case "ContentMap": foreach (var x in v.NeedList().Items) x.NeedList(2); c.Lots = v.Items.Select(x => x[0].Text).ToArray(); c.Substs = v.Items.Select(x => x[1].Text).ToArray(); if (c.Substs.Where(x => x != "").GroupBy(x => x).Any(x => x.Count() > 1)) throw No(7, "ContentMap HAS DUPLICATE SUBSTID"); foreach (var x in c.Substs.Where(x => x != "")) NeedName(x); break;
                    default: throw No(4, a[0].Text);
                }
            }
        }
        Carrier ByIdOrPort(string cid, int ptn) { Carrier c; if (cid != "") return carriers.TryGetValue(cid, out c) ? c : null; return NeedPort(ptn).Carrier; }

        /// <summary>캐리어 요청(S3F17, 또는 작업자가 화면에서 한 것). 돌려주는 값은 CAACK: 0 했음, 4 접수했고 끝나면 이벤트로 알림.</summary>
        int CarrierAction(string action, string cid, int ptn, Item attrs)
        {
            Carrier c; Port p; var probe = new Carrier { Id = "" }; ReadAttrs(probe, attrs); // 속성이 틀렸으면 아무것도 바꾸지 않고 거절
            switch (action.ToUpperInvariant())
            {
                case "BIND":
                    p = NeedPort(ptn); NeedName(cid); if (p.Transfer == OutOfService) throw No(17, "PORT OUT OF SERVICE"); if (p.Associated || p.Present) throw No(49); carriers.TryGetValue(cid, out c);
                    if (c != null && (c.Present || c.Port != null)) throw No(11, cid); if (c == null) { c = NewCarrier(cid); ReadAttrs(c, attrs); SetId(c, NotRead, true); } else ReadAttrs(c, attrs); Attach(p, c); SetReserve(p, true); return 0;
                case "CANCELBIND":
                    c = ByIdOrPort(cid, ptn); if (c == null) throw No(3, cid); if (c.Port == null || c.Present) throw No(17); p = c.Port; Delete(c); Detach(p, c.Id); SetReserve(p, false); return 0;
                case "CARRIERNOTIFICATION": NeedName(cid); if (carriers.ContainsKey(cid)) throw No(11, cid); c = NewCarrier(cid); ReadAttrs(c, attrs); SetId(c, NotRead, true); return 0;
                case "CANCELCARRIERNOTIFICATION": c = NeedCarrier(cid); if (c.Present || c.Port != null) throw No(17); Delete(c); return 0;
                case "PROCEEDWITHCARRIER":
                    c = ByIdOrPort(cid, ptn); if (c == null && cid != "") { NameByHost(cid, ptn, attrs, Ok); return 0; } if (c == null) throw No(3, cid); if (!c.Present) throw No(17, "CARRIER NOT AT EQUIPMENT");
                    if (c.IdStatus == Waiting) { ReadAttrs(c, attrs); SetId(c, Ok); return 0; }
                    if (c.IdStatus == Ok && c.SlotStatus == Waiting) { ReadAttrs(c, attrs); SetSlot(c, Ok, 0); return 0; }
                    throw No(17);
                case "CANCELCARRIER": case "CANCELCARRIERATPORT":
                    c = action.Length > 13 ? NeedPort(ptn).Carrier : ByIdOrPort(cid, ptn); if (c == null && cid != "" && action.Length == 13) { c = NameByHost(cid, ptn, attrs, Failed); c.Canceled = true; TellCarrier(c, "cancel"); return 0; }
                    if (c == null) { p = ports.FirstOrDefault(x => x.Id == ptn); if (p == null || !p.Present || !p.NoId) throw No(3, cid); p.NoId = false; g.Notify("carrier", D("action", "cancel", "carrier", "", "port", p.Id)); return 0; }
                    if (!c.Present || c.Access != 0) throw No(17); if (c.IdStatus == Waiting) SetId(c, Failed); else if (c.SlotStatus == Waiting) SetSlot(c, Failed, c.Reason); c.Canceled = true; TellCarrier(c, "cancel"); return 0;
                case "CARRIERRECREATE": // 내려놓지 않고 같은 캐리어를 다시 처리: 새로 올라온 것처럼 번호 읽기부터 다시
                    c = ByIdOrPort(cid, ptn); if (c == null) throw No(3, cid); if (!c.Present || c.Port == null || c.Access == 1 || InUse(c)) throw No(17); p = c.Port; Delete(c); c = NewCarrier(c.Id); ReadAttrs(c, attrs); c.Port = p; SetId(c, NotRead, true); Attach(p, c); if (p.Transfer != Blocked) SetTransfer(p, Blocked); TellCarrier(c, "recreate"); return 0;
                case "CARRIERRELEASE": c = ByIdOrPort(cid, ptn); if (c == null) throw No(3, cid); if (!c.Present || c.Access == 1) throw No(17); TellCarrier(c, "release"); return 4;
                case "CARRIERIN": NeedBuffer(); c = NeedCarrier(cid); if (!c.Present || c.Port == null || c.IdStatus != Ok) throw No(17); if (cfg.buffers.All(b => Free(b) < 1)) throw No(16, "NO BUFFER SPACE"); TellCarrier(c, "in"); return 4;
                case "CARRIEROUT": NeedBuffer(); c = NeedCarrier(cid); if (ptn != 0) NeedPort(ptn); if (!c.Present || c.Port != null) throw No(17); if (outs.Contains(cid)) throw No(15); outs.Add(cid); { var d = CarrierJson(c); d["action"] = "out"; d["toPort"] = ptn; g.Notify("carrier", d); } return 4;
                case "CANCELCARRIEROUT": NeedBuffer(); c = NeedCarrier(cid); if (!outs.Remove(cid)) throw No(17); TellCarrier(c, "cancelOut"); return 0;
                default: throw No(14, action);
            }
        }
        /// <summary>장비가 번호를 못 읽었거나 잘못 읽은 캐리어에 서버가 바른 번호를 준 경우. 그 번호로 새로 등록한다.</summary>
        Carrier NameByHost(string cid, int ptn, Item attrs, int state)
        {
            var p = ports.FirstOrDefault(x => x.Id == ptn); if (p == null || !p.Present || !(p.NoId || p.Carrier != null && p.Carrier.IdStatus == Waiting)) throw No(3, cid); NeedName(cid);
            if (p.Carrier != null) Delete(p.Carrier); var c = NewCarrier(cid); ReadAttrs(c, attrs); c.Present = true; c.Loc = p.Loc; c.Port = p; p.NoId = false; SetId(c, state, true); Attach(p, c); return c;
        }
        void NeedBuffer() { if (cfg.buffers.Count == 0) throw No(14, "NO INTERNAL BUFFER"); }
        BufferDef BufferOf(string loc) { return cfg.buffers.FirstOrDefault(b => loc == b.id || loc.StartsWith(b.id + ".", StringComparison.Ordinal)); }
        int Free(BufferDef b) { return b.capacity - carriers.Values.Count(c => c.Present && BufferOf(c.Loc) == b); }
        Item BufferItem(BufferDef b) { int f = Free(b); return Item.L(Item.A(b.id), Item.A(b.type), N1(f), N1(b.capacity), N1(f)); }
        bool InUse(Carrier c) { return pjs.Values.Any(j => j.State != Queued && j.Mat.Any(m => m.Key == c.Id)); }

        void Placed(Port p)
        {
            if (p.Present) throw No(49); if (p.Transfer == OutOfService) throw No(17, "PORT OUT OF SERVICE"); SetTransfer(p, Blocked); p.Before = -1; p.Present = true; p.NoId = false; Fire("MaterialReceived", "PortID", p.Id, "CarrierID", p.Carrier == null ? "" : p.Carrier.Id); SetReserve(p, false);
        }
        void ReadId(Port p, string id)
        {
            if (!p.Present) throw No(24, "NO CARRIER AT PORT"); var bound = p.Carrier; if (bound != null && bound.Present) throw No(17, "CARRIER ID ALREADY READ");
            if (id == "")
            {
                Fire("CarrierIDReadFail", "PortID", p.Id, "CarrierID", bound == null ? "" : bound.Id); if (bound != null) { bound.Present = true; bound.Loc = p.Loc; SetId(bound, Waiting); } else { p.NoId = true; Fire("CarrierUnknownID", "PortID", p.Id); }
                return;
            }
            NeedName(id); Carrier c; carriers.TryGetValue(id, out c); if (c != null && (c.Present || c.Port != null && c.Port != p)) { Fire("CarrierDuplicateID", "PortID", p.Id, "CarrierID", id); throw No(11, id); }
            if (bound != null && bound != c) Delete(bound); // 예약된 번호와 다른 캐리어가 왔다
            bool known = c != null; if (!known) c = NewCarrier(id); c.Present = true; c.Loc = p.Loc; c.Port = p; c.At = DateTime.UtcNow; p.NoId = false;
            if (known) SetId(c, Ok); else SetId(c, Waiting, true); if (p.Carrier != c) Attach(p, c);
        }
        void ReadMap(Carrier c, int[] map)
        {
            if (!c.Present || c.IdStatus != Ok) throw No(17, "CARRIER ID NOT VERIFIED"); if (c.SlotStatus != NotRead) throw No(17, SlotName[c.SlotStatus]); if (map == null) { SetSlot(c, Waiting, 2); return; }
            if (map.Length == 0 || map.Length > 255 || map.Any(x => x < 0 || x > 5)) throw No(7, "SlotMap"); c.Map = map; c.Capacity = map.Length; bool bad = map.Any(x => x == 4 || x == 5 || x == 0);
            if (!bad && c.HostMap != null && c.HostMap.SequenceEqual(map)) SetSlot(c, Ok, 0); else SetSlot(c, Waiting, bad ? 3 : c.HostMap == null ? 0 : 1); // 이유: 0 서버 확인 필요, 1 서버가 준 것과 다름, 2 읽기 실패, 3 비뚤어지거나 겹친 기판
        }
        void Removed(Port p, bool ready)
        {
            if (!p.Present) throw No(24, "NO CARRIER AT PORT"); if (p.Transfer != OutOfService) SetTransfer(p, Blocked); p.Before = -1; p.Present = false; p.NoId = false; var c = p.Carrier; Fire("MaterialRemoved", "PortID", p.Id, "CarrierID", c == null ? "" : c.Id);
            if (c != null) { Delete(c); Detach(p, c.Id); } if (ready && p.Transfer == Blocked) SetTransfer(p, ToLoad);
        }
        void Moved(Carrier c, string loc)
        {
            if (!c.Present) throw No(17, "CARRIER NOT AT EQUIPMENT"); if (c.Loc == loc) return; var to = ports.FirstOrDefault(p => p.Loc == loc); var from = c.Port; BufferDef nb = BufferOf(loc), ob = BufferOf(c.Loc); if (to == null && nb == null) throw No(3, loc);
            if (to != null && (to.Present || to.Associated && to.Carrier != c)) throw No(49); if (nb != null && nb != ob && Free(nb) < 1) throw No(16, "NO BUFFER SPACE"); c.Loc = loc; c.Port = to;
            Fire("CarrierLocationChanged", Values(c)); if (from != null) { from.Present = false; Detach(from, c.Id); if (from.Transfer == Blocked) SetTransfer(from, ToLoad); }
            if (to != null) { to.Present = true; if (to.Transfer != OutOfService) SetTransfer(to, Blocked); Attach(to, c); outs.Remove(c.Id); } foreach (var b in new[] { ob, nb }.Where(b => b != null).Distinct()) if (ob != nb) Fire("BufferCapacityChanged", "BufferPartitionInfo", BufferItem(b));
        }

        // ================ 프로세스 잡 ================
        PJob NeedPj(string id) { PJob j; if (!pjs.TryGetValue(id, out j)) throw No(3, id); return j; }
        static bool Exec(PJob j) { return j.State >= SettingUp && j.State <= Processing; }
        static bool Pause(PJob j) { return j.State == Pausing || j.State == Paused; }
        static object Plain(Item i) { return i.Type == Fmt.L ? i.ToJson() : i.Text; }
        static Dictionary<string, object> JobJson(PJob j) { return D("kind", "pj", "job", j.Id, "state", j.State, "stateName", PjName[j.State], "recipe", j.Recipe, "method", j.Method, "auto", j.Auto, "materials", j.Mat.Select(x => D("id", x.Key, "slots", x.Value)).ToArray(), "params", j.Vars.Select(x => D("name", x.Key, "value", Plain(x.Value))).ToArray(), "control", j.Ctl == null ? "" : j.Ctl.Id); }
        void TellJob(PJob j, string action) { var d = JobJson(j); d["action"] = action; g.Notify("job", d); }
        void FirePj(PJob j, string ev, int state, int prev) { Fire(ev, "PRJobID", j.Id, "PRJobState", state, "PRJobPreviousState", prev, "PRRecipeID", j.Recipe, "PRMtlNameList", Names(j.Mat.Select(x => x.Key)), "CtrlJobID", j.Ctl == null ? "" : j.Ctl.Id, "PRMtlType", j.Kind, "PRProcessStart", j.Auto, "PRRecipeMethod", j.Method, "RecVariableList", RecipeVars(j), "PRPauseEvent", Item.L(j.Pause.Select(g.IdItem))); }
        static Item RecipeVars(PJob j) { return Item.L(j.Vars.Select(v => Item.L(Item.A(v.Key), v.Value))); }
        void SetPj(PJob j, int to, string ev, string action) { int from = j.State; j.State = to; FirePj(j, ev, to, from); TellJob(j, action); }
        void EndPj(PJob j, int final, string ev) { int from = j.State; j.State = final; pjs.Remove(j.Id); pjOrder.Remove(j.Id); if (j.Ctl != null) j.Ctl.Done[j.Id] = final; FirePj(j, ev, final, from); TellJob(j, "removed"); }

        static List<long> EventIds(Item l) { return l.Type == Fmt.L ? l.Items.Select(x => x.Int()).ToList() : l.Count == 0 ? new List<long>() : new List<long> { l.Int() }; } // 목록이 아니라 값 하나로 오는 서버도 받는다
        static PJob ReadJob(Item id, Item kind, Item mat, Item rcp, Item start, Item pause)
        {
            var j = new PJob { Id = id.Text, Auto = start.Count == 0 || start.Int() != 0, Pause = EventIds(pause), Kind = kind.Type == Fmt.A && kind.Count == 1 && !char.IsDigit(kind.Text[0]) ? kind.Text[0] : (int)kind.Int() };
            foreach (var x in mat.NeedList().Items) if (x.Type == Fmt.L) { x.NeedList(2); j.Mat.Add(new KeyValuePair<string, int[]>(x[0].Text, x[1].NeedList().Items.Select(s => (int)s.Int()).ToArray())); } else j.Mat.Add(new KeyValuePair<string, int[]>(x.Text, new int[0]));
            rcp.NeedList(3); j.Method = (int)rcp[0].Int(); j.Recipe = rcp[1].Text; foreach (var x in rcp[2].NeedList().Items) { x.NeedList(2); j.Vars.Add(new KeyValuePair<string, Item>(x[0].Text, x[1])); }
            return j;
        }
        List<Err> CheckNew(List<PJob> list)
        {
            var e = new List<Err>(); if (list.Count == 0) e.Add(new Err(13)); if (pjs.Count + list.Count > cfg.maxProcessJobs) e.Add(new Err(15, "NO SPACE FOR PROCESS JOB")); foreach (var d in list.GroupBy(x => x.Id).Where(x => x.Count() > 1)) e.Add(new Err(11, d.Key));
            foreach (var j in list) try
                {
                    NeedName(j.Id); if (pjs.ContainsKey(j.Id)) throw No(11, j.Id); if (j.Kind != 13 && j.Kind != 14) throw No(7, "MF"); if (j.Method != 1 && j.Method != 2) throw No(7, "PRRECIPEMETHOD"); if (j.Recipe == "" || cfg.checkRecipe && !g.RecipeExists(j.Recipe)) throw No(21, j.Recipe);
                    foreach (var ce in j.Pause) if (!g.HasEvent(ce)) throw No(29, ce.ToString()); if (j.Mat.Count == 0 && ports.Count > 0) throw No(13, "MATERIAL");
                    if (j.Kind == 13) foreach (var x in j.Mat) { NeedName(x.Key); Carrier c; if (x.Value.Any(s => s < 1 || s > 255)) throw No(7, "SLOTID"); if (carriers.TryGetValue(x.Key, out c) && c.SlotStatus == Ok && Missing(c, x.Value).Any()) throw No(24, x.Key + " SLOT " + string.Join(",", Missing(c, x.Value))); }
                }
                catch (Refuse r) { e.Add(r.E); }
            return e;
        }
        static IEnumerable<int> Missing(Carrier c, int[] slots) { return slots.Where(s => c.Map != null && (s > c.Map.Length || c.Map[s - 1] != 3 && c.Map[s - 1] != 2)); } // 읽은 결과가 없으면 따지지 않는다
        void Add(PJob j) { pjs[j.Id] = j; pjOrder.Add(j.Id); FirePj(j, "PJNoStateToQueued", Queued, Queued); TellJob(j, "created"); }
        void CreateJobs(Message m, List<PJob> list, Func<List<Err>, Item> reply)
        {
            List<Err> e; lock (g.Sync) { try { NeedRemote(); e = CheckNew(list); } catch (Refuse r) { e = new List<Err> { r.E }; } } if (e.Count > 0) { g.ReplyTo(m, reply(e)); return; }
            Confirm(m, "processJobCreate", D("jobs", list.Select(JobJson).ToArray()), no => Host(m, () => { var f = no != null ? new List<Err> { no } : CheckNew(list); if (f.Count == 0) foreach (var j in list) Add(j); return reply(f); })); // 하나라도 틀리면 모두 만들지 않는다
        }
        void PjCommand(PJob j, string cmd)
        {
            switch (cmd.ToUpperInvariant())
            {
                case "START": case "STARTPROCESS": if (j.State != WaitStart) throw No(17, PjName[j.State]); SetPj(j, Processing, "PJWaitingForStartToProcessing", "start"); break;
                case "PAUSE": if (!Exec(j)) throw No(17, PjName[j.State]); j.Prev = j.State; SetPj(j, Pausing, "PJExecutingToPausing", "pause"); break;
                case "RESUME": if (!Pause(j)) throw No(17, PjName[j.State]); { SetPj(j, j.Prev, "PJPauseToExecuting", "resume"); var late = j.Late.ToList(); j.Late.Clear(); foreach (var s in late.TakeWhile(_ => pjs.ContainsValue(j))) try { PjProgress(j, s); } catch (Refuse e) { g.Say("멈춘 동안 온 진행 보고 무시 " + j.Id + " " + s + ": " + e.Message); } break; }
                case "STOP": if (j.State == Queued) goto case "CANCEL"; if (!Exec(j) && !Pause(j)) throw No(17, PjName[j.State]); SetPj(j, Stopping, Exec(j) ? "PJExecutingToStopping" : "PJPauseToStopping", "stop"); break;
                case "ABORT": if (j.State == Queued) goto case "CANCEL"; if (!Exec(j) && !Pause(j) && j.State != Stopping) throw No(17, PjName[j.State]); SetPj(j, Aborting, Exec(j) ? "PJExecutingToAborting" : Pause(j) ? "PJPauseToAborting" : "PJStoppingToAborting", "abort"); break;
                case "CANCEL": if (j.State != Queued) throw No(17, PjName[j.State]); EndPj(j, Queued, "PJQueuedToNoState"); break;
                default: throw No(14, cmd);
            }
        }
        static readonly string[] Progress = { "settingUp", "setupDone", "processComplete", "complete", "paused", "stopped", "aborted" };
        void PjProgress(PJob j, string st) // 장비 프로그램이 알려 주는 진행 상황
        {
            Action<int> need = s => { if (j.State != s) throw No(17, PjName[j.State]); }; if (!Progress.Contains(st)) throw new ArgumentException("모르는 진행 상황 '" + st + "'. 가능한 값: " + string.Join(", ", Progress));
            if (j.State == Stopping && (st == "stopped" || st == "complete")) { EndPj(j, 10, "PJStoppingToNoState"); return; } if (j.State == Aborting && (st == "aborted" || st == "complete")) { EndPj(j, 11, "PJAbortingToNoState"); return; }
            if (j.State == Stopping || j.State == Aborting) return;                                                      // 멈추라고 하기 전에 하던 일의 보고가 늦게 온 것
            if (Pause(j) && (st == "setupDone" || st == "processComplete" || st == "complete")) { if (!j.Late.Contains(st)) j.Late.Add(st); return; } // 멈춤이 풀리면 반영한다
            switch (st)
            {
                case "settingUp": need(Queued); if (cfg.needControlJob && (j.Ctl == null || j.Ctl.State != CExecuting || j.Ctl.Ending != 0)) throw No(17, "CONTROL JOB NOT EXECUTING"); Setup(j); break;
                case "setupDone": need(SettingUp); if (j.Auto) SetPj(j, Processing, "PJSettingUpToProcessing", "start"); else SetPj(j, WaitStart, "PJSettingUpToWaitingForStart", "waiting"); break;
                case "processComplete": need(Processing); SetPj(j, Complete, "PJProcessingToProcessComplete", "processComplete"); break;
                case "complete": if (j.State == Processing) SetPj(j, Complete, "PJProcessingToProcessComplete", "processComplete"); need(Complete); EndPj(j, Complete, "PJProcessCompleteToNoState"); break;
                case "paused": need(Pausing); SetPj(j, Paused, "PJPausingToPaused", "paused"); break;
                default: throw No(17, PjName[j.State]);
            }
        }
        bool Ready(PJob j) // 자재가 와 있고 확인이 끝났는지
        {
            if (j.Kind == 14) return j.Mat.All(x => substs.ContainsKey(x.Key)); if (ports.Count == 0) return true;
            foreach (var x in j.Mat)
            {
                Carrier c; if (!carriers.TryGetValue(x.Key, out c) || !c.Present || c.Canceled || c.IdStatus != Ok || c.SlotStatus != Ok || c.Access > 1) return false;
                if (Missing(c, x.Value).Any()) { if (!j.Told) { j.Told = true; g.Say("프로세스 잡 " + j.Id + ": " + x.Key + "의 빈 칸이 지정되어 시작하지 않음 " + string.Join(",", Missing(c, x.Value))); TellJob(j, "slotEmpty"); } return false; }
            }
            return true;
        }
        void Setup(PJob j) { if (j.Ctl != null) Destinations(j.Ctl); SetPj(j, SettingUp, "PJQueuedToSettingUp", "setup"); }

        // ================ 컨트롤 잡 ================
        CJob NeedCj(string id) { var c = cjs.FirstOrDefault(x => x.Id == id); if (c == null) throw No(3, id); return c; }
        IEnumerable<PJob> Jobs(CJob c) { return c.Jobs.Where(x => pjs.ContainsKey(x) && pjs[x].Ctl == c).Select(x => pjs[x]); }
        int JobState(CJob c, string id) { PJob j; int s; return c.Done.TryGetValue(id, out s) ? s : pjs.TryGetValue(id, out j) ? j.State : Queued; }
        Dictionary<string, object> JobJson(CJob c) { return D("kind", "cj", "job", c.Id, "state", c.State, "stateName", CjName[c.State], "jobs", c.Jobs.ToArray(), "carriers", c.Carriers.ToArray(), "order", c.Order, "auto", c.Auto, "plan", c.Plan, "outByStatus", c.OutByStatus.ToJson()); }
        Item Current(CJob c) { return Names(Jobs(c).Where(j => j.State != Queued).Select(j => j.Id)); }
        Item States(CJob c) { return Item.L(c.Jobs.Select(x => Item.L(Item.A(x), N1(JobState(c, x))))); }
        object[] Values(CJob c) { return new object[] { "CtrlJobID", c.Id, "CtrlJobState", c.State, "CarrierInputSpec", Names(c.Carriers), "CurrentPRJob", Current(c), "DataCollectionPlan", c.Plan, "MtrlOutByStatus", c.OutByStatus, "MtrlOutSpec", c.Out, "PRJobStatusList", States(c), "ProcessingCtrlSpec", c.Spec, "ProcessOrderMgmt", c.Order, "StartMethod", c.Auto, "CtrlPauseEvent", Item.L(c.Pause.Select(g.IdItem)) }; }
        void SetCj(CJob c, int to, string ev) { c.State = to; Fire(ev, Values(c)); var d = JobJson(c); d["action"] = to == CSelected ? "selected" : to == CWaitStart ? "waiting" : to == CExecuting ? "executing" : to == CPaused ? "paused" : to == CCompleted ? "completed" : "queued"; g.Notify("job", d); }
        void DropCj(CJob c, string ev) { cjs.Remove(c); foreach (var j in Jobs(c).ToList()) j.Ctl = null; Fire(ev, Values(c)); var d = JobJson(c); d["action"] = "removed"; g.Notify("job", d); }
        List<Err> CheckNew(CJob c)
        {
            var e = new List<Err>();
            try
            {
                NeedName(c.Id); if (cjs.Any(x => x.Id == c.Id)) throw No(11, c.Id); if (cjs.Count >= cfg.maxControlJobs) throw No(15, "NO SPACE FOR CONTROL JOB"); if (c.Jobs.Count == 0) throw No(13, "ProcessingCtrlSpec"); if (c.Jobs.Distinct().Count() != c.Jobs.Count) throw No(7, "ProcessingCtrlSpec");
                if (c.Order < 1 || c.Order > 3) throw No(7, "ProcessOrderMgmt"); foreach (var ce in c.Pause) if (!g.HasEvent(ce)) throw No(29, ce.ToString()); foreach (var x in c.Jobs) { var j = NeedPj(x); if (j.Ctl != null) throw No(16, x + " IS IN " + j.Ctl.Id); if (j.State != Queued) throw No(17, x); }
                foreach (var x in c.Out.Items) { x.NeedList(2); foreach (var y in x.Items) { if (y.NeedList(2)[0].Type == Fmt.L) throw No(7, "MtrlOutSpec"); foreach (var z in y[1].NeedList().Items) if (z.Int() < 1 || z.Int() > 255) throw No(7, "MtrlOutSpec"); } }
            }
            catch (Refuse r) { e.Add(r.E); }
            catch (SecsFormatException) { e.Add(new Err(7, "MtrlOutSpec")); }
            return e;
        }
        void Add(CJob c) { cjs.Add(c); foreach (var x in c.Jobs) pjs[x].Ctl = c; SetCj(c, CQueued, "CJNoStateToQueued"); }
        void CjCommand(CJob c, int cmd, bool removeJobs)
        {
            Action<int> need = s => { if (c.State != s || c.Ending != 0) throw No(17, CjName[c.State]); };
            Action release = () => { foreach (var j in Jobs(c).Where(j => j.State == Queued).ToList()) if (removeJobs) EndPj(j, Queued, "PJQueuedToNoState"); else { j.Ctl = null; c.Done[j.Id] = Queued; } }; // 남기기를 고르면 잡은 대기 상태로 남아 다른 컨트롤 잡에 쓸 수 있다
            switch (cmd)
            {
                case 1: need(CWaitStart); SetCj(c, CExecuting, "CJWaitingForStartToExecuting"); break;
                case 2: need(CExecuting); SetCj(c, CPaused, "CJExecutingToPaused"); break; // 진행 중인 프로세스 잡은 끝까지 가고, 새 잡만 시작하지 않는다
                case 3: need(CPaused); SetCj(c, CExecuting, "CJPausedToExecuting"); break;
                case 4: need(CQueued); release(); DropCj(c, "CJQueuedToNoState"); break;
                case 5: need(CSelected); c.Held = true; SetCj(c, CQueued, "CJSelectedToQueued"); break;
                case 6: case 7:
                    if (c.State == CQueued) { release(); DropCj(c, "CJQueuedToNoState"); break; } if (c.State == CCompleted || c.Ending == 7 || c.Ending == cmd) throw No(17, CjName[c.State]); c.Ending = cmd; release();
                    foreach (var j in Jobs(c).Where(j => Exec(j) || Pause(j) || cmd == 7 && j.State == Stopping).ToList()) PjCommand(j, cmd == 6 ? "STOP" : "ABORT"); break;
                case 8: need(CQueued); cjs.Remove(c); cjs.Insert(0, c); c.Held = false; break;
                default: throw No(14, cmd.ToString());
            }
        }
        PJob Next(IEnumerable<PJob> jobs, int order)
        {
            var q = jobs.Where(j => j.State == Queued).ToList(); if (q.Count == 0) return null; if (order == cfg.listOrder) return Ready(q[0]) ? q[0] : null; // 적힌 순서대로
            return q.Where(Ready).OrderBy(j => j.Mat.Select(x => { Carrier c; return carriers.TryGetValue(x.Key, out c) ? c.At : DateTime.MinValue; }).DefaultIfEmpty(DateTime.MinValue).Max()).FirstOrDefault(); // 그 밖에는 먼저 도착한 자재부터
        }
        /// <summary>한 단계만 진행시킨다: 대기 중인 컨트롤 잡 선택 → 자재가 오면 실행 → 다음 프로세스 잡 준비 → 다 끝나면 완료. 할 일이 없으면 false.</summary>
        bool Step()
        {
            if (cjs.Count(c => c.State >= CSelected && c.State <= CPaused) < cfg.activeControlJobs) { var n = cjs.FirstOrDefault(c => c.State == CQueued && !c.Held); if (n != null) { foreach (var o in cjs) o.Held = false; SetCj(n, CSelected, "CJQueuedToSelected"); return true; } }
            foreach (var c in cjs)
            {
                if (c.State == CSelected && c.Ending == 0 && (Next(Jobs(c), c.Order) != null || !Jobs(c).Any())) { SetCj(c, c.Auto ? CExecuting : CWaitStart, c.Auto ? "CJSelectedToExecuting" : "CJSelectedToWaitingForStart"); return true; }
                if (Jobs(c).Any(j => j.State != Queued)) continue;
                if (c.State == CExecuting && c.Ending == 0) { var j = Next(Jobs(c), c.Order); if (j != null) { Setup(j); return true; } if (Jobs(c).Any()) continue; }
                else if (c.Ending == 0) continue;
                SetCj(c, CCompleted, c.Ending == 0 ? "CJExecutingToCompleted" : c.Ending == 6 ? "CJActiveToStopped" : "CJActiveToAborted"); DropCj(c, "CJCompletedToNoState"); return true;
            }
            if (!cfg.needControlJob && !pjs.Values.Any(j => j.State != Queued)) { var j = Next(pjOrder.Select(x => pjs[x]).Where(x => x.Ctl == null), 1); if (j != null) { Setup(j); return true; } }
            return false;
        }
        /// <summary>장비가 이벤트를 낼 때마다 불린다. 잡에 "이 이벤트가 나면 멈춤"이 걸려 있으면 멈춘다.</summary>
        internal void OnEvent(long ceid) { if (busy) hits.Enqueue(ceid); else if (pjs.Count + cjs.Count > 0) Work(() => { PauseBy(ceid); return 0; }); }
        void PauseBy(long ceid)
        {
            foreach (var j in pjs.Values.Where(j => Exec(j) && j.Pause.Contains(ceid)).ToList()) PjCommand(j, "PAUSE"); foreach (var c in cjs.Where(c => c.State == CExecuting && c.Ending == 0 && c.Pause.Contains(ceid)).ToList()) CjCommand(c, 2, false);
        }

        // ================ 기판 ================
        static string SlotLoc(string carrier, int slot) { return carrier + "." + slot.ToString("00"); }
        static bool IsSlot(string loc, Carrier c) { int n; return loc.Length > c.Id.Length + 1 && loc.StartsWith(c.Id + ".", StringComparison.Ordinal) && int.TryParse(loc.Substring(c.Id.Length + 1), out n) && n >= 1 && n <= Math.Max(c.Capacity, 1) && loc == SlotLoc(c.Id, n); }
        static int Slots(Carrier c) { return !c.Present || c.SlotStatus != Ok ? 0 : c.Map != null ? c.Map.Length : c.Capacity; } // 기판을 넣고 뺄 수 있는 칸 수. 슬롯 확인이 끝나야 쓸 수 있다
        bool IsSlot(string loc) { return carriers.Values.Any(c => Slots(c) > 0 && IsSlot(loc, c)); }
        Subst NeedSubst(string id) { Subst s; if (!substs.TryGetValue(id, out s)) throw No(3, id); return s; }
        Item History(Subst s) { return Item.L(s.History.Select(h => Item.L(h.Select(Item.A)))); }
        object[] Values(Subst s) { return new object[] { "SubstID", s.Id, "SubstLocID", s.Loc, "SubstState", s.Where, "SubstProcState", s.Proc, "SubstIDStatus", s.IdStatus, "SubstAcquiredID", s.Read, "SubstLotID", s.Lot, "SubstSource", s.Source, "SubstDestination", s.Dest, "SubstHistory", History(s), "SubstType", s.Type, "SubstUsage", s.Use, "SubstMtrlStatus", s.Quality }; }
        static Dictionary<string, object> SubstJson(Subst s) { return D("substrate", s.Id, "location", s.Loc, "lot", s.Lot, "source", s.Source, "destination", s.Dest, "where", s.Where, "process", s.Proc, "idStatus", s.IdStatus, "read", s.Read, "type", s.Type, "usage", s.Use, "quality", s.Quality); }
        void TellSubst(Subst s, string action) { var d = SubstJson(s); d["action"] = action; g.Notify("substrate", d); }
        void Occupy(string loc, string id) { Fire(id == "" ? "SubstLocUnoccupied" : "SubstLocOccupied", "SubstLocID", loc, "SubstLocState", id == "" ? 0 : 1, "SubstLocSubstID", id); }
        Subst NewSubst(string id, string loc, string lot, string source, string dest, int type = 0, int use = 0)
        {
            if (substs.ContainsKey(id)) throw No(11, id); if (substs.Values.Any(x => x.Loc == loc)) throw No(15, loc); var s = substs[id] = new Subst { Id = id, Loc = loc, Lot = lot, Source = source, Dest = dest, Type = type, Use = use, Where = loc == source ? 0 : 1 };
            s.History.Add(new[] { loc, g.ClockText, "" }); Occupy(loc, id); if (s.Where == 0) Fire("SubstNoStateToAtSource", Values(s)); return s;
        }
        void RemoveSubst(Subst s) { substs.Remove(s.Id); Occupy(s.Loc, ""); Fire("SubstRemoved", Values(s)); }
        void MakeSubsts(Carrier c)
        {
            for (int i = 0; i < (c.Map ?? new int[0]).Length; i++)
            {
                if (c.Map[i] != 3 && c.Map[i] != 2) continue; string loc = SlotLoc(c.Id, i + 1), id = i < c.Substs.Length && c.Substs[i] != "" ? c.Substs[i] : loc;
                if (substs.ContainsKey(id) || substs.Values.Any(x => x.Loc == loc)) { g.Say("같은 번호나 같은 자리의 기판이 이미 있어 만들지 않음: " + id); continue; } NewSubst(id, loc, i < c.Lots.Length ? c.Lots[i] : "", loc, loc);
            }
        }
        void Destinations(CJob c) // MtrlOutSpec: [ [ [원래 캐리어, [칸..]], [놓을 캐리어, [칸..]] ], .. ]
        {
            foreach (var x in c.Out.Items)
            {
                string a = x[0][0].Text, b = x[1][0].Text; var from = x[0][1].Items.Select(i => (int)i.Int()).ToList(); var to = x[1][1].Items.Select(i => (int)i.Int()).ToList(); if (from.Count == 0) from = Enumerable.Range(1, 255).ToList();
                for (int i = 0; i < from.Count; i++) { if (to.Count > 0 && i >= to.Count) break; foreach (var s in substs.Values.Where(s => s.Source == SlotLoc(a, from[i]))) s.Dest = SlotLoc(b, to.Count == 0 ? from[i] : to[i]); }
            }
        }
        void Move(Subst s, string loc)
        {
            bool slot = IsSlot(loc); if (!slot && !cfg.locations.Contains(loc)) throw No(3, loc); if (loc == s.Loc) return; if (substs.Values.Any(x => x.Loc == loc)) throw No(15, loc);
            string old = s.Loc, now = g.ClockText; s.History[s.History.Count - 1][2] = now; s.History.Add(new[] { loc, now, "" }); s.Loc = loc; Occupy(old, ""); Occupy(loc, s.Id);
            int to = !slot ? 1 : loc == s.Source && (s.Dest != s.Source || s.Proc == 0) ? 0 : 2; if (to == 2) s.Dest = loc; if (s.Where != 1) SetWhere(s, 1); else if (to == 1) SetWhere(s, 1); if (to != 1) SetWhere(s, to); TellSubst(s, "moved");
        }
        void SetWhere(Subst s, int to) { string ev = "Subst" + WhereName[s.Where] + "To" + WhereName[to]; s.Where = to; Fire(ev, Values(s)); }
        static void CanProc(Subst s, int to) { if (to != s.Proc && (s.Proc > 1 || to == 0 && s.Proc != 1)) throw No(17, ProcName[s.Proc]); }
        void SetProc(Subst s, int to)
        {
            CanProc(s, to); if (to == s.Proc) return; string ev = "Subst" + ProcName[s.Proc] + "To" + ProcName[to]; s.Proc = to; Fire(ev, Values(s)); TellSubst(s, "process");
        }
        void SetRead(Subst s, int to) { string ev = "Subst" + ReadName[s.IdStatus] + "To" + ReadName[to]; s.IdStatus = to; Fire(ev, Values(s)); TellSubst(s, new[] { "", "idWaiting", "idOk", "idFailed" }[to]); }
        void ReadSubst(Subst s, string id) { if (s.IdStatus != 0) throw No(17, ReadName[s.IdStatus]); s.Read = id; SetRead(s, id != "" && id == s.Id ? Ok : Waiting); }
        void ConfirmSubst(Subst s, string id, bool ok)
        {
            if (s.IdStatus != Waiting) throw No(17, ReadName[s.IdStatus]); if (ok && id != "" && id != s.Id) { NeedName(id); if (substs.ContainsKey(id)) throw No(11, id); substs.Remove(s.Id); s.Id = id; substs[id] = s; } SetRead(s, ok ? Ok : Failed);
        }
        static readonly string[] UseName = { "PRODUCT", "TEST", "FILLER" };
        /// <summary>서버가 준 값으로 기판 정보를 고친다. apply가 false면 값과 상태가 맞는지만 본다.</summary>
        void UpdateSubst(Subst s, List<KeyValuePair<string, Item>> set, bool apply)
        {
            if (set.Count == 0) throw No(13); if (set.Select(x => x.Key.ToUpperInvariant()).Distinct().Count() < set.Count) throw No(12, "DUPLICATE"); // 같은 항목이 두 번 오면 앞의 것만 반영된 채 거절될 수 있다
            foreach (var x in set)
            {
                string key = x.Key; Item v = x.Value; int n = 0; Func<int, int> num = max => { long i = v.Int(); if (i < 0 || i > max) throw No(7, key); return (int)i; };
                switch (key.ToUpperInvariant())
                {
                    case "SUBSTTYPE": n = num(3); if (apply) s.Type = n; break;
                    case "SUBSTUSAGE": n = v.Type == Fmt.A ? Array.IndexOf(UseName, v.Text.ToUpperInvariant()) : num(2); if (n < 0) throw No(7, key); if (apply) s.Use = n; break;
                    case "MATERIALSTATUS": n = num(255); if (apply) s.Quality = n; break;
                    case "LOTID": if (apply) s.Lot = v.Text; break;
                    case "SUBSTDESTINATION": if (apply) s.Dest = v.Text; break;
                    case "SUBSTPROCSTATE": n = num(7); CanProc(s, n); if (apply) SetProc(s, n); break;
                    case "SUBSTSTATE": n = num(2); if (n != s.Where && (n != 0 || s.Where != 2)) throw No(17, WhereName[s.Where]); if (apply && n != s.Where) { s.Source = s.Loc; SetWhere(s, 0); } break; // 실제 위치와 다르게 바꿀 수는 없다. 목적지에 놓인 것을 새 출발지로 바꾸는 것만 된다
                    default: throw No(4, key);
                }
            }
            if (apply) TellSubst(s, "updated");
        }

        // ================ 가동 추적 ================
        bool SetEpt(string module, int state, string task, int type, int reason, string text)
        {
            Ept e; if (!epts.TryGetValue(module, out e)) throw new ArgumentException("모르는 단위: " + module); if (state < 0 || state > 2 || type < 0 || type > 255 || reason < 0 || reason > 255) throw new ArgumentException("가동 상태 값 오류");
            if (state != 2) { reason = 0; text = ""; } if (state == 0) { task = ""; type = 0; } if (e.State == state && e.Task == task && e.Type == type && e.Reason == reason && e.Text == text) return false; var now = DateTime.UtcNow;
            var old = e; epts[module] = new Ept { State = state, Task = task, Type = type, Reason = reason, Text = text, Since = now };
            Fire("EPTStateChanged", "EPTModule", module, "EPTState", state, "EPTPreviousState", old.State, "EPTStateTime", (long)Math.Max(0, (now - old.Since).TotalSeconds), "EPTTaskName", task, "EPTTaskType", type, "EPTPreviousTaskName", old.Task, "EPTPreviousTaskType", old.Type, "EPTBlockedReason", reason, "EPTBlockedReasonText", text); return true;
        }

        // ================ 상태 변수와 개체 조회 ================
        internal Item Value(string n)
        {
            lock (g.Sync) switch (n)
                {
                    case "PortStateInfoList": return Item.L(ports.Select(p => Item.L(N1(p.Associated ? 1 : 0), N1(p.Transfer)))); case "PortTransferStateList": return Item.L(ports.Select(p => N1(p.Transfer))); case "PortAssociationStateList": return Item.L(ports.Select(p => N1(p.Associated ? 1 : 0)));
                    case "PortReservationStateList": return Item.L(ports.Select(p => N1(p.Reserved ? 1 : 0))); case "PortAccessModeList": return Item.L(ports.Select(p => N1(p.Auto ? 1 : 0)));
                    case "CarrierLocationMatrix": return Item.L(ports.Select(p => Item.L(Item.A(p.Loc), Item.A(p.Carrier != null && p.Carrier.Present ? p.Carrier.Id : ""))).Concat(carriers.Values.Where(c => c.Present && c.Port == null).OrderBy(c => c.Loc, StringComparer.Ordinal).Select(c => Item.L(Item.A(c.Loc), Item.A(c.Id)))));
                    case "BufferCapacityList": return Item.L(cfg.buffers.Select(BufferItem)); case "PRJobList": return Item.L(pjOrder.Select(x => Item.L(Item.A(x), N1(pjs[x].State)))); case "PRJobIDList": return Names(pjOrder); case "PRJobSpace": return Item.U2((ushort)(cfg.maxProcessJobs - pjs.Count));
                    case "CtrlJobQueue": return Names(cjs.Where(c => c.State == CQueued).Select(c => c.Id)); case "CtrlJobSpace": return Item.U2((ushort)(cfg.maxControlJobs - cjs.Count)); case "EPTStateList": return Item.L(cfg.eptModules.Select(m => Item.L(Item.A(m), N1(epts[m].State))));
                    default: return Item.L();
                }
        }
        static KeyValuePair<string, Item> At(string n, Item v) { return new KeyValuePair<string, Item>(n, v); }
        Dictionary<string, List<KeyValuePair<string, Item>>> Objects(string type)
        {
            var r = new Dictionary<string, List<KeyValuePair<string, Item>>>(); Action<string, KeyValuePair<string, Item>[]> add = (id, a) => { var l = new List<KeyValuePair<string, Item>> { At("ObjType", Item.A(type)), At("ObjID", Item.A(id)) }; l.AddRange(a); r[id] = l; };
            switch (type)
            {
                case "Carrier": foreach (var c in carriers.Values) add(c.Id, new[] { At("Capacity", N1(c.Capacity)), At("SubstrateCount", N1((c.Map ?? new int[0]).Count(x => x == 2 || x == 3))), At("CarrierIDStatus", N1(c.IdStatus)), At("CarrierAccessingStatus", N1(c.Access)), At("ContentMap", Content(c)), At("LocationID", Item.A(c.Loc)), At("SlotMap", MapItem(c.Map)), At("SlotMapStatus", N1(c.SlotStatus)), At("Usage", Item.A(c.Usage)) }); return r;
                case "ProcessJob": foreach (var j in pjs.Values) add(j.Id, new[] { At("PauseEvent", Item.L(j.Pause.Select(g.IdItem))), At("PRJobState", N1(j.State)), At("PRMtlNameList", Names(j.Mat.Select(x => x.Key))), At("PRMtlType", Item.B((byte)j.Kind)), At("PRProcessStart", Item.Bool(j.Auto)), At("PRRecipeMethod", N1(j.Method)), At("RecID", Item.A(j.Recipe)), At("RecVariableList", RecipeVars(j)) }); return r;
                case "ControlJob": foreach (var c in cjs) add(c.Id, new[] { At("CarrierInputSpec", Names(c.Carriers)), At("CurrentPRJob", Current(c)), At("DataCollectionPlan", Item.A(c.Plan)), At("MtrlOutByStatus", c.OutByStatus), At("MtrlOutSpec", c.Out), At("PauseEvent", Item.L(c.Pause.Select(g.IdItem))), At("PRJobStatusList", States(c)), At("ProcessingCtrlSpec", c.Spec), At("ProcessOrderMgmt", N1(c.Order)), At("StartMethod", Item.Bool(c.Auto)), At("State", N1(c.State)) }); return r;
                case "Substrate": foreach (var s in substs.Values) add(s.Id, new[] { At("AcquiredID", Item.A(s.Read)), At("LotID", Item.A(s.Lot)), At("MaterialStatus", N1(s.Quality)), At("SubstDestination", Item.A(s.Dest)), At("SubstHistory", History(s)), At("SubstIDStatus", N1(s.IdStatus)), At("SubstLocID", Item.A(s.Loc)), At("SubstProcState", N1(s.Proc)), At("SubstSource", Item.A(s.Source)), At("SubstState", N1(s.Where)), At("SubstType", N1(s.Type)), At("SubstUsage", N1(s.Use)) }); return r;
                case "SubstLoc": foreach (var l in cfg.locations.Concat(carriers.Values.SelectMany(c => Enumerable.Range(1, Slots(c)).Select(i => SlotLoc(c.Id, i))))) { var s = substs.Values.FirstOrDefault(x => x.Loc == l); add(l, new[] { At("SubstID", Item.A(s == null ? "" : s.Id)), At("SubstLocState", N1(s == null ? 0 : 1)) }); } return r;
                default: return null;
            }
        }
        // 조건 검색. 서버가 준 값(want)이 장비 값(v)과 0 같다, 1 다르다, 2 작다, 3 작거나 같다, 4 크다, 5 크거나 같다, 6 장비 값 목록에 들어 있다, 7 들어 있지 않다
        static bool Match(Item v, Item want, long rel)
        {
            if (rel == 6 || rel == 7) return (rel == 6) == (v.Type == Fmt.L ? v.Items.Any(x => Match(x, want, 0)) : Match(v, want, 0)); int c; double a, b; Func<Item, double?> num = i => { double d; return i.Type != Fmt.L && i.Count == 1 && double.TryParse(i.Text, NumberStyles.Float, CultureInfo.InvariantCulture, out d) ? d : (double?)null; };
            if (v.Type == Fmt.L || want.Type == Fmt.L) c = Item.Encode(v).SequenceEqual(Item.Encode(want)) ? 0 : 1; else if (num(v) != null && num(want) != null) { a = num(v).Value; b = num(want).Value; c = a.CompareTo(b); } else c = string.CompareOrdinal(v.Text, want.Text);
            switch (rel) { case 0: return c == 0; case 1: return c != 0; case 2: return c > 0; case 3: return c >= 0; case 4: return c < 0; case 5: return c <= 0; default: throw No(7, "ATTRRELN"); }
        }
        Item GetAttr(Item b)
        {
            b.NeedList(5); var ids = b[2].NeedList().Items.Select(x => x.Text).ToList(); var want = b[4].NeedList().Items.Select(x => x.Text).ToList(); var errs = new List<Err>(); var found = new List<Item>(); var o = Objects(b[1].Text); if (o == null) errs.Add(new Err(6, b[1].Text));
            else try
                {
                    foreach (var id in ids.Count == 0 ? o.Keys.ToList() : ids)
                    {
                        List<KeyValuePair<string, Item>> a; if (!o.TryGetValue(id, out a)) { errs.Add(new Err(3, id)); continue; } Func<string, Item> get = n => { foreach (var x in a) if (x.Key == n) return x.Value; throw No(4, n); };
                        if (!b[3].NeedList().Items.All(q => Match(get(q.NeedList(3)[0].Text), q[1], q[2].Int()))) continue; found.Add(Item.L(Item.A(id), Item.L((want.Count == 0 ? a.Select(x => x.Key) : want).Select(n => Item.L(Item.A(n), get(n))))));
                    }
                }
                catch (Refuse r) { errs.Add(r.E); found.Clear(); }
            return Item.L(Item.L(found), Item.L(N1(errs.Count == 0 ? 0 : 1), Errs(errs)));
        }

        // ================ 서버가 보낸 메시지 ================
        static int Num(Item i) { return i.Count == 0 ? 0 : (int)i.Int(); }
        /// <summary>작업 하나를 해 보고 거절되면 이유를 모은다.</summary>
        static bool Try(List<Err> e, Action a) { try { a(); return true; } catch (Refuse r) { e.Add(r.E); return false; } }
        internal bool Handle(Message m, int sf)
        {
            var b = m.Body; var e = new List<Err>();
            switch (sf)
            {
                case 3017: { b.NeedList(5); string act = b[1].Text, cid = b[2].Text; int ptn = Num(b[3]); b[4].NeedList(); Host(m, () => { int a = 0; Try(e, () => { NeedRemote(); a = CarrierAction(act, cid, ptn, b[4]); }); return Item.L(N1(e.Count > 0 ? CaAck(e[0].Code) : a), Errs(e)); }); return true; }
                case 3019: Host(m, () => { Try(e, () => { NeedRemote(); NeedBuffer(); foreach (var x in outs.ToList()) CarrierAction("CancelCarrierOut", x, 0, Item.L()); }); return Item.L(N1(e.Count > 0 ? CaAck(e[0].Code) : 0), Errs(e)); }); return true;
                case 3025: b.NeedList(3); b[2].NeedList(); Host(m, () => { Try(e, () => { NeedRemote(); PortAction(b[0].Text, Num(b[1]), b[2]); }); return Item.L(N1(e.Count > 0 ? CaAck(e[0].Code) : 0), Errs(e)); }); return true;
                case 3027:
                    {
                        b.NeedList(2); int mode = Num(b[0]); var ids = b[1].NeedList().Items.Select(Num).ToList(); var bad = new List<Item>();
                        Host(m, () => { if (!Try(e, () => { NeedRemote(); if (mode > 1) throw No(7, "ACCESSMODE"); })) return Item.L(N1(CaAck(e[0].Code)), Item.L()); foreach (int id in ids.Count == 0 ? ports.Select(p => p.Id).ToList() : ids) if (!Try(e, () => SetAccess(NeedPort(id), mode == 1))) bad.Add(Item.L(N1(id), Item.U2((ushort)e.Last().Code), Item.A(e.Last().Text))); return Item.L(N1(e.Count > 0 ? CaAck(e[0].Code) : 0), Item.L(bad)); }); return true;
                    }
                case 3029: case 3031: b.NeedList(sf == 3029 ? 4 : 5); Tag(m, b, sf == 3031); return true;
                case 14001: { Item r; lock (g.Sync) r = GetAttr(b); g.ReplyTo(m, r); return true; }
                case 14009: b.NeedList(3); CreateControl(m, b); return true;
                case 14019: b.NeedList(5); foreach (var x in b[4].NeedList().Items) x.NeedList(2); Service(m, b[2].Text, b[3].Text, b[4]); return true;
                case 16005: b.NeedList(4); Host(m, () => { Try(e, () => { NeedRemote(); PjCommand(NeedPj(b[1].Text), b[2].Text); }); return Item.L(b[1], Ack(e)); }); return true;
                case 16011: b.NeedList(7); CreateJobs(m, new List<PJob> { ReadJob(b[1], b[2], b[3], b[4], b[5], b[6]) }, x => Item.L(b[1], Ack(x))); return true;
                case 16015: { var list = b.NeedList(2)[1].NeedList().Items.Select(x => { x.NeedList(6); return ReadJob(x[0], x[1], x[2], x[3], x[4], x[5]); }).ToList(); CreateJobs(m, list, x => Item.L(Names(x.Count > 0 ? new string[0] : list.Select(j => j.Id)), Ack(x))); return true; }
                case 16017: { var ids = b.NeedList().Items.Select(x => x.Text).ToList(); var gone = new List<string>(); Host(m, () => { if (Try(e, NeedRemote)) foreach (var id in ids.Count == 0 ? pjOrder.Where(x => pjs[x].State == Queued && pjs[x].Ctl == null).ToList() : ids) if (Try(e, () => { var j = NeedPj(id); if (j.Ctl != null) throw No(17, id + " IS IN " + j.Ctl.Id); PjCommand(j, "CANCEL"); })) gone.Add(id); return Item.L(Names(gone), Ack(e)); }); return true; }
                case 16019: g.ReplyTo(m, Value("PRJobList")); return true;
                case 16021: g.ReplyTo(m, Value("PRJobSpace")); return true;
                case 16023: b.NeedList(2); foreach (var x in b[1].NeedList().Items) x.NeedList(2); Host(m, () => { Try(e, () => { NeedRemote(); var j = NeedPj(b[0].Text); if (j.State > WaitStart) throw No(17, PjName[j.State]); if (j.Method != 2) throw No(14, "PRRECIPEMETHOD IS NOT 2"); foreach (var x in b[1].Items) { j.Vars.RemoveAll(v => v.Key == x[0].Text); j.Vars.Add(new KeyValuePair<string, Item>(x[0].Text, x[1])); } TellJob(j, "params"); }); return Ack(e); }); return true;
                case 16025: { var ids = b.NeedList(2)[0].NeedList().Items.Select(x => x.Text).ToList(); bool auto = b[1].Int() != 0; var done = new List<string>(); Host(m, () => { if (Try(e, NeedRemote)) foreach (var id in ids) if (Try(e, () => { var j = NeedPj(id); if (j.State > WaitStart) throw No(17, PjName[j.State]); j.Auto = auto; if (auto && j.State == WaitStart) PjCommand(j, "START"); })) done.Add(id); return Item.L(Names(done), Ack(e)); }); return true; }
                case 16027:
                    {
                        b.NeedList(3); b[2].NeedList(); int cmd = Num(b[1]); string p = b[2].Count == 2 ? (b[2][0].Text + " " + b[2][1].Text).ToUpperInvariant() : ""; bool remove = p.Contains("REMOVE") || !p.Contains("SAVE") && p.EndsWith(" 1");
                        Host(m, () => { Try(e, () => { NeedRemote(); CjCommand(NeedCj(b[0].Text), cmd, remove); }); return Item.L(Item.Bool(e.Count == 0), Item.L(Item.U2((ushort)(e.Count > 0 ? e[0].Code : 0)), Item.A(e.Count > 0 ? e[0].Text : ""))); }); return true;
                    }
                default: return false;
            }
        }
        void PortAction(string act, int ptn, Item pars)
        {
            var p = NeedPort(ptn);
            switch (act.ToUpperInvariant())
            {
                case "CHANGESERVICESTATUS": { var v = pars.Items.Select(x => x.NeedList(2)).FirstOrDefault(x => x[0].Text.Equals("ServiceStatus", StringComparison.OrdinalIgnoreCase)); if (v == null) throw No(13, "ServiceStatus"); string t = v[1].Text.Replace(" ", "").ToUpperInvariant(); if (t != "0" && t != "1" && t != "INSERVICE" && t != "OUTOFSERVICE") throw No(7, "ServiceStatus"); SetService(p, t == "1" || t == "INSERVICE"); break; }
                case "RESERVEATPORT": if (p.Transfer != ToLoad || p.Reserved) throw No(17); SetReserve(p, true); break;
                case "CANCELRESERVATIONATPORT": if (!p.Reserved || p.Associated) throw No(17); SetReserve(p, false); break;
                default: throw No(14, act);
            }
        }
        void Tag(Message m, Item b, bool write) // 캐리어 꼬리표(RFID 등) 읽기·쓰기는 장비 프로그램이 한다
        {
            Func<int, string, Err, Item> reply = (a, data, x) => { var list = Errs(x == null ? new Err[0] : new[] { x }); return write ? Item.L(N1(a), list) : Item.L(Item.A(data), Item.L(N1(a), list)); };
            lock (g.Sync) { var e = new List<Err>(); if (!Try(e, () => { NeedRemote(); if (b[1].Text != "" && !carriers.ContainsKey(b[1].Text) || b[1].Text == "" && ports.All(p => p.Loc != b[0].Text)) throw No(3, b[1].Text == "" ? b[0].Text : b[1].Text); })) { g.ReplyTo(m, reply(CaAck(e[0].Code), "", e[0])); return; } }
            var d = D("location", b[0].Text, "carrier", b[1].Text, "segment", b[2].Text, "length", Num(b[3])); if (write) d["data"] = b[4].Text;
            g.AskProgram(new HostRequest { Kind = "ask", Command = write ? "carrierTagWrite" : "carrierTagRead", Data = d }, (code, q) => g.ReplyTo(m, code == 0 ? reply(0, q.Text, null) : reply(2, "", new Err(10, q.Text == "" ? "REJECTED BY EQUIPMENT" : q.Text))));
        }
        void CreateControl(Message m, Item b)
        {
            var c = new CJob(); var e = new List<Err>(); if (b[1].Text != "ControlJob") e.Add(new Err(b[1].Text == "ProcessJob" ? 14 : 6, b[1].Text));
            else foreach (var a in b[2].NeedList().Items)
                {
                    a.NeedList(2); var v = a[1];
                    switch (a[0].Text)
                    {
                        case "ObjID": c.Id = v.Text; break; case "ObjType": break; case "CarrierInputSpec": c.Carriers = v.NeedList().Items.Select(x => x.Text).ToList(); break; case "MtrlOutSpec": c.Out = v.NeedList(); break; case "MtrlOutByStatus": c.OutByStatus = v.NeedList(); break;
                        case "ProcessingCtrlSpec": c.Spec = v.NeedList(); c.Jobs = v.Items.Select(x => x.Type == Fmt.L ? x[0].Text : x.Text).ToList(); break; case "ProcessOrderMgmt": c.Order = Num(v); break; case "StartMethod": c.Auto = Num(v) != 0; break; case "PauseEvent": c.Pause = EventIds(v); break; case "DataCollectionPlan": c.Plan = v.Text; break;
                        case "CurrentPRJob": case "PRJobStatusList": case "State": e.Add(new Err(5, a[0].Text)); break; default: e.Add(new Err(4, a[0].Text)); break;
                    }
                }
            Func<List<Err>, Item> reply = x => Item.L(Item.A(x.Count == 0 ? "ControlJob:" + c.Id + ">" : ""), b[2], Item.L(N1(x.Count == 0 ? 0 : 1), Errs(x)));
            lock (g.Sync) if (e.Count == 0) { if (c.Id == "") c.Id = "CJ-" + g.ClockText; if (Try(e, NeedRemote)) e = CheckNew(c); } if (e.Count > 0) { g.ReplyTo(m, reply(e)); return; }
            Confirm(m, "controlJobCreate", JobJson(c), no => Host(m, () => { var f = no != null ? new List<Err> { no } : CheckNew(c); if (f.Count == 0) Add(c); return reply(f); }));
        }
        // 서비스 응답: 0 했음, 1 없는 서비스, 2 지금 불가, 3 값이 틀림, 5 거절, 6 없는 개체
        static int SvcAck(int code) { return code == 14 ? 1 : code == 15 || code == 16 || code == 17 ? 2 : code == 10 ? 5 : code == 3 || code == 6 ? 6 : 3; }
        void Service(Message m, string spec, string svc, Item pars) // S14F19: 기판 번호 확인(ProceedWithSubstrate)·취소(CancelSubstrate), 기판 정보 고치기(UpdateSubstrateObject)
        {
            string id = "", loc = "", act = svc.ToUpperInvariant(); var set = new List<KeyValuePair<string, Item>>(); int k = spec.IndexOf(':'); string type = k < 0 ? spec : spec.Substring(0, k);
            foreach (var x in pars.Items) switch (x[0].Text.ToUpperInvariant()) { case "SUBSTID": case "SUBSTRATEID": id = x[1].Text; break; case "SUBSTLOCID": case "SUBSTRATELOCATIONID": loc = x[1].Text; break; default: set.Add(new KeyValuePair<string, Item>(x[0].Text, x[1])); break; }
            if (id == "" && k >= 0) id = spec.Substring(k + 1).TrimEnd('>');
            Func<List<Err>, Item> reply = e => Item.L(Item.B((byte)(e.Count == 0 ? 0 : SvcAck(e[0].Code))), Item.U4(0), Item.L(), Item.L(N1(e.Count == 0 ? 0 : 1), Errs(e)));
            Func<Subst> find = () => { NeedRemote(); if (type != "" && !type.Equals("Substrate", StringComparison.OrdinalIgnoreCase)) throw No(6, type); if (act != "PROCEEDWITHSUBSTRATE" && act != "CANCELSUBSTRATE" && act != "UPDATESUBSTRATEOBJECT") throw No(14, svc); return (loc == "" ? null : substs.Values.FirstOrDefault(x => x.Loc == loc)) ?? NeedSubst(id); };
            if (act != "UPDATESUBSTRATEOBJECT") { Host(m, () => { var e = new List<Err>(); Try(e, () => ConfirmSubst(find(), id, act[0] == 'P')); return reply(e); }); return; }
            var bad = new List<Err>(); Subst s = null; lock (g.Sync) Try(bad, () => { s = find(); UpdateSubst(s, set, false); }); if (bad.Count > 0) { g.ReplyTo(m, reply(bad)); return; }
            Confirm(m, "substrateUpdate", D("substrate", s.Id, "location", s.Loc, "params", set.Select(x => D("name", x.Key, "value", Plain(x.Value))).ToArray()), no => Host(m, () => { var e = new List<Err>(); if (no != null) e.Add(no); else Try(e, () => { var t = find(); UpdateSubst(t, set, false); UpdateSubst(t, set, true); }); return reply(e); }));
        }

        // ================ 장비 프로그램이 부르는 명령 ================
        static readonly string[] Cmds = { "carrierComing", "carrierPlaced", "carrierRemoved", "carrierId", "slotMap", "carrierAccess", "carrierMoved", "carrierAction", "readyToLoad", "readyToUnload", "portService", "portAccess", "portReserve", "pjCreate", "pjState", "pjCommand", "cjCreate", "cjCommand", "substCreate", "substMove", "substAtSource", "substProcess", "substId", "substConfirm", "substRemove", "ept", "gem300" };
        public static bool Knows(string cmd) { return Cmds.Contains(cmd); }
        static string S(IDictionary<string, object> d, string k, string def = null) { object v; if (d.TryGetValue(k, out v) && v != null) return Convert.ToString(v, CultureInfo.InvariantCulture); if (def == null) throw new ArgumentException("'" + k + "' 값이 필요합니다"); return def; }
        static int I(IDictionary<string, object> d, string k, int? def = null) { return int.Parse(S(d, k, def == null ? null : def.Value.ToString()), CultureInfo.InvariantCulture); }
        static bool Yes(IDictionary<string, object> d, string k, bool? def = null) { string s = S(d, k, def == null ? null : def.Value.ToString()); return s == "1" || s.Equals("true", StringComparison.OrdinalIgnoreCase); }
        static List<object> Arr(IDictionary<string, object> d, string k) { object v; if (!d.TryGetValue(k, out v) || v == null) return new List<object>(); return v is string ? ((string)v).Split(new[] { ',' }, StringSplitOptions.RemoveEmptyEntries).Select(x => (object)x.Trim()).ToList() : ((IEnumerable<object>)v).ToList(); }
        static int Pick(string s, string[] names) { int n; if (int.TryParse(s, out n) && n >= 0 && n < names.Length) return n; n = Array.FindIndex(names, x => x.Equals(s, StringComparison.OrdinalIgnoreCase)); if (n < 0) throw new ArgumentException("모르는 값 '" + s + "'. 가능한 값: " + string.Join(", ", names)); return n; }
        Carrier CarrierOf(IDictionary<string, object> d) { string id = S(d, "carrier", ""); if (id != "") return NeedCarrier(id); var c = NeedPort(I(d, "port")).Carrier; if (c == null) throw No(24, "NO CARRIER AT PORT"); return c; }
        Subst SubstOf(IDictionary<string, object> d) { string id = S(d, "substrate", ""); if (id != "") return NeedSubst(id); string at = S(d, "at"); var s = substs.Values.FirstOrDefault(x => x.Loc == at); if (s == null) throw No(24, "NO SUBSTRATE AT " + at); return s; }
        static int[] MapOf(IDictionary<string, object> d, string k) { object v; if (!d.TryGetValue(k, out v) || v == null) return null; if (v is string && !((string)v).Contains(",")) return ((string)v).Select(c => c - '0').ToArray(); return Arr(d, k).Select(x => Convert.ToInt32(x, CultureInfo.InvariantCulture)).ToArray(); }

        public object Api(string cmd, IDictionary<string, object> d)
        {
            try { return Work(() => Do(cmd, d)); } catch (Refuse e) { throw new ArgumentException(e.Message + " (코드 " + e.E.Code + ")"); }
        }
        object Do(string cmd, IDictionary<string, object> d)
        {
            switch (cmd)
            {
                case "carrierComing": { var p = NeedPort(I(d, "port")); if (Yes(d, "on", true)) { if (p.Transfer < ToLoad) throw No(17, TransferName[p.Transfer]); int was = p.Transfer; SetTransfer(p, Blocked); p.Before = was; } else { if (p.Transfer != Blocked || p.Before < 0) throw No(17, TransferName[p.Transfer]); p.Transfer = p.Before; p.Before = -1; Fire("PortTransferBlockedToTransferReady", "PortID", p.Id, "PortTransferState", p.Transfer); Fire("PortTransferReadyTo" + TransferName[p.Transfer], "PortID", p.Id, "PortTransferState", p.Transfer); TellPort(p); } return null; }
                case "carrierPlaced": Placed(NeedPort(I(d, "port"))); return null;
                case "carrierRemoved": Removed(NeedPort(I(d, "port")), Yes(d, "ready", true)); return null;
                case "carrierId": { var p = NeedPort(I(d, "port")); ReadId(p, S(d, "carrier", "")); return p.Carrier == null ? null : CarrierJson(p.Carrier); }
                case "slotMap": { var c = CarrierOf(d); ReadMap(c, MapOf(d, "map")); return CarrierJson(c); }
                case "carrierAccess": SetCarrierAccess(CarrierOf(d), Pick(S(d, "state"), AccessName)); return null;
                case "carrierMoved": Moved(NeedCarrier(S(d, "carrier")), S(d, "location")); return null;
                case "carrierAction":
                    {
                        var a = new List<Item>(); if (d.ContainsKey("usage")) a.Add(Item.L(Item.A("Usage"), Item.A(S(d, "usage")))); var map = MapOf(d, "slotMap"); if (map != null) a.Add(Item.L(Item.A("SlotMap"), MapItem(map)));
                        if (d.ContainsKey("substrates")) { var lots = Arr(d, "lots"); a.Add(Item.L(Item.A("ContentMap"), Item.L(Arr(d, "substrates").Select((x, i) => Item.L(Item.A(i < lots.Count ? Convert.ToString(lots[i]) : ""), Item.A(Convert.ToString(x))))))); } return CarrierAction(S(d, "action"), S(d, "carrier", ""), I(d, "port", 0), Item.L(a));
                    }
                case "readyToLoad": { var p = NeedPort(I(d, "port")); if (p.Transfer != Blocked || p.Present) throw No(17, TransferName[p.Transfer]); SetTransfer(p, ToLoad); return null; }
                case "readyToUnload": { var p = NeedPort(I(d, "port")); if (p.Transfer != Blocked || !p.Present || p.Carrier != null && p.Carrier.Access == 1) throw No(17, TransferName[p.Transfer]); SetTransfer(p, ToUnload); return null; }
                case "portService": SetService(NeedPort(I(d, "port")), Yes(d, "on")); return null;
                case "portAccess": SetAccess(NeedPort(I(d, "port")), Yes(d, "auto")); return null;
                case "portReserve": { var p = NeedPort(I(d, "port")); bool on = Yes(d, "on"); if (on && p.Transfer != ToLoad || !on && p.Associated) throw No(17); SetReserve(p, on); return null; }
                case "pjCreate":
                    {
                        var j = new PJob { Id = S(d, "job"), Recipe = S(d, "recipe"), Method = I(d, "method", 1), Auto = Yes(d, "auto", true), Kind = I(d, "kind", 13), Pause = Arr(d, "pauseEvents").Select(x => Convert.ToInt64(x, CultureInfo.InvariantCulture)).ToList() };
                        foreach (var x in Arr(d, "materials")) { var o = x as IDictionary<string, object>; j.Mat.Add(o == null ? new KeyValuePair<string, int[]>(Convert.ToString(x), new int[0]) : new KeyValuePair<string, int[]>(S(o, "id"), Arr(o, "slots").Select(s => Convert.ToInt32(s, CultureInfo.InvariantCulture)).ToArray())); }
                        foreach (var x in Arr(d, "params").Cast<IDictionary<string, object>>()) j.Vars.Add(new KeyValuePair<string, Item>(S(x, "name"), Item.A(S(x, "value", "")))); var e = CheckNew(new List<PJob> { j }); if (e.Count > 0) throw new Refuse(e[0]); Add(j); return null;
                    }
                case "pjState": { var j = NeedPj(S(d, "job")); PjProgress(j, S(d, "state")); return PjName[j.State]; }
                case "pjCommand": { var j = NeedPj(S(d, "job")); PjCommand(j, S(d, "command")); return PjName[j.State]; }
                case "cjCreate": { var c = new CJob { Id = S(d, "job"), Order = I(d, "order", 1), Auto = Yes(d, "auto", true), Jobs = Arr(d, "jobs").Select(Convert.ToString).ToList(), Carriers = Arr(d, "carriers").Select(Convert.ToString).ToList() }; c.Spec = Item.L(c.Jobs.Select(x => Item.L(Item.A(x), Item.L(), Item.L()))); var e = CheckNew(c); if (e.Count > 0) throw new Refuse(e[0]); Add(c); return null; }
                case "cjCommand": CjCommand(NeedCj(S(d, "job")), 1 + Pick(S(d, "command"), new[] { "start", "pause", "resume", "cancel", "deselect", "stop", "abort", "hoq" }), Yes(d, "removeJobs", false)); return null;
                case "substCreate": { string loc = S(d, "location"); if (!IsSlot(loc) && !cfg.locations.Contains(loc)) throw No(3, loc); return SubstJson(NewSubst(NeedName(S(d, "substrate")), loc, S(d, "lot", ""), S(d, "source", loc), S(d, "destination", loc), I(d, "type", 0), I(d, "usage", 0))); }
                case "substMove": { var s = SubstOf(d); Move(s, S(d, "location")); return SubstJson(s); }
                case "substProcess": { var s = SubstOf(d); int to = Pick(S(d, "state"), ProcName), q = I(d, "quality", s.Quality); CanProc(s, to); if (q < 0 || q > 255) throw No(7, "quality"); s.Quality = q; SetProc(s, to); return null; }
                case "substId": { var s = SubstOf(d); ReadSubst(s, S(d, "read", "")); return SubstJson(s); }
                case "substConfirm": ConfirmSubst(SubstOf(d), S(d, "newId", ""), Yes(d, "ok")); return null;
                case "substAtSource": { var s = SubstOf(d); if (s.Where != 2) throw No(17, WhereName[s.Where]); s.Source = s.Loc; SetWhere(s, 0); TellSubst(s, "atSource"); return SubstJson(s); } // 그 자리에서 다시 처리할 때: 목적지를 새 출발지로
                case "substRemove": { var s = SubstOf(d); RemoveSubst(s); return null; }
                case "ept": return SetEpt(S(d, "module", cfg.eptModules[0]), Pick(S(d, "state"), EptName), S(d, "task", ""), I(d, "taskType", 0), I(d, "reason", 0), S(d, "text", ""));
                default: return D("ports", ports.Select(PortJson).ToArray(), "carriers", carriers.Values.Select(CarrierJson).ToArray(), "processJobs", pjOrder.Select(x => JobJson(pjs[x])).ToArray(), "controlJobs", cjs.Select(JobJson).ToArray(), "substrates", substs.Values.Select(SubstJson).ToArray(), "ept", cfg.eptModules.Select(m => D("module", m, "state", epts[m].State, "stateName", EptName[epts[m].State], "task", epts[m].Task)).ToArray());
            }
        }
    }
}
