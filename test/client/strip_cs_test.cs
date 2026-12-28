// C# 연결 코드(GemClient.cs)로 스트립 정보와 맵을 주고받는 시험. 서버 노릇을 하는 test\strip_bindings.py 가 실행한다.
// strip_cs_test.exe 포트(exe 방식) 또는 설정 파일(DLL 방식). 서버가 어떻게 답할지는 스트립 ID로 고른다
using System; using System.Collections.Generic; using System.Diagnostics; using System.Globalization; using System.Text; using System.Threading; using GemClientLib;
static class StripTest
{
    static int ok, bad; static GemClient c; static long took;
    static void Ck(string n, bool b, GemResult r = null) { if (b) ok++; else { bad++; Console.WriteLine("FAIL " + n + (r == null ? "" : " / ok=" + r.Ok + " / " + r.Error)); } }
    static string T(object o) { return Convert.ToString(o, CultureInfo.InvariantCulture); }
    static bool At(GemResult r, string k, string v) { return T(r.Get("attrs", k)) == v; }
    static bool No(GemResult r) { return !r.Ok && !string.IsNullOrEmpty(r.Error); }
    static GemResult Timed(Func<GemResult> f) { var w = Stopwatch.StartNew(); var r = f(); took = w.ElapsedMilliseconds; return r; }
    static bool Ready(int ms) { for (var w = Stopwatch.StartNew(); w.ElapsedMilliseconds < ms; Thread.Sleep(50)) { var s = c.Status(); if (s.Ok && true.Equals(s.Get("communicating")) && T(s.Get("controlCode")) == "5") return true; } return false; }
    static int Main(string[] a)
    {
        Console.OutputEncoding = new UTF8Encoding(false); int port; bool dll = !int.TryParse(a[0], out port); GemResult r; c = new GemClient(); if (dll) { r = c.Start(a[0]); Ck("시작", r.Ok, r); } else c.Start(port);
        Ck("온라인", Ready(10000));
        r = c.LotInfo("OK1"); Ck("스트립 정보", r.Ok && T(r.Get("ack")) == "0" && T(r.Get("id")) == "OK1" && At(r, "Lot_No", "LOT-OK1") && At(r, "Dcc", "D1") && At(r, "Operation_Code", "1000"), r);
        r = c.MapDownload("OK1"); var g = r.Get("attrs", "CellGrade") as object[]; Ck("맵 받기", r.Ok && At(r, "Rows", "2") && At(r, "Columns", "3") && At(r, "OriginLocation", "2") && g != null && g.Length == 6 && T(g[3]) == "2", r);
        r = c.MapUpload("OK1", "1000", 2, 2, 3, 1, "1A0101"); Ck("맵 보내기", r.Ok && T(r.Get("ack")) == "0", r);
        r = c.LotInfo("NO"); Ck("스트립 정보를 서버가 거절: Ok는 true, ack 1", r.Ok && T(r.Get("ack")) == "1", r); r = c.MapUpload("NO", "1000", 2, 2, 3, 1, "110101"); Ck("맵 보내기를 서버가 거절: Ok는 true, ack 1", r.Ok && T(r.Get("ack")) == "1", r);
        r = Timed(() => c.LotInfo("QUIET")); Ck("서버가 답하지 않음: T3 뒤에 오류", No(r) && r.Error.Contains("T3") && took > 2500 && took < 4500, r);
        foreach (var s in new[] { "ABORT", "EMPTY", "SHAPE" }) { r = c.LotInfo(s); Ck(s, No(r), r); r = c.MapDownload(s); Ck(s, No(r), r); r = c.MapUpload(s, "1000", 2, 2, 3, 1, "110101"); Ck(s, No(r), r); }
        r = c.MapUpload("BADSEND", "1000", 2, 2, 2, 1, "111"); Ck("칸 수가 다름: 보내지 않고 오류", No(r) && r.Error.Contains("2x2 / 3"), r); r = c.MapUpload("BADSEND", "1000", 2, 0, 3, 1, ""); Ck("행이 0", No(r), r); r = c.MapUpload("BADSEND", "1000", 2, -1, 3, 1, "111"); Ck("행이 음수", No(r), r); r = c.MapUpload("BADSEND", "1000", 300, 1, 3, 1, "111"); Ck("원점 번호가 300", No(r), r);
        var b = new StringBuilder(); for (int i = 0; i < 5200; i++) b.Append(i % 3 == 0 ? '1' : '0'); var big = b.ToString(); r = c.MapDownload("BIG"); g = r.Get("attrs", "CellGrade") as object[]; Ck("5200칸 맵 받기", r.Ok && g != null && g.Length == 5200 && T(g[5199]) == "1", r);
        r = c.MapUpload("BIG", "1000", 2, 40, 130, 1, big); Ck("5200칸 맵 보내기", r.Ok && T(r.Get("ack")) == "0", r); r = c.MapUpload("ECHO", "1000", 2, 40, 130, 1, big); Ck("서버가 받은 맵을 답에 그대로 돌려줌", r.Ok && T(r.Get("ack")) == "0", r);
        int mixed = 0; var w = new List<Thread>(); for (int i = 0; i < 8; i++) { string s = "P" + i; var t = new Thread(() => { var x = c.LotInfo(s); if (!x.Ok || T(x.Get("attrs", "Lot_No")) != "LOT-" + s) Interlocked.Increment(ref mixed); }); t.Start(); w.Add(t); } foreach (var t in w) t.Join(); Ck("8개를 한꺼번에: 답이 뒤섞이지 않음", mixed == 0);
        r = c.Online(false); Ck("오프라인", r.Ok, r); r = Timed(() => c.LotInfo("OFF")); Ck("오프라인일 때 스트립 정보", No(r) && took < 500, r); r = Timed(() => c.MapUpload("OFF", "1000", 2, 2, 3, 1, "110101")); Ck("오프라인일 때 맵 보내기", No(r) && took < 500, r); c.Online(true); Ck("다시 온라인", Ready(5000)); r = c.LotInfo("OK2"); Ck("다시 온라인이 된 뒤", r.Ok && At(r, "Lot_No", "LOT-OK2"), r);
        r = Timed(() => c.LotInfo("CUT")); Ck("답을 기다리는 중에 서버가 끊음", No(r) && took < 1500, r); r = c.MapDownload("OFF"); Ck("서버와 끊긴 동안", No(r), r); Ck("다시 붙음", Ready(8000)); r = c.MapDownload("OK3"); Ck("다시 붙은 뒤", r.Ok && At(r, "Columns", "3"), r);
        GemResult last = null; long wait = 0; var l = new Thread(() => { var x = Stopwatch.StartNew(); last = c.LotInfo("LAST"); wait = x.ElapsedMilliseconds; }); l.Start();
        if (dll) { Thread.Sleep(300); var x = Stopwatch.StartNew(); c.Dispose(); Ck("답을 기다리는 중에 Dispose", x.ElapsedMilliseconds < 4000); bool back = l.Join(10000); Ck("기다리던 호출도 오류로 돌아옴", back && No(last) && wait < 4500, last); r = c.LotInfo("OFF"); Ck("끝낸 뒤의 호출", No(r), r); }
        else { bool back = l.Join(10000); Ck("답을 기다리는 중에 GemDriver.exe 가 끝남", back && No(last) && wait < 2500, last); r = Timed(() => c.MapUpload("OFF", "1000", 2, 2, 3, 1, "110101")); Ck("GemDriver.exe 가 없을 때", No(r) && took < 500, r); c.Dispose(); }
        Console.WriteLine(ok + " 통과, " + bad + " 실패"); return bad > 0 ? 1 : 0;
    }
}
