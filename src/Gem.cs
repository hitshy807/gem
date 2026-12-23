// GEM 장비 동작: 통신/제어 상태, 변수, 보고, 알람, 원격 명령, 레시피, 시계, 저장 후 재전송, 추적
using System;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Threading;

namespace GemDriver
{
    public enum ControlState { EquipmentOffline = 1, AttemptOnline = 2, HostOffline = 3, OnlineLocal = 4, OnlineRemote = 5 }

    /// <summary>장비 프로그램의 답을 기다리는 서버 요청. 한 번만 답할 수 있고 시간이 지나면 자동으로 답한다.</summary>
    public sealed class HostRequest
    {
        public string Kind; public string Command; public List<KeyValuePair<string, Item>> Params = new List<KeyValuePair<string, Item>>(); public Message Message;
        public Dictionary<string, object> Data;                       // Kind == "ask": 장비 프로그램에 물어볼 내용
        public string Text = ""; public List<object> Errors;         // 장비 프로그램이 답할 때 붙인 이유
        internal Action<int, Item> Answer; int done; internal Timer Timeout;
        public bool Reply(int code, Item body = null)
        {
            if (Interlocked.Exchange(ref done, 1) != 0) return false;
            var t = Timeout; if (t != null) t.Dispose();
            Answer(code, body); return true;
        }
    }

    public sealed partial class GemEquipment : IDisposable
    {
        sealed class Outgoing { public byte S, F; public Item Body; public bool Unload; public string What; }
        sealed class Trace { public Timer T; public long[] Ids; public long Total, Count; public int Group; public Item Id; public List<Item> Buf = new List<Item>(); }

        readonly GemConfig cfg; readonly FileLog log; readonly ISecsLink hs; readonly object sync = new object(); readonly string stateFile; readonly Fmt idFmt;
        readonly Dictionary<long, VarDef> vars; readonly Dictionary<long, EcDef> ecs; readonly Dictionary<long, EventDef> evs; readonly Dictionary<long, AlarmDef> als;
        readonly Dictionary<long, Item> values = new Dictionary<long, Item>(); readonly HashSet<long> alarmSet = new HashSet<long>(), evOn, alOn;
        readonly BlockingCollection<Outgoing> outbox = new BlockingCollection<Outgoing>(20000); readonly Spool spool; ControlState previous; long spoolTotal; string spoolStart = "", spoolFull = ""; readonly Dictionary<string, Trace> traces = new Dictionary<string, Trace>();
        readonly ManualResetEvent stop = new ManualResetEvent(false); readonly AutoResetEvent commKick = new AutoResetEvent(false);
        SavedState saved; public readonly Gem300 G300; ControlState control; volatile bool communicating, commPending; int dataId; TimeSpan clockOffset = TimeSpan.Zero; long dropped; int commEpoch;

        // 장비 프로그램에 알리는 일
        internal Func<bool> HasProgram = () => true;                          // 접속한 장비 프로그램이 있는지
        public event Action<HostRequest> HostRequested;                       // 원격 명령, 통과 메시지
        public event Action<string, Dictionary<string, object>> Notified;     // 그 밖의 알림

        public GemEquipment(GemConfig c, FileLog l)
        {
            Gem300.Register(c); cfg = c; log = l; Directory.CreateDirectory(c.dataDir); Directory.CreateDirectory(c.recipeDir);
            stateFile = Path.Combine(c.dataDir, "state.json"); idFmt = F(c.idFormat);
            vars = c.variables.ToDictionary(v => v.id); ecs = c.constants.ToDictionary(v => v.id); evs = c.events.ToDictionary(v => v.id); als = c.alarms.ToDictionary(v => v.id);
            foreach (var v in c.variables) values[v.id] = Item.Make(F(v.type), v.value ?? (F(v.type) == Fmt.A || F(v.type) == Fmt.L ? null : (object)0));
            foreach (var v in c.constants) values[v.id] = Item.Make(F(v.type), v.value);
            saved = SavedState.Load(stateFile, log.Write);
            foreach (var kv in saved.constants) { long id; if (long.TryParse(kv.Key, out id) && ecs.ContainsKey(id)) try { var it = Item.Decode(Convert.FromBase64String(kv.Value)); if (it.Type == F(ecs[id].type)) values[id] = it; } catch { } }
            // 설정에서 사라진 번호는 버린다
            foreach (var k in saved.reports.Where(r => r.Value.Any(v => !HasVar(v))).Select(r => r.Key).ToList()) saved.reports.Remove(k);
            foreach (var k in saved.links.Keys.ToList()) if (!evs.ContainsKey(long.Parse(k))) saved.links.Remove(k); else saved.links[k] = saved.links[k].Where(r => saved.reports.ContainsKey(r.ToString())).ToArray();
            evOn = new HashSet<long>(saved.events.Where(evs.ContainsKey));
            alOn = new HashSet<long>(saved.alarmsInitialized ? saved.alarms.Where(als.ContainsKey) : als.Values.Where(a => a.enabled).Select(a => a.id));
            spool = new Spool(Path.Combine(c.dataDir, "spool.dat"), c.spoolMax, c.spoolOverwrite, log.Write); spoolTotal = spool.Count;
            control = c.initialControl == "offline" ? ControlState.EquipmentOffline : ControlState.AttemptOnline;
            if (c.gem300.enabled) G300 = new Gem300(this, c); StartZones();
            hs = c.transport == "secs1" ? (ISecsLink)new SecsIConnection(c.SecsI()) : new HsmsConnection(c.Hsms()); hs.Log += log.Write; hs.StateChanged += OnLink; hs.Primary += OnPrimary;
            hs.Traffic += (d, m) => log.Write(d + " " + m.Name + (m.W ? " W" : "") + " sys=" + m.SystemBytes + (m.Body == null ? "" : "\r\n" + m.Body.ToSml(cfg.logMaxLines).TrimEnd()));
        }
        public void Start() { hs.Start(); Run("GEM comm", CommLoop); Run("GEM send", SendLoop); }
        static void Run(string n, ThreadStart f) { new Thread(f) { IsBackground = true, Name = n }.Start(); }
        static Fmt F(string s) { return (Fmt)Enum.Parse(typeof(Fmt), s); }
        Item Id(long v) { return Item.Make(idFmt, v); }
        bool HasVar(long id) { return vars.ContainsKey(id) || ecs.ContainsKey(id); }

        // ---------------- 상태 ----------------
        public bool Communicating { get { return communicating; } }
        public ControlState Control { get { lock (sync) return control; } }
        public bool Online { get { var c = Control; return c == ControlState.OnlineLocal || c == ControlState.OnlineRemote; } }
        public int Port { get { return hs.BoundPort; } }
        public Dictionary<string, object> Status()
        {
            lock (sync) return new Dictionary<string, object> { { "link", hs.State.ToString() }, { "communicating", communicating }, { "control", control.ToString() }, { "controlCode", (int)control },
                { "spooled", spool.Count }, { "queued", outbox.Count + held.Count }, { "dropped", Interlocked.Read(ref dropped) }, { "eventsEnabled", evOn.OrderBy(x => x).ToArray() }, { "alarmsSet", alarmSet.OrderBy(x => x).ToArray() } };
        }
        void Tell(string what, Dictionary<string, object> d = null) { var h = Notified; if (h != null) try { h(what, d ?? new Dictionary<string, object>()); } catch (Exception e) { log.Write("알림 오류: " + e); } }
        void OnLink(LinkState s, string why)
        {
            if (s != LinkState.Selected) { communicating = false; Interlocked.Increment(ref commEpoch); StopTraces(); }
            if (s == LinkState.Selected) commKick.Set(); Tell("link", new Dictionary<string, object> { { "state", s.ToString() }, { "reason", why } });
        }
        void CommLoop()
        {
            // 연결되면 장비가 먼저 S1F13을 보내 통신을 연다. 실패하면 commDelay 뒤 다시 한다.
            while (true)
            {
                if (WaitHandle.WaitAny(new WaitHandle[] { stop, commKick }, cfg.commDelay * 1000) == 0) return;
                if (hs.State != LinkState.Selected) continue;
                if (!communicating)
                {
                    commPending = true;
                    try
                    {
                        int epoch = commEpoch; var r = hs.Request(1, 13, Item.L(Item.A(cfg.model), Item.A(cfg.softwareRevision)));
                        if (r.Body[0].Int() == 0) { if (epoch == commEpoch) SetCommunicating(); } else log.Write("서버가 통신 요청을 거절함(S1F14)");
                    }
                    catch (SecsRequestException e) { NoReply(e); log.Write("S1F13 실패: " + e.Message); }
                    catch (SecsFormatException e) { log.Write("S1F14 형식 오류: " + e.Message); }
                    catch (NullReferenceException) { log.Write("S1F14 본문 없음"); }
                    finally { commPending = false; }
                }
                if (communicating && Control == ControlState.AttemptOnline) TryOnline();
            }
        }
        void SetCommunicating() { if (communicating) return; communicating = true; log.Write("통신 상태: COMMUNICATING"); Tell("communicating");
            if (!cfg.onlineCheck && Control == ControlState.AttemptOnline) SetControl(cfg.onlineMode == "local" ? ControlState.OnlineLocal : ControlState.OnlineRemote);
            commKick.Set();
        }
        /// <summary>서버는 S1F14를 받자마자 다음 메시지를 보낸다. 상태 전환이 끝나기 전에 온 것을 거절하지 않도록 잠깐 기다린다.</summary>
        void Settle() { for (int i = 0; i < 200 && (!communicating && commPending || communicating && Control == ControlState.AttemptOnline); i++) Thread.Sleep(10); }
        void NoReply(SecsRequestException e) { if (e.Kind == FailKind.T3Timeout && e.SentHeader != null) hs.SendError(9, e.SentHeader); }
        void TryOnline()
        {
            try { hs.Request(1, 1, null); lock (sync) if (control != ControlState.AttemptOnline) return; SetControl(cfg.onlineMode == "local" ? ControlState.OnlineLocal : ControlState.OnlineRemote); }
            catch (SecsRequestException e)
            {
                NoReply(e); log.Write("온라인 전환 실패(S1F1): " + e.Message);
                if (e.Kind == FailKind.Aborted) { lock (sync) if (control != ControlState.AttemptOnline) return; SetControl(ControlState.HostOffline); } // 그 외에는 다음 주기에 다시 시도
            }
        }
        void SetControl(ControlState s)
        {
            ControlState old; lock (sync) { old = control; if (old == s) return; }
            bool goingOff = (int)s <= 3 && (int)old >= 4;
            if (goingOff) FireBuiltin("offline"); // 오프라인 보고는 온라인일 때 넣어야 나간다
            lock (sync) { previous = old; control = s; }
            log.Write("제어 상태: " + old + " -> " + s); if (goingOff) StopTraces();
            if (s == ControlState.OnlineLocal) FireBuiltin("local"); if (s == ControlState.OnlineRemote) FireBuiltin("remote");
            Tell("control", new Dictionary<string, object> { { "state", s.ToString() }, { "code", (int)s } });
        }
        public void GoOnline() { if (Online) return; SetControl(ControlState.AttemptOnline); commKick.Set(); }
        public void GoOffline() { SetControl(ControlState.EquipmentOffline); }
        public void SetRemote(bool remote)
        {
            cfg.onlineMode = remote ? "remote" : "local"; if (Online) SetControl(remote ? ControlState.OnlineRemote : ControlState.OnlineLocal);
        }

        // ---------------- 변수 ----------------
        public DateTime Now { get { return DateTime.Now + clockOffset; } }
        string Clock() { return Now.ToString(cfg.clockFormat, CultureInfo.InvariantCulture); }
        public void SetValue(long id, object v)
        {
            VarDef d; if (!vars.TryGetValue(id, out d)) throw new ArgumentException("변수 " + id + " 없음");
            var it = v as Item ?? (v is IDictionary<string, object> ? Item.FromJson(v) : Item.Make(F(d.type), v));
            lock (sync) { values[id] = it; CheckLimits(id, it); }
        }
        public Item GetValue(long id)
        {
            VarDef d;
            if (vars.TryGetValue(id, out d) && !string.IsNullOrEmpty(d.builtin))
            {
                if (d.builtin.StartsWith("g300:")) return G300 == null ? Item.Make(F(d.type), null) : G300.Value(d.builtin.Substring(5));
                object v = null;
                lock (sync) switch (d.builtin)
                    {
                        case "clock": v = Clock(); break; case "controlState": v = (int)control; break;
                        case "model": v = cfg.model; break; case "softwareRevision": v = cfg.softwareRevision; break;
                        case "spoolCount": v = spool.Count; break; case "spoolTotal": v = spoolTotal; break; case "spoolStart": v = spoolStart; break; case "spoolFull": v = spoolFull; break; case "previousControlState": v = (int)previous; break;
                        case "eventsEnabled": return Item.L(evOn.OrderBy(x => x).Select(Id)); case "alarmsEnabled": return Item.L(alOn.OrderBy(x => x).Select(Id)); case "alarmsSet": return Item.L(alarmSet.OrderBy(x => x).Select(Id));
                    }
                if (v != null) return Item.Make(F(d.type), v);
            }
            lock (sync) { Item it; return values.TryGetValue(id, out it) ? it : Item.L(); }
        }

        // ---------------- 보고 ----------------
        void FireBuiltin(string b) { foreach (var e in cfg.events.Where(e => e.builtin == b)) SendEvent(e.id, null); }
        Item[] ReportItems(long ceid, IDictionary<long, Item> dv)
        {
            lock (sync)
            {
                long[] rp; if (!saved.links.TryGetValue(ceid.ToString(), out rp)) return new Item[0];
                return rp.Where(r => saved.reports.ContainsKey(r.ToString())).Select(r => Item.L(Id(r), ReportValues(r, dv))).ToArray();
            }
        }
        Item ReportValues(long r, IDictionary<long, Item> dv) { return Item.L(saved.reports[r.ToString()].Select(v => { Item x; return dv != null && dv.TryGetValue(v, out x) ? x : GetValue(v); })); }

        /// <summary>이벤트 보고. 값은 부르는 순간의 것으로 고정된다. 서버가 켜지 않은 이벤트는 보내지 않고 false.</summary>
        public bool SendEvent(long ceid, IDictionary<long, object> dataValues)
        {
            if (!evs.ContainsKey(ceid)) throw new ArgumentException("이벤트 " + ceid + " 없음");
            Dictionary<long, Item> dv = null;
            if (dataValues != null) { dv = new Dictionary<long, Item>(); foreach (var kv in dataValues) { VarDef d; if (!vars.TryGetValue(kv.Key, out d)) throw new ArgumentException("변수 " + kv.Key + " 없음"); dv[kv.Key] = kv.Value as Item ?? (kv.Value is IDictionary<string, object> ? Item.FromJson(kv.Value) : Item.Make(F(d.type), kv.Value)); } }
            lock (sync)
            {
                if (dv != null) foreach (var kv in dv) values[kv.Key] = kv.Value;
                bool sent = evOn.Contains(ceid) && (int)control >= 4 && Queue(6, 11, Item.L(Item.U4(unchecked((uint)++dataId)), Id(ceid), Item.L(ReportItems(ceid, dv))), "이벤트 " + ceid);
                if (dv != null) foreach (var kv in dv) CheckLimits(kv.Key, kv.Value);
                if (G300 != null) G300.OnEvent(ceid);
                return sent;
            }
        }
        /// <summary>알람 발생/해제. 상태가 바뀔 때만 보고한다.</summary>
        public bool SetAlarm(long id, bool on, string text = null)
        {
            AlarmDef a; if (!als.TryGetValue(id, out a)) throw new ArgumentException("알람 " + id + " 없음");
            bool sent = false;
            lock (sync)
            {
                if (on ? !alarmSet.Add(id) : !alarmSet.Remove(id)) return false;
                if (alOn.Contains(id) && (int)control >= 4) sent = Queue(5, 1, AlarmItem(a, on, text), "알람 " + id);
                long ce = on ? a.setEvent : a.clearEvent; if (ce != 0) { var d = new Dictionary<long, object>(); foreach (var v in cfg.variables) if (v.builtin == "alarmId") d[v.id] = id; SendEvent(ce, d); }
            }
            return sent;
        }
        Item AlarmItem(AlarmDef a, bool on, string text = null)
        {
            string t = text ?? a.text; if (t.Length > 120) t = t.Substring(0, 120);
            return Item.L(Item.B((byte)((a.category & 0x7F) | (on ? 0x80 : 0))), Id(a.id), Item.A(t));
        }
        bool Queue(byte s, byte f, Item body, string what) // lock(sync) 안에서만 부른다
        {
            var o = new Outgoing { S = s, F = f, Body = body, What = what }; if (holds > 0) { held.Add(o); return true; } return Enqueue(o);
        }
        bool Enqueue(Outgoing o)
        {
            try { if (outbox.TryAdd(o)) return true; } catch (InvalidOperationException) { return false; }
            Interlocked.Increment(ref dropped); log.Write("보고 버림(대기열 가득): " + o.What); return false;
        }
        // 서버 요청을 처리하면서 난 이벤트는 답을 보낸 뒤에 나가게 한다. 그동안 난 다른 이벤트도 순서대로 뒤에 붙는다.
        readonly List<Outgoing> held = new List<Outgoing>(); int holds;
        internal void Hold() { lock (sync) holds++; }
        internal void Release() { lock (sync) { if (--holds > 0) return; foreach (var o in held) Enqueue(o); held.Clear(); } }
        bool Spoolable(byte s, byte f)
        {
            if (!cfg.spoolEnabled || s == 1) return false;
            lock (sync) { if (!saved.spoolDefined) return s == 5 || s == 6; int[] fs; return saved.spool.TryGetValue(s.ToString(), out fs) && (fs.Length == 0 || fs.Contains(f)); }
        }
        void SendLoop()
        {
            foreach (var o in outbox.GetConsumingEnumerable())
            {
                if (stop.WaitOne(0)) return;
                try
                {
                    if (o.Unload) { Unload(); continue; }
                    if (!Online && o.S != 6 && o.S != 5) continue;
                    if (spool.Count > 0 && Spoolable(o.S, o.F)) { Keep(o); continue; } // 순서를 지키려고 저장분 뒤에 붙인다
                    if (!communicating) { Keep(o); continue; }
                    try { if (Granted(o.S, o.F, o.Body)) hs.Request(o.S, o.F, o.Body); else Interlocked.Increment(ref dropped); }
                    catch (SecsRequestException e)
                    {
                        NoReply(e); log.Write(o.What + " 전송 실패: " + e.Message);
                        if (e.Kind == FailKind.Disconnected || e.Kind == FailKind.NotSelected || e.Kind == FailKind.T3Timeout) Keep(o); else Interlocked.Increment(ref dropped);
                    }
                }
                catch (Exception e) { log.Write("전송 처리 오류: " + e); }
            }
        }
        void Keep(Outgoing o)
        {
            bool keep = Spoolable(o.S, o.F); if (keep) lock (sync) { if (spool.Count == 0) { spoolTotal = 0; spoolStart = Clock(); spoolFull = ""; } spoolTotal++; if (spoolFull == "" && spool.Count + 1 >= cfg.spoolMax) spoolFull = Clock(); } // 저장이 시작된 뒤 저장하려 한 개수, 시작한 시각, 가득 찬 시각
            if (keep && spool.Add(o.S, o.F, Item.Encode(o.Body))) { log.Write(o.What + " 저장(재전송 대기 " + spool.Count + "건)"); return; }
            Interlocked.Increment(ref dropped); log.Write(o.What + " 버림: 서버와 연결되지 않음"); Tell("dropped", new Dictionary<string, object> { { "what", o.What } });
        }
        void Unload()
        {
            int n = 0;
            while (spool.Count > 0 && communicating && !stop.WaitOne(0) && (cfg.spoolMaxTransmit <= 0 || n < cfg.spoolMaxTransmit))
            {
                byte s, f; byte[] b; if (!spool.Peek(out s, out f, out b)) break;
                try { hs.Request(s, f, Item.Decode(b)); }
                catch (SecsRequestException e) { NoReply(e); if (e.Kind != FailKind.Aborted && e.Kind != FailKind.Rejected) { log.Write("재전송 중단: " + e.Message); break; } }
                spool.Pop(); n++;
            }
            log.Write("재전송 " + n + "건, 남은 저장 " + spool.Count + "건");
        }

        /// <summary>장비가 서버에 직접 요청(스트립 맵 등). 온라인일 때만 가능.</summary>
        public Message Request(byte s, byte f, Item body)
        {
            if (!communicating || !Online) throw new SecsRequestException(FailKind.NotSelected, "온라인이 아님");
            try { return hs.Request(s, f, body); } catch (SecsRequestException e) { NoReply(e); throw; }
        }
        public void Send(byte s, byte f, Item body) { if (!communicating || !Online) throw new SecsRequestException(FailKind.NotSelected, "온라인이 아님"); hs.Send(s, f, body); }

        // ---------------- 서버가 보낸 메시지 ----------------
        void OnPrimary(Message m)
        {
            if (m.Stream == 9) { Tell("hostError", new Dictionary<string, object> { { "name", m.Name } }); return; }
            int sf = m.Stream * 1000 + m.Function;
            if (sf == 1013)
            {
                if (m.Body != null && m.Body.Type != Fmt.L) { hs.SendErrorFor(m, 7); return; }
                hs.Reply(m, 14, Item.L(Item.B(0), Item.L(Item.A(cfg.model), Item.A(cfg.softwareRevision)))); SetCommunicating(); return;
            }
            Settle();
            if (!communicating) { log.Write(m.Name + " 무시: 통신 확립 전(S1F13 필요)"); return; }
            if (!Online && sf != 1017) { hs.Reply(m, 0, null); return; }
            try
            {
                Item r; if (cfg.passthrough.Contains(m.Name)) { Ask(new HostRequest { Kind = "message", Command = m.Name, Message = m }, (c, b) => { if (b == null && c != 0) hs.Reply(m, 0, null); else hs.Reply(m, (byte)(m.Function + 1), b); }); return; }
                if (G300 != null && G300.Handle(m, sf)) return;
                switch (sf)
                {
                    case 1001: r = Item.L(Item.A(cfg.model), Item.A(cfg.softwareRevision)); break;
                    case 1003: r = Item.L(Ids(m.Body, vars.Keys).Select(i => vars.ContainsKey(i) ? GetValue(i) : Item.L())); break;
                    case 1011: r = Item.L(Ids(m.Body, vars.Keys).Select(i => { VarDef v; return vars.TryGetValue(i, out v) ? Item.L(Id(i), Item.A(v.name), Item.A(v.unit)) : Item.L(Id(i), Item.A(""), Item.A("")); })); break;
                    case 1015: hs.Reply(m, 16, Item.B(0)); SetControl(ControlState.HostOffline); return;
                    case 1017: S1F17(m); return;
                    case 1021: r = Item.L(Ids(m.Body, vars.Keys).Select(i => { VarDef v; return vars.TryGetValue(i, out v) ? Item.L(Id(i), Item.A(v.name), Item.A(v.unit)) : Item.L(Id(i), Item.A(""), Item.A("")); })); break;
                    case 1023: r = EventNames(m.Body); break;
                    case 2013: r = Item.L(Ids(m.Body, ecs.Keys).Select(i => ecs.ContainsKey(i) ? GetValue(i) : Item.L())); break;
                    case 2015: r = Item.B(SetConstants(m.Body)); break;
                    case 2017: r = Item.A(Clock()); break;
                    case 2023: r = Item.B(StartTrace(m.Body)); break;
                    case 2025: r = m.Body ?? Item.B(); break;
                    case 2039: case 3015: case 16001: m.Body.NeedList(2); r = Item.B((byte)(m.Body[1].Int() > 64 * 1024 * 1024 ? 2 : 0)); break;
                    case 2045: r = SetLimits(m.Body); break;
                    case 2047: r = LimitList(m.Body); break;
                    case 2029: r = Item.L(Ids(m.Body, ecs.Keys).Select(EcName)); break;
                    case 2031: r = Item.B(SetClock(m.Body.Text)); break;
                    case 2033: r = Item.B(DefineReports(m.Body)); break;
                    case 2035: r = Item.B(LinkEvents(m.Body)); break;
                    case 2037: r = Item.B(EnableEvents(m.Body)); break;
                    case 2041: m.Body.NeedList(2); RemoteCommand(m, m.Body[0], m.Body[1]); return;
                    case 2043: r = SetSpool(m.Body); break;
                    case 2049: m.Body.NeedList(4); RemoteCommand(m, m.Body[2], m.Body[3]); return;
                    case 5003: r = Item.B(EnableAlarms(m.Body)); break;
                    case 5005: { var ids = m.Body == null || m.Body.Count == 0 ? als.Keys.ToList() : Enumerable.Range(0, m.Body.Count).Select(m.Body.Int).ToList(); lock (sync) r = Item.L(ids.Select(i => als.ContainsKey(i) ? AlarmItem(als[i], alarmSet.Contains(i)) : Item.L(Item.B(), Id(i), Item.A("")))); break; }
                    case 5007: lock (sync) r = Item.L(alOn.OrderBy(x => x).Select(i => AlarmItem(als[i], alarmSet.Contains(i)))); break;
                    case 6015: { long ce = m.Body.Int(); lock (sync) r = Item.L(Item.U4(unchecked((uint)++dataId)), Id(ce), Item.L(evs.ContainsKey(ce) ? ReportItems(ce, null) : new Item[0])); break; }
                    case 6019: { long id = m.Body.Int(); lock (sync) r = saved.reports.ContainsKey(id.ToString()) ? ReportValues(id, null) : Item.L(); break; }
                    case 6023: S6F23(m); return;
                    case 7001: { m.Body.NeedList(2); string pp = m.Body[0].Text; long len = m.Body[1].Int(); r = Item.B((byte)(!RecipeNameOk(pp) ? 3 : len > cfg.recipeMaxBytes ? 2 : 0)); break; }
                    case 7003: r = Item.B(SaveRecipe(m.Body)); break;
                    case 7005: { string pp = m.Body.Text; string f = RecipePath(pp); r = f != null && File.Exists(f) ? Item.L(Item.A(pp), RecipeBody(File.ReadAllBytes(f))) : Item.L(); break; }
                    case 7017: r = Item.B(DeleteRecipes(m.Body)); break;
                    case 7023: { byte a = SaveFormatted(m.Body); hs.Reply(m, 24, Item.B(a)); if (a == 0) { Tell("recipeReceived", new Dictionary<string, object> { { "ppid", m.Body[0].Text }, { "path", FormattedPath(m.Body[0].Text) }, { "formatted", true } }); VerifyFormatted(m.Body); } return; }
                    case 7025: r = LoadFormatted(m.Body.Text); break;
                    case 7019: r = Item.L(RecipeNames().Select(Item.A)); break;
                    case 10003: m.Body.NeedList(2); Tell("terminal", new Dictionary<string, object> { { "tid", m.Body[0].Int() }, { "text", new[] { m.Body[1].Text } } }); r = Item.B((byte)(HasProgram() ? 0 : 2)); break; // 2 = 표시할 곳이 없음
                    case 10005: m.Body.NeedList(2); Tell("terminal", new Dictionary<string, object> { { "tid", m.Body[0].Int() }, { "text", m.Body[1].NeedList().Items.Select(x => x.Text).ToArray() } }); r = Item.B((byte)(HasProgram() ? 0 : 2)); break;
                    default: hs.SendErrorFor(m, (byte)(new[] { 1, 2, 5, 6, 7, 10 }.Contains(m.Stream) || G300 != null && new[] { 3, 14, 16 }.Contains(m.Stream) ? 5 : 3)); return;
                }
                hs.Reply(m, (byte)(m.Function + 1), r);
            }
            catch (SecsFormatException e) { log.Write(m.Name + " 형식 오류: " + e.Message); hs.SendErrorFor(m, 7); }
            catch (NullReferenceException) { log.Write(m.Name + " 본문이 비어 있음"); hs.SendErrorFor(m, 7); }
            catch (Exception e) { log.Write(m.Name + " 처리 실패: " + e); hs.Reply(m, 0, null); }
        }
        static List<long> Ids(Item b, IEnumerable<long> all)
        {
            if (b == null || b.Count == 0) return all.OrderBy(x => x).ToList();
            return b.Type == Fmt.L ? b.Items.Select(x => x.Int()).ToList() : Enumerable.Range(0, b.Count).Select(b.Int).ToList();
        }
        void S1F17(Message m)
        {
            var c = Control;
            if (c >= ControlState.OnlineLocal) { hs.Reply(m, 18, Item.B(2)); return; }
            if (c != ControlState.HostOffline) { hs.Reply(m, 18, Item.B(1)); return; } // 작업자가 오프라인으로 둔 상태는 서버가 바꿀 수 없다
            hs.Reply(m, 18, Item.B(0)); SetControl(cfg.onlineMode == "local" ? ControlState.OnlineLocal : ControlState.OnlineRemote);
        }
        Item EventNames(Item b)
        {
            lock (sync) return Item.L(Ids(b, evs.Keys).Select(i =>
            {
                long[] rp; EventDef e; evs.TryGetValue(i, out e); saved.links.TryGetValue(i.ToString(), out rp);
                var v = (rp ?? new long[0]).Where(r => saved.reports.ContainsKey(r.ToString())).SelectMany(r => saved.reports[r.ToString()]).Distinct();
                return Item.L(Id(i), Item.A(e == null ? "" : e.name), Item.L(v.Select(Id)));
            }));
        }
        void Save() { try { saved.events = evOn.OrderBy(x => x).ToList(); saved.alarms = alOn.OrderBy(x => x).ToList(); saved.Save(stateFile); } catch (Exception e) { log.Write("상태 저장 실패: " + e.Message); } }

        // 보고 설정: 하나라도 틀리면 전체를 적용하지 않는다
        byte DefineReports(Item b)
        {
            var list = b.NeedList(2)[1].NeedList();
            var req = list.Items.Select(x => { x.NeedList(2); return new KeyValuePair<long, long[]>(x[0].Int(), x[1].NeedList().Items.Select(v => v.Int()).ToArray()); }).ToList();
            lock (sync)
            {
                if (req.Count == 0) { saved.reports.Clear(); saved.links.Clear(); Save(); return 0; }
                var removing = new HashSet<long>(req.Where(r => r.Value.Length == 0).Select(r => r.Key));
                var adding = req.Where(r => r.Value.Length > 0).ToList();
                if (adding.GroupBy(r => r.Key).Any(g => g.Count() > 1) || adding.Any(r => saved.reports.ContainsKey(r.Key.ToString()) && !removing.Contains(r.Key))) return 3;
                if (adding.Any(r => r.Value.Any(v => !HasVar(v)))) return 4;
                foreach (var r in removing) { saved.reports.Remove(r.ToString()); foreach (var k in saved.links.Keys.ToList()) saved.links[k] = saved.links[k].Where(x => x != r).ToArray(); }
                foreach (var r in adding) saved.reports[r.Key.ToString()] = r.Value;
                Save(); return 0;
            }
        }
        byte LinkEvents(Item b)
        {
            var req = b.NeedList(2)[1].NeedList().Items.Select(x => { x.NeedList(2); return new KeyValuePair<long, long[]>(x[0].Int(), x[1].NeedList().Items.Select(v => v.Int()).ToArray()); }).ToList();
            lock (sync)
            {
                if (req.Any(r => !evs.ContainsKey(r.Key))) return 4;
                if (req.Any(r => r.Value.Any(v => !saved.reports.ContainsKey(v.ToString())))) return 5;
                long[] cur; if (req.Any(r => r.Value.Length > 0 && saved.links.TryGetValue(r.Key.ToString(), out cur) && cur.Length > 0) || req.GroupBy(r => r.Key).Any(g => g.Count() > 1)) return 3;
                foreach (var r in req) if (r.Value.Length == 0) saved.links.Remove(r.Key.ToString()); else saved.links[r.Key.ToString()] = r.Value;
                Save(); return 0;
            }
        }
        byte EnableEvents(Item b)
        {
            b.NeedList(2); bool on = b[0].Int() != 0; var ids = b[1].NeedList().Items.Select(x => x.Int()).ToList();
            lock (sync)
            {
                if (ids.Any(i => !evs.ContainsKey(i))) return 1;
                foreach (var i in ids.Count == 0 ? evs.Keys.ToList() : ids) if (on) evOn.Add(i); else evOn.Remove(i);
                Save(); return 0;
            }
        }
        byte EnableAlarms(Item b)
        {
            b.NeedList(2); bool on = (b[0].Int() & 0x80) != 0; var ids = Enumerable.Range(0, b[1].Count).Select(b[1].Int).ToList(); // 번호가 비어 있으면 전체 알람
            lock (sync)
            {
                if (ids.Any(i => !als.ContainsKey(i))) return 1;
                foreach (var i in ids.Count == 0 ? als.Keys.ToList() : ids) if (on) alOn.Add(i); else alOn.Remove(i);
                saved.alarmsInitialized = true; Save(); return 0;
            }
        }
        Item EcName(long i)
        {
            EcDef e; if (!ecs.TryGetValue(i, out e)) return Item.L(Id(i), Item.A(""), Item.A(""), Item.A(""), Item.A(""), Item.A(""));
            Func<object, Item> v = x => x == null ? Item.A("") : Item.Make(F(e.type), x);
            return Item.L(Id(i), Item.A(e.name), v(e.min), v(e.max), v(e.value), Item.A(e.unit));
        }
        byte SetConstants(Item b)
        {
            var set = new Dictionary<long, Item>();
            foreach (var x in b.NeedList().Items)
            {
                x.NeedList(2); long id = x[0].Int(); EcDef e; if (!ecs.TryGetValue(id, out e)) return 1;
                Item v; var f = F(e.type);
                try
                {
                    v = x[1].Type == f ? x[1] : f == Fmt.A ? Item.A(x[1].Text) : Item.Make(f, x[1].Type == Fmt.A ? (object)x[1].Text : x[1].Value(0));
                    if (f != Fmt.A && f != Fmt.L && f != Fmt.BL)
                    {
                        if (v.Count != 1) return 3; double d = Convert.ToDouble(v.Value(0));
                        if (e.min != null && d < Convert.ToDouble(e.min) || e.max != null && d > Convert.ToDouble(e.max)) return 3;
                    }
                }
                catch (SecsFormatException) { return 3; }
                set[id] = v;
            }
            lock (sync) { foreach (var kv in set) { values[kv.Key] = kv.Value; saved.constants[kv.Key.ToString()] = Convert.ToBase64String(Item.Encode(kv.Value)); } Save(); }
            foreach (var kv in set) Tell("constant", new Dictionary<string, object> { { "id", kv.Key }, { "value", kv.Value.ToJson() } });
            return 0;
        }

        // ---------------- 원격 명령 ----------------
        void RemoteCommand(Message m, Item name, Item pars)
        {
            string cmd = name.Text; var q = new HostRequest { Kind = "command", Command = cmd, Message = m };
            foreach (var p in pars.NeedList().Items) { p.NeedList(2); q.Params.Add(new KeyValuePair<string, Item>(p[0].Text, p[1])); }
            Action<int, Item> answer = (code, body) => hs.Reply(m, (byte)(m.Function + 1), Item.L(Item.B((byte)code), body ?? Item.L()));
            var def = cfg.commands.FirstOrDefault(c => c.name == cmd);
            if (def == null) { answer(1, null); return; }
            var bad = q.Params.Where(p => !def.parameters.Contains(p.Key)).Select(p => Item.L(Item.A(p.Key), Item.B(1))).ToArray();
            if (bad.Length > 0) { answer(3, Item.L(bad)); return; }
            if (Control != ControlState.OnlineRemote) { answer(2, null); return; }
            Ask(q, answer);
        }
        void Ask(HostRequest q, Action<int, Item> answer)
        {
            q.Answer = answer; var h = HostRequested;
            if (h == null) { q.Reply(2); return; }
            q.Timeout = new Timer(_ => { if (q.Reply(2)) log.Write(q.Command + ": 장비 프로그램이 답하지 않아 거절로 응답"); }, null, cfg.hostReplySeconds * 1000, Timeout.Infinite);
            try { h(q); } catch (Exception e) { log.Write("명령 전달 오류: " + e); q.Reply(2); }
        }
        /// <summary>장비 프로그램에 묻고 답을 받는다. 답이 없거나 접속한 프로그램이 없으면 코드 2.</summary>
        internal void AskProgram(HostRequest q, Action<int, HostRequest> answer) { Ask(q, (c, b) => answer(c, q)); }
        // GEM300 부분이 쓰는 기능
        internal object Sync { get { return sync; } }
        internal void ReplyTo(Message m, Item body) { hs.Reply(m, (byte)(m.Function + 1), body); }
        internal void RefuseTo(Message m) { hs.Reply(m, 0, null); }
        internal void Notify(string what, Dictionary<string, object> d) { Tell(what, d); }
        internal void Say(string s) { log.Write(s); }
        internal string ClockText { get { return Clock(); } }
        internal bool HasEvent(long id) { return evs.ContainsKey(id); }
        internal Item IdItem(long id) { return Id(id); }
        internal SavedState Saved { get { return saved; } }
        internal void SaveNow() { lock (sync) Save(); }

        // ---------------- 시계 ----------------
        [StructLayout(LayoutKind.Sequential)] struct SysTime { public ushort Y, M, W, D, H, Mi, S, Ms; }
        [DllImport("kernel32.dll", SetLastError = true)] static extern bool SetLocalTime(ref SysTime t);
        byte SetClock(string s)
        {
            DateTime t; string[] f = { "yyyyMMddHHmmssff", "yyMMddHHmmss", "yyyyMMddHHmmss", "yyyy-MM-ddTHH:mm:ss.fffK", "yyyy-MM-ddTHH:mm:ssK", "yyyy-MM-ddTHH:mm:ss.ffK" };
            if (!DateTime.TryParseExact(s.Trim(), f, CultureInfo.InvariantCulture, DateTimeStyles.None, out t)) return 1;
            if (cfg.setSystemClock)
            {
                var x = new SysTime { Y = (ushort)t.Year, M = (ushort)t.Month, D = (ushort)t.Day, H = (ushort)t.Hour, Mi = (ushort)t.Minute, S = (ushort)t.Second, Ms = (ushort)t.Millisecond };
                if (!SetLocalTime(ref x)) { log.Write("Windows 시계 변경 실패(관리자 권한 필요)"); return 1; }
                clockOffset = TimeSpan.Zero;
            }
            else clockOffset = t - DateTime.Now;
            Tell("clock", new Dictionary<string, object> { { "time", t.ToString("yyyy-MM-dd HH:mm:ss.fff") } }); return 0;
        }

        // ---------------- 저장 후 재전송 ----------------
        void S6F23(Message m)
        {
            long c = m.Body.Int();
            if (spool.Count == 0) { hs.Reply(m, 24, Item.B(2)); return; }
            if (c == 1) { spool.Clear(); log.Write("서버 요청으로 저장분 삭제"); }
            hs.Reply(m, 24, Item.B(0)); if (c != 1) outbox.TryAdd(new Outgoing { Unload = true });
        }
        Item SetSpool(Item b)
        {
            var bad = new List<Item>(); var d = new Dictionary<string, int[]>();
            foreach (var x in b.NeedList().Items)
            {
                x.NeedList(2); long s = x[0].Int(); var fs = x[1].NeedList().Items.Select(i => (int)i.Int()).ToArray();
                if (s == 1) bad.Add(Item.L(x[0], Item.B(1), Item.L())); else if (s != 5 && s != 6 && s != 10) bad.Add(Item.L(x[0], Item.B(2), Item.L())); else d[s.ToString()] = fs;
            }
            if (bad.Count > 0) return Item.L(Item.B(1), Item.L(bad));
            lock (sync) { saved.spool = d; saved.spoolDefined = true; Save(); }
            return Item.L(Item.B(0), Item.L());
        }

        // ---------------- 주기 보고 ----------------
        byte StartTrace(Item b)
        {
            b.NeedList(5); string key = b[0].Text, per = b[1].Text; long total = b[2].Int(), grp = b[3].Int(); var ids = b[4].NeedList().Items.Select(x => x.Int()).ToArray();
            Trace old; lock (sync) { if (traces.TryGetValue(key, out old)) { traces.Remove(key); old.T.Dispose(); } }
            if (total == 0) return 0;
            int h, mi, s, cs = 0;
            if (per.Length != 6 && per.Length != 8 || !int.TryParse(per.Substring(0, 2), out h) || !int.TryParse(per.Substring(2, 2), out mi) || !int.TryParse(per.Substring(4, 2), out s) || per.Length == 8 && !int.TryParse(per.Substring(6, 2), out cs)) return 3;
            long ms = ((h * 60L + mi) * 60 + s) * 1000 + cs * 10; if (ms < 100 || ms > int.MaxValue) return 3;
            if (ids.Any(i => !vars.ContainsKey(i))) return 4; if (grp < 1 || grp > total) return 5;
            lock (sync)
            {
                if (traces.Count >= 20) return 2;
                var t = new Trace { Id = b[0], Ids = ids, Total = total, Group = (int)grp }; traces[key] = t;
                t.T = new Timer(_ => Sample(key, t), null, ms, ms);
            }
            return 0;
        }
        void Sample(string key, Trace t)
        {
            lock (sync)
            {
                Trace cur; if (!traces.TryGetValue(key, out cur) || cur != t) return;
                t.Buf.AddRange(t.Ids.Select(GetValue)); t.Count++;
                if (t.Count % t.Group == 0 || t.Count >= t.Total) { Queue(6, 1, Item.L(t.Id, Item.U4((uint)t.Count), Item.A(Clock()), Item.L(t.Buf)), "추적 " + key); t.Buf = new List<Item>(); }
                if (t.Count >= t.Total) { t.T.Dispose(); traces.Remove(key); }
            }
        }
        void StopTraces() { lock (sync) { foreach (var t in traces.Values) t.T.Dispose(); traces.Clear(); } }

        // ---------------- 레시피 ----------------
        static readonly string[] Reserved = { "CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9" };
        static bool RecipeNameOk(string n) // 서버가 보낸 이름으로 다른 폴더에 쓰지 못하게 한다
        {
            return n.Length > 0 && n.Length <= 120 && n.IndexOfAny(Path.GetInvalidFileNameChars()) < 0 && n.Trim() == n && !n.EndsWith(".") && !n.StartsWith(".") && !Reserved.Contains(n.Split('.')[0].ToUpperInvariant());
        }
        string RecipePath(string n) { return RecipeNameOk(n) ? Path.Combine(cfg.recipeDir, n + ".rcp") : null; }
        public IEnumerable<string> RecipeNames() { return Directory.GetFiles(cfg.recipeDir, "*.rcp").Concat(Directory.GetFiles(cfg.recipeDir, "*.fpp")).Select(Path.GetFileNameWithoutExtension).Distinct().OrderBy(x => x, StringComparer.Ordinal).ToArray(); }
        Item RecipeBody(byte[] b) { return F(cfg.recipeBodyFormat) == Fmt.A ? Item.A(System.Text.Encoding.GetEncoding(28591).GetString(b)) : Item.B(b); }
        byte SaveRecipe(Item b)
        {
            b.NeedList(2); string pp = b[0].Text, f = RecipePath(pp); var body = b[1];
            if (f == null) return 4; if (body.Type == Fmt.L) return 5; if (body.Raw.Length > cfg.recipeMaxBytes) return 2;
            WriteFile(f, body.Raw);
            Tell("recipeReceived", new Dictionary<string, object> { { "ppid", pp }, { "path", f }, { "bytes", body.Raw.Length } }); return 0;
        }
        byte DeleteRecipes(Item b)
        {
            if (!cfg.allowHostRecipeDelete) return 1;
            var names = b == null || b.Count == 0 ? RecipeNames().ToList() : b.NeedList().Items.Select(x => x.Text).ToList();
            if (names.Any(n => !RecipeExists(n))) return 4;
            string dir = Path.Combine(cfg.recipeDir, "_deleted", DateTime.Now.ToString("yyyyMMdd_HHmmss_fff")); // 지우지 않고 옮겨 둔다
            if (names.Count > 0) Directory.CreateDirectory(dir);
            foreach (var f in names.Distinct().SelectMany(n => new[] { RecipePath(n), FormattedPath(n) }).Where(File.Exists)) File.Move(f, Path.Combine(dir, Path.GetFileName(f)));
            Tell("recipeDeleted", new Dictionary<string, object> { { "ppid", names.ToArray() } }); return 0;
        }
        /// <summary>장비에 있는 레시피를 서버로 올린다(S7F1 → S7F3). 0이면 성공.</summary>
        public int UploadRecipe(string pp)
        {
            string f = RecipePath(pp); if (f == null || !File.Exists(f)) throw new ArgumentException("레시피 없음: " + pp);
            var body = File.ReadAllBytes(f); int g = (int)Request(7, 1, Item.L(Item.A(pp), Item.U4((uint)body.Length))).Body.Int(); if (g != 0 && g != 1) return g;
            return (int)Request(7, 3, Item.L(Item.A(pp), RecipeBody(body))).Body.Int();
        }
        public void Dispose()
        {
            stop.Set(); StopTraces(); hs.Dispose(); outbox.CompleteAdding(); lock (sync) Save(); spool.Dispose();
        }
    }

    /// <summary>보내지 못한 보고를 파일에 쌓는다. 파일 구조: [길이4][S][F][본문]... 앞에서 읽은 위치는 별도 파일.</summary>
    public sealed class Spool : IDisposable
    {
        readonly string file, posFile; readonly int max; readonly bool overwrite; readonly Action<string> log; readonly object sync = new object();
        readonly Queue<long> index = new Queue<long>(); FileStream fs; long head;
        public Spool(string file, int max, bool overwrite, Action<string> log)
        {
            this.file = file; posFile = file + ".pos"; this.max = max; this.overwrite = overwrite; this.log = log;
            fs = new FileStream(file, FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.Read);
            if (File.Exists(posFile)) long.TryParse(File.ReadAllText(posFile), out head); if (head < 0 || head > fs.Length) head = 0;
            long p = head; var h = new byte[6];
            while (p + 6 <= fs.Length) { fs.Position = p; Fill(h, 6); int n = BitConverter.ToInt32(h, 0); if (n < 0 || p + 6 + n > fs.Length) break; index.Enqueue(p); p += 6 + n; }
            if (p < fs.Length) { log("저장 파일 끝이 잘려 있어 정리함"); fs.SetLength(p); }
            if (index.Count > 0) log("이전에 보내지 못한 보고 " + index.Count + "건 있음");
        }
        void Fill(byte[] b, int n) { int p = 0; while (p < n) { int k = fs.Read(b, p, n - p); if (k <= 0) throw new EndOfStreamException(); p += k; } }
        public int Count { get { lock (sync) return index.Count; } }
        public bool Add(byte s, byte f, byte[] body)
        {
            lock (sync)
            {
                if (index.Count >= max) { if (!overwrite) return false; Pop(); }
                long p = fs.Length; var b = new byte[6 + body.Length]; Buffer.BlockCopy(BitConverter.GetBytes(body.Length), 0, b, 0, 4); b[4] = s; b[5] = f; Buffer.BlockCopy(body, 0, b, 6, body.Length);
                fs.Position = p; fs.Write(b, 0, b.Length); fs.Flush(true); index.Enqueue(p); return true;
            }
        }
        public bool Peek(out byte s, out byte f, out byte[] body)
        {
            s = f = 0; body = null;
            lock (sync) { if (index.Count == 0) return false; fs.Position = index.Peek(); var h = new byte[6]; Fill(h, 6); s = h[4]; f = h[5]; body = new byte[BitConverter.ToInt32(h, 0)]; Fill(body, body.Length); return true; }
        }
        public void Pop() { lock (sync) { if (index.Count == 0) return; index.Dequeue(); if (index.Count == 0) { Clear(); return; } head = index.Peek(); if (head > 32 * 1024 * 1024) Compact(); File.WriteAllText(posFile, head.ToString()); } }
        void Compact()
        {
            var rest = new byte[fs.Length - head]; fs.Position = head; Fill(rest, rest.Length);
            File.WriteAllText(posFile, "0"); fs.Position = 0; fs.Write(rest, 0, rest.Length); fs.SetLength(rest.Length); fs.Flush(true);
            var q = index.Select(x => x - head).ToArray(); index.Clear(); foreach (var x in q) index.Enqueue(x); head = 0;
        }
        public void Clear() { lock (sync) { index.Clear(); head = 0; File.WriteAllText(posFile, "0"); fs.SetLength(0); fs.Flush(true); } }
        public void Dispose() { lock (sync) fs.Dispose(); }
    }
}
