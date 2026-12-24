// 장비 프로그램용 C# 연결 코드. 이 파일 하나만 프로젝트에 넣고 System.Web.Extensions 를 참조하면 된다(.NET Framework 3.5 이상). 두 가지 방식이 있고, 시작하는 줄만 다르다.
//   g.Start(@"config\gem_config.json");   DLL 방식: GemDriver.dll 을 실행 파일 옆에 둔다. GemDriver.exe 는 필요 없다.
//   g.Start(5100);                        exe 방식: GemDriver.exe 를 따로 켜 둔다.
// WinForms/WPF 화면 스레드에서 Start 를 부르면 이벤트도 화면 스레드로 온다.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Net.Sockets;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Web.Script.Serialization;

namespace GemClientLib
{
    public sealed class GemResult
    {
        public bool Ok; public string Error = ""; public object Value;
        public bool Sent { get { return Ok && Value is bool && (bool)Value; } }                 // SendEvent/Alarm: 서버로 보냈는지
        /// <summary>응답에서 값 꺼내기. 예: Get("ack"), Get("attrs", "Lot_No")</summary>
        public object Get(params string[] path) { object o = Value; foreach (string k in path) { Dictionary<string, object> d = o as Dictionary<string, object>; if (d == null || !d.TryGetValue(k, out o)) return null; } return o; }
    }
    /// <summary>GemDriver가 알려 준 일. Type: command, control, link, terminal, recipeReceived ...</summary>
    public sealed class GemEvent
    {
        public string Type; public Dictionary<string, object> Data;
        public string Name { get { return Text("name"); } }
        public long Token { get { return Convert.ToInt64(Data["token"], CultureInfo.InvariantCulture); } }
        public string Text(string key) { object v; return Data.TryGetValue(key, out v) ? Convert.ToString(v, CultureInfo.InvariantCulture) : ""; }
        public object[] Array(string key) { object v; Data.TryGetValue(key, out v); return v as object[] ?? new object[0]; }
        /// <summary>command의 인자. 없으면 null</summary>
        public string Param(string name) { foreach (object p in Array("params")) { Dictionary<string, object> d = p as Dictionary<string, object>; if (d != null && Convert.ToString(d["name"]) == name) return Convert.ToString(d["value"], CultureInfo.InvariantCulture); } return null; }
    }

    public sealed class GemClient : IDisposable
    {
        sealed class Wait { public ManualResetEvent Done = new ManualResetEvent(false); public Dictionary<string, object> Json; }
        readonly Dictionary<long, Wait> waits = new Dictionary<long, Wait>(); readonly Queue<Action> events = new Queue<Action>(); readonly object sendLock = new object(), life = new object();   // life: Start와 Dispose를 한 번에 하나씩
        TcpClient tcp; volatile bool run, up, ended; long id; SynchronizationContext ui;

        // GemDriver.dll 의 함수. DLL은 이 프로그램과 비트 수(32/64)가 같아야 한다
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)] delegate void Notice(IntPtr g, IntPtr type, IntPtr json, IntPtr user);
        [DllImport("GemDriver.dll", CallingConvention = CallingConvention.Cdecl)] static extern IntPtr gem_start(byte[] config, Notice cb, IntPtr user);
        [DllImport("GemDriver.dll", CallingConvention = CallingConvention.Cdecl)] static extern int gem_close(IntPtr g);
        [DllImport("GemDriver.dll", CallingConvention = CallingConvention.Cdecl)] static extern void gem_last_error(IntPtr g, byte[] text, int size);
        [DllImport("GemDriver.dll", CallingConvention = CallingConvention.Cdecl)] static extern IntPtr gem_json_call(IntPtr g, byte[] request, int timeoutMs);
        [DllImport("GemDriver.dll", CallingConvention = CallingConvention.Cdecl)] static extern void gem_free(IntPtr text);
        [DllImport("kernel32.dll")] static extern bool SetHandleInformation(IntPtr h, uint mask, uint flags);
        IntPtr drv; Notice keep;   // keep: DLL이 쥐고 있는 동안 지워지지 않게 한다
        static byte[] Bytes(string s) { return Encoding.UTF8.GetBytes(s + "\0"); }
        static string Read(IntPtr p) { int n = 0; while (Marshal.ReadByte(p, n) != 0) n++; byte[] b = new byte[n]; Marshal.Copy(p, b, 0, n); return Encoding.UTF8.GetString(b); }

        public event Action<GemEvent> Received;
        public event Action<bool> ConnectionChanged;     // GemDriver.exe 와의 연결. DLL 방식은 시작할 때 true 한 번
        public bool Connected { get { return up; } }

        static JavaScriptSerializer Js() { return new JavaScriptSerializer { MaxJsonLength = int.MaxValue, RecursionLimit = 200 }; }
        /// <summary>DLL 방식. 드라이버를 이 프로그램 안에서 시작한다. Ok가 false면 Error에 이유가 있다. 상대 경로는 작업 폴더에서 찾고, 없으면 실행 파일 옆에서 찾는다. 프로그램을 끝내기 전에 Dispose를 부른다. 다시 시작하려면 새 GemClient를 만든다.</summary>
        public GemResult Start(string configFile) { lock (life) return StartDll(configFile); }
        GemResult StartDll(string configFile)
        {
            GemResult r = new GemResult(); if (run || ended) { r.Error = ended ? "끝낸 GemClient입니다. 새로 만드세요" : "이미 시작했습니다"; return r; } ui = SynchronizationContext.Current; keep = FromDll;
            try { run = true; drv = gem_start(Bytes(configFile), keep, IntPtr.Zero); r.Ok = drv != IntPtr.Zero; if (!r.Ok) { byte[] b = new byte[4096]; gem_last_error(IntPtr.Zero, b, b.Length); r.Error = Encoding.UTF8.GetString(b, 0, System.Array.IndexOf(b, (byte)0)); } }
            catch (DllNotFoundException) { r.Error = "GemDriver.dll 을 찾을 수 없습니다. 실행 파일 옆에 두세요."; }
            catch (EntryPointNotFoundException) { r.Error = "GemDriver.dll 이 다른 파일이거나 오래된 것입니다."; }
            catch (BadImageFormatException) { r.Error = "GemDriver.dll 의 비트 수가 이 프로그램과 다릅니다. 이 프로그램은 " + IntPtr.Size * 8 + "비트입니다."; }
            if (r.Ok) new Thread(EventLoop) { IsBackground = true, Name = "GemClient event" }.Start(); else run = false; return r;
        }
        void FromDll(IntPtr g, IntPtr type, IntPtr json, IntPtr user)
        {
            try { if (Read(type) == "connected") { SetUp(true); return; } Dictionary<string, object> d = Js().DeserializeObject(Read(json)) as Dictionary<string, object>; if (d != null) Take(d); } catch (Exception) { } // 예외가 DLL로 넘어가면 프로그램이 죽는다
        }
        /// <summary>exe 방식. 한 번만 부르면 된다. 끊기면 자동으로 다시 붙는다.</summary>
        public void Start(int port)
        {
            lock (life) { if (ended) throw new ObjectDisposedException("GemClient"); if (run) return; run = true; } ui = SynchronizationContext.Current;
            new Thread(delegate() { NetLoop(port); }) { IsBackground = true, Name = "GemClient net" }.Start(); new Thread(EventLoop) { IsBackground = true, Name = "GemClient event" }.Start();
        }
        public void Dispose() { ended = true; lock (life) { IntPtr g = drv; drv = IntPtr.Zero; if (g != IntPtr.Zero) gem_close(g); run = up = false; } TcpClient t = tcp; if (t != null) t.Close(); lock (events) Monitor.PulseAll(events); }

        public GemResult SendEvent(long ceid, IDictionary<int, object> values) { return Call("event", 5000, "ceid", ceid, "values", Map(values)); }
        public GemResult Set(IDictionary<int, object> values) { return Call("set", 5000, "values", Map(values)); }
        public GemResult Alarm(long alid, bool on) { return Call("alarm", 5000, "alid", alid, "on", on); }
        /// <summary>command에 답. 0=수락 2=지금 불가 4=나중에 완료</summary>
        public GemResult Reply(GemEvent command, int code) { return Reply(command, code, ""); }
        /// <summary>text: 거절 이유나 읽은 내용</summary>
        public GemResult Reply(GemEvent command, int code, string text) { return Call("reply", 5000, "token", command.Token, "code", code, "text", text); }
        public GemResult Online(bool on) { return Call(on ? "online" : "offline", 5000); }
        public GemResult Remote(bool on) { return Call(on ? "remote" : "local", 5000); }
        public GemResult Status() { return Call("status", 5000); }
        public GemResult LotInfo(string strip) { return Call("lotInfo", 60000, "strip", strip); }
        public GemResult MapDownload(string strip) { return Call("mapDownload", 60000, "strip", strip); }
        public GemResult MapUpload(string strip, string operation, int origin, int rows, int cols, int block, string map) { return Call("mapUpload", 60000, "strip", strip, "operation", operation, "origin", origin, "rows", rows, "cols", cols, "block", block, "map", map); }
        static Dictionary<string, object> Map(IDictionary<int, object> v) { Dictionary<string, object> d = new Dictionary<string, object>(); if (v != null) foreach (KeyValuePair<int, object> k in v) d[k.Key.ToString(CultureInfo.InvariantCulture)] = k.Value; return d; }

        /// <summary>GEM300 명령 등 그 밖의 명령. 이름과 값을 번갈아 준다. 예: Call("carrierId", 5000, "port", 1, "carrier", "CAR1")</summary>
        public GemResult Call(string cmd, int timeoutMs, params object[] args)
        {
            long n = Interlocked.Increment(ref id); Dictionary<string, object> d = new Dictionary<string, object>(); d["id"] = n; d["cmd"] = cmd; for (int i = 0; i + 1 < args.Length; i += 2) d[(string)args[i]] = args[i + 1];
            string line = Js().Serialize(d); GemResult r = new GemResult(); IntPtr g = drv; if (g != IntPtr.Zero) { IntPtr p = gem_json_call(g, Bytes(line), timeoutMs); if (p == IntPtr.Zero) r.Error = "메모리 부족"; else { try { Fill(r, Js().DeserializeObject(Read(p)) as Dictionary<string, object>); } finally { gem_free(p); } } return r; }
            byte[] b = Encoding.UTF8.GetBytes(line + "\n"); Wait w = new Wait(); lock (waits) waits[n] = w;
            try
            {
                try { lock (sendLock) { TcpClient t = tcp; if (!up || t == null) { r.Error = "GemDriver에 연결되지 않음"; return r; } t.GetStream().Write(b, 0, b.Length); } }
                catch (Exception e) { if (!(e is IOException) && !(e is ObjectDisposedException) && !(e is InvalidOperationException)) throw; r.Error = "연결 끊김"; return r; }
                if (!w.Done.WaitOne(timeoutMs, false)) { r.Error = "응답 시간 초과"; return r; }
                if (w.Json == null) { r.Error = "연결 끊김"; return r; }
                Fill(r, w.Json); return r;
            }
            finally { lock (waits) waits.Remove(n); }
        }
        static void Fill(GemResult r, Dictionary<string, object> d) { object v; r.Ok = d.TryGetValue("ok", out v) && true.Equals(v); if (d.TryGetValue("error", out v)) r.Error = Convert.ToString(v); d.TryGetValue("result", out r.Value); }
        void Take(Dictionary<string, object> d) { GemEvent e = new GemEvent { Type = Convert.ToString(d["evt"]), Data = d }; Post(delegate { Action<GemEvent> h = Received; if (h != null) h(e); }); }
        void Post(Action a) { lock (events) { events.Enqueue(a); Monitor.PulseAll(events); } }
        void EventLoop()
        {
            while (run)
            {
                Action a; lock (events) { while (run && events.Count == 0) Monitor.Wait(events); if (!run) return; a = events.Dequeue(); }
                SynchronizationContext c = ui; if (c != null) c.Post(delegate { if (run) a(); }, null); else a();
            }
        }
        void SetUp(bool on) { up = on; Post(delegate { Action<bool> h = ConnectionChanged; if (h != null) h(on); }); }
        void NetLoop(int port)
        {
            while (run)
            {
                TcpClient t = null; bool was = false;
                try
                {
                    t = new TcpClient(); t.NoDelay = true; SetHandleInformation(t.Client.Handle, 1, 0); t.Connect("127.0.0.1", port); tcp = t; SetUp(true); was = true;
                    StreamReader r = new StreamReader(t.GetStream(), new UTF8Encoding(false)); string s;
                    while (run && (s = r.ReadLine()) != null)
                    {
                        Dictionary<string, object> d = Js().DeserializeObject(s) as Dictionary<string, object>; object v; if (d == null) continue;
                        if (d.ContainsKey("evt")) Take(d);
                        else if (d.TryGetValue("id", out v) && v != null) { Wait w; lock (waits) if (waits.TryGetValue(Convert.ToInt64(v), out w)) { w.Json = d; w.Done.Set(); } }
                    }
                }
                catch (Exception) { } // 끊김: 아래에서 다시 붙는다
                tcp = null; if (t != null) t.Close(); if (was) { SetUp(false); lock (waits) foreach (Wait w in waits.Values) w.Done.Set(); }
                for (int i = 0; i < 10 && run; i++) Thread.Sleep(100);
            }
        }
    }
}
