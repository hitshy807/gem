// 장비 제어 프로그램이 붙는 곳. 같은 PC에서만 접속 가능하며, 한 줄에 JSON 하나(UTF-8)를 주고받는다.
using System;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Net;
using System.Net.Sockets;
using System.Text;
using System.Threading;
using System.Threading.Tasks;

namespace GemDriver
{
    public sealed class Gateway : IDisposable
    {
        sealed class Client { public TcpClient Tcp; public BlockingCollection<string> Out = new BlockingCollection<string>(5000); public List<string> Early = new List<string>(); } // Early: 인사(hello)를 보내기 전에 생긴 알림. 인사를 보내면 null
        readonly GemEquipment gem; readonly FileLog log; readonly TcpListener listener; readonly ConcurrentDictionary<Client, bool> clients = new ConcurrentDictionary<Client, bool>();
        readonly ConcurrentDictionary<long, HostRequest> waiting = new ConcurrentDictionary<long, HostRequest>(); long token; volatile bool stopping;
        const int MaxLine = 32 * 1024 * 1024;

        public Gateway(GemEquipment g, int port, FileLog l)
        {
            gem = g; log = l; listener = new TcpListener(IPAddress.Loopback, port) { ExclusiveAddressUse = true }; listener.Start();
            gem.Notified += (w, d) => { d["evt"] = w; Broadcast(d); }; gem.HostRequested += OnHost; gem.HasProgram = () => !clients.IsEmpty;
            new Thread(AcceptLoop) { IsBackground = true, Name = "API accept" }.Start();
        }
        public int Port { get { return ((IPEndPoint)listener.LocalEndpoint).Port; } }
        void AcceptLoop()
        {
            while (!stopping)
            {
                TcpClient t; try { t = listener.AcceptTcpClient(); } catch { if (stopping) return; Thread.Sleep(200); continue; }
                t.NoDelay = true; t.SendTimeout = 5000; var c = new Client { Tcp = t }; clients[c] = true; log.Write("장비 프로그램 접속 (" + clients.Count + ")");
                var s = gem.Status(); s["evt"] = "hello"; lock (c) { Put(c, Json.Text(s)); foreach (var x in c.Early) Put(c, x); c.Early = null; } // 인사가 항상 첫 줄
                new Thread(() => ReadLoop(c)) { IsBackground = true, Name = "API read" }.Start(); new Thread(() => WriteLoop(c)) { IsBackground = true, Name = "API write" }.Start();
            }
        }
        void Post(Client c, object o) { string s = Json.Text(o); lock (c) if (c.Early != null) c.Early.Add(s); else Put(c, s); }
        void Put(Client c, string s) { try { if (!c.Out.TryAdd(s)) { log.Write("장비 프로그램이 읽지 않아 접속을 끊음"); Drop(c); } } catch (InvalidOperationException) { } }
        void Broadcast(object o) { foreach (var c in clients.Keys) Post(c, o); }
        void Drop(Client c) { bool x; if (!clients.TryRemove(c, out x)) return; try { c.Out.CompleteAdding(); } catch { } try { c.Tcp.Close(); } catch { } log.Write("장비 프로그램 접속 종료 (" + clients.Count + ")"); }
        void WriteLoop(Client c)
        {
            try { var s = c.Tcp.GetStream(); foreach (var l in c.Out.GetConsumingEnumerable()) { var b = Encoding.UTF8.GetBytes(l + "\n"); s.Write(b, 0, b.Length); } } catch { }
            Drop(c);
        }
        void ReadLoop(Client c)
        {
            try
            {
                var s = c.Tcp.GetStream(); var buf = new byte[65536]; var line = new MemoryStream(); int n;
                while ((n = s.Read(buf, 0, buf.Length)) > 0)
                    for (int i = 0, st = 0; i <= n; i++)
                    {
                        if (i == n) { line.Write(buf, st, n - st); if (line.Length > MaxLine) throw new InvalidDataException("한 줄이 너무 김"); break; }
                        if (buf[i] != 10) continue;
                        line.Write(buf, st, i - st); st = i + 1; string t = Encoding.UTF8.GetString(line.ToArray()).Trim(); line.SetLength(0);
                        if (t.Length > 0) Handle(c, t);
                    }
            }
            catch (Exception e) { if (!(e is IOException) && !(e is ObjectDisposedException)) log.Write("API 읽기 오류: " + e.Message); }
            Drop(c);
        }
        void OnHost(HostRequest q)
        {
            if (clients.IsEmpty) { log.Write(q.Command + ": 접속한 장비 프로그램이 없어 거절"); q.Reply(2); return; }
            long t = Interlocked.Increment(ref token); waiting[t] = q;
            foreach (var k in waiting.Keys.Where(k => k < t - 1000)) { HostRequest o; waiting.TryRemove(k, out o); }
            if (q.Kind == "command") Broadcast(new Dictionary<string, object> { { "evt", "command" }, { "token", t }, { "name", q.Command }, { "params", q.Params.Select(p => new Dictionary<string, object> { { "name", p.Key }, { "value", p.Value.Type == Fmt.L ? p.Value.ToJson() : p.Value.Text } }).ToArray() } });
            else if (q.Kind == "ask") { q.Data["evt"] = q.Command; q.Data["token"] = t; Broadcast(q.Data); }
            else Broadcast(new Dictionary<string, object> { { "evt", "message" }, { "token", t }, { "name", q.Command }, { "body", q.Message.Body == null ? null : q.Message.Body.ToJson() } });
        }

        // ---- 요청 처리 ----
        static object Get(IDictionary<string, object> d, string k, bool need = true) { object v; if (d.TryGetValue(k, out v) && v != null) return v; if (need) throw new ArgumentException("'" + k + "' 값이 필요합니다"); return null; }
        static long Num(object o) { return Convert.ToInt64(o, CultureInfo.InvariantCulture); }
        static string Str(object o) { return Convert.ToString(o, CultureInfo.InvariantCulture); }
        static Dictionary<long, object> Values(object o) { return o == null ? null : ((IDictionary<string, object>)o).ToDictionary(k => long.Parse(k.Key, CultureInfo.InvariantCulture), k => k.Value); }
        void Handle(Client c, string text)
        {
            object id = null;
            try
            {
                var d = Json.Parse(text) as IDictionary<string, object>; if (d == null) throw new ArgumentException("JSON 객체가 아님");
                id = Get(d, "id", false); string cmd = Str(Get(d, "cmd")); object rid = id;
                // 서버의 답을 기다리는 요청은 따로 돌려서 다른 요청을 막지 않는다
                if (new[] { "send", "lotInfo", "mapDownload", "mapUpload", "terminal", "recipeUpload", "recipeRequest" }.Contains(cmd)) Task.Factory.StartNew(() => Finish(c, rid, () => Slow(cmd, d)), TaskCreationOptions.LongRunning);
                else Finish(c, id, () => Quick(cmd, d));
            }
            catch (Exception e) { Post(c, new Dictionary<string, object> { { "id", id }, { "ok", false }, { "error", e.Message } }); }
        }
        void Finish(Client c, object id, Func<object> f)
        {
            var r = new Dictionary<string, object> { { "id", id } };
            try { r["result"] = f(); r["ok"] = true; }
            catch (SecsRequestException e) { r["ok"] = false; r["error"] = e.Message; r["kind"] = e.Kind.ToString(); }
            catch (Exception e) { r["ok"] = false; r["error"] = e.Message; }
            Post(c, r);
        }
        object Quick(string cmd, IDictionary<string, object> d)
        {
            switch (cmd)
            {
                case "status": return gem.Status();
                case "set": foreach (var kv in Values(Get(d, "values"))) gem.SetValue(kv.Key, kv.Value); return null;
                case "get": return gem.GetValue(Num(Get(d, "vid"))).ToJson();
                case "event": return gem.SendEvent(Num(Get(d, "ceid")), Values(Get(d, "values", false)));      // true = 서버로 보냄
                case "alarm": return gem.SetAlarm(Num(Get(d, "alid")), Convert.ToBoolean(Get(d, "on")), (string)Get(d, "text", false));
                case "online": gem.GoOnline(); return null;
                case "offline": gem.GoOffline(); return null;
                case "remote": gem.SetRemote(true); return null;
                case "local": gem.SetRemote(false); return null;
                case "recipes": return gem.RecipeNames();
                case "reply":
                    HostRequest q; if (!waiting.TryRemove(Num(Get(d, "token")), out q)) return false;
                    q.Text = Str(Get(d, "text", false) ?? ""); var es = Get(d, "errors", false) as IEnumerable<object>; if (es != null) q.Errors = es.ToList();
                    object b = Get(d, "body", false); return q.Reply((int)Num(Get(d, "code", false) ?? 0), b == null ? null : Item.FromJson(b));                 // false = 이미 답했거나 시간 초과
                case "constant": gem.ChangeConstant(Num(Get(d, "ecid")), Get(d, "value")); return null;                       // 장비 화면에서 설정값을 바꿨을 때
                case "recipeSave": gem.SaveFormattedLocal(Str(Get(d, "ppid")), (IEnumerable<object>)Get(d, "commands")); return null;
                case "recipeChanged": gem.RecipeChanged(Str(Get(d, "ppid")), (int)Num(Get(d, "status"))); return null;           // 1 만듦, 2 고침, 3 지움
                default:
                    if (!Gem300.Knows(cmd)) throw new ArgumentException("모르는 명령 " + cmd); if (gem.G300 == null) throw new ArgumentException("설정에서 gem300.enabled가 꺼져 있습니다"); return gem.G300.Api(cmd, d);
            }
        }
        object Slow(string cmd, IDictionary<string, object> d)
        {
            switch (cmd)
            {
                case "send":
                    byte s = Convert.ToByte(Get(d, "s")), f = Convert.ToByte(Get(d, "f")); var body = Item.FromJson(Get(d, "body", false));
                    if (d.ContainsKey("wait") && !Convert.ToBoolean(d["wait"])) { gem.Send(s, f, body); return null; }
                    var r = gem.Request(s, f, body); return r.Body == null ? null : r.Body.ToJson();
                case "lotInfo": return Strip.Parse(gem.Request(14, 1, Strip.LotInfoRequest(Str(Get(d, "strip")))).Body);
                case "mapDownload": return Strip.Parse(gem.Request(14, 1, Strip.MapRequest(Str(Get(d, "strip")))).Body);
                case "mapUpload":
                    object m = Get(d, "map"); var codes = m is string ? ((string)m).Select(x => x.ToString()).ToList() : ((IEnumerable<object>)m).Select(Str).ToList();
                    return Strip.Parse(gem.Request(14, 3, Strip.MapUpload(Str(Get(d, "strip")), Str(Get(d, "operation")), Convert.ToByte(Get(d, "origin")), Convert.ToUInt32(Get(d, "rows")), Convert.ToUInt32(Get(d, "cols")), Convert.ToUInt32(Get(d, "block")), codes)).Body);
                case "terminal": return gem.Request(10, 1, Item.L(Item.B(Convert.ToByte(Get(d, "tid", false) ?? 0)), Item.A(Str(Get(d, "text"))))).Body.Int();
                case "recipeRequest": return gem.RequestRecipe(Str(Get(d, "ppid")), Convert.ToBoolean(Get(d, "formatted", false) ?? false));
                default: return Convert.ToBoolean(Get(d, "formatted", false) ?? false) ? gem.UploadFormatted(Str(Get(d, "ppid"))) : gem.UploadRecipe(Str(Get(d, "ppid")));
            }
        }
        public void Dispose() { stopping = true; try { listener.Stop(); } catch { } foreach (var c in clients.Keys) Drop(c); }
    }
}
