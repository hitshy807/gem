// 엉터리 입력 시험: 서버 쪽에는 모양만 맞고 내용이 뒤죽박죽인 메시지를, 장비 프로그램 쪽에는 뒤죽박죽인 명령을 쏟아붓는다. 무엇을 받든 드라이버가 죽거나 멈추지 않아야 한다.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Net.Sockets;
using System.Text;
using System.Threading;
using GemDriver;

static partial class T
{
    static void Fuzz(int sec, int seed)
    {
        using (var r = new Rig(c => { c.hostReplySeconds = 1; c.onlineCheck = false; c.logMaxLines = 3; c.t8 = 1; c.linktest = 0; c.spoolEnabled = true; c.spoolMax = 50; c.passthrough = new[] { "S2F21", "S14F3" }; }, "gem_config_gem300.json"))
        {
            var w = Stopwatch.StartNew(); long msgs = 0, cmds = 0, cuts = 0; string bad = null; Func<bool> go = () => w.Elapsed.TotalSeconds < sec && bad == null; string[] words = { "", "A", "C1", "C2", "J1", "J2", "K1", "RCP", "../x", "a\\b", "CON", "STAGE", "SlotMap", "ContentMap", "ObjID", "Carrier", "ProcessJob", "ControlJob", "Substrate", "START", "ABORT", "Bind", "ProceedWithCarrier", "CancelCarrier", "ReserveAtPort", "한글", "%s%n", new string('x', 90), new string('y', 5000), "-1", "999999999999", "1.5e400" }; long[] nums = { 0, 1, 2, 3, 4, 13, 20, 100, 255, 256, 9001, 10101, 30001, 30010, 30075, 65535, 2147483647, 2147483648, 4294967295 };
            // 규격에 맞는 요청의 뼈대. 여기서 일부를 바꾸면 처리 코드 깊은 곳까지 들어간다
            Func<Random, Item> job = q => R3.Job(words[q.Next(8)], new[] { R3.Mat("C1", 1, 3) }, "RCP", q.Next(2) == 0, q.Next(3)); var seeds = new Dictionary<int, Func<Random, Item>> {
                { 1003, q => Item.L(U(4), U(30001)) }, { 1011, q => Item.L() }, { 1021, q => Item.L() }, { 1023, q => Item.L(U(9001)) }, { 2013, q => Item.L(U(1)) }, { 2015, q => Item.L(Item.L(U(1), U(5))) }, { 2023, q => Item.L(Item.A("T" + q.Next(5)), Item.A("000001"), U(3), U(1), Item.L(U(4), U(100))) }, { 2025, q => Item.B(1, 2) }, { 2029, q => Item.L() }, { 2031, q => Item.A("20261223154530") },
                { 2033, q => Def(q.Next(5), 1, 4, 100, 30001) }, { 2035, q => Link(9001, q.Next(5)) }, { 2037, q => Ev(q.Next(4) > 0, 9001) }, { 2039, q => Item.L(U(1), U(100)) }, { 2041, q => Item.L(Item.A("START"), Item.L(Item.L(Item.A("LOTID"), Item.A("L")))) }, { 2043, q => Item.L(Item.L(Item.U1(6), Item.L(Item.U1(11)))) }, { 2045, q => Lim(100, L1(1, F(80), F(70))) }, { 2047, q => Item.L(U(100)) }, { 2049, q => Item.L(U(1), Item.A(""), Item.A("START"), Item.L(Item.L(Item.A("A"), U(1)))) },
                { 3017, q => Item.L(U(1), Item.A(words[q.Next(21, 24)]), Item.A("C1"), Item.U1(1), Item.L(R3.Map(3, 1, 3), R3.Content("A", "", "B"))) }, { 3025, q => Item.L(Item.A("ReserveAtPort"), Item.U1(1), Item.L()) }, { 3027, q => Item.L(Item.U1(1), Item.L(Item.U1(1), Item.U1(2))) }, { 5003, q => Item.L(Item.B(0x80), U(10101)) }, { 5005, q => Item.L() }, { 6015, q => U(9001) }, { 6019, q => U(1) }, { 6023, q => Item.U1((byte)q.Next(2)) }, { 7001, q => Item.L(Item.A("RCP"), U(10)) }, { 7003, q => Item.L(Item.A(words[q.Next(12)]), Item.B(1, 2, 3)) }, { 7005, q => Item.A("RCP") }, { 7017, q => Item.L(Item.A("A")) }, { 7019, q => null }, { 7023, q => Item.L(Item.A("F"), Item.A("M"), Item.A("1"), Item.L(Item.L(U(1), Item.L(U(1))))) }, { 7025, q => Item.A("RCP") },
                { 10003, q => Item.L(Item.B(0), Item.A("HI")) }, { 10005, q => Item.L(Item.B(0), Item.L(Item.A("A"), Item.A("B"))) }, { 14001, q => Item.L(Item.A(""), Item.A(words[q.Next(15, 19)]), Item.L(Item.A("C1")), Item.L(), Item.L(Item.A("ObjID"))) }, { 14009, q => Item.L(Item.A(""), Item.A("ControlJob"), Item.L(R3.At("ObjID", Item.A("K1")), R3.At("ProcessingCtrlSpec", Item.L(Item.L(Item.A("J1"), Item.L(), Item.L()))), R3.At("StartMethod", Item.Bool(true)))) }, { 14019, q => Item.L(U(1), U(1), Item.A(""), Item.A("ProceedWithSubstrate"), Item.L(R3.At("SubstLocID", Item.A("STAGE")))) },
                { 16001, q => Item.L(U(1), U(1000)) }, { 16005, q => Item.L(U(1), Item.A("J1"), Item.A("START"), Item.L()) }, { 16011, q => Item.L(U(1), Item.A("J1"), Item.B(13), Item.L(R3.Mat("C1")), Item.L(Item.U1(1), Item.A("RCP"), Item.L()), Item.Bool(true), Item.L()) }, { 16015, q => Item.L(U(1), Item.L(job(q), job(q))) }, { 16017, q => Item.L(Item.A("J1")) }, { 16019, q => null }, { 16021, q => null }, { 16023, q => Item.L() }, { 16025, q => Item.L(Item.L(Item.A("J1")), Item.Bool(true)) }, { 16027, q => Item.L(Item.A("K1"), Item.U1((byte)q.Next(1, 9)), Item.L()) }, { 2021, q => Item.A("X") }, { 14003, q => Item.L() } }; var keys = seeds.Keys.ToArray();
            Func<Random, Item> leaf = q => { switch (q.Next(9)) { case 0: return Item.A(words[q.Next(words.Length)].Replace("한글", "??")); case 1: return U(nums[q.Next(nums.Length)]); case 2: return Item.L(); case 3: return Item.Make(Fmt.F8, q.Next(2) == 0 ? double.NaN : double.MaxValue); case 4: return Item.Make(Fmt.I4, -1); case 5: return Item.B(); case 6: return Item.W(q.Next(1, 4), "A"); case 7: return Item.Make(Fmt.U1, new object[] { 1, 2, 3 }); default: return Item.Bool(q.Next(2) == 0); } };
            Func<Random, Item, int, Item> twist = null; twist = (q, x, d) => { if (x == null || q.Next(8) == 0) return leaf(q); if (x.Type != Fmt.L) return q.Next(6) == 0 ? leaf(q) : x; var l = x.Items.Select(z => twist(q, z, d + 1)).ToList(); int k = q.Next(12); if (k == 0 && l.Count > 0) l.RemoveAt(q.Next(l.Count)); if (k == 1) l.Insert(q.Next(l.Count + 1), leaf(q)); if (k == 2 && l.Count > 0) l.Add(l[0]); return Item.L(l); };
            ThreadStart host = () =>
            {
                var q = new Random(seed); try
                {
                    while (go())
                    {
                        var s = Sel(r); if (!s.Connected) { bad = "8초 안에 다시 접속하지 못함 " + DateTime.Now.ToString("HH:mm:ss.fff"); return; } bool alive = true; var rd = new Thread(() => { try { while (true) { var b = Rd(s, 200); if (b == null) break; if (b.Length >= 10 && b[5] == 0 && (b[2] & 0x80) != 0) { int n = q.Next(4); Item a = b[2] == 0x81 ? Item.L(Item.B(0), Item.L()) : n == 0 ? null : Item.B(0); if (n != 3) s.Send(Fr(0, (uint)(b[6] << 24 | b[7] << 16 | b[8] << 8 | b[9]), (byte)(b[2] & 127), (byte)(b[3] + 1), Item.Encode(a), 1)); } } } catch (Exception) { } alive = false; }); rd.Start();
                        s.Send(Fr(0, 1, 0x81, 13, new byte[] { 1, 0 }, 1)); int count = q.Next(200, 3000);
                        try
                        {
                            for (int i = 0; i < count && alive && go(); i++)
                            {
                                int sf = keys[q.Next(keys.Length)]; Item x = seeds[sf](q); if (q.Next(3) > 0) x = twist(q, x, 0); byte[] b = Item.Encode(x); if (q.Next(30) == 0 && b.Length > 0) b[q.Next(b.Length)] ^= (byte)(1 << q.Next(8)); if (q.Next(100) == 0) sf = q.Next(128) * 1000 + q.Next(256);
                                s.Send(Fr(0, (uint)(100 + i), (byte)((sf / 1000) | (q.Next(20) == 0 ? 0 : 0x80)), (byte)(sf % 1000), b, 1)); Interlocked.Increment(ref msgs); if (i % 50 == 0) Thread.Sleep(q.Next(5));
                            }
                            if (q.Next(3) == 0) { var junk = new byte[q.Next(1, 60)]; q.NextBytes(junk); s.Send(junk); Thread.Sleep(20); } // 메시지 중간에 끊거나 쓰레기를 보냄
                        }
                        catch (SocketException) { }
                        s.Close(); rd.Join(); Interlocked.Increment(ref cuts);
                    }
                }
                catch (Exception e) { bad = "서버 역할: " + e; }
            };
            // 명령과 그 명령이 쓰는 값. 절반쯤은 그럴듯한 값을 넣어 상태가 실제로 움직이게 하고, 나머지는 아무 값이나 넣는다
            var table = "alarm alid on|constant ecid value|event ceid values|get id|set values|local|remote|offline|online|lotInfo|mapDownload strip rows|mapUpload strip rows cols|recipeChanged ppid on|recipeRequest ppid|recipeSave ppid data|recipes|reply token code errors body|send s f body sml|status|terminal text|carrierComing carrier port|carrierPlaced port|carrierRemoved port ready|carrierId port carrier|slotMap port carrier map|carrierAccess carrier state|carrierMoved carrier location|carrierAction carrier port action|readyToLoad port|readyToUnload port|portService port on|portAccess port auto|portReserve port on|pjCreate job recipe carrier slots auto materials|pjState job state|pjCommand job command|cjCreate job jobs carriers auto order|cjCommand job command removeJobs|substCreate substrate location lot type|substMove substrate location|substAtSource substrate|substProcess substrate state quality|substId substrate read|substConfirm substrate newId ok|substRemove substrate|ept module state task taskType reason text|gem300|nope".Split('|').Select(x => x.Split(' ')).ToArray(); string[] args = table.SelectMany(x => x.Skip(1)).Distinct().ToArray(), states = "settingUp waiting setupDone start processComplete complete stopped aborted inProcess inAccess notAccessed stop abort pause resume cancel hoq processed rejected lost skipped needsProcessing idle busy blocked stopped".Split(' '), locs = { "STAGE", "ALIGNER", "C1.01", "C1.02", "C2.01", "OUT" };
            Func<Random, string, object> fit = (q, n) => { switch (n) { case "port": return q.Next(1, 4); case "carrier": return "C" + q.Next(1, 4); case "job": return (q.Next(2) == 0 ? "J" : "K") + q.Next(1, 5); case "jobs": return new[] { "J" + q.Next(1, 5) }; case "carriers": return new[] { "C1" }; case "location": return locs[q.Next(locs.Length)]; case "state": case "command": case "action": return states[q.Next(states.Length)]; case "substrate": return "C1.0" + q.Next(1, 4); case "map": return new[] { 3, 1, 3 }; case "slots": return new[] { 1, 3 }; case "ppid": case "recipe": return "RCP"; case "ceid": return 9001; case "alid": return 10101; case "ecid": return 5; case "id": return 100; case "data": return "AQID"; case "values": return D(100, q.Next(120)); case "on": case "auto": case "ok": case "ready": case "removeJobs": return q.Next(2) == 0; case "module": return "EQ"; case "s": return 1; case "f": return 1; case "token": return q.Next(1, 500); case "code": return q.Next(3); case "sml": return "S1F1 W."; default: return "T" + q.Next(9); } };
            ParameterizedThreadStart prog = o =>
            {
                var q = new Random(seed * 100 + (int)o); Func<int, object> val = null; val = d => { switch (q.Next(d > 2 ? 6 : 9)) { case 0: return nums[q.Next(nums.Length)]; case 1: case 2: return words[q.Next(words.Length)]; case 3: return q.Next(2) == 0; case 4: return null; case 5: return -1.5; case 6: return Enumerable.Range(0, q.Next(4)).Select(_ => val(d + 1)).ToArray(); case 7: return leaf(q).ToJson(); default: return Enumerable.Range(0, q.Next(3)).ToDictionary(i => q.Next(2) == 0 ? nums[i * 6 + q.Next(6)].ToString() : args[q.Next(args.Length)] + i, i => val(d + 1)); } };
                try
                {
                    while (go())
                    {
                        using (var t = new TcpClient("127.0.0.1", r.W.Port) { NoDelay = true, SendTimeout = 10000 })
                        {
                            var st = t.GetStream(); bool open = true; var rd = new Thread(() => { try { var b = new byte[65536]; while (st.Read(b, 0, b.Length) > 0) { } } catch (IOException) { } catch (ObjectDisposedException) { } open = false; }); rd.Start(); int count = q.Next(50, 1500);
                            try
                            {
                                for (int i = 0; i < count && open && go(); i++)
                                {
                                    string line; if (q.Next(60) == 0) { var junk = new byte[q.Next(1, 80)]; q.NextBytes(junk); line = Encoding.GetEncoding(28591).GetString(junk); }
                                    else { var c = table[q.Next(table.Length)]; var d = new Dictionary<string, object> { { "cmd", q.Next(100) < 98 ? (object)c[0] : val(0) } }; foreach (string n in c.Skip(1)) if (q.Next(8) > 0) d[n] = q.Next(4) > 0 ? fit(q, n) : val(0); if (q.Next(10) == 0) d[args[q.Next(args.Length)]] = val(0); if (!d.ContainsKey("id") || q.Next(2) == 0) d["id"] = i; if (d["cmd"] as string == "offline" && q.Next(4) > 0) d["cmd"] = "remote"; line = Json.Text(d); if (q.Next(40) == 0) line = line.Substring(0, q.Next(line.Length)); }
                                    var u = Encoding.UTF8.GetBytes(line + "\n"); st.Write(u, 0, u.Length); Interlocked.Increment(ref cmds); if (i % 40 == 0) Thread.Sleep(q.Next(8));
                                }
                            }
                            catch (IOException) { }
                            t.Close(); rd.Join();
                        }
                    }
                }
                catch (Exception e) { bad = "장비 프로그램 역할: " + e; }
            };
            var ths = new List<Thread> { new Thread(host) }; for (int i = 0; i < 3; i++) ths.Add(new Thread(prog)); for (int i = 0; i < 4; i++) if (i == 0) ths[0].Start(); else ths[i].Start(i); while (w.Elapsed.TotalSeconds < sec && !r.P.HasExited) Thread.Sleep(100); bool died = r.P.HasExited; if (died) bad = "드라이버가 죽음, 코드 " + r.P.ExitCode; foreach (var t in ths) t.Join(20000);
            Ck("엉터리 입력을 받아도 죽지 않음", bad == null, "메시지 " + msgs + "건, 명령 " + cmds + "건, 접속 끊기 " + cuts + "번 " + bad); if (died) return;
            using (var a = new Api(r.W.Port)) { a.Ok("offline"); a.Ok("online"); using (var h = new Host(r.G.Port)) { string last = ""; Func<string> state = () => (string)((IDictionary<string, object>)a.Ok("status"))["control"]; bool fine = Until(() => { try { if (state() == "EquipmentOffline") a.Ok("online"); a.Ok("remote"); /* 먼저 끊긴 프로그램이 보내 둔 offline이나 local이 이제야 처리될 수 있다 */ return h.Q(1, 1).Count == 2 && h.Q(1, 3, Item.L(U(4)))[0].Int() == 5; } catch (Exception e) { last = e.Message; return false; } }, 10000); Ck("  그 뒤에도 정상 동작", fine, fine ? "" : state() + " " + last); Ck("  장비 프로그램 쪽도 정상", a.Ok("status") != null); } }
            r.Stop(); var logs = Directory.GetFiles(r.C.logDir).SelectMany(f => File.ReadLines(f)).Where(l => l.Contains("치명적") || l.Contains("스레드 오류")).Take(3).ToArray(); Ck("  처리하지 못한 오류 기록 없음", logs.Length == 0, string.Join(" / ", logs)); string outside = string.Join(",", Directory.GetFileSystemEntries(r.Dir).Select(Path.GetFileName).Where(n => n != "gem_config.json" && n != "log" && n != "data" && n != "recipe")); Ck("  레시피 폴더 밖에 파일을 만들지 않음", outside == "" && Directory.GetDirectories(r.C.recipeDir).All(n => Path.GetFileName(n) == "_deleted"), outside); // _deleted: 서버가 지운 레시피를 옮겨 두는 곳
        }
    }
}
