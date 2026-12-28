// 자체 시험. bin\GemDriver.exe(C++)를 띄워 놓고 고객사 서버와 장비 프로그램 역할을 한다. 서버 역할의 통신 코드(test\peer)는 C#으로 따로 만든 것이라, 양쪽이 같은 실수를 해서 통과하는 일을 줄인다.
// 사용: GemTest.exe codec|hsms|gem|spool|more|serial|serialnoise [초] [빈도] [single|multi]|gem300|gem300rand [초] [번호]|fuzz [초] [번호]|soak [초]|replay <로그> [설정]|codeclog <로그>
using System;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Net.Sockets;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using GemDriver;

static partial class T
{
    static int ok, bad;
    static void Ck(string n, bool b, object info = null) { if (b) ok++; else bad++; Console.WriteLine((b ? "PASS " : "FAIL ") + n + (info == null ? "" : "  " + info)); }
    static bool Until(Func<bool> f, int ms = 5000) { var w = Stopwatch.StartNew(); while (w.ElapsedMilliseconds < ms) { if (f()) return true; Thread.Sleep(5); } return f(); }
    static bool Same(Item a, Item b) { return Item.Encode(a).SequenceEqual(Item.Encode(b)); }

    static int Main(string[] a)
    {
        Console.OutputEncoding = Encoding.UTF8; var w = Stopwatch.StartNew();
        AppDomain.CurrentDomain.UnhandledException += (s, e) => { Console.WriteLine("FAIL 처리되지 않은 예외 " + e.ExceptionObject); Environment.Exit(9); };
        try
        {
            switch (a[0]) { case "codec": Codec(); break; case "codeclog": CodecLog(a[1]); break; case "hsms": Hsms(); break; case "gem": Gem(); break; case "spool": SpoolTest(); break; case "more": More(); break; case "serial": Serial(); break; case "serialnoise": SerialNoise(a.Length > 1 ? int.Parse(a[1]) : 10, a.Length > 2 ? int.Parse(a[2]) : 750, a.Length <= 3 || a[3] == "single", a.Length > 4 ? int.Parse(a[4]) : 11); break; case "fuzz": Fuzz(a.Length > 1 ? int.Parse(a[1]) : 20, a.Length > 2 ? int.Parse(a[2]) : 1); break; case "gem300": G300(); break; case "gem300rand": G300Random(a.Length > 1 ? int.Parse(a[1]) : 20, a.Length > 2 ? int.Parse(a[2]) : 1); break; case "soak": Soak(a.Length > 1 ? int.Parse(a[1]) : 40); break; case "replay": Replay(a[1], a.Length > 2 ? Path.GetFullPath(a[2]) : "gem_config_from_log.json"); break; default: return 2; }
        }
        catch (Exception e) { bad++; Console.WriteLine("FAIL 시험 중단: " + e); }
        Console.WriteLine("== " + a[0] + ": " + ok + " 통과, " + bad + " 실패, " + w.Elapsed.TotalSeconds.ToString("0.0") + "초"); return bad == 0 ? 0 : 1;
    }

    // ---------------- 공통 도구 ----------------
    sealed class Host : IDisposable
    {
        public ISecsLink H; public ConcurrentQueue<Message> Got = new ConcurrentQueue<Message>(), All = new ConcurrentQueue<Message>(); public Func<Message, Item> Answer; public int Port; public ushort Dev; public volatile bool Mute; public bool Keep;
        public Host(int port, ushort dev = 1, bool comm = true) : this(new HsmsConnection(new HsmsSettings { Active = true, Ip = "127.0.0.1", Port = port, DeviceId = dev, T3 = 4000, T5 = 200, LinktestMs = 0 }), comm) { Port = port; Dev = dev; }
        public Host(ISecsLink link, bool comm)
        {
            H = link; H.Traffic += (d, m) => { if (Keep && d == "RECV") All.Enqueue(m); };
            H.Primary += m =>
            {
                Got.Enqueue(m); if (Mute || m.Stream == 9) return; Item r = Answer == null ? null : Answer(m);
                if (r == null) switch (m.Stream * 1000 + m.Function) { case 1001: r = Item.L(); break; case 1013: r = Item.L(Item.B(0), Item.L()); break; default: r = Item.B(0); break; }
                H.Reply(m, (byte)(m.Function + 1), r);
            };
            H.Start(); if (!Until(() => H.State == LinkState.Selected)) throw new Exception("접속 실패");
            if (comm) Q(1, 13, Item.L());
        }
        public Item Q(byte s, byte f, Item b = null) { return H.Request(s, f, b).Body; }
        public string Err(byte s, byte f, Item b) { try { H.Request(s, f, b); return "ok"; } catch (SecsRequestException e) { return e.Kind + (e.Kind == FailKind.Rejected ? e.Message : ""); } }
        public Message Wait(byte s, byte f, int ms = 4000) { Message r = null; Until(() => { Message m; while (Got.TryDequeue(out m)) if (m.Stream == s && m.Function == f) { r = m; return true; } return false; }, ms); return r; }
        public void Dispose() { H.Dispose(); }
    }
    sealed class Api : IDisposable
    {
        readonly TcpClient t; int id; readonly object wl = new object(); readonly ConcurrentDictionary<int, BlockingCollection<IDictionary<string, object>>> w = new ConcurrentDictionary<int, BlockingCollection<IDictionary<string, object>>>();
        public BlockingCollection<IDictionary<string, object>> Ev = new BlockingCollection<IDictionary<string, object>>(); public Func<IDictionary<string, object>, int> OnCommand; public Func<IDictionary<string, object>, object[]> OnAsk; public volatile bool Closed;
        public Api(int port)
        {
            t = new TcpClient("127.0.0.1", port) { NoDelay = true }; var r = new StreamReader(t.GetStream(), Encoding.UTF8);
            new Thread(() =>
            {
                try { string l; while ((l = r.ReadLine()) != null) { var d = (IDictionary<string, object>)Json.Parse(l); object k; if (d.TryGetValue("evt", out k)) { if ((string)k == "command" && OnCommand != null) { int c = OnCommand(d); if (c >= 0) Send("reply", new { token = d["token"], code = c }); } else if (d.ContainsKey("token") && (string)k != "message" && OnAsk != null) { var q = OnAsk(d); if (q != null) Send("reply", D(new object[] { "token", d["token"] }.Concat(q).ToArray())); } Ev.Add(d); } else if (d["id"] != null) { BlockingCollection<IDictionary<string, object>> q; if (w.TryGetValue(Convert.ToInt32(d["id"]), out q)) q.Add(d); } } } catch { }
                Closed = true;
            }) { IsBackground = true }.Start();
        }
        public void Raw(string s) { var b = Encoding.UTF8.GetBytes(s); lock (wl) t.GetStream().Write(b, 0, b.Length); }
        int Send(string cmd, object args)
        {
            int i = Interlocked.Increment(ref id); w[i] = new BlockingCollection<IDictionary<string, object>>(); var d = new Dictionary<string, object> { { "id", i }, { "cmd", cmd } };
            var ad = args as IDictionary<string, object>; if (ad != null) foreach (var kv in ad) d[kv.Key] = kv.Value; else if (args != null) foreach (var p in args.GetType().GetProperties()) d[p.Name] = p.GetValue(args, null);
            Raw(Json.Text(d) + "\n"); return i;
        }
        public IDictionary<string, object> Call(string cmd, object args = null)
        { int i = Send(cmd, args); IDictionary<string, object> r; if (!w[i].TryTake(out r, 20000)) throw new Exception("API 응답 없음 " + cmd); BlockingCollection<IDictionary<string, object>> x; w.TryRemove(i, out x); return r; }
        public object Ok(string cmd, object args = null) { var r = Call(cmd, args); if (!(bool)r["ok"]) throw new Exception(cmd + ": " + r["error"]); object v; r.TryGetValue("result", out v); return v; }
        public IDictionary<string, object> Wait(string evt, int ms = 4000) { var s = Stopwatch.StartNew(); IDictionary<string, object> d; while (s.ElapsedMilliseconds < ms) if (Ev.TryTake(out d, 50) && (string)d["evt"] == evt) return d; return null; }
        public void Dispose() { t.Close(); }
    }
    static Dictionary<string, object> D(params object[] a) { var d = new Dictionary<string, object>(); for (int i = 0; i < a.Length; i += 2) d[a[i].ToString()] = a[i + 1]; return d; }
    static Item U(long v) { return Item.U4((uint)v); }
    static Item Def(long rpt, params long[] v) { return Item.L(U(1), Item.L(Item.L(U(rpt), Item.L(v.Select(U))))); }
    static Item Ev(bool on, params long[] v) { return Item.L(Item.Bool(on), Item.L(v.Select(U))); }

    // ---------------- 1. 본문 변환 ----------------
    // 드라이버는 S2F25로 받은 본문을 풀었다가 다시 만들어 돌려준다. S2F21은 JSON으로 바꿔 장비 프로그램에 넘기게 해 두고, 받은 JSON을 그대로 답하면 드라이버가 다시 본문으로 바꾼다.
    static void Codec()
    {
        var rnd = new Random(7); Func<int, Item> gen = null; var types = ((Fmt[])Enum.GetValues(typeof(Fmt))).ToArray(); int[] codes = { 1, 2, 3, 8, 10, 11, 13 }; string[] words = { "ABC", "온도 이상", "スライス", "检查完成", "檢查完成", "Zelle", "" }; var wordOf = new Dictionary<int, string[]> { { 1, words }, { 2, words }, { 3, new[] { "ABC", "" } }, { 8, new[] { "スライス", "ABC" } }, { 10, new[] { "온도 이상", "뷁" } }, { 11, new[] { "检查完成" } }, { 13, new[] { "檢查完成" } } };
        gen = d =>
        {
            var t = types[rnd.Next(types.Length)]; if (t == Fmt.L) return d > 5 ? Item.L() : Item.L(Enumerable.Range(0, rnd.Next(6)).Select(_ => gen(d + 1)));
            if (t == Fmt.A || t == Fmt.J) return Item.Make(t, new string(Enumerable.Range(0, rnd.Next(400)).Select(_ => (char)rnd.Next(256)).ToArray())); if (t == Fmt.W) { int c = codes[rnd.Next(codes.Length)]; return Item.W(c, wordOf[c][rnd.Next(wordOf[c].Length)]); }
            int n = rnd.Next(5); double lim = t == Fmt.I1 ? 127 : t == Fmt.I2 ? 32767 : t == Fmt.U1 || t == Fmt.B ? 255 : t == Fmt.U2 ? 65535 : t == Fmt.U8 || t == Fmt.I8 ? 9e15 : 2e9;
            bool neg = t.ToString()[0] == 'I' || t.ToString()[0] == 'F'; return Item.Make(t, Enumerable.Range(0, n).Select(_ => t == Fmt.BL ? (object)(rnd.Next(2) == 0) : t == Fmt.F4 || t == Fmt.F8 ? (object)(rnd.NextDouble() * 1e5 - 5e4) : (object)Math.Floor(rnd.NextDouble() * lim * (neg && rnd.Next(2) == 0 ? -1 : 1))).ToArray());
        };
        using (var r = new Rig(c => { c.passthrough = new[] { "S2F21" }; c.onlineCheck = false; c.logMaxLines = 5; c.linktest = 0; c.hostReplySeconds = 10; c.t3 = 20; }))
        {
            using (var h = new Host(r.G.Port))
            {
                Until(() => r.G.Online); int fail = 0, jfail = 0; Item sent = null; bool stop = false; var th = new Thread(() => { while (!stop) { var d = r.Api.Wait("message", 200); if (d == null) continue; Item got; try { got = Item.FromJson(d["body"]); } catch (Exception e) { Console.WriteLine(e.Message); got = null; } if (got == null || !Same(got, sent)) Interlocked.Increment(ref jfail); r.Api.Call("reply", new { token = d["token"], body = d["body"] }); } }); th.Start();
                for (int i = 0; i < 200; i++) { var x = Item.L(Enumerable.Range(0, 100).Select(_ => gen(0))); if (!Same(h.Q(2, 25, x), x)) fail++; sent = x; if (!Same(h.Q(2, 21, x), x)) jfail++; } stop = true; th.Join();
                Ck("무작위 항목 2만 개: 드라이버를 거쳐도 바이트 일치", fail == 0, fail); Ck("무작위 항목 2만 개: JSON으로 바꿨다가 되돌려도 일치", jfail == 0, jfail);
                Ck("길이 경계(255/256/65535/65536)", new[] { 0, 255, 256, 65535, 65536 }.All(n => { var x = Item.A(new string('x', n)); return Same(h.Q(2, 25, x), x); }));
                foreach (var z in new[] { new[] { "U1", "256" }, new[] { "U4", "-1" }, new[] { "U2", "abc" }, new[] { "A", "한글" }, new[] { "I1", "-129" }, new[] { "U8", "18446744073709551616" } }) Ck("범위를 넘는 값 거부 " + z[1], !(bool)r.Api.Call("send", new { s = 1, f = 1, body = D("t", z[0], "v", z[1]) })["ok"]);
            }
            // 깨진 본문: 상대역(C#)이 틀렸다고 보는 것은 드라이버도 S9F7로 거절하고, 맞다고 보는 것은 똑같이 되돌려 주어야 한다
            var s = Sel(r); s.Send(Fr(0, 1, 0x81, 13, new byte[] { 1, 0 }, 1)); RdUntil(s, x => x[5] == 0 && x[3] == 14); int differ = 0, good = 0, total = 6000; string ex = "";
            for (int i = 0; i < total; i++)
            {
                byte[] b = new byte[rnd.Next(1, 40)]; rnd.NextBytes(b); if (rnd.Next(2) == 0) b[0] = (byte)(1 | rnd.Next(64) << 2); if (rnd.Next(4) == 0) { b = Item.Encode(gen(3)); if (rnd.Next(2) == 0) b[rnd.Next(b.Length)] ^= (byte)(1 << rnd.Next(8)); } Item v = null; bool okHere = true; try { v = Item.Decode(b); good++; } catch (SecsFormatException) { okHere = false; }
                s.Send(Fr(0, (uint)(1000 + i), 0x82, 25, b, 1)); var a = RdUntil(s, x => x[5] == 0 && (x[2] == 2 && x[3] == 26 || x[2] == 9)); bool okThere = a != null && a.Length > 9 && a[2] == 2; if (okHere != okThere || okHere && !a.Skip(10).SequenceEqual(Item.Encode(v))) { differ++; if (ex == "") ex = BitConverter.ToString(b); }
            }
            Ck("깨진 본문 " + total + "개: 받아들이고 거절하는 판단이 상대역과 일치", differ == 0 && good > 100 && good < total, "정상 " + good + ", 다름 " + differ + " " + ex); var deep = Enumerable.Repeat(new byte[] { 1, 1 }, 5000).SelectMany(x => x).ToArray(); s.Send(Fr(0, 9, 0x82, 25, deep, 1)); var q = RdUntil(s, x => x[5] == 0 && (x[2] & 127) == 9); Ck("지나치게 깊은 리스트 거부", q.Length > 10 && q[3] == 7); s.Close();
        }
    }

    // ---------------- 로그 읽기 ----------------
    sealed class Rec { public string Time; public bool Send; public uint Sys; public byte S, F; public bool W; public Item Body; public bool Cut; }
    static List<Rec> LoadLog(string path)
    {
        string t = Encoding.GetEncoding(28591).GetString(File.ReadAllBytes(path)).Replace("\r\n", "\n"); var h = Regex.Matches(t, @"^(\d\d:\d\d:\d\d) \((Send|Receive) message\)\s+IP Address:\S+\s+System byte:(\d+)\s+Header:S(\d+)F(\d+)[^\n]*\n", RegexOptions.Multiline); var r = new List<Rec>();
        var tok = new Regex(@"\G\s*<([A-Z]+\d?)\[(\d+)/\d+\]"); var hd = new Regex(@"\G<S\d+F\d+( W)?\s*");
        for (int i = 0; i < h.Count; i++)
        {
            var m = h[i]; var x = new Rec { Time = m.Groups[1].Value, Send = m.Groups[2].Value == "Send", Sys = uint.Parse(m.Groups[3].Value), S = byte.Parse(m.Groups[4].Value), F = byte.Parse(m.Groups[5].Value) };
            var k = hd.Match(t, m.Index + m.Length); x.W = k.Groups[1].Success; int p = k.Index + k.Length; if (tok.IsMatch(t, p)) x.Body = ReadItem(t, ref p, tok, x); r.Add(x);
        }
        return r;
    }
    static Item ReadItem(string t, ref int p, Regex tok, Rec x)
    {
        var m = tok.Match(t, p); var f = (Fmt)Enum.Parse(typeof(Fmt), m.Groups[1].Value); int n = int.Parse(m.Groups[2].Value); p = m.Index + m.Length;
        if (f == Fmt.L) { var l = new Item[n]; for (int i = 0; i < n; i++) l[i] = ReadItem(t, ref p, tok, x); p = t.IndexOf('>', p) + 1; return Item.L(l); }
        if (f == Fmt.A) { int q = t.IndexOf('"', p) + 1; string s = t.Substring(q, n); p = t.IndexOf('>', q + n) + 1; return Item.A(s); }
        int e = t.IndexOf('>', p); var w = t.Substring(p, e - p).Split(new[] { ' ', '\n', '\t' }, StringSplitOptions.RemoveEmptyEntries); p = e + 1; if (w.Length > 0 && w[w.Length - 1] == "...") { x.Cut = true; w = w.Take(w.Length - 1).ToArray(); }
        return Item.Make(f, w.Select(v => f == Fmt.BL ? (object)(v == "TRUE") : v).ToArray());
    }
    static void CodecLog(string path)
    {
        var l = LoadLog(path); int same = 0; using (var r = new Rig(c => { c.logMaxLines = 5; c.onlineCheck = false; c.t3 = 20; })) using (var h = new Host(r.G.Port)) { Until(() => r.G.Online); foreach (var x in l) if (x.Body == null || Same(h.Q(2, 25, x.Body), x.Body)) same++; } Ck("실제 로그 메시지를 드라이버에 보내 그대로 돌아오는지", same == l.Count && l.Count > 1000, same + "/" + l.Count + ", 종류 " + l.Select(x => x.S * 1000 + x.F).Distinct().Count() + ", 로그에서 본문이 잘린 것 " + l.Count(x => x.Cut));
    }

    // ---------------- 2. HSMS ----------------
    static byte[] Fr(byte st, uint sys, byte b2 = 0, byte b3 = 0, byte[] body = null, ushort sid = 0xFFFF, byte pt = 0) { body = body ?? new byte[0]; int n = 10 + body.Length; return new[] { (byte)(n >> 24), (byte)(n >> 16), (byte)(n >> 8), (byte)n, (byte)(sid >> 8), (byte)sid, b2, b3, pt, st, (byte)(sys >> 24), (byte)(sys >> 16), (byte)(sys >> 8), (byte)sys }.Concat(body).ToArray(); }
    static byte[] Rd(Socket s, int ms = 3000)
    {
        s.ReceiveTimeout = ms; try { var h = new byte[4]; int p = 0; while (p < 4) { int k = s.Receive(h, p, 4 - p, SocketFlags.None); if (k == 0) return null; p += k; } int n = h[0] << 24 | h[1] << 16 | h[2] << 8 | h[3]; var b = new byte[n]; p = 0; while (p < n) { int k = s.Receive(b, p, n - p, SocketFlags.None); if (k == 0) return null; p += k; } return b; }
        catch (SocketException e) { return e.SocketErrorCode == SocketError.TimedOut ? new byte[0] : null; }
    }
    static byte[] RdUntil(Socket s, Func<byte[], bool> f) { for (int i = 0; i < 20; i++) { var b = Rd(s); if (b == null || b.Length == 0) return b; if (f(b)) return b; } return new byte[0]; }
    static Socket Tcp(int port) { var s = new Socket(AddressFamily.InterNetwork, SocketType.Stream, ProtocolType.Tcp) { NoDelay = true }; s.Connect("127.0.0.1", port); return s; }
    static Socket Sel(Rig r) { Socket s = null; Until(() => { s = Tcp(r.G.Port); try { s.Send(Fr(1, 1)); var b = Rd(s); if (b != null && b.Length == 10 && b[5] == 2) return true; } catch (SocketException) { } s.Close(); Thread.Sleep(100); return false; }, 8000); return s; }
    static void Hsms()
    {
        using (var r = new Rig(c => { c.t7 = 1; c.t8 = 1; c.t6 = 1; c.linktest = 1; c.t3 = 2; }))
        {
            var s = Tcp(r.G.Port); var w = Stopwatch.StartNew(); Ck("T7: Select 없이 있으면 끊음", Rd(s, 4000) == null && w.ElapsedMilliseconds > 800, w.ElapsedMilliseconds + "ms");
            s = Tcp(r.G.Port); s.Send(Fr(0, 5, 0x81, 1, null, 1)); var b = Rd(s); Ck("Select 전 데이터는 Reject(이유 4)", b != null && b.Length == 10 && b[5] == 7 && b[3] == 4); s.Close();
            s = Sel(r); Ck("Select", s.Connected); s.Send(Fr(1, 2)); b = RdUntil(s, x => x[5] == 2); Ck("두 번째 Select는 '이미 연결됨'", b.Length == 10 && b[3] == 1);
            s.Send(Fr(5, 77)); b = RdUntil(s, x => x[5] == 6); Ck("Linktest 응답", b.Length == 10 && b[9] == 77);
            s.Send(Fr(33, 78)); b = RdUntil(s, x => x[5] == 7); Ck("모르는 제어 메시지는 Reject(이유 1)", b.Length == 10 && b[3] == 1);
            s.Send(Fr(0, 79, 0x81, 1, null, 1, 9)); b = RdUntil(s, x => x[5] == 7); Ck("모르는 표현 방식은 Reject(이유 2)", b.Length == 10 && b[3] == 2);
            s.Send(Fr(0, 80, 0x81, 1, null, 9)); b = RdUntil(s, x => x[5] == 0 && (x[2] & 127) == 9); Ck("다른 장비 번호는 S9F1", b.Length > 10 && b[3] == 1);
            s.Send(Fr(0, 81, 0x81, 3, new byte[] { 1, 5, 0xA5 }, 1)); b = RdUntil(s, x => x[5] == 0 && (x[2] & 127) == 9); Ck("깨진 본문은 S9F7", b.Length > 10 && b[3] == 7);
            var fr = Fr(0, 82, 0x81, 13, new byte[] { 1, 0 }, 1); foreach (var x in fr) { s.Send(new[] { x }); Thread.Sleep(2); } b = RdUntil(s, x => x[5] == 0 && x[2] == 1 && x[3] == 14); Ck("1바이트씩 나눠 보내도 처리", b != null && b.Length > 10 && b[9] == 82);
            s.Send(fr.Take(8).ToArray()); w.Restart(); b = RdUntil(s, x => false); Ck("T8: 메시지 중간에 멈추면 끊음", b == null && w.ElapsedMilliseconds < 4000, w.ElapsedMilliseconds + "ms"); s.Close();
            s = Sel(r); w.Restart(); b = RdUntil(s, x => false); Ck("상대가 Linktest에 답하지 않으면 끊음", b == null && w.ElapsedMilliseconds < 5000, w.ElapsedMilliseconds + "ms"); s.Close();
            s = Sel(r); s.Send(new byte[] { 0x7F, 0xFF, 0xFF, 0xFF }.Concat(Fr(0, 9, 0x81, 3, null, 1).Skip(4)).ToArray()); b = RdUntil(s, x => x[5] == 0 && x[2] == 9); Ck("너무 큰 메시지는 S9F11 후 끊음", b != null && b.Length > 10 && b[3] == 11 && RdUntil(s, x => false) == null); s.Close();
            s = Sel(r); s.Send(new byte[] { 0, 0, 0, 3, 1, 2, 3 }); Ck("잘못된 길이면 끊음", RdUntil(s, x => false) == null); s.Close();
            s = Sel(r); s.Send(Fr(9, 5)); Ck("Separate로 종료", RdUntil(s, x => false) == null); s.Close();
            var rnd = new Random(3); for (int i = 0; i < 60; i++) { try { s = Tcp(r.G.Port); if (i % 2 == 0) s.Send(Fr(1, 1)); var g = new byte[rnd.Next(1, 300)]; rnd.NextBytes(g); if (i % 3 == 0) { g[0] = 0; g[1] = 0; g[2] = 0; } s.Send(g); s.Close(); } catch (SocketException) { } }
            using (var h = new Host(r.G.Port)) Ck("쓰레기 데이터 60회 뒤에도 정상 접속", h.Q(1, 1) != null);
        }
        using (var r = new Rig(c => { c.t6 = 1; c.linktest = 0; }))
        {
            var dead = Sel(r); var w = Stopwatch.StartNew(); using (var h = new Host(r.G.Port, 1, false)) { Ck("죽은 연결이 남아 있어도 새 서버가 곧 접속", h.H.State == LinkState.Selected, w.ElapsedMilliseconds + "ms"); } dead.Close();
        }
        int port; { var l = new TcpListener(System.Net.IPAddress.Loopback, 0); l.Start(); port = ((System.Net.IPEndPoint)l.LocalEndpoint).Port; l.Stop(); }
        using (var r = new Rig(c => { c.mode = "active"; c.port = port; }))
        {
            var hs = new HsmsConnection(new HsmsSettings { Ip = "127.0.0.1", Port = port, DeviceId = 1 }); hs.Primary += m => hs.Reply(m, (byte)(m.Function + 1), m.Function == 13 ? Item.L(Item.B(0), Item.L()) : Item.L()); hs.Start();
            Ck("장비가 먼저 접속하는 방식(active)", Until(() => r.G.Online, 6000)); hs.Dispose();
        }
    }

    // ---------------- 3. GEM ----------------
    static void Gem()
    {
        using (var r = new Rig()) using (var h = new Host(r.G.Port))
        {
            Ck("통신 확립과 온라인 전환(S1F1 확인)", Until(() => r.G.Control == ControlState.OnlineRemote));
            Ck("S1F1", h.Q(1, 1)[0].Text == "MODEL"); var x = h.Q(1, 3, Item.L(U(4), U(999), U(1))); Ck("S1F3 값·없는 번호·시계", x[0].Int() == 5 && x[1].Type == Fmt.L && x[1].Count == 0 && x[2].Text.Length == 16, x[2].Text);
            Ck("S1F3 빈 목록 = 전체", h.Q(1, 3, Item.L()).Count == r.C.variables.Count); Ck("S1F11 이름", h.Q(1, 11, Item.L(U(1001)))[0][1].Text == "LotId");
            Ck("S2F33 없는 변수 거부(4)", h.Q(2, 33, Def(10, 1001, 555)).Int() == 4); Ck("S2F33 정의", h.Q(2, 33, Def(10, 1001, 1101)).Int() == 0); Ck("S2F33 중복 거부(3)", h.Q(2, 33, Def(10, 1001)).Int() == 3);
            Ck("S2F35 없는 이벤트(4)", h.Q(2, 35, Def(777, 10)).Int() == 4); Ck("S2F35 없는 보고(5)", h.Q(2, 35, Def(1000, 99)).Int() == 5); Ck("S2F35 연결", h.Q(2, 35, Def(1000, 10)).Int() == 0); Ck("S2F35 중복(3)", h.Q(2, 35, Def(1000, 10)).Int() == 3);
            Ck("켜지 않은 이벤트는 보내지 않음", !(bool)r.Api.Ok("event", new { ceid = 1000 })); Ck("S2F37 없는 이벤트(1)", h.Q(2, 37, Ev(true, 5555)).Int() == 1); Ck("S2F37 전체 켜기", h.Q(2, 37, Ev(true)).Int() == 0);
            r.Api.Ok("set", new { values = D(1101, "STRIP1") }); Ck("API 이벤트", (bool)r.Api.Ok("event", new { ceid = 1000, values = D(1001, "LOT1") })); var m = h.Wait(6, 11); Ck("S6F11 내용", m != null && m.Body[1].Int() == 1000 && m.Body[2][0][1][0].Text == "LOT1" && m.Body[2][0][1][1].Text == "STRIP1");
            for (int i = 0; i < 300; i++) r.Api.Ok("event", new { ceid = 1000, values = D(1001, "N" + i) }); bool order = true; for (int i = 0; i < 300; i++) { m = h.Wait(6, 11); order &= m != null && m.Body[2][0][1][0].Text == "N" + i; } Ck("연속 이벤트 300건 순서·값 유지", order);
            Ck("S6F15 보고 요청", h.Q(6, 15, U(1000))[2][0][1][0].Text == "N299"); Ck("S6F19", h.Q(6, 19, U(10))[1].Text == "STRIP1"); Ck("S1F23 이벤트 목록", h.Q(1, 23, Item.L(U(1000)))[0][2].Count == 2);
            r.Api.Ok("alarm", new { alid = 10101, on = true }); m = h.Wait(5, 1); Ck("S5F1 발생", m != null && m.Body[0].Int() == 129 && m.Body[1].Int() == 10101); m = h.Wait(6, 11); Ck("알람 연결 이벤트", m != null && m.Body[1].Int() == 9001);
            Ck("같은 알람 반복은 보고 안 함", !(bool)r.Api.Ok("alarm", new { alid = 10101, on = true })); Ck("S5F5 목록에 발생 표시", h.Q(5, 5, null)[0][0].Int() == 129);
            Ck("S5F3 번호 비움 = 전체 끄기", h.Q(5, 3, Item.L(Item.B(0), Item.Make(Fmt.U4, new object[0]))).Int() == 0 && h.Q(5, 7).Count == 0); r.Api.Ok("alarm", new { alid = 10101, on = false }); Ck("꺼진 알람은 보내지 않음", h.Wait(5, 1, 300) == null); Ck("S5F3 없는 번호(1)", h.Q(5, 3, Item.L(Item.B(128), U(7))).Int() == 1); h.Q(5, 3, Item.L(Item.B(128), U(10101)));
            Ck("S2F13 상수", h.Q(2, 13, Item.L(U(5001)))[0].Int() == 30); Ck("S2F15 범위 밖(3)", h.Q(2, 15, Item.L(Item.L(U(5001), Item.U2(9999)))).Int() == 3 && h.Q(2, 13, Item.L(U(5001)))[0].Int() == 30); Ck("S2F15 다른 형식도 변환", h.Q(2, 15, Item.L(Item.L(U(5001), Item.U1(45)))).Int() == 0 && h.Q(2, 13, Item.L(U(5001)))[0].Type == Fmt.U2); Ck("S2F29", h.Q(2, 29, Item.L())[0].Count == 6);
            IDictionary<string, object> got = null; r.Api.OnCommand = d => { got = d; return 0; }; x = h.Q(2, 41, Item.L(Item.A("START"), Item.L(Item.L(Item.A("LOTID"), Item.A("L7"))))); Ck("S2F41 → 장비 프로그램 → 수락", x[0].Int() == 0 && got != null && (string)((IDictionary<string, object>)((object[])got["params"])[0])["value"] == "L7");
            Ck("모르는 명령(1)", h.Q(2, 41, Item.L(Item.A("XX"), Item.L()))[0].Int() == 1); x = h.Q(2, 41, Item.L(Item.A("START"), Item.L(Item.L(Item.A("BAD"), Item.A(""))))); Ck("모르는 인자(3)", x[0].Int() == 3 && x[1].Count == 1);
            r.Api.OnCommand = d => -1; var w = Stopwatch.StartNew(); long hc = -1; var th = new Thread(() => { hc = h.Q(2, 41, Item.L(Item.A("STOP"), Item.L()))[0].Int(); }); th.Start(); Thread.Sleep(100); long t0 = w.ElapsedMilliseconds; h.Q(1, 1); Ck("명령 대기 중에도 다른 요청 처리", w.ElapsedMilliseconds - t0 < 300); th.Join(); Ck("답이 없으면 자동 거절", hc > 0 && hc != 4 && w.ElapsedMilliseconds < 3000, w.ElapsedMilliseconds + "ms"); r.Api.OnCommand = null;
            r.Api.Ok("local"); Ck("Local에서 원격 명령 거절(2)", h.Q(2, 41, Item.L(Item.A("STOP"), Item.L()))[0].Int() == 2); r.Api.Ok("remote");
            Ck("S2F31 시계 설정", h.Q(2, 31, Item.A("2030010203040500")).Int() == 0 && h.Q(2, 17).Text.StartsWith("20300102030405")); Ck("S2F31 잘못된 값(1)", h.Q(2, 31, Item.A("20301399")).Int() == 1);
            var body = new byte[70000]; new Random(1).NextBytes(body); Ck("S7F1/F3 레시피 저장", h.Q(7, 1, Item.L(Item.A("RCP-1"), U(70000))).Int() == 0 && h.Q(7, 3, Item.L(Item.A("RCP-1"), Item.B(body))).Int() == 0); Ck("S7F5 읽기 일치", h.Q(7, 5, Item.A("RCP-1"))[1].Raw.SequenceEqual(body)); Ck("S7F19", h.Q(7, 19)[0].Text == "RCP-1");
            foreach (var n in new[] { @"..\..\evil", "C:\\x", "CON", "a/b", "", ".." }) Ck("위험한 레시피 이름 거부 '" + n + "'", h.Q(7, 3, Item.L(Item.A(n), Item.B(1))).Int() == 4); Ck("폴더 밖에 파일 없음", Directory.GetFiles(r.Dir, "*evil*", SearchOption.AllDirectories).Length == 0);
            Ck("API 레시피 올리기", Convert.ToInt32(r.Api.Ok("recipeUpload", new { ppid = "RCP-1" })) == 0 && h.Wait(7, 3).Body[1].Raw.SequenceEqual(body)); Ck("S7F17 삭제는 보관함으로 이동", h.Q(7, 17, Item.L()).Int() == 0 && h.Q(7, 19).Count == 0 && Directory.GetFiles(r.C.recipeDir, "RCP-1.rcp", SearchOption.AllDirectories).Length == 1);
            r.Api.Ev.Take(r.Api.Ev.Count); Ck("S10F3 → 장비 화면", h.Q(10, 3, Item.L(Item.B(0), Item.A("HELLO"))).Int() == 0 && (string)((object[])r.Api.Wait("terminal")["text"])[0] == "HELLO"); Ck("API 터미널 → S10F1", Convert.ToInt32(r.Api.Ok("terminal", new { text = "HI" })) == 0 && h.Wait(10, 1).Body[1].Text == "HI"); var no = r.Api.Call("terminal", new { text = "가나" }); Ck("  한글은 ?로 바꿔 보내지 않고 오류로 알림", !(bool)no["ok"] && h.Wait(10, 1, 200) == null, no.ContainsKey("error") ? no["error"] : "");
            Ck("S2F23 추적 → S6F1", h.Q(2, 23, Item.L(U(1), Item.A("00000010"), U(4), U(2), Item.L(U(4), U(1101)))).Int() == 0 && (m = h.Wait(6, 1)) != null && m.Body[3].Count == 4 && (m = h.Wait(6, 1)) != null && m.Body[1].Int() == 4 && h.Wait(6, 1, 300) == null);
            Ck("모르는 메시지: S9F5/S9F3", h.Err(2, 99, null).Contains("S9F5") && h.Err(77, 1, null).Contains("S9F3")); Ck("형식이 틀린 본문: S9F7", h.Err(2, 33, Item.A("x")).Contains("S9F7") && h.Err(2, 41, null).Contains("S9F7"));
            Ck("S1F15 오프라인 → 다른 요청은 거래 취소", h.Q(1, 15).Int() == 0 && h.Err(1, 3, Item.L()) == "Aborted" && !(bool)r.Api.Ok("event", new { ceid = 1000 })); Ck("S1F17 다시 온라인", h.Q(1, 17).Int() == 0 && h.Q(1, 17).Int() == 2);
            r.Api.Ok("offline"); Ck("작업자 오프라인은 서버가 못 바꿈", h.Q(1, 17).Int() == 1); r.Api.Ok("online"); Ck("작업자 온라인", Until(() => r.G.Online));
            h.Answer = q => q.Stream == 14 ? Item.L(Item.L(Item.L(Item.A("S1"), Item.L(Item.L(Item.A("Rows"), U(2)), Item.L(Item.A("CellGrade"), Item.Make(Fmt.U1, new object[] { 1, 0 }))))), Item.L(Item.U1(0), Item.L())) : null; var md = (IDictionary<string, object>)r.Api.Ok("mapDownload", new { strip = "S1" }); Ck("API 스트립 맵 받기", Convert.ToInt32(((IDictionary<string, object>)md["attrs"])["Rows"]) == 2);
            Ck("맵 개수 오류 거부", !(bool)r.Api.Call("mapUpload", new { strip = "S", operation = "1", origin = 2, rows = 2, cols = 2, block = 1, map = "111" })["ok"]);
            h.Mute = true; var e1 = r.Api.Call("send", new { s = 1, f = 1 }); Ck("T3 시간 초과 → S9F9", !(bool)e1["ok"] && (string)e1["kind"] == "T3Timeout" && h.Wait(9, 9) != null); h.Mute = false;
            r.Api.Raw("쓰레기\n{\"id\":5}\n[1]\n{\"id\":6,\"cmd\":\"event\",\"ceid\":\"x\"}\n"); Ck("API 잘못된 입력 뒤에도 정상", r.Api.Ok("status") != null); Ck("API 없는 변수 거부", !(bool)r.Api.Call("set", new { values = D(4242, 1) })["ok"]);
            // 재시작 뒤 설정 유지
            string dir = r.Dir; h.Dispose(); r.Stop();
            using (var r2 = new Rig(null, "gem_config.json", dir)) using (var h2 = new Host(r2.G.Port)) { Until(() => r2.G.Online); r2.Api.Ok("event", new { ceid = 1000, values = D(1001, "AFTER") }); m = h2.Wait(6, 11); Until(() => { if (m != null && m.Body[1].Int() == 1000) return true; m = h2.Wait(6, 11, 500); return false; }); Ck("재시작 뒤에도 보고 설정·상수 유지", m != null && m.Body[2][0][1][0].Text == "AFTER" && h2.Q(2, 13, Item.L(U(5001)))[0].Int() == 45); }
        }
        using (var r = new Rig(c => { c.passthrough = new[] { "S2F21" }; c.onlineCheck = false; })) using (var h = new Host(r.G.Port)) { var th = new Thread(() => { var d = r.Api.Wait("message"); r.Api.Call("reply", new { token = d["token"], body = D("t", "B", "v", new[] { 7 }) }); }); th.Start(); Ck("고객사 전용 메시지를 장비 프로그램이 답함", h.Q(2, 21, Item.A("X")).Int() == 7); th.Join(); }
        // 접속 직후 쉬지 않고 설정을 보내는 서버
        int fail = 0; using (var r = new Rig(c => c.linktest = 0)) for (int i = 0; i < 40; i++) using (var h = new Host(r.G.Port)) { try { if (h.Q(2, 33, Item.L(U(1), Item.L())).Int() != 0) fail++; } catch (SecsRequestException e) { fail++; Console.WriteLine("  " + i + " " + e.Message); } } Ck("접속 직후 바로 온 설정도 처리(40회)", fail == 0, "실패 " + fail);
    }

    // ---------------- 4. 단선 ----------------
    static void SpoolTest()
    {
        foreach (bool on in new[] { true, false })
        {
            string dir = null; int sent = 0; var seen = new List<int>(); Action<Host> take = h => { Message m; while ((m = h.Wait(6, 11, 700)) != null) if (m.Body[1].Int() == 1000) seen.Add(int.Parse(m.Body[2][0][1][0].Text)); };
            using (var r = new Rig(c => { c.spoolEnabled = on; c.onlineCheck = false; c.linktest = 0; }))
            {
                dir = r.Dir; using (var h = new Host(r.G.Port)) { h.Q(2, 33, Def(10, 1001)); h.Q(2, 35, Def(1000, 10)); h.Q(2, 37, Ev(true)); for (int i = 0; i < 20; i++) r.Api.Ok("event", new { ceid = 1000, values = D(1001, (sent++).ToString()) }); take(h); }
                Until(() => !r.G.Communicating); for (int i = 0; i < 50; i++) r.Api.Ok("event", new { ceid = 1000, values = D(1001, (sent++).ToString()) }); Until(() => Convert.ToInt32(r.G.Status()["queued"]) == 0); Thread.Sleep(100); var st = r.G.Status();
                if (!on)
                {
                    Ck("저장 끔: 끊긴 동안의 보고 50건은 버리고 개수를 기록", Convert.ToInt64(st["dropped"]) == 50, st["dropped"]);
                    using (var h = new Host(r.G.Port)) { for (int i = 0; i < 5; i++) r.Api.Ok("event", new { ceid = 1000, values = D(1001, (sent++).ToString()) }); take(h); Ck("저장 끔: 재접속 뒤 새 보고는 바로 나감", seen.Count == 25 && seen.Last() == 74, seen.Count); Ck("저장분 없음(2)", h.Q(6, 23, Item.U1(0)).Int() == 2); }
                    continue;
                }
                Ck("저장 켬: 끊긴 동안 50건 저장", Convert.ToInt32(st["spooled"]) == 50, st["spooled"]); r.Stop();
                using (var fs = new FileStream(Path.Combine(dir, "data", "spool.dat"), FileMode.Append)) fs.Write(new byte[] { 9, 9, 9 }, 0, 3); // 정전으로 끝이 잘린 상황
                using (var r2 = new Rig(c => { c.spoolEnabled = true; c.onlineCheck = false; }, "gem_config.json", dir))
                {
                    Ck("재시작 + 파일 끝 손상에도 50건 유지", Convert.ToInt32(r2.G.Status()["spooled"]) == 50, r2.G.Status()["spooled"]);
                    using (var h = new Host(r2.G.Port)) { for (int i = 0; i < 5; i++) r2.Api.Ok("event", new { ceid = 1000, values = D(1001, (sent++).ToString()) }); Ck("서버가 요청하기 전에는 보내지 않음", h.Wait(6, 11, 400) == null); Ck("S6F23 재전송 요청", h.Q(6, 23, Item.U1(0)).Int() == 0); take(h); Ck("재전송: 빠짐·중복·뒤바뀜 없음", seen.SequenceEqual(Enumerable.Range(0, sent)), seen.Count + "/" + sent); Ck("재전송 뒤 비었음", Convert.ToInt32(r2.G.Status()["spooled"]) == 0); }
                    using (var h = new Host(r2.G.Port)) { h.Mute = true; r2.Api.Ok("event", new { ceid = 1000, values = D(1001, "9999") }); Ck("응답 없으면(T3) 저장", Until(() => Convert.ToInt32(r2.G.Status()["spooled"]) >= 1, 6000)); h.Mute = false; r2.Api.Ok("event", new { ceid = 1000, values = D(1001, "10000") }); seen.Clear(); Until(() => { take(h); return seen.Count > 0 && seen.Last() == 10000; }, 8000); Ck("  서버가 다시 답하면 요청하지 않아도 저장분부터 순서대로 보냄", seen.SequenceEqual(new[] { 9999, 9999, 10000 }) && Convert.ToInt32(r2.G.Status()["spooled"]) == 0, string.Join(",", seen)); h.Mute = true; r2.Api.Ok("event", new { ceid = 1000, values = D(1001, "9999") }); Until(() => Convert.ToInt32(r2.G.Status()["spooled"]) >= 1, 6000); h.Mute = false; Ck("S6F23 삭제 요청", h.Q(6, 23, Item.U1(1)).Int() == 0 && Convert.ToInt32(r2.G.Status()["spooled"]) == 0); Ck("S2F43 설정", h.Q(2, 43, Item.L(Item.L(Item.U1(6), Item.L(Item.U1(11))))).Items[0].Int() == 0 && h.Q(2, 43, Item.L(Item.L(Item.U1(1), Item.L())))[0].Int() == 1); }
                    r2.Stop(); string all = string.Join("\n", Directory.GetFiles(r2.C.logDir).SelectMany(f => File.ReadAllLines(f))); int gone = all.LastIndexOf("저장분 삭제"); Ck("저장분을 지운 뒤에 '지웠음'으로 답함", gone > 0 && gone < all.LastIndexOf("S6F24"));
                    using (var r3 = new Rig(c => { c.spoolEnabled = true; c.onlineCheck = false; }, "gem_config.json", dir))
                    {
                        using (var h = new Host(r3.G.Port)) Until(() => r3.G.Online); Until(() => !r3.G.Communicating); for (int i = 0; i < 300; i++) r3.Api.Ok("event", new { ceid = 1000, values = D(1001, (sent++).ToString()) }); r3.Stop(); string file = Path.Combine(dir, "data", "spool.dat"); byte[] kept = File.ReadAllBytes(file);
                        using (var r4 = new Rig(c => { c.spoolEnabled = true; c.onlineCheck = false; }, "gem_config.json", dir)) { int n = Convert.ToInt32(r4.G.Status()["spooled"]); seen.Clear(); using (var h = new Host(r4.G.Port)) { Until(() => r4.G.Online); h.Q(6, 23, Item.U1(0)); take(h); } Ck("끊긴 동안 300건을 넣자마자 끝내도 모두 저장했다가 순서대로 보냄", n == 300 && seen.SequenceEqual(Enumerable.Range(sent - 300, 300)), n + ", " + seen.Count); }
                        int at = 0; for (int i = 0; i < 100; i++) at += 6 + BitConverter.ToInt32(kept, at); kept[at + 6] = 0xFF; Directory.CreateDirectory(Path.GetDirectoryName(file)); File.WriteAllBytes(file, kept); // 100번째 기록만 깨진 파일
                        using (var r5 = new Rig(c => { c.spoolEnabled = true; c.onlineCheck = false; }, "gem_config.json", dir)) { seen.Clear(); using (var h = new Host(r5.G.Port)) { Until(() => r5.G.Online); h.Q(6, 23, Item.U1(0)); take(h); } var s5 = r5.G.Status(); Ck("  가운데 기록 하나가 깨져 있어도 나머지는 모두 보냄", seen.SequenceEqual(Enumerable.Range(sent - 300, 300).Where(i => i != sent - 200)) && Convert.ToInt32(s5["spooled"]) == 0 && Convert.ToInt64(s5["dropped"]) == 1, seen.Count + "건, 버림 " + s5["dropped"]); }
                    }
                }
            }
        }
    }

    // ---------------- 5. 연속 운전(가속) ----------------
    static void Soak(int sec)
    {
        using (var r = new Rig(c => { c.spoolEnabled = true; c.onlineCheck = false; c.linktest = 1; }))
        {
            int sent = 0; var seen = new List<int>(); var rnd = new Random(5); var w = Stopwatch.StartNew(); bool stop = false, slow = sec > 120; /* 장시간 시험은 실제 장비와 비슷한 속도로 */ int drops = 0, polls = 0; long maps = 0, mem0 = 0; int th0 = 0, hd0 = 0; var p = r.P; string err = null;
            using (var h = new Host(r.G.Port)) { h.Q(2, 33, Def(10, 1001)); h.Q(2, 35, Def(1000, 10)); h.Q(2, 37, Ev(true, 1000)); }
            var prod = new Thread(() => { try { while (!stop) { r.Api.Ok("event", new { ceid = 1000, values = D(1001, (sent).ToString()) }); sent++; if (slow) Thread.Sleep(200); else if (sent % 20 == 0) Thread.Sleep(15); if (sent % 200 == 0) while (!stop && Convert.ToInt32(r.G.Status()["queued"]) > 1000) Thread.Sleep(20); /* 저장이 느린 PC에서 끝없이 쌓이지 않게 */ } } catch (Exception e) { err = e.ToString(); } }); prod.Start();
            string big = new string('1', 5200);
            Action<Host> drain = h => { Message m; while (h.Got.TryDequeue(out m)) if (m.Stream == 6 && m.Function == 11) seen.Add(int.Parse(m.Body[2][0][1][0].Text)); };
            while (w.Elapsed.TotalSeconds < sec && err == null)
            {
                using (var h = new Host(r.G.Port))
                {
                    h.Answer = q => q.Stream == 14 ? Item.L(Item.L(), Item.L(Item.U1(0), Item.L())) : null; h.H.Request(6, 23, Item.U1(0)); var life = Stopwatch.StartNew(); int span = slow ? rnd.Next(5000, 120000) : rnd.Next(200, 1500);
                    while (life.ElapsedMilliseconds < span) { h.Q(1, 3, Item.L(U(4), U(1101))); polls++; if (rnd.Next(12) == 0) { if ((bool)r.Api.Call("mapUpload", new { strip = "S", operation = "1", origin = 2, rows = 40, cols = 130, block = 2, map = big })["ok"]) maps++; } if (r.G.Status()["spooled"].ToString() != "0" && rnd.Next(5) == 0) h.H.Request(6, 23, Item.U1(0)); drain(h); Thread.Sleep(slow ? 200 : 5); }
                    if (rnd.Next(2) == 0) { h.Mute = true; Thread.Sleep(20); } h.H.Dispose(); drain(h);
                }
                drops++; if (mem0 == 0 && w.Elapsed.TotalSeconds > sec * 0.3) { p.Refresh(); mem0 = p.PrivateMemorySize64; th0 = p.Threads.Count; hd0 = p.HandleCount; }
            }
            stop = true; prod.Join(); using (var h = new Host(r.G.Port)) { int calm = 0; Until(() => { var st = r.G.Status(); calm = Convert.ToInt32(st["queued"]) == 0 && Convert.ToInt32(st["spooled"]) == 0 ? calm + 1 : 0; if (calm > 2) return true; h.Q(6, 23, Item.U1(0)); Thread.Sleep(100); drain(h); return false; }, 60000); Thread.Sleep(300); drain(h); }
            p.Refresh(); long mem1 = p.PrivateMemorySize64; var lost = Enumerable.Range(0, sent).Except(seen).ToList(); var dup = seen.Count - seen.Distinct().Count(); var firsts = seen.Distinct().ToList(); bool ordered = firsts.SequenceEqual(firsts.OrderBy(z => z));
            Ck("API 오류 없음", err == null, err); Ck("이벤트 유실 없음", lost.Count == 0, "보냄 " + sent + ", 유실 " + lost.Count + (lost.Count > 0 ? " 예: " + string.Join(",", lost.Take(5)) : "")); Ck("순서 유지", ordered); Console.WriteLine("INFO 강제 단선 " + drops + "회, 상태 조회 " + polls + "회, 맵 " + maps + "장, 단선 순간 중복 전송 " + dup + "건"); Ck("중복은 단선 횟수 이하", dup <= drops + 1, dup);
            Ck("메모리 증가 없음", mem1 < mem0 + 8000000, (mem0 / 1024) + "KB → " + (mem1 / 1024) + "KB"); Ck("스레드·핸들 증가 없음", p.Threads.Count <= th0 + 10 && p.HandleCount < hd0 + 150, "스레드 " + th0 + "→" + p.Threads.Count + ", 핸들 " + hd0 + "→" + p.HandleCount);
        }
    }

    // ---------------- 6. 실제 로그 재생 ----------------
    static void Replay(string path, string config)
    {
        var log = LoadLog(path); var reply = new Dictionary<string, Rec>(); int n = 0; var res = new SortedDictionary<string, int[]>(); var diffs = new List<string>();
        Action<string, bool, string> cmp = (k, b, d) => { int[] c; if (!res.TryGetValue(k, out c)) res[k] = c = new int[2]; c[b ? 0 : 1]++; if (!b && diffs.Count < 12) { diffs.Add(k + " " + d); Console.WriteLine("  진행중 차이: " + k + " " + (d.Length > 300 ? d.Substring(0, 300) : d)); } };
        // 요청과 응답 짝짓기: 같은 번호로 뒤에 오는 첫 응답
        var pair = new Dictionary<int, Rec>(); for (int i = 0; i < log.Count; i++) if (log[i].F % 2 == 1 && log[i].S != 9) for (int j = i + 1; j < log.Count && j < i + 60; j++) if (log[j].Sys == log[i].Sys && log[j].Send != log[i].Send && log[j].S == log[i].S && log[j].F == log[i].F + 1) { pair[i] = log[j]; break; }
        using (var r = new Rig(c => { c.linktest = 0; c.t3 = 10; }, config))
        {
            r.Api.OnCommand = d => 0; Host h = null; var defs = new Dictionary<long, long[]>(); Item next = null; Func<Host> open = () => { var x = new Host(r.G.Port); x.Answer = q => q.Stream == 14 ? next : null; return x; }; h = open(); var alarm = new HashSet<long>(); int dupAlarm = 0, reconn = 0; string lastHello = null;
            // 로그가 시작될 때 이미 서버가 설정해 둔 상태를 만든다(로그 안의 설정과 같은 내용)
            foreach (var x in log.SkipWhile(q => q.F != 13).Where(q => q.Send && q.S == 2 && (q.F == 33 || q.F == 35 || q.F == 37)).Take(6)) h.Q(x.S, x.F, x.Body); Action<Item> learn = b => { if (b[1].Count == 0) defs.Clear(); foreach (var q in b[1].Items) defs[q[0].Int()] = q[1].Items.Select(z => z.Int()).ToArray(); }; learn(log.First(q => q.S == 2 && q.F == 33 && q.Body[1].Count > 0).Body);
            for (int i = 0; i < log.Count; i++)
            {
                var x = log[i]; Rec a; pair.TryGetValue(i, out a); if (x.F % 2 == 0 || x.S == 9) continue; n++; string k = "S" + x.S + "F" + x.F;
                if (x.S == 1 && x.F == 13) { if (x.Time != lastHello) { h.Dispose(); h = open(); reconn++; lastHello = x.Time; var c = h.Q(1, 13, Item.L()); cmp("S1F13 → S1F14 응답", Same(c, Item.L(Item.B(0), Item.L(Item.A(r.C.model), Item.A(r.C.softwareRevision)))), ""); } continue; }
                if (x.Send)
                {
                    if (x.S == 1 && x.F == 3 && a != null) for (int j = 0; j < x.Body.Count; j++) { long id = x.Body[j].Int(); if (r.C.variables.Any(v => v.id == id && v.builtin == "")) r.G.SetValue(id, a.Body[j]); }
                    if (x.S == 2 && x.F == 33) learn(x.Body); Item y; try { y = h.Q(x.S, x.F, x.Body); } catch (SecsRequestException e) { cmp(k + " 응답", false, x.Time + " " + e.Message); continue; }
                    if (x.S == 5) { cmp("S5F3 알람 켜기 → 정상 수락(기존 장비는 거부)", y.Int() == 0, ""); continue; }
                    if (a == null) { cmp(k + " 응답(로그에는 응답 없음)", y != null, ""); continue; }
                    if (x.S == 7 && x.F == 19) { cmp("S7F19 형식", y.Type == Fmt.L && y.Items.All(z => z.Type == Fmt.A), ""); continue; }
                    if (x.S == 1) { bool same = y.Count == a.Body.Count; for (int j = 0; same && j < y.Count; j++) same = x.Body[j].Int() == 1 ? y[j].Type == a.Body[j].Type && y[j].Text.Length == a.Body[j].Text.Length : Same(y[j], a.Body[j]); cmp("S1F3 → S1F4 내용 일치", same, x.Time + " " + y + " / " + a.Body); continue; }
                    cmp(k + " → 응답 바이트 일치", Same(y, a.Body), x.Time + " " + y + " / " + a.Body); continue;
                }
                // 장비가 보낸 것: 장비 프로그램처럼 API로 일으키고, 서버가 받은 내용을 로그와 비교
                if (a != null) next = a.Body; Message m;
                if (x.S == 6) { var vals = new Dictionary<string, object>(); foreach (var rp in x.Body[2].Items) { var ids = defs[rp[0].Int()]; for (int j = 0; j < ids.Length; j++) vals[ids[j].ToString()] = rp[1][j].ToJson(); } r.Api.Ok("event", new { ceid = x.Body[1].Int(), values = vals }); m = h.Wait(6, 11); if (x.Body[2].Count == 0 && i > 0 && log[i - 1].Send && log[i - 1].S == 2 && log[i - 1].F == 35 && m != null && Same(m.Body[1], x.Body[1])) { Console.WriteLine("INFO " + x.Time + " 서버가 보고 설정을 바꾸는 도중(S2F35 응답 전)에 난 이벤트 1건은 순서가 달라 내용 비교에서 제외"); continue; } cmp("S6F11 이벤트 바이트 일치(일련번호 제외)", m != null && Same(m.Body[1], x.Body[1]) && Same(m.Body[2], x.Body[2]), x.Time + " " + (m == null ? "없음" : m.Body.ToString()) + " / " + x.Body); }
                else if (x.S == 5) { long id = x.Body[1].Int(); bool on = (x.Body[0].Int() & 128) != 0; if (on == alarm.Contains(id)) { dupAlarm++; continue; } if (on) alarm.Add(id); else alarm.Remove(id); r.Api.Ok("alarm", new { alid = id, on }); m = h.Wait(5, 1); cmp("S5F1 알람 바이트 일치", m != null && Same(m.Body, x.Body), x.Time); }
                else if (x.S == 14 && x.F == 1) { string id = x.Body[2][0].Text; var q = (IDictionary<string, object>)r.Api.Ok(x.Body[1].Text == "StripMap" ? "mapDownload" : "lotInfo", new { strip = id }); m = h.Wait(14, 1); cmp("S14F1 " + x.Body[1].Text + " 요청 바이트 일치", m != null && Same(m.Body, x.Body), x.Time); cmp("S14F2 해석", (string)q["id"] == id && Convert.ToInt32(q["ack"]) == 0, x.Time); }
                else if (x.S == 14) { Func<string, Item> at = z => x.Body[3].Items.First(q => q[0].Text == z)[1]; r.Api.Ok("mapUpload", new { strip = x.Body[2][0].Text, operation = at("Operation_Code").Text, origin = at("OriginLocation").Int(), rows = at("Rows").Int(), cols = at("Columns").Int(), block = at("BlockSize").Int(), map = string.Concat(at("MapData").Items.Select(q => q[3].Text)) }); m = h.Wait(14, 3); cmp("S14F3 맵 올리기 바이트 일치", m != null && Same(m.Body, x.Body), x.Time); }
                else cmp(k + " 미처리", false, x.Time);
            }
            h.Dispose(); Console.WriteLine("INFO 요청 " + n + "건 재생, 재접속 " + reconn + "회, 상태 변화 없는 알람 " + dupAlarm + "건 제외");
        }
        foreach (var kv in res) Ck(kv.Key, kv.Value[1] == 0, kv.Value[0] + "/" + (kv.Value[0] + kv.Value[1])); foreach (var d in diffs) Console.WriteLine("   차이: " + (d.Length > 400 ? d.Substring(0, 400) : d));
    }
}
