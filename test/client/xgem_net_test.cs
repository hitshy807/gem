// XGemNet.dll(xgem\XGemNet.cs)을 XGEM을 쓰던 모양 그대로 써 본다. 서버 역할은 드라이버와 따로 만든 test\peer\*.cs가 한다. GemDriver.dll 옆에서 실행한다.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Linq.Expressions;
using System.Net;
using System.Net.Sockets;
using System.Reflection;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Windows.Forms;
using GemDriver;
using GEM_XGem;
using XGem300ProNet = GEM_XGem.XGemNet;
using Message = GemDriver.Message;

static class Program
{
    static int passed, failed; static readonly string Bin = AppDomain.CurrentDomain.BaseDirectory, Dir = Path.Combine(Bin, "xgem_net_test_" + Process.GetCurrentProcess().Id);
    static void Ck(string n, bool ok, string info = "") { if (ok) passed++; else failed++; Console.WriteLine((ok ? "PASS " : "FAIL ") + n + (info == "" || info == null ? "" : "  (" + info + ")")); }
    static void Eq(string n, string got, string want) { Ck(n, got == want, got == want ? "" : "\n     받음 " + got + "\n     기대 " + want); }
    static bool Until(Func<bool> f, int ms = 8000) { var t = Stopwatch.StartNew(); while (!f()) { if (t.ElapsedMilliseconds > ms) return false; Thread.Sleep(5); } return true; }
    static int FreePort() { var l = new TcpListener(IPAddress.Loopback, 0); l.Start(); int p = ((IPEndPoint)l.LocalEndpoint).Port; l.Stop(); return p; }

    /// <summary>이름 표(xgem\api.txt)의 한 줄</summary>
    sealed class Sign { public bool Off, Event; public string Name; public List<KeyValuePair<string, string>> Args = new List<KeyValuePair<string, string>>(); }
    static List<Sign> Signs()
    {
        var r = new List<Sign>(); foreach (string l in File.ReadAllLines(Path.Combine(Bin, @"..\..\xgem\api.txt"), Encoding.UTF8)) { var m = Regex.Match(l, @"^(!?)(\w+)\((.*?)\) -- "); if (!m.Success) continue; var s = new Sign { Off = m.Groups[1].Value == "!", Name = m.Groups[2].Value }; s.Event = s.Name.StartsWith("On"); foreach (string a in m.Groups[3].Value.Split(new[] { ", " }, StringSplitOptions.RemoveEmptyEntries)) { var p = a.Split(':'); s.Args.Add(new KeyValuePair<string, string>(p[0], p[1])); } r.Add(s); } return r;
    }
    static string Text(object o)
    {
        if (o is string) return "'" + o + "'"; if (o is byte[]) return "바이트 " + BitConverter.ToString((byte[])o); var a = o as Array; return a == null ? o.GetType() == typeof(long) ? o.ToString() : "형식이 다름 " + o.GetType() : a.GetType() == typeof(long[]) || a.GetType() == typeof(string[]) ? "[" + string.Join(" ", a.Cast<object>().Select(Text)) + "]" : "형식이 다름 " + a.GetType();
    }
    static readonly List<string> Seen = new List<string>(); static void Record(string name, object[] a) { Seen.Add(name + " " + string.Join(" ", a.Select(Text))); }

    /// <summary>이름 표에 있는 이벤트를 모두 받아 보고, 함수를 모두 불러 본다</summary>
    static void Every()
    {
        const BindingFlags Hidden = BindingFlags.NonPublic | BindingFlags.Instance; var signs = Signs(); var type = typeof(XGemNet); var fire = type.GetMethod("Fire", Hidden); var reader = type.GetNestedType("Reader", BindingFlags.NonPublic); var record = typeof(Program).GetMethod("Record", BindingFlags.NonPublic | BindingFlags.Static); int n = 0; var wrong = new List<string>();
        using (var g = new XGemNet()) foreach (var s in signs.Where(x => x.Event))
        {
            var ev = type.GetEvent(s.Name); if (ev == null || ev.EventHandlerType.Name != s.Name) { wrong.Add(s.Name + " 없음"); continue; } var ps = ev.EventHandlerType.GetMethod("Invoke").GetParameters().Select(p => Expression.Parameter(p.ParameterType, p.Name)).ToArray(); ev.AddEventHandler(g, Expression.Lambda(ev.EventHandlerType, Expression.Call(record, Expression.Constant(s.Name), Expression.NewArrayInit(typeof(object), ps.Select(p => (Expression)Expression.Convert(p, typeof(object))))), ps).Compile());
            var json = new List<string>(); var want = new List<object>(); foreach (var a in s.Args) { int k = json.Count + 1; if (a.Value == "i") { json.Add("-" + k); want.Add((long)-k); } else if (a.Value == "s") { json.Add("\"글 \\\"" + k + "\\\\\""); want.Add("글 \"" + k + "\\"); } else if (a.Value[0] == 'i') { json.Add("[1," + k + "]"); want.Add(new long[] { 1, k }); } else if (a.Value[0] == 's') { json.Add("[\"값" + k + "\",\"\\u0041\\n\"]"); want.Add(new[] { "값" + k, "A\n" }); } else { json.Add("\"AAH/\""); want.Add(new byte[] { 0, 1, 255 }); } }
            Seen.Clear(); fire.Invoke(g, new[] { s.Name, reader.GetMethod("Value").Invoke(Activator.CreateInstance(reader, "[" + string.Join(",", json) + "]"), null) }); string expected = s.Name + " " + string.Join(" ", want.Select(Text)); if (Seen.Count == 1 && Seen[0] == expected) n++; else wrong.Add("\n     " + expected + "\n     " + string.Join("; ", Seen));
        }
        Ck("이벤트를 모두 받을 수 있음", n == 120 && wrong.Count == 0, n + "개" + string.Join(" ", wrong.Take(5))); wrong.Clear(); n = 0;
        using (var g = new XGemNet()) foreach (var s in signs.Where(x => !x.Event))
        {
            var all = type.GetMethods().Where(m => m.Name == s.Name).ToList(); if (all.Count == 0) { wrong.Add(s.Name + " 없음"); continue; } n++;
            foreach (var m in all) { var a = m.GetParameters().Select(p => { var t = p.ParameterType.IsByRef ? p.ParameterType.GetElementType() : p.ParameterType; return t == typeof(string) ? "" : t.IsArray ? null : Activator.CreateInstance(t); }).ToArray(); long r = (long)m.Invoke(g, a); if ((r == -10999) != s.Off || r == -10034 || (r >= 0 && s.Name != "MakeObject" && !s.Name.Contains("Close")) || (r < 0 && g.LastError == "")) wrong.Add(s.Name + " " + r); }
        }
        Ck("함수를 모두 부를 수 있고, Initialize 전에는 실패로 알림", n == 195 && wrong.Count == 0, n + "개 " + string.Join(", ", wrong.Take(10)));
    }

    /// <summary>고객사 서버 역할</summary>
    sealed class Server : IDisposable
    {
        readonly HsmsConnection link; public readonly List<Message> Got = new List<Message>(); public readonly Dictionary<string, Item> Answers = new Dictionary<string, Item>();
        public Server(int port) { link = new HsmsConnection(new HsmsSettings { Active = true, Ip = "127.0.0.1", Port = port, DeviceId = 1, T3 = 8000, T5 = 200, LinktestMs = 0 }); link.Primary += m => { Item r; lock (Got) { Got.Add(m); if (!Answers.TryGetValue(m.Name, out r)) r = m.Name == "S1F13" ? Item.L(Item.B(0), Item.L()) : m.Name == "S1F1" ? Item.L() : Item.B(0); } if (m.W) link.Reply(m, (byte)(m.Function + 1), r); }; link.Start(); }
        public Item Ask(int s, int f, Item body) { return link.Request((byte)s, (byte)f, body).Body; }
        public string Saw(string name) { Item x = null; Until(() => { lock (Got) x = Got.Where(m => m.Name == name).Select(m => m.Body).LastOrDefault(); return x != null; }, 4000); return x == null ? "없음" : Show(x); }
        public void Dispose() { link.Dispose(); }
    }
    static string Show(Item i) { return i == null ? "" : i.Type == Fmt.L ? "[" + string.Join(" ", i.Items.Select(Show)) + "]" : i.Type == Fmt.A ? "'" + Encoding.Default.GetString(i.Raw) + "'" : string.Join(",", Enumerable.Range(0, i.Count).Select(k => Convert.ToString(i.Value(k), System.Globalization.CultureInfo.InvariantCulture))); }
    static Item A(string s) { return Item.A(s); }
    static string Config(string name, int port)
    {
        var d = (IDictionary<string, object>)Json.Parse(File.ReadAllText(Path.Combine(Bin, @"..\..\config\gem_config.json"), Encoding.UTF8)); d["ip"] = "127.0.0.1"; d["port"] = port; d["commDelay"] = 1; d["t3"] = 5; d["initialControl"] = "online"; d["onlineMode"] = "remote"; d["xgem"] = new Dictionary<string, object> { { "messages", new[] { "S99F1" } } };
        string f = Path.Combine(Dir, name); Directory.CreateDirectory(f); File.WriteAllText(Path.Combine(f, "gem_config.json"), Json.Text(d), new UTF8Encoding(false)); File.WriteAllText(Path.Combine(f, "Eq.cfg"), "[XGEM]\r\nProjectPath=gem_config.json\r\n"); return Path.Combine(f, "Eq.cfg");
    }

    /// <summary>XGEM을 쓰던 장비 프로그램의 모양. 이름과 인자는 XGEM의 C# 예제를 따른 것이고, 답하는 코드는 여기서 쓴 것이다</summary>
    sealed class Equipment
    {
        public readonly XGem300ProNet m_XGem = new XGem300ProNet(); public readonly List<string> Log = new List<string>(); public volatile int State = -1, Control = -1; public readonly HashSet<int> Threads = new HashSet<int>(); public Action OnReady;
        public Equipment()
        {
            m_XGem.OnXGemStateEvent += new OnXGemStateEvent(m_XGem_OnXGemStateEvent); m_XGem.OnGEMControlStateChanged += new OnGEMControlStateChanged(m_XGem_OnGEMControlStateChanged); m_XGem.OnGEMReqRemoteCommand += new OnGEMReqRemoteCommand(m_XGem_OnGEMReqRemoteCommand); m_XGem.OnGEMReqPPSend += new OnGEMReqPPSend(m_XGem_OnGEMReqPPSend); m_XGem.OnGEMReqPP += new OnGEMReqPP(m_XGem_OnGEMReqPP); m_XGem.OnGEMReqPPList += new OnGEMReqPPList(m_XGem_OnGEMReqPPList); m_XGem.OnSECSMessageReceived += new OnSECSMessageReceived(m_XGem_OnSECSMessageReceived);
            m_XGem.OnGEMTerminalMessage += (tid, text) => Add("TERM " + tid + " " + text); m_XGem.OnGEMReqChangeECV += (msg, count, ids, values) => m_XGem.GEMRspChangeECV(msg, values[0] == "77" ? 0 : 1); m_XGem.OnGEMECVChanged += (count, ids, values) => Add("EC " + count + " " + ids[0] + "=" + values[0]);
        }
        void Add(string s) { lock (Log) Log.Add(s); lock (Threads) Threads.Add(Thread.CurrentThread.ManagedThreadId); }
        public string Saw(string head) { string r = null; Until(() => { lock (Log) r = Log.LastOrDefault(x => x.StartsWith(head)); return r != null; }, 4000); return r ?? "없음"; }
        public long Open(string cfg) { long r = m_XGem.Initialize(cfg); if (r == 0) r = m_XGem.Start(); return r == 0 ? m_XGem.GEMSetEstablish(1) : r; }
        void m_XGem_OnXGemStateEvent(long nState) { State = (int)nState; Add("STATE " + nState); }
        void m_XGem_OnGEMControlStateChanged(long nState) { Control = (int)nState; Add("CONTROL " + nState); if (nState == 5 && OnReady != null) OnReady(); }
        void m_XGem_OnGEMReqRemoteCommand(long nMsgId, string sRcmd, long nCount, string[] psNames, string[] psVals) { Add("RCMD " + sRcmd + " " + nCount + " " + string.Join(",", psNames) + "=" + string.Join(",", psVals)); m_XGem.GEMRspRemoteCommand(nMsgId, sRcmd, 0, nCount, psNames, new long[nCount]); }
        void m_XGem_OnGEMReqPPSend(long nMsgId, string sPpid, long nLength, byte[] pbBody) { Add("PPSEND " + sPpid + " " + nLength + " " + BitConverter.ToString(pbBody)); m_XGem.GEMRspPPSend(nMsgId, sPpid, 0); }
        void m_XGem_OnGEMReqPP(long nMsgId, string sPpid) { m_XGem.GEMRspPP(nMsgId, sPpid, 3, new byte[] { 0, 128, 255 }); }
        void m_XGem_OnGEMReqPPList(long nMsgId) { m_XGem.GEMRspPPList(nMsgId, 2, new[] { "R1", "R2" }); }
        void m_XGem_OnSECSMessageReceived(long nObjectID, long nStream, long nFunction, long nSysbyte) // 받은 값을 형식마다 읽어 그대로 돌려보낸다
        {
            long n = 0, type = 0, count = 0, o = 0; byte[] b = null, u1 = null; bool[] t = null; ushort[] u2 = null; uint[] u4 = null; ulong[] u8 = null; sbyte[] i1 = null; short[] i2 = null; int[] i4 = null; long[] i8 = null; float[] f4 = null; double[] f8 = null; string s = null; var x = m_XGem;
            long r = x.GetListItem(nObjectID, ref n) + x.GetBinaryItem(nObjectID, ref b) + x.GetBoolItem(nObjectID, ref t) + x.GetUint1Item(nObjectID, ref u1); r += x.GetCurrentItemInfo(nObjectID, ref type, ref count); r += x.GetUint2Item(nObjectID, ref u2) + x.GetUint4Item(nObjectID, ref u4) + x.GetUint8Item(nObjectID, ref u8) + x.GetInt1Item(nObjectID, ref i1) + x.GetInt2Item(nObjectID, ref i2) + x.GetInt4Item(nObjectID, ref i4) + x.GetInt8Item(nObjectID, ref i8) + x.GetFloat4Item(nObjectID, ref f4) + x.GetFloat8Item(nObjectID, ref f8) + x.GetStringItem(nObjectID, ref s) + x.CloseObject(nObjectID);
            r += x.MakeObject(ref o) + x.SetListItem(o, n) + x.SetBinaryItem(o, b) + x.SetBoolItem(o, t) + x.SetUint1Item(o, u1) + x.SetUint2Item(o, u2) + x.SetUint4Item(o, u4) + x.SetUint8Item(o, u8) + x.SetInt1Item(o, i1) + x.SetInt2Item(o, i2) + x.SetInt4Item(o, i4) + x.SetInt8Item(o, i8) + x.SetFloat4Item(o, f4) + x.SetFloat8Item(o, f8) + x.SetStringItem(o, s); r += x.SendSECSMessage(o, nStream, nFunction + 1, nSysbyte); Add("MSG S" + nStream + "F" + nFunction + " " + r + " " + type + "/" + count + " " + s);
        }
    }
    static void Talk()
    {
        int port = FreePort(); using (var h = new Server(port))
        {
            var e = new Equipment(); var x = e.m_XGem; long r = e.Open(Config("talk", port)); Ck("시작", r == 0 && Until(() => e.Control == 5) && e.State == 4, r + " " + x.LastError); Ck("  화면이 없으면 드라이버의 스레드 하나에서", e.Threads.Count == 1 && !e.Threads.Contains(Thread.CurrentThread.ManagedThreadId));
            Eq("원격 명령", Show(h.Ask(2, 41, Item.L(A("START"), Item.L(Item.L(A("LOTID"), A("L1")))))), "[0 [['LOTID' 0]]]"); Eq("  받은 값", e.Saw("RCMD"), "RCMD START 1 LOTID=L1"); long[] ids = { 1101, 1201 }; string[] v = null; r = x.GEMSetVariable(2, ids, new[] { "S1", "가\"\\\n나" }) + x.GEMGetVariable(2, ref ids, ref v); Ck("변수 넣고 읽기", r == 0 && v.Length == 2 && v[0] == "S1" && v[1] == "가\"\\\n나", r + " " + x.LastError);
            string[] names = { "StripId" }, got = { "" }; Ck("이름으로 읽기: 준 배열에 채움", x.GEMGetVarName(1, names, got) == 0 && got[0] == "S1", x.LastError); Eq("레시피 받기", Show(h.Ask(7, 3, Item.L(A("R9"), Item.B(1, 0, 255)))), "0"); Eq("  받은 값", e.Saw("PPSEND"), "PPSEND R9 3 01-00-FF"); Eq("레시피 주기", Show(h.Ask(7, 5, A("R9"))), "['R9' 0,128,255]"); Eq("레시피 목록", Show(h.Ask(7, 19, null)), "['R1' 'R2']");
            Ck("단계로 나눈 레시피 보내기: 합쳐진 배열", x.GEMReqPPFmtSend("F1", "M", "1", 2, new[] { "1", "2" }, new long[] { 1, 2 }, new[] { "A", "B", "C" }) == 0, x.LastError); Eq("  서버가 받은 값", h.Saw("S7F23"), "['F1' 'M' '1' [[1 ['A']] [2 ['B' 'C']]]]"); Ck("  개수보다 짧은 배열은 -10007", x.GEMReqPPFmtSend("F1", "M", "1", 2, new[] { "1", "2" }, new long[] { 1, 2 }, new[] { "A", "B" }) == -10007 && x.LastError != "");
            var body = Item.L(Item.B(0, 255), Item.Make(Fmt.BL, new object[] { true, false }), Item.Make(Fmt.U1, new object[] { 0, 255 }), Item.Make(Fmt.U2, new object[] { 1, 65535 }), Item.Make(Fmt.U4, new object[] { 1, 4294967295 }), Item.Make(Fmt.U8, new object[] { 1, 18446744073709551615 }), Item.Make(Fmt.I1, new object[] { -128, 127 }), Item.Make(Fmt.I2, new object[] { -32768, 1 }), Item.Make(Fmt.I4, new object[] { -2147483648, 1 }), Item.Make(Fmt.I8, new object[] { -9223372036854775808, 1 }), Item.Make(Fmt.F4, new object[] { 1.5, -0.25 }), Item.Make(Fmt.F8, new object[] { 1e300, 0.1 }), A("END"));
            var back = h.Ask(99, 1, body); Ck("직접 만드는 메시지: 모든 형식을 받아서 그대로 돌려보냄", back != null && back.Count == 13 && Enumerable.Range(0, 13).All(i => back[i].Type == body[i].Type && back[i].Raw.SequenceEqual(body[i].Raw)), Show(back) + " " + e.Saw("MSG")); Eq("  다음 항목의 형식과 개수(U2, 2개)", e.Saw("MSG"), "MSG S99F1 0 42/2 END");
            Ck("화면 메시지", Show(h.Ask(10, 3, Item.L(Item.B(0), A("HELLO")))) == "0" && e.Saw("TERM") == "TERM 0 HELLO"); Eq("설정값 바꾸기", Show(h.Ask(2, 15, Item.L(Item.L(Item.U4(5001), Item.U4(77))))) + " " + e.Saw("EC"), "0 EC 1 5001=77"); string p = null; Ck("값 하나 읽기", x.GEMGetParam("Port", ref p) == 0 && p == port.ToString(), p);
            int bad = 0; var ts = Enumerable.Range(0, 6).Select(i => new Thread(() => { for (int k = 0; k < 150; k++) { long[] id = { 1101 }; string[] w = null; if (x.GEMSetVariable(1, id, new[] { "T" + k }) != 0 || x.GEMGetVariable(1, ref id, ref w) != 0 || w[0][0] != 'T' || x.GEMSetEvent(-3) != -30253) Interlocked.Increment(ref bad); } })).ToList(); ts.ForEach(t => t.Start()); for (int k = 0; k < 40; k++) if (Show(h.Ask(2, 41, Item.L(A("STOP"), Item.L()))) != "[0 []]") bad++; ts.ForEach(t => t.Join()); Ck("스레드 6개에서 한꺼번에 부르기", bad == 0, bad.ToString()); Ck("Stop, Close", x.Stop() == 0 && x.Close() == 0 && Until(() => e.State == 0)); x.Dispose(); Ck("Dispose한 뒤에는 -10034와 까닭", x.Start() == -10034 && x.LastError.Contains("Dispose"), x.LastError);
        }
    }
    static void Life()
    {
        int port = FreePort(); string cfg = Config("life", port); using (var h = new Server(port))
        {
            var e = new Equipment(); long r = 99; bool gone = false; e.OnReady = () => { r = e.m_XGem.Stop() + e.m_XGem.Close(); e.m_XGem.Dispose(); gone = true; }; Ck("이벤트 안에서 Stop, Close, Dispose", e.Open(cfg) == 0 && Until(() => gone) && r == 0, r.ToString());
            Leave(cfg); Until(() => { GC.Collect(); GC.WaitForPendingFinalizers(); return new Equipment().m_XGem.Initialize(cfg) == 0; }); var k = new Equipment(); long s = -1; Ck("끄지 않고 버린 객체도 정리되어 다시 켤 수 있음", Until(() => { GC.Collect(); GC.WaitForPendingFinalizers(); if (k.State < 1) k.m_XGem.Initialize(cfg); s = k.m_XGem.Start(); return s == 0; }), s + " " + k.m_XGem.LastError); k.m_XGem.Dispose();
        }
    }
    static void Leave(string cfg) { var e = new Equipment(); Ck("시작", e.Open(cfg) == 0 && Until(() => e.Control == 5), e.m_XGem.LastError); }
    static void Ui() // WinForms 화면에서 쓰기
    {
        int port = FreePort(); string cfg = Config("ui", port), why = "실행 안 됨"; var t = new Thread(() =>
        {
            using (var h = new Server(port)) using (var form = new Form { ShowInTaskbar = false, Opacity = 0, FormBorderStyle = FormBorderStyle.None, Size = new System.Drawing.Size(1, 1) })
            {
                Equipment e = null; string reply = null; int me = Thread.CurrentThread.ManagedThreadId; form.Load += delegate { e = new Equipment(); e.OnReady = () => ThreadPool.QueueUserWorkItem(delegate { reply = Show(h.Ask(2, 41, Item.L(A("STOP"), Item.L()))); form.BeginInvoke(new Action(form.Close)); }); long r = e.Open(cfg); if (r != 0) { why = r + " " + e.m_XGem.LastError; form.Close(); } }; form.FormClosing += delegate { e.m_XGem.Stop(); e.m_XGem.Close(); e.m_XGem.Dispose(); };
                var guard = new System.Windows.Forms.Timer { Interval = 10000 }; guard.Tick += delegate { why = "시간 초과"; form.Close(); }; guard.Start(); Application.Run(form); if (e.State >= 4 || reply != null) why = reply == "[0 []]" && e.Threads.Count == 1 && e.Threads.Contains(me) ? "" : reply + " 스레드 " + string.Join(",", e.Threads) + " 화면 " + me;
            }
        }); t.SetApartmentState(ApartmentState.STA); t.Start(); t.Join(); Ck("화면(WinForms)에서 쓰면 이벤트가 화면 스레드로 옴", why == "", why);
    }
    static void Missing() // GemDriver.dll이 없을 때
    {
        string d = Path.Combine(Dir, "missing"); Directory.CreateDirectory(d); foreach (string f in new[] { "xgem_net_test.exe", "XGemNet.dll" }) File.Copy(Path.Combine(Bin, f), Path.Combine(d, f)); using (var p = Process.Start(new ProcessStartInfo(Path.Combine(d, "xgem_net_test.exe"), "missing") { UseShellExecute = false, CreateNoWindow = true, WorkingDirectory = d })) { bool done = p.WaitForExit(20000); if (!done) p.Kill(); Ck("GemDriver.dll이 없으면 -10034와 까닭", done && p.ExitCode == 0); }
    }

    static int Main(string[] a)
    {
        Console.OutputEncoding = Encoding.UTF8; if (a.Length > 0 && a[0] == "missing") { var g = new XGemNet(); long r = g.Initialize("x.cfg"); return r == -10034 && g.LastError.Contains("GemDriver.dll") ? 0 : 1; }
        try { foreach (var f in new Action[] { Every, Talk, Life, Ui, Missing }) try { f(); } catch (Exception x) { Ck(f.Method.Name + " 도중에 오류", false, x.ToString()); } } finally { try { Directory.Delete(Dir, true); } catch (IOException) { } catch (UnauthorizedAccessException) { } }
        Console.WriteLine("통과 " + passed + ", 실패 " + failed); return failed > 0 ? 1 : 0;
    }
}
