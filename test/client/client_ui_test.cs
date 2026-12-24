// C# 연결 코드를 화면 프로그램(WinForms)처럼 쓰는 시험: client_ui_test.exe <포트 또는 설정 파일>   포트면 GemDriver.exe, 설정 파일이면 GemDriver.dll
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Threading;
using System.Windows.Forms;
using GemClientLib;

static class UiTest
{
    static int ok, bad; static readonly List<string> seen = new List<string>(); static int screen, elsewhere;
    static void Ck(string name, bool b, string info) { if (b) ok++; else { bad++; Console.WriteLine("FAIL " + name + "  (" + info + ")"); } }
    static bool Pump(Func<bool> f) { Stopwatch w = Stopwatch.StartNew(); while (!f()) { if (w.ElapsedMilliseconds > 8000) return false; Application.DoEvents(); Thread.Sleep(5); } return true; }
    static void Note(string s) { seen.Add(s); if (Thread.CurrentThread.ManagedThreadId != screen) elsewhere++; }
    [DllImport("kernel32.dll")] static extern bool GetHandleInformation(IntPtr h, out uint flags);
    [DllImport("ws2_32.dll")] static extern int getsockopt(IntPtr s, int level, int name, out int value, ref int size);
    /// <summary>이 프로그램이 실행하는 다른 프로그램에 물려주게 되어 있는 소켓의 수. 0이어야 한다</summary>
    static int Lent() { int n = 0; for (int h = 4; h < 100000; h += 4) { uint f; int type, k = 4; if (GetHandleInformation(new IntPtr(h), out f) && (f & 1) != 0 && getsockopt(new IntPtr(h), 0xFFFF, 0x1008, out type, ref k) == 0) n++; } return n; }
    static bool Begin(GemClient g, string a) { int port; if (int.TryParse(a, out port)) { g.Start(port); return true; } GemResult r = g.Start(a); if (!r.Ok) Console.WriteLine(r.Error); return r.Ok; }

    [STAThread] static int Main(string[] a)
    {
        Console.OutputEncoding = System.Text.Encoding.UTF8; screen = Thread.CurrentThread.ManagedThreadId; bool dll = a[0].EndsWith(".json"); SynchronizationContext.SetSynchronizationContext(new WindowsFormsSynchronizationContext());
        GemClient g = new GemClient(); GemResult inside = null; g.ConnectionChanged += delegate(bool on) { Note("connected " + on); }; g.Received += delegate(GemEvent e) { Note(e.Type); if (e.Type == "control" && inside == null) inside = g.Status(); };
        Ck("시작", Begin(g, a[0]), ""); Ck("연결과 현재 상태가 차례로 옴", Pump(delegate { return seen.Count >= 2; }) && seen[0] == "connected True" && seen[1] == "hello", string.Join(",", seen.ToArray())); g.Online(false); Ck("알림을 처리하면서 다시 명령", Pump(delegate { return inside != null; }) && inside.Ok && Convert.ToString(inside.Get("control")) == "EquipmentOffline", "");
        Ck("값 쓰기", g.Set(new Dictionary<int, object> { { 1101, "STRIP-1" } }).Ok && !g.Set(new Dictionary<int, object> { { 999999, 1 } }).Ok, ""); int n = 0; Stopwatch w = Stopwatch.StartNew(); for (int i = 0; i < 2000; i++) if (g.SendEvent(1000, null).Ok) n++; Ck("화면 스레드에서 이벤트 2천 건", n == 2000, n + "건"); Console.WriteLine("INFO 한 건에 " + (w.Elapsed.TotalMilliseconds / 2000).ToString("0.000") + "ms");
        int lent = Lent(); Ck("실행한 다른 프로그램에 소켓을 물려주지 않음", lent == 0, lent + "개"); Ck("알림은 모두 화면 스레드로 옴", elsewhere == 0, elsewhere.ToString()); w = Stopwatch.StartNew(); g.Dispose(); Ck("화면 스레드에서 끝내기", w.ElapsedMilliseconds < 2000 && !g.Connected, w.ElapsedMilliseconds + "ms"); int before = seen.Count; for (int i = 0; i < 40; i++) { Application.DoEvents(); Thread.Sleep(5); } Ck("끝낸 뒤에는 알림이 오지 않음", seen.Count == before, "");
        Ck("끝낸 뒤 명령은 오류로 돌아옴", !g.Status().Ok, ""); if (dll) Ck("끝낸 것은 다시 쓰지 않음", !g.Start(a[0]).Ok, ""); else try { g.Start(1); Ck("끝낸 것은 다시 쓰지 않음", false, ""); } catch (ObjectDisposedException) { Ck("끝낸 것은 다시 쓰지 않음", true, ""); }
        int left = 0; for (int i = 0; i < 40; i++) { GemClient k = new GemClient(); Thread t = new Thread(delegate() { try { Begin(k, a[0]); } catch (ObjectDisposedException) { } }); t.Start(); Thread.Sleep(i % 8); k.Dispose(); t.Join(); if (k.Connected || k.Status().Ok) left++; } Ck("다른 스레드에서 시작하는 중에 끝내도 남는 것이 없음", left == 0, left + "번");
        GemClient h = new GemClient(); seen.Clear(); h.Received += delegate(GemEvent e) { Note(e.Type); }; Ck("새로 만들어 다시 시작", Begin(h, a[0]) && Pump(delegate { return seen.Contains("hello"); }), "");
        Console.WriteLine("== client_ui" + (dll ? " dll" : "") + ": " + ok + " 통과, " + bad + " 실패"); return bad; // h는 일부러 끝내지 않는다. 끝내지 않은 프로그램도 문제없이 종료되어야 한다
    }
}
