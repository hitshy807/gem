// 나머지 기본 기능(한계값 감시, 항목형 레시피 등)과 직렬 통신(SECS-I) 시험
using System;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Net;
using System.Net.Sockets;
using System.Threading;
using GemDriver;

static partial class T
{
    static int FreePort() { var l = new TcpListener(IPAddress.Loopback, 0); l.Start(); int p = ((IPEndPoint)l.LocalEndpoint).Port; l.Stop(); return p; }
    static Item Link(long ce, params long[] rpt) { return Item.L(U(1), Item.L(Item.L(U(ce), Item.L(rpt.Select(U))))); }
    static Item Lim(long vid, params Item[] l) { return Item.L(U(1), Item.L(Item.L(U(vid), Item.L(l)))); }
    static Item L1(int id, Item up, Item lo) { return Item.L(Item.B((byte)id), Item.L(up, lo)); }
    static Item F(double d) { return Item.Make(Fmt.F4, d); }
    static Message WaitEv(Host h, long ce, int ms = 3000) { var w = Stopwatch.StartNew(); Message m; while (w.ElapsedMilliseconds < ms && (m = h.Wait(6, 11, Math.Max(1, ms - (int)w.ElapsedMilliseconds))) != null) if (m.Body[1].Int() == ce) return m; return null; }

    // ---------------- 7. 나머지 기본 기능 ----------------
    static void More()
    {
        const string cf = "gem_config_gem300.json"; string dir;
        using (var r = new Rig(null, cf)) using (var h = new Host(r.G.Port))
        {
            Until(() => r.G.Online); Func<long> say = () => h.Q(10, 3, Item.L(Item.B(0), Item.A("HI"))).Int(); bool stop = false; var th = new Thread(() => { while (!stop) say(); }); th.Start(); int first = 0;
            for (int i = 0; i < 200; i++) using (var t = new TcpClient("127.0.0.1", r.W.Port)) if ((new StreamReader(t.GetStream()).ReadLine() ?? "").Contains("\"evt\":\"hello\"")) first++;
            stop = true; th.Join(); Ck("접속하면 첫 줄은 항상 hello(알림이 쏟아지는 중에 200번 접속)", first == 200, first.ToString());
            if (!Dll) { r.Api.Dispose(); Ck("접속한 장비 프로그램이 없으면 S10F3에 2(표시할 곳 없음)", Until(() => say() == 2)); using (var a = new Api(r.W.Port)) Ck("  다시 붙으면 0", Until(() => say() == 0)); } // DLL은 콜백을 주었는지로 정하므로 dll_test가 본다
        }
        // 양쪽이 동시에 S1F13을 보내고, 서버가 장비 것에는 답하지 않는 경우
        using (var r = new Rig(c => c.t3 = 3))
        {
            var s = Sel(r); var b = RdUntil(s, z => z[5] == 0); Ck("양쪽이 동시에 S1F13: 서버 것을 받으면", b != null && b[2] == 0x81 && b[3] == 13); var t = Stopwatch.StartNew(); s.Send(Fr(0, 50, 0x81, 13, new byte[] { 1, 0 }, 1)); b = RdUntil(s, z => z[5] == 0); bool a14 = b != null && b[2] == 1 && b[3] == 14; b = RdUntil(s, z => z[5] == 0); Ck("  답을 기다리지 않고 바로 온라인 전환", a14 && b != null && b.Length >= 10 && b[2] == 0x81 && b[3] == 1 && t.ElapsedMilliseconds < 1500, t.ElapsedMilliseconds + "ms");
            s.Send(Fr(0, (uint)(b[6] << 24 | b[7] << 16 | b[8] << 8 | b[9]), 1, 2, new byte[] { 1, 0 }, 1)); Ck("  온라인", Until(() => r.G.Online)); b = Rd(s, 3500); Ck("  시간 초과(S9F9)를 보내지 않음", b != null && b.Length == 0); s.Close();
        }
        // 실행 파일의 명령
        using (var r = new Rig(c => { c.port = FreePort(); c.variables.Add(new VarDef { id = 1001, name = "LotName", type = "W" }); }, cf)) using (var h = new Host(r.G.Port))
        {
            string cfg = Path.Combine(r.Dir, "gem_config.json"), o; Until(() => r.G.Online); int code = Run(out o, cfg); Ck("같은 설정으로 두 번 실행하면 알려 주고 끝남", code == 3 && o.Contains("이미 실행 중"), code + " " + o); code = Run(out o, "--check", cfg); Ck("--check: 설정 확인", code == 0 && o.Contains(cfg), code + " " + o.Replace(r.Dir, "폴더")); if (!Dll) { code = Run(out o, cfg, "--check"); Ck("  순서를 바꿔 적으면 시작하지 않고 알려 줌", code == 2 && o.Contains("--check"), code + " " + o); } code = Run(out o, "--list", cfg); Ck("--list: 번호표", code == 0 && o.Contains("CarrierID") && o.Contains("MaterialReceived"), code.ToString()); code = Run(out o, "--nope"); Ck("모르는 옵션은 알려 줌", code == 2 && o.Contains("--nope"), code + " " + o);
            h.Answer = m => m.Stream == 2 && m.Function == 25 ? m.Body : null; var a = r.Api.Call("send", new { sml = "S2F25 W <B 0x01 0x02>." }); object body; Ck("SML로 써서 보내고 SML로 답 받기", (bool)a["ok"] && Json.Text(a["result"]).Contains("S2F26") && Json.Text(a["result"]).Contains("0x01 0x02"), Json.Text(a)); a = r.Api.Call("send", new { sml = "S2F25 W <B 0x01" }); Ck("  틀린 SML은 보내지 않고 알려 줌", !(bool)a["ok"] && a["error"].ToString().Contains("SML") && !a.TryGetValue("result", out body), Json.Text(a));
            h.Q(2, 33, Def(70, 1001)); h.Q(2, 35, Link(9001, 70)); h.Q(2, 37, Ev(true, 9001)); r.Api.Ok("event", new { ceid = 9001, values = D(1001, D("t", "W", "v", "온도 이상")) }); var e = WaitEv(h, 9001); Ck("한글(W 형식)을 이벤트에 실어 보냄", e != null && e.Body[2][0][1][0].Type == Fmt.W && e.Body[2][0][1][0].Text == "온도 이상", e == null ? "없음" : e.Body.ToString());
            var p = r.P; code = Run(out o, "--stop", cfg); Ck("--stop: 돌고 있는 드라이버를 정상 종료", code == 0 && p.WaitForExit(60000) && p.ExitCode == 0, code + " " + o); code = Run(out o, "--stop", cfg); Ck("  돌고 있지 않으면 알려 줌", code == 4, code + " " + o); r.P = null;
        }
        // 명령 하나만 보내고 끝내는 프로그램(받은 글을 읽지 않고 닫으면 Windows가 보낸 것까지 버리므로 끝까지 읽고 닫는다)
        using (var r = new Rig(null, cf)) using (var h = new Host(r.G.Port))
        {
            Until(() => r.G.Online); int got = 0; for (int i = 0; i < 100; i++) { using (var a = new TcpClient("127.0.0.1", r.W.Port)) { var b = System.Text.Encoding.UTF8.GetBytes("{\"cmd\":\"terminal\",\"text\":\"ONE\"}\n"); a.GetStream().Write(b, 0, b.Length); var st = a.GetStream(); a.ReceiveTimeout = 2000; a.Client.Shutdown(SocketShutdown.Send); try { while (st.ReadByte() >= 0) { } } catch (IOException) { } } if (h.Wait(10, 1, 300) != null) got++; } Ck("한 줄 보내고 보내기를 끝내도 처리(100번)", got == 100, got.ToString());
        }
        // 서버가 답하지 않는데 답을 기다리는 명령을 쏟아부음. DLL로 돌릴 때는 시험용 껍데기(GemDllHost.exe)가 스레드를 1,100개 만드는데, PC가 바쁘면 몇 초가 걸려 넉넉히 기다린다
        using (var r = new Rig(c => { c.t3 = Dll ? 12 : 4; }, cf)) using (var h = new Host(r.G.Port))
        {
            Until(() => r.G.Online); r.P.Refresh(); int t0 = r.P.Threads.Count; h.Mute = true; using (var a = new TcpClient("127.0.0.1", r.W.Port)) { var sb = new System.Text.StringBuilder(); for (int i = 0; i < 3000; i++) sb.Append("{\"id\":" + i + ",\"cmd\":\"terminal\",\"text\":\"T\"}\n"); var b = System.Text.Encoding.UTF8.GetBytes(sb.ToString()); a.GetStream().Write(b, 0, b.Length); int refused = 0; var rd = new StreamReader(a.GetStream()); a.ReceiveTimeout = Dll ? 12000 : 3000; string l; while (refused < 1984 && (l = rd.ReadLine()) != null) if (l.Contains("너무 많습니다")) refused++; r.P.Refresh(); int t1 = r.P.Threads.Count; if (!Dll) Ck("답을 기다리는 명령 3천 개: 스레드는 정해진 수까지만", t1 - t0 <= 20, t0 + "→" + t1); Ck((Dll ? "답을 기다리는 명령 3천 개: " : "  ") + "넘치는 것은 바로 거절", refused >= 1984 && refused <= 2000, refused.ToString()); }
            var w = Stopwatch.StartNew(); r.Api.Ok("status"); h.Mute = false; Ck("  그동안 다른 명령과 서버 요청은 바로 처리", h.Q(1, 1).Count == 2 && w.ElapsedMilliseconds < 500, w.ElapsedMilliseconds + "ms"); Ck("  끊고 나간 프로그램의 남은 명령은 버림", Until(() => { try { return Convert.ToInt64(r.Api.Ok("terminal", new { text = "X" })) == 0; } catch (Exception) { return false; } }, Dll ? 20000 : 9000), w.ElapsedMilliseconds + "ms");
        }
        // 드라이버가 값을 채우는 변수
        using (var r = new Rig(c => { c.spoolEnabled = true; c.spoolMax = 3; }, cf))
        {
            var h = new Host(r.G.Port); Until(() => r.G.Online); h.Q(2, 33, Def(24, 24)); h.Q(2, 35, Link(9001, 24)); h.Q(2, 37, Ev(true, 9001)); r.Api.Ok("alarm", new { alid = 10101, on = true }); var m = WaitEv(h, 9001); Ck("알람 이벤트에 알람 번호가 실림", m != null && m.Body[2][0][1][0].Int() == 10101);
            var v = h.Q(1, 3, Item.L(U(2), U(3), U(5), U(8), U(20), U(21), U(22), U(23))); Ck("상태 변수: 켠 이벤트·켠 알람·난 알람·직전 제어 상태", v[0].Count == 1 && v[0][0].Int() == 9001 && v[1][0].Int() == 10101 && v[2][0].Int() == 10101 && v[3].Int() == 2, v.ToString()); Ck("  저장한 적이 없으면 0과 빈 값", v[4].Int() == 0 && v[5].Int() == 0 && v[6].Count == 0 && v[7].Count == 0);
            h.Dispose(); Until(() => !(bool)r.G.Status()["communicating"]); for (int i = 0; i < 5; i++) r.Api.Call("event", new { ceid = 9001 }); Until(() => Convert.ToInt32(r.G.Status()["spooled"]) == 3); Thread.Sleep(200); h = new Host(r.G.Port); Until(() => r.G.Online); v = h.Q(1, 3, Item.L(U(20), U(21), U(22), U(23))); Ck("저장 3건 한도에 5건: 저장된 수 3, 저장하려 한 수 5, 시작·가득 찬 시각", v[0].Int() == 3 && v[1].Int() == 5 && v[2].Count == 16 && v[3].Count == 16 && string.CompareOrdinal(v[2].Text, v[3].Text) <= 0, v.ToString()); h.Dispose();
        }
        {
            string[] vb = { "clock", "controlState", "previousControlState", "model", "softwareRevision", "eventsEnabled", "alarmsEnabled", "alarmsSet", "alarmId", "spoolCount", "spoolTotal", "spoolStart", "spoolFull", "recipeName", "recipeChange", "changedConstant", "limitVariable", "eventLimit", "transitionType" }, eb = { "offline", "local", "remote", "recipeChanged", "constantChanged" }; foreach (string n in new[] { "gem_config.json", cf }) { var c = ReadConfig(Path.Combine(ConfigDir, n)); Ck("기본 설정에 드라이버가 채우는 변수와 이벤트가 모두 있음(" + n + ")", vb.All(b => c.variables.Any(v => v.builtin == b)) && eb.All(b => c.events.Any(e => e.builtin == b))); }
            string tmp = Path.Combine(Path.GetTempPath(), "gemcfg_" + Guid.NewGuid().ToString("N") + ".json"), err; File.WriteAllText(tmp, "{\"variables\":[{\"id\":1,\"builtin\":\"clok\"}],\"events\":[{\"id\":1,\"builtin\":\"remot\"}]}"); int code = Run(out err, "--check", tmp); File.Delete(tmp); Ck("설정에 모르는 builtin이 있으면 알려 줌", code == 2 && err.Contains("clok") && err.Contains("remot"), err.Replace("\n", " ").Replace(tmp, "설정파일"));
        }
        using (var r = new Rig(null, cf)) using (var h = new Host(r.G.Port))
        {
            dir = r.Dir; Until(() => r.G.Online); Message m; Item x; var b300 = Enumerable.Range(0, 300).Select(i => (byte)i).ToArray();
            Ck("S2F25 보낸 그대로 되돌려 줌", h.Q(2, 25, Item.B(b300)).Raw.SequenceEqual(b300)); Ck("S2F39·S3F15·S16F1 긴 메시지 허가", h.Q(2, 39, Item.L(U(1), U(1000))).Int() == 0 && h.Q(3, 15, Item.L(U(1), U(1000))).Int() == 0 && h.Q(16, 1, Item.L(U(1), U(1000))).Int() == 0);
            // 한계값 감시
            x = h.Q(2, 47, Item.L()); Ck("S2F47 감시할 수 있는 변수와 범위", x.Count == 1 && x[0][0].Int() == 100 && x[0][1][0].Text == "degC" && x[0][1][1].Text == "0" && x[0][1][2].Text == "100" && x[0][1][3].Count == 0); Ck("S2F47 감시할 수 없는 변수는 빈 목록", h.Q(2, 47, Item.L(U(4)))[0][1].Count == 0);
            h.Q(2, 33, Def(20, 33, 34, 35, 100)); h.Q(2, 35, Link(13, 20)); h.Q(2, 37, Ev(true)); Ck("S2F45 한계 정하기(80/70)", h.Q(2, 45, Lim(100, L1(1, F(80), F(70))))[0].Int() == 0); x = h.Q(2, 47, Item.L(U(100)))[0][1][3]; Ck("S2F47에 정한 값이 보임", x.Count == 1 && x[0][0].Int() == 1 && x[0][1].Text == "80" && x[0][2].Text == "70");
            Action<double> set = v => r.Api.Ok("set", new { values = D(100, v) }); Func<int, string> lim = ms => { m = WaitEv(h, 13, ms); return m == null ? "" : string.Join(",", m.Body[2][0][1].Items.Select(q => q.Text)); };
            set(75); Ck("중간(70~80)으로 가면 보고 없음", lim(300) == ""); set(85); string s1 = lim(3000); Ck("위 한계를 넘으면 보고(0 = 올라감)", s1 == "100,1,0,85", s1); set(75); set(82); set(71); Ck("중간을 오가도 보고 없음", lim(300) == ""); set(70); s1 = lim(3000); Ck("아래 한계에 닿으면 보고(1 = 내려감)", s1 == "100,1,1,70", s1);
            r.Api.Ok("event", new { ceid = 1, values = D(100, 90.5) }); s1 = lim(3000); Ck("이벤트에 실은 값도 감시", s1 == "100,1,0,90.5", s1); set(50); lim(3000);
            h.Q(2, 45, Item.L(U(1), Item.L())); set(75); h.Q(2, 45, Lim(100, L1(1, F(80), F(70)))); Ck("한계 사이에서 시작하면 정하는 순간은 보고 없음", lim(300) == ""); set(85); s1 = lim(3000); Ck("  거기서 처음 위로 넘으면 보고", s1 == "100,1,0,85", s1); h.Q(2, 45, Item.L(U(1), Item.L())); set(90); h.Q(2, 45, Lim(100, L1(1, F(80), F(70)))); Ck("이미 위에 있을 때 정해도 보고 없음", lim(300) == ""); set(50); s1 = lim(3000); Ck("  거기서 아래로 내려가면 보고", s1 == "100,1,1,50", s1);
            Ck("한계 두 개를 따로 감시", h.Q(2, 45, Lim(100, L1(2, F(95), F(90))))[0].Int() == 0); set(96); var two = new[] { lim(3000), lim(3000) }; Ck("두 한계를 한 번에 넘으면 보고 2건", two.SequenceEqual(new[] { "100,1,0,96", "100,2,0,96" }), string.Join(" / ", two)); set(50); lim(3000); lim(3000);
            Func<Item, string> why = q => { var y = h.Q(2, 45, q); return y[0].Int() + ":" + string.Join(" ", y[1].Items.Select(z => z[1].Int() + (z[2].Count > 0 ? "/" + z[2][1].Int() : ""))); };
            Ck("S2F45 거절: 없는 변수", why(Lim(999, L1(1, F(1), F(0)))) == "1:1"); Ck("S2F45 거절: 감시할 수 없는 변수", why(Lim(4, L1(1, F(1), F(0)))) == "1:2"); Ck("S2F45 거절: 같은 변수 두 번", why(Item.L(U(1), Item.L(Item.L(U(100), Item.L()), Item.L(U(100), Item.L())))) == "1:3");
            Ck("S2F45 거절: 한계 번호", why(Lim(100, L1(8, F(1), F(0)))) == "1:4/1"); Ck("S2F45 거절: 최댓값 초과", why(Lim(100, L1(1, F(101), F(0)))) == "1:4/2"); Ck("S2F45 거절: 최솟값 미만", why(Lim(100, L1(1, F(50), F(-1)))) == "1:4/3"); Ck("S2F45 거절: 위아래 뒤바뀜", why(Lim(100, L1(1, F(50), F(60)))) == "1:4/4"); Ck("S2F45 거절: 형식", why(Lim(100, L1(1, Item.Bool(true), F(0)))) == "1:4/5"); Ck("S2F45 거절: 숫자가 아닌 글자", why(Lim(100, L1(1, Item.A("abc"), F(0)))) == "1:4/6"); Ck("S2F45 거절: 한계 번호 중복", why(Lim(100, L1(1, F(5), F(1)), L1(1, F(5), F(1)))) == "1:4/7");
            Ck("거절된 요청은 아무것도 바꾸지 않음", h.Q(2, 47, Item.L(U(100)))[0][1][3].Count == 2); Ck("한계 하나만 지우기", h.Q(2, 45, Lim(100, Item.L(Item.B(2), Item.L())))[0].Int() == 0 && h.Q(2, 47, Item.L(U(100)))[0][1][3].Count == 1);
            // 항목형 레시피
            var pp = Item.L(Item.A("FMT-1"), Item.A("MODEL"), Item.A("1.0"), Item.L(Item.L(Item.Make(Fmt.U2, 10), Item.L(U(5), F(1.5))), Item.L(Item.A("SPEED"), Item.L(Item.A("FAST"))))); object[] ans = { "code", 0 }; IDictionary<string, object> asked = null; r.Api.OnAsk = d => { asked = d; return ans; };
            Ck("S7F23 항목형 레시피 받기", h.Q(7, 23, pp).Int() == 0); m = h.Wait(7, 27); Ck("장비 프로그램이 확인 → S7F27 이상 없음", m != null && m.Body[0].Text == "FMT-1" && m.Body[1].Count == 0 && asked != null && (string)asked["evt"] == "recipeVerify" && ((object[])asked["commands"]).Length == 2); Ck("S7F25 읽기 일치", Same(h.Q(7, 25, Item.A("FMT-1")), pp)); Ck("S7F25 없는 레시피는 빈 목록", h.Q(7, 25, Item.A("NONE")).Count == 0); Ck("S7F19 목록에 포함", h.Q(7, 19).Items.Any(q => q.Text == "FMT-1"));
            ans = new object[] { "code", 1, "errors", new[] { D("code", 4, "seq", 2, "text", "SPEED OUT OF RANGE") } }; h.Q(7, 23, pp); m = h.Wait(7, 27); Ck("장비 프로그램이 찾은 오류를 서버에 알림", m != null && m.Body[1].Count == 1 && m.Body[1][0][0].Int() == 4 && m.Body[1][0][1].Int() == 2 && m.Body[1][0][2].Text == "SPEED OUT OF RANGE");
            ans = null; h.Q(7, 23, pp); m = h.Wait(7, 27); Ck("장비 프로그램이 답이 없으면 확인 실패로 알림", m != null && m.Body[1].Count == 1 && m.Body[1][0][0].Int() == 5); ans = new object[] { "code", 0 };
            h.Q(7, 23, Item.L(Item.A("FMT-2"), Item.A("OTHER"), Item.A("9.9"), Item.L())); m = h.Wait(7, 27); Ck("모델·버전이 다르면 확인 실패로 알림", m != null && m.Body[1].Items.Select(q => q[0].Int()).SequenceEqual(new long[] { 1, 2 })); Ck("S7F23 위험한 이름 거부", h.Q(7, 23, Item.L(Item.A(@"..\x"), Item.A("MODEL"), Item.A("1.0"), Item.L())).Int() == 4); Ck("S7F23 형식 오류는 S9F7", h.Err(7, 23, Item.L(Item.A("X"), Item.A("MODEL"))).Contains("S9F7"));
            h.Q(2, 33, Def(21, 30, 31)); h.Q(2, 35, Link(11, 21)); Func<string> chg = () => { m = WaitEv(h, 11); return m == null ? "" : m.Body[2][0][1][0].Text + "," + m.Body[2][0][1][1].Int(); };
            var cmds = new object[] { D("code", D("t", "U2", "v", 7), "params", new object[] { 3, "ABC", 2.5, -1, true }) }; r.Api.Ok("recipeSave", new { ppid = "LOCAL-1", commands = cmds }); Ck("장비에서 만든 레시피 → 이벤트(1 = 만듦)", chg() == "LOCAL-1,1"); r.Api.Ok("recipeSave", new { ppid = "LOCAL-1", commands = cmds }); Ck("고치면 이벤트(2 = 고침)", chg() == "LOCAL-1,2"); x = h.Q(7, 25, Item.A("LOCAL-1")); Ck("서버가 읽을 수 있음", x[1].Text == "MODEL" && x[3][0][0].Type == Fmt.U2 && x[3][0][1].Items.Select(q => q.Type).SequenceEqual(new[] { Fmt.U4, Fmt.A, Fmt.F8, Fmt.I4, Fmt.BL }));
            Ck("항목형 레시피 올리기", Convert.ToInt32(r.Api.Ok("recipeUpload", new { ppid = "LOCAL-1", formatted = true })) == 0 && (m = h.Wait(7, 23)) != null && Same(m.Body, x));
            h.Answer = q => q.Stream == 7 && q.Function == 25 ? (q.Body.Text == "HOST-1" ? Item.L(Item.A("HOST-1"), Item.A("MODEL"), Item.A("1.0"), Item.L()) : q.Body.Text == "HOST-X" ? Item.L(Item.A("OTHER"), Item.A("MODEL"), Item.A("1.0"), Item.L()) : Item.L()) : q.Stream == 7 && q.Function == 5 ? Item.L(q.Body, Item.B(1, 2, 3)) : null;
            Ck("서버에 레시피 달라고 하기(항목형)", (bool)r.Api.Ok("recipeRequest", new { ppid = "HOST-1", formatted = true }) && h.Q(7, 25, Item.A("HOST-1")).Count == 4); Ck("서버에 없으면 false", !(bool)r.Api.Ok("recipeRequest", new { ppid = "HOST-0", formatted = true })); Ck("서버가 다른 레시피를 주면 오류", !(bool)r.Api.Call("recipeRequest", new { ppid = "HOST-X", formatted = true })["ok"]); Ck("서버에 레시피 달라고 하기(일반)", (bool)r.Api.Ok("recipeRequest", new { ppid = "BIN-1" }) && h.Q(7, 5, Item.A("BIN-1"))[1].Raw.Length == 3); h.Answer = null;
            Ck("S7F17 두 형식 모두 삭제(보관함으로)", h.Q(7, 17, Item.L(Item.A("FMT-1"), Item.A("BIN-1"))).Int() == 0 && !h.Q(7, 19).Items.Any(q => q.Text == "FMT-1" || q.Text == "BIN-1")); r.Api.Ok("recipeChanged", new { ppid = "GONE", status = 3 }); Until(() => chg() == "GONE,3", 100); Ck("장비에서 지운 것도 알림", m != null && m.Body[2][0][1][0].Text == "GONE" && m.Body[2][0][1][1].Int() == 3);
            // 장비 화면에서 바꾼 설정값
            h.Q(2, 33, Def(22, 32, 5001)); h.Q(2, 35, Link(12, 22)); r.Api.Ok("constant", new { ecid = 5001, value = 60 }); m = WaitEv(h, 12); Ck("장비에서 바꾼 설정값 → 이벤트", m != null && m.Body[2][0][1][0].Int() == 5001 && m.Body[2][0][1][1].Int() == 60 && h.Q(2, 13, Item.L(U(5001)))[0].Int() == 60); Ck("범위 밖·없는 번호는 거절", !(bool)r.Api.Call("constant", new { ecid = 5001, value = 9999 })["ok"] && !(bool)r.Api.Call("constant", new { ecid = 1, value = 1 })["ok"]); set(75);
            h.Dispose(); r.Stop();
            using (var r2 = new Rig(null, cf, dir)) using (var h2 = new Host(r2.G.Port))
            {
                Until(() => r2.G.Online); x = h2.Q(2, 47, Item.L(U(100)))[0][1][3]; Ck("재시작 뒤에도 한계값 유지", x.Count == 1 && x[0][1].Text == "80"); r2.Api.Ok("set", new { values = D(100, 85) }); m = WaitEv(h2, 13); Ck("재시작 뒤에도 감시", m != null && m.Body[2][0][1][3].Text == "85"); Ck("S2F45 전체 지우기", h2.Q(2, 45, Item.L(U(1), Item.L()))[0].Int() == 0 && h2.Q(2, 47, Item.L(U(100)))[0][1][3].Count == 0); r2.Api.Ok("set", new { values = D(100, 10) }); Ck("지운 뒤에는 보고 없음", WaitEv(h2, 13, 300) == null);
            }
        }
        using (var r = new Rig()) using (var h = new Host(r.G.Port)) { Until(() => r.G.Online); Ck("GEM300을 끄면 기본 GEM으로만 동작(S3·S16은 모르는 메시지)", h.Err(3, 17, Item.L()).Contains("S9F3") && h.Err(16, 21, null).Contains("S9F3") && !(bool)r.Api.Call("carrierPlaced", new { port = 1 })["ok"]); }
    }

    // ---------------- 8. 직렬 통신(SECS-I) ----------------
    /// <summary>가상 직렬 케이블. 양쪽이 TCP로 붙고, 지나가는 글자를 바꾸거나 버릴 수 있다.</summary>
    sealed class Cable : IDisposable
    {
        readonly TcpListener[] l = { new TcpListener(IPAddress.Loopback, 0), new TcpListener(IPAddress.Loopback, 0) }; readonly Socket[] s = new Socket[2]; volatile bool stop; readonly object[] wl = { new object(), new object() };
        public Func<int, byte, int> Byte; public long[] Bytes = new long[2]; // (방향 0 = 장비→서버, 글자) → 내보낼 글자, -1이면 버림
        public Cable() { for (int i = 0; i < 2; i++) { int k = i; l[k].Start(); new Thread(() => Loop(k)) { IsBackground = true }.Start(); } }
        public string Port(int i) { return "tcp:127.0.0.1:" + ((IPEndPoint)l[i].LocalEndpoint).Port; }
        void Loop(int i)
        {
            while (!stop)
            {
                Socket c; try { c = l[i].AcceptSocket(); } catch { return; } c.NoDelay = true; s[i] = c; var b = new byte[4096]; var o = new List<byte>();
                try { int n; while ((n = c.Receive(b)) > 0) { o.Clear(); for (int k = 0; k < n; k++) { var f = Byte; int x = f == null ? b[k] : f(i, b[k]); if (x >= 0) o.Add((byte)x); } Bytes[i] += n; var t = s[1 - i]; if (t != null && o.Count > 0) try { t.Send(o.ToArray()); } catch (SocketException) { } catch (ObjectDisposedException) { } } } catch (SocketException) { } catch (ObjectDisposedException) { }
                c.Close();
            }
        }
        public void Cut() { foreach (var x in s) if (x != null) try { x.Close(); } catch { } }
        public void Dispose() { stop = true; foreach (var x in l) x.Stop(); Cut(); }
    }
    /// <summary>글자 단위로 서버 쪽을 흉내 낸다.</summary>
    sealed class Wire : IDisposable
    {
        readonly TcpListener l = new TcpListener(IPAddress.Loopback, 0); Socket s; public Wire() { l.Start(); } public string Port { get { return "tcp:127.0.0.1:" + ((IPEndPoint)l.LocalEndpoint).Port; } }
        public void Accept() { if (s != null) s.Close(); s = l.AcceptSocket(); s.NoDelay = true; }
        public int Get(int ms = 3000) { s.ReceiveTimeout = ms; var b = new byte[1]; try { return s.Receive(b) == 1 ? b[0] : -2; } catch (SocketException) { return -1; } }
        public void Put(params byte[] b) { s.Send(b); }
        public byte[] Frame() { int n = Get(); if (n < 0) return null; var b = new byte[n + 2]; for (int i = 0; i < b.Length; i++) { int x = Get(); if (x < 0) return null; b[i] = (byte)x; } int sum = b.Take(n).Sum(x => (int)x); if (sum != (b[n] << 8 | b[n + 1])) return null; return b.Take(n).ToArray(); }
        /// <summary>장비가 보내는 블록 하나 받기(ENQ → EOT → 블록 → ACK)</summary>
        public byte[] Take(int ms = 3000) { if (Get(ms) != 5) return null; Put(4); var b = Frame(); if (b != null) Put(6); return b; }
        public static byte[] Block(byte s, byte f, bool w, uint sys, byte[] data, int no = 1, bool end = true, int dev = 1) { var b = new List<byte> { (byte)(dev >> 8), (byte)dev, (byte)(s | (w ? 128 : 0)), f, (byte)((end ? 128 : 0) | no >> 8), (byte)no, (byte)(sys >> 24), (byte)(sys >> 16), (byte)(sys >> 8), (byte)sys }; b.AddRange(data); int sum = b.Sum(x => (int)x); b.Insert(0, (byte)(10 + data.Length)); b.Add((byte)(sum >> 8)); b.Add((byte)sum); return b.ToArray(); }
        /// <summary>블록 하나 보내고 장비의 대답(6 = ACK, 21 = NAK) 받기</summary>
        public int Give(byte[] b, int ms = 3000) { Put(5); if (Get(ms) != 4) return -9; Put(b); return Get(ms); }
        public void Dispose() { l.Stop(); if (s != null) s.Close(); }
    }
    static void Serial()
    {
        // 양쪽이 동시에 S1F13을 보내고, 서버가 장비 것에는 답하지 않는 경우
        using (var w = new Wire()) using (var r = new Rig(c => { c.transport = "secs1"; c.comPort = w.Port; c.t3 = 6; }))
        {
            w.Accept(); var b = w.Take(); Ck("양쪽이 동시에 S1F13: 서버 것을 받으면", b != null && b[2] == 0x81 && b[3] == 13 && w.Give(Wire.Block(1, 13, true, 50, Item.Encode(Item.L()))) == 6); var t = Stopwatch.StartNew(); b = w.Take(); bool a14 = b != null && b[2] == 1 && b[3] == 14; b = w.Take(); Ck("  답을 기다리지 않고 바로 온라인 전환(직렬)", a14 && b != null && b[2] == 0x81 && b[3] == 1 && t.ElapsedMilliseconds < 1500, t.ElapsedMilliseconds + "ms");
            w.Give(Wire.Block(1, 2, false, (uint)(b[6] << 24 | b[7] << 16 | b[8] << 8 | b[9]), Item.Encode(Item.L()))); Ck("  온라인", Until(() => r.G.Online)); Ck("  시간 초과(S9F9)를 보내지 않음", w.Get(6500) == -1);
        }
        // 글자 단위 규칙
        using (var w = new Wire()) using (var r = new Rig(c => { c.transport = "secs1"; c.comPort = w.Port; c.t2 = 0.4; c.t1Ms = 150; c.retry = 2; c.t4 = 1; c.onlineCheck = false; c.t3 = 2; }))
        {
            w.Accept(); var b = w.Take(); Ck("연결되면 S1F13을 보냄(ENQ·EOT·블록·ACK)", b != null && b[0] == 0x80 && b[1] == 1 && b[2] == 0x81 && b[3] == 13 && b[4] == 0x80 && b[5] == 1); var sys = b.Skip(6).Take(4).ToArray(); uint sy = (uint)(sys[0] << 24 | sys[1] << 16 | sys[2] << 8 | sys[3]);
            Ck("S1F14를 받고 통신 확립", w.Give(Wire.Block(1, 14, false, sy, Item.Encode(Item.L(Item.B(0), Item.L())))) == 6 && Until(() => r.G.Online)); var q = Wire.Block(1, 1, true, 100, new byte[0]);
            Ck("S1F1 → S1F2", w.Give(q) == 6 && (b = w.Take()) != null && b[2] == 1 && b[3] == 2 && b[9] == 100); w.Put(1, 2, 3, 0xFF); Ck("잡음 글자는 무시", w.Give(Wire.Block(1, 1, true, 101, new byte[0])) == 6 && w.Take() != null);
            var bad = Wire.Block(1, 1, true, 102, new byte[0]); bad[5] ^= 1; Ck("검사값이 틀리면 NAK, 다시 보내면 처리", w.Give(bad) == 21 && w.Give(Wire.Block(1, 1, true, 102, new byte[0])) == 6 && w.Take() != null);
            w.Put(5); w.Get(); w.Put(9); Ck("블록 길이가 10보다 작으면 NAK", w.Get() == 21); w.Put(5); w.Get(); w.Put(q.Take(6).ToArray()); var t = Stopwatch.StartNew(); Ck("T1: 블록 중간에 멈추면 NAK", w.Get() == 21 && t.ElapsedMilliseconds < 1000, t.ElapsedMilliseconds + "ms");
            q = Wire.Block(1, 1, true, 103, new byte[0]); Ck("같은 블록이 두 번 오면 한 번만 처리", w.Give(q) == 6 && w.Take() != null && w.Give(q) == 6 && w.Get(500) == -1);
            Ck("다른 장비 번호는 S9F1", w.Give(Wire.Block(1, 1, true, 104, new byte[0], 1, true, 7)) == 6 && (b = w.Take()) != null && b[2] == 9 && b[3] == 1); Ck("깨진 본문은 S9F7", w.Give(Wire.Block(1, 3, true, 105, new byte[] { 1, 5 })) == 6 && (b = w.Take()) != null && b[2] == 9 && b[3] == 7);
            var big = Item.Encode(Item.L(Item.A("SER-1"), Item.B(Enumerable.Range(0, 500).Select(i => (byte)i).ToArray()))); Func<int, byte[]> part = i => big.Skip(i * 244).Take(244).ToArray(); int nb = (big.Length + 243) / 244; bool ok1 = true; for (int i = 0; i < nb; i++) ok1 &= w.Give(Wire.Block(7, 3, true, 106, part(i), i + 1, i == nb - 1)) == 6; Ck("여러 블록 메시지 이어 붙이기(" + nb + "블록)", ok1 && (b = w.Take()) != null && b[2] == 7 && b[3] == 4 && b.Last() == 0 && File.ReadAllBytes(Path.Combine(r.C.recipeDir, "SER-1.rcp")).Length == 500);
            w.Give(Wire.Block(7, 3, true, 107, part(0), 1, false)); Thread.Sleep(1500); w.Give(Wire.Block(7, 3, true, 107, part(1), 2, false)); w.Give(Wire.Block(7, 3, true, 107, part(2), 3, true)); Ck("T4: 다음 블록이 너무 늦으면 버림", w.Get(500) == -1); w.Give(Wire.Block(7, 3, true, 108, part(0), 1, false)); w.Give(Wire.Block(7, 3, true, 108, part(2), 3, true)); Ck("블록 순서가 틀리면 버림", w.Get(500) == -1);
            // 동시에 보내려 할 때: 장비가 우선. 서버의 ENQ에는 답하지 않고 자기 블록을 먼저 보낸다
            r.Api.Raw("{\"id\":900,\"cmd\":\"send\",\"s\":1,\"f\":1}\n"); bool enq = w.Get() == 5; w.Put(5); bool quiet = w.Get(200) == -1; w.Put(4); b = w.Frame(); w.Put(6); Ck("동시에 보내려 하면 장비 것이 먼저", enq && quiet && b != null && b[2] == 0x81 && b[3] == 1); sy = (uint)(b[6] << 24 | b[7] << 16 | b[8] << 8 | b[9]); Ck("그 뒤 서버 것도 처리", w.Give(Wire.Block(1, 2, false, sy, Item.Encode(Item.L()))) == 6 && w.Give(Wire.Block(1, 1, true, 109, new byte[0])) == 6 && w.Take() != null);
            r.Api.Raw("{\"id\":901,\"cmd\":\"send\",\"s\":1,\"f\":1}\n"); while (w.Get(700) == 5) { }
            Ck("실패하면 통신 확립부터 다시", Until(() => { b = w.Take(400); return b != null && b[2] == 0x81 && b[3] == 13; }, 6000));
        }
        using (var w = new Wire()) using (var r = new Rig(c => { c.transport = "secs1"; c.comPort = w.Port; c.t2 = 0.3; c.retry = 2; c.onlineCheck = false; }))
        {
            w.Accept(); var b = w.Take(); w.Give(Wire.Block(1, 14, false, (uint)(b[6] << 24 | b[7] << 16 | b[8] << 8 | b[9]), Item.Encode(Item.L(Item.B(0), Item.L())))); Until(() => r.G.Online); IDictionary<string, object> a = null; long took = 0; var t = Stopwatch.StartNew(); var th = new Thread(() => { a = r.Api.Call("send", new { s = 1, f = 1 }); took = t.ElapsedMilliseconds; }); th.Start(); var at = new List<long>(); while (th.IsAlive && t.ElapsedMilliseconds < 5000) if (w.Get(50) == 5) at.Add(t.ElapsedMilliseconds); th.Join(3000);
            int tries = at.Count(x => x - at[0] < 850); object kind = null; if (a != null) a.TryGetValue("kind", out kind); Ck("T2: 답이 없으면 정한 횟수만 다시 시도하고 실패로 알림", tries == 3 && (string)kind == "Disconnected" && took > 800 && took < 1500, tries + "번, " + took + "ms, " + kind); // 실패한 뒤에 오는 것은 새로 보내는 S1F13
        }
        // 두 프로그램을 케이블로 연결
        using (var cb = new Cable()) using (var r = new Rig(c => { c.transport = "secs1"; c.comPort = cb.Port(0); c.t2 = 0.5; c.t1Ms = 200; c.t3 = 4; c.spoolEnabled = true; })) using (var h = new Host(new SecsIConnection(new SecsISettings { Port = cb.Port(1), Equipment = false, DeviceId = 1, T1 = 200, T2 = 500, T3 = 6000 }), false))
        {
            Ck("직렬로 통신 확립·온라인", Until(() => r.G.Online, 8000)); Ck("상태 조회", h.Q(1, 3, Item.L(U(4)))[0].Int() == 5); var body = new byte[20000]; new Random(4).NextBytes(body); Ck("20KB 레시피 내려받기·읽기 일치", h.Q(7, 3, Item.L(Item.A("BIG"), Item.B(body))).Int() == 0 && h.Q(7, 5, Item.A("BIG"))[1].Raw.SequenceEqual(body));
            h.Q(2, 33, Def(10, 1001)); h.Q(2, 35, Def(1000, 10)); h.Q(2, 37, Ev(true)); string lot = new string('L', 300); while (h.Got.Count > 0) { Message z; h.Got.TryDequeue(out z); } r.Api.Ok("event", new { ceid = 1000, values = D(1001, lot) }); var m1 = h.Wait(6, 5); var m2 = h.Wait(6, 11); Ck("긴 보고는 S6F5로 먼저 물어보고 보냄", m1 != null && m1.Body[1].Int() > 300 && m2 != null && m2.Body[2][0][1][0].Text == lot);
            h.Answer = q => q.Stream == 6 && q.Function == 5 ? Item.B(3) : null; r.Api.Ok("event", new { ceid = 1000, values = D(1001, lot) }); Ck("서버가 거절하면 보내지 않음", h.Wait(6, 5) != null && h.Wait(6, 11, 800) == null); h.Answer = null;
            // 양쪽이 동시에 쏟아 냄
            int n = 150, polls = 0, err = 0; var th = new Thread(() => { for (int i = 0; i < n; i++) try { if (h.Q(1, 3, Item.L(U(4), U(1101))).Count == 2) polls++; } catch (SecsRequestException) { err++; } }); th.Start(); for (int i = 0; i < n; i++) r.Api.Ok("event", new { ceid = 1000, values = D(1001, "N" + i) }); th.Join(); var got = new List<string>(); Message mm; while (got.Count < n && (mm = h.Wait(6, 11)) != null) got.Add(mm.Body[2][0][1][0].Text); Ck("양쪽이 동시에 " + n + "건씩 보내도 빠짐·뒤바뀜 없음", polls == n && err == 0 && got.SequenceEqual(Enumerable.Range(0, n).Select(i => "N" + i)), polls + "/" + got.Count);
            // 케이블을 뽑았다 꽂기
            cb.Cut(); Until(() => !r.G.Communicating); for (int i = 0; i < 20; i++) r.Api.Ok("event", new { ceid = 1000, values = D(1001, "S" + i) }); Ck("케이블을 뽑았다 꽂으면 스스로 다시 연결", Until(() => r.G.Communicating, 12000)); Ck("끊긴 동안의 보고 20건은 저장됨", Convert.ToInt32(r.G.Status()["spooled"]) == 20); got.Clear(); h.Q(6, 23, Item.U1(0)); while (got.Count < 20 && (mm = h.Wait(6, 11)) != null) if (mm.Body[1].Int() == 1000) got.Add(mm.Body[2][0][1][0].Text); Ck("재전송으로 모두 받음", got.SequenceEqual(Enumerable.Range(0, 20).Select(i => "S" + i)), got.Count);
        }
        using (var r = new Rig(c => { c.transport = "secs1"; c.comPort = "COM" + (1000 + Process.GetCurrentProcess().Id); })) { Thread.Sleep(300); Ck("없는 포트면 멈추지 않고 계속 다시 시도", r.G.Status()["link"].ToString() == "NotConnected" && r.Api.Ok("status") != null); }
    }
    // rate: 글자 몇 개에 하나꼴로 깨뜨릴지. 750이면 재시도로 모두 복구되어야 하고, 200은 블록 넷 중 셋이 깨지는 가혹한 조건이다. single: 한 블록에 한 글자만 깨뜨림
    static void SerialNoise(int sec, int rate, bool single, int seed)
    {
        bool mild = rate > 500 && single; string name = "잡음 선로(" + rate + "글자에 하나" + (single ? "" : ", 겹치기도 함") + "): "; /* 한 블록에서 오류가 둘 이상 겹치면 SECS-I의 검사값(합계)이 우연히 맞을 수 있다. 그때는 규격상 알아챌 방법이 없으므로 엄격하게 보지 않는다 */ using (var cb = new Cable()) using (var r = new Rig(c => { c.transport = "secs1"; c.comPort = cb.Port(0); c.t2 = 0.2; c.t1Ms = 60; c.retry = 9; c.t3 = 20; c.onlineCheck = false; })) using (var h = new Host(new SecsIConnection(new SecsISettings { Port = cb.Port(1), Equipment = false, DeviceId = 1, T1 = 60, T2 = 200, T3 = 20000, Retry = 9 }), false))
        {
            Until(() => r.G.Online, 8000); h.Q(2, 33, Def(10, 1001)); h.Q(2, 35, Def(1000, 10)); h.Q(2, 37, Ev(true, 1000)); var rnd = new Random(seed); long broke = 0; var quiet = new int[2]; int undetected = 0; object lk = new object(); cb.Byte = (d, x) => { lock (lk) { if (single && quiet[d]-- > 0) return x; int z = rnd.Next(rate * 2); if (z < 2) quiet[d] = 300; if (z == 0) { broke++; return x ^ (1 << rnd.Next(8)); } if (z == 1) { broke++; return -1; } return x; } };
            var w = Stopwatch.StartNew(); int sent = 0, polls = 0, bad = 0; string err = null; var body = new byte[700]; rnd.NextBytes(body); var th = new Thread(() => { try { while (w.Elapsed.TotalSeconds < sec) { try { h.Q(7, 3, Item.L(Item.A("R"), Item.B(body))); var y = h.Q(7, 5, Item.A("R"))[1].Raw; if (!y.SequenceEqual(body)) { var df = Enumerable.Range(0, Math.Min(y.Length, 700)).Where(i => y[i] != body[i]).ToList(); Console.WriteLine("INFO 달라진 바이트 " + string.Join(", ", df.Select(i => i + "번 " + body[i].ToString("x2") + "→" + y[i].ToString("x2")))); if (!single && y.Length == 700 && df.Count > 1 && df.Sum(i => y[i] - body[i]) == 0) undetected++; else bad++; } polls++; } catch (SecsRequestException e) { err = e.Message; } catch (Exception e) { if (single) { bad++; err = e.ToString(); return; } undetected++; } } } catch (Exception e) { bad++; err = e.ToString(); } }); th.Start();
            while (w.Elapsed.TotalSeconds < sec) { r.Api.Ok("event", new { ceid = 1000, values = D(1001, "N" + sent++) }); Thread.Sleep(30); } th.Join(); cb.Byte = null; var got = new List<string>(); Message m; while (got.Count < sent && (m = h.Wait(6, 11, 3000)) != null) got.Add(m.Body[2][0][1][0].Text); var no = got.Select(x => int.Parse(x.Substring(1))).ToList();
            string info = got.Count + "/" + sent + ", 깨뜨린 글자 " + broke + "개 / " + cb.Bytes.Sum() + "개"; bool ordered = no.SequenceEqual(no.Distinct().OrderBy(x => x)); Ck(name + (mild ? "이벤트 빠짐·중복·뒤바뀜 없음" : "이벤트 중복·뒤바뀜 없음(재시도를 다 쓴 것은 빠질 수 있음)"), ordered && got.Count > 0 && (!mild || got.Count == sent), info); Ck(name + "레시피 왕복 내용 정확", bad == 0 && (!mild || err == null && polls > 0), polls + "회 " + err + (undetected > 0 ? ", 검사값으로 못 잡는 오류 " + undetected + "회" : ""));
        }
    }
}
