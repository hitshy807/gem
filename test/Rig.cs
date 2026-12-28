// 시험할 GemDriver.exe(또는 GemDriver.dll을 부르는 껍데기 GemDllHost.exe)를 실제로 띄우고, 상태를 물어보고, 끝내는 도구. 드라이버 안쪽은 들여다보지 않고 밖에서 보이는 것만 쓴다.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Net.Sockets;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using GemDriver;

enum ControlState { EquipmentOffline = 1, AttemptOnline = 2, HostOffline = 3, OnlineLocal = 4, OnlineRemote = 5 }

static partial class T
{
    static readonly string Bin = AppDomain.CurrentDomain.BaseDirectory, Tool = Path.Combine(Bin, "GemDriver.exe"), Exe = Path.Combine(Bin, Environment.GetEnvironmentVariable("GEMTEST_DRIVER") ?? "GemDriver.exe"), ConfigDir = Path.Combine(Bin, "..", "config"); // GEMTEST_DRIVER=x64\GemDllHost.exe 이면 같은 시험을 GemDriver.dll로 한다
    static readonly bool Dll = Exe != Tool;
    static readonly HashSet<string> StatusVars = new HashSet<string> { "PortStateInfoList", "PortTransferStateList", "PortAssociationStateList", "PortReservationStateList", "PortAccessModeList", "CarrierLocationMatrix", "BufferCapacityList", "PRJobList", "PRJobIDList", "PRJobSpace", "CtrlJobQueue", "CtrlJobSpace", "EPTStateList" }; // 이벤트와 함께 나가지 않고 물을 때 답하는 변수

    /// <summary>한 번 실행하고 끝나는 명령. 끝난 코드와 출력한 글을 돌려준다.</summary>
    static int Run(out string text, params string[] args)
    {
        var o = new StringBuilder(); using (var p = new Process { StartInfo = Info(args) }) { DataReceivedEventHandler add = (s, e) => { if (e.Data != null) lock (o) o.Append(e.Data).Append('\n'); }; p.OutputDataReceived += add; p.ErrorDataReceived += add; p.Start(); p.BeginOutputReadLine(); p.BeginErrorReadLine(); if (!p.WaitForExit(20000)) { p.Kill(); throw new Exception("끝나지 않음: " + string.Join(" ", args)); } p.WaitForExit(); text = o.ToString().Trim(); return p.ExitCode; }
    }
    static ProcessStartInfo Info(params string[] args) { return new ProcessStartInfo(args[0].StartsWith("--") ? Tool : Exe, string.Join(" ", args.Select(a => "\"" + a + "\""))) { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, RedirectStandardError = true, StandardOutputEncoding = Encoding.UTF8, StandardErrorEncoding = Encoding.UTF8 }; }
    static GemConfig ReadConfig(string file) { return Json.Parse<GemConfig>(File.ReadAllText(file, Encoding.UTF8)); }

    /// <summary>드라이버가 답하는 상태</summary>
    sealed class Drv
    {
        readonly Rig r; public int Port; public Drv(Rig rig) { r = rig; }
        public IDictionary<string, object> Status()
        {
            if (!r.Api.Closed) try { return (IDictionary<string, object>)r.Api.Ok("status"); } catch (IOException) { } catch (InvalidOperationException) { }
            using (var t = new TcpClient("127.0.0.1", r.W.Port)) return (IDictionary<string, object>)Json.Parse(new StreamReader(t.GetStream(), Encoding.UTF8).ReadLine()); // 접속하면 첫 줄에 상태가 온다
        }
        public ControlState Control { get { return (ControlState)Convert.ToInt32(Status()["controlCode"]); } }
        public bool Online { get { return Control >= ControlState.OnlineLocal; } }
        public bool Communicating { get { return (bool)Status()["communicating"]; } }
        public void SetValue(long id, Item v) { r.Api.Ok("set", new { values = D(id, v.ToJson()) }); }
    }
    sealed class PortOnly { public int Port; }

    sealed class Rig : IDisposable
    {
        public GemConfig C; public Drv G; public PortOnly W = new PortOnly(); public string Dir; public Api Api; public Process P; readonly List<string> output = new List<string>(); string key;
        public Rig(Action<GemConfig> f = null, string file = "gem_config.json", string dir = null)
        {
            Dir = dir ?? Path.Combine(Path.GetTempPath(), "gemtest_" + Guid.NewGuid().ToString("N")); Directory.CreateDirectory(Dir); string path = Path.Combine(Dir, "gem_config.json"), raw = File.ReadAllText(Path.Combine(ConfigDir, file), Encoding.UTF8);
            // 바꾼 항목만 원래 설정에 덮어쓴다. 나머지는 파일에 적힌 그대로, 적지 않은 것은 드라이버의 기본값으로 돈다
            C = Json.Parse<GemConfig>(raw); var before = Fields(C); C.ip = "127.0.0.1"; C.port = 0; C.apiPort = 0; C.logDir = Path.Combine(Dir, "log"); C.dataDir = Path.Combine(Dir, "data"); C.recipeDir = Path.Combine(Dir, "recipe"); C.t3 = 3; C.t5 = 1; C.commDelay = 1; C.hostReplySeconds = 1; if (f != null) f(C);
            var d = (IDictionary<string, object>)Json.Parse(raw); foreach (var kv in Fields(C)) if (Json.Text(kv.Value) != Json.Text(before[kv.Key])) d[kv.Key] = kv.Value; File.WriteAllText(path, Json.Text(d), new UTF8Encoding(false));
            if (C.gem300.enabled) { string l; if (Run(out l, "--list", path) != 0) throw new Exception(l); foreach (var a in l.Split('\n').Select(x => x.Split(',')).Where(x => x.Length >= 5)) { long id; if (!long.TryParse(a[1], out id)) continue; if (a[0] == "변수" && C.variables.All(v => v.id != id)) C.variables.Add(new VarDef { id = id, name = a[2], type = a[3], builtin = StatusVars.Contains(a[2]) ? "g300:" + a[2] : "" }); if (a[0] == "이벤트" && C.events.All(v => v.id != id)) C.events.Add(new EventDef { id = id, name = a[2] }); } }
            P = new Process { StartInfo = Info(path) }; var ready = new ManualResetEvent(false); Match m = null; DataReceivedEventHandler read = (s, e) => { if (e.Data == null) { ready.Set(); return; } lock (output) if (output.Count < 200) output.Add(e.Data); if (m == null || !m.Success) { m = Regex.Match(e.Data, @"시작: 서버용 (?:포트 (\d+) |직렬 ).*장비 프로그램용 포트 (\d+)"); if (m.Success) ready.Set(); } };
            P.OutputDataReceived += read; P.ErrorDataReceived += read; P.Start(); Job.Add(P); P.BeginOutputReadLine(); P.BeginErrorReadLine(); if (!ready.WaitOne(15000) || m == null || !m.Success) { End(P); lock (output) throw new Exception("드라이버가 시작되지 않음(코드 " + P.ExitCode + "): " + string.Join(" / ", output)); }
            G = new Drv(this) { Port = m.Groups[1].Success ? int.Parse(m.Groups[1].Value) : 0 }; W.Port = int.Parse(m.Groups[2].Value); key = C.transport == "secs1" ? C.comPort : C.port == 0 ? "pid_" + P.Id : C.ip + "_" + C.port; Api = new Api(W.Port);
        }
        /// <summary>끝나는 중인 프로세스에 Kill을 하면 "액세스 거부"가 난다. 그 오류가 진짜 이유를 가리지 않게 하고 끝날 때까지 기다린다.</summary>
        static void End(Process p) { try { p.Kill(); } catch (InvalidOperationException) { } catch (System.ComponentModel.Win32Exception) { } if (!p.WaitForExit(60000)) throw new Exception("드라이버를 끝낼 수 없음"); }
        /// <summary>스스로 끝나기를 기다린다. 드라이버가 할 일은 다 끝나고 Windows가 프로세스를 치우는 중(남은 스레드 1개 이하)이면 더 기다린다. PC가 바쁘면 그 단계만 몇 초씩 걸린다.</summary>
        static bool Ended(Process p, int ms, out int left) { left = 0; if (p.WaitForExit(ms)) return true; p.Refresh(); try { left = p.Threads.Count; } catch (InvalidOperationException) { } return left <= 1 && p.WaitForExit(60000); }
        static IDictionary<string, object> Fields(GemConfig c) { return (IDictionary<string, object>)Json.Parse(Json.Text(c)); }
        /// <summary>밖에서 끝내라고 알리고(--stop과 같은 방법) 제대로 끝나는지 본다.</summary>
        public void Stop()
        {
            if (P == null) return; var p = P; P = null; Api.Dispose(); string why = null; try { using (var e = EventWaitHandle.OpenExisting(@"Local\GemDriver_stop_" + Regex.Replace(key, @"[\\.:]", "_"))) e.Set(); } catch (WaitHandleCannotBeOpenedException) { why = p.HasExited ? "시험 도중에 끝남, 코드 " + p.ExitCode : "끝내는 신호가 없음"; }
            int left; if (!Ended(p, 8000, out left)) { End(p); why = why ?? "8초 안에 끝나지 않음, 남은 스레드 " + left + "개"; } else if (p.ExitCode != 0) why = "코드 " + p.ExitCode; p.Dispose(); if (why != null) lock (output) Ck("드라이버가 정상 종료", false, why + " / " + string.Join(" / ", output.Skip(Math.Max(0, output.Count - 5))));
        }
        public void Dispose() { Stop(); if (Environment.GetEnvironmentVariable("GEMTEST_KEEP") != null) { Console.WriteLine("INFO 폴더를 남겨 둠: " + Dir); return; } for (int i = 0; i < 10; i++) try { Directory.Delete(Dir, true); break; } catch (IOException) { Thread.Sleep(50); } catch (UnauthorizedAccessException) { Thread.Sleep(50); } }
    }

    /// <summary>시험이 도중에 죽어도 띄워 둔 드라이버가 남지 않게 한다.</summary>
    static class Job
    {
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern IntPtr CreateJobObject(IntPtr a, string n);
        [DllImport("kernel32.dll")] static extern bool SetInformationJobObject(IntPtr h, int kind, byte[] info, int size);
        [DllImport("kernel32.dll")] static extern bool AssignProcessToJobObject(IntPtr h, IntPtr process);
        static readonly IntPtr h = Make();
        static IntPtr Make() { var x = CreateJobObject(IntPtr.Zero, null); var b = new byte[IntPtr.Size == 8 ? 144 : 112]; BitConverter.GetBytes(0x2000).CopyTo(b, 16); SetInformationJobObject(x, 9, b, b.Length); return x; } // 0x2000 = 이 프로그램이 끝나면 함께 끝냄
        public static void Add(Process p) { try { AssignProcessToJobObject(h, p.Handle); } catch (System.ComponentModel.Win32Exception) { } catch (InvalidOperationException) { } } // 이미 끝났으면 할 일이 없다
    }
}
