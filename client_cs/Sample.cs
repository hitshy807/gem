// 사용 예(C#): sample_cs.exe [포트]
using System;
using System.Collections.Generic;
using System.Text;
using System.Threading;
using GemClientLib;

static class Sample
{
    static int Main(string[] a)
    {
        Console.OutputEncoding = Encoding.UTF8; bool stop = false;
        using (GemClient g = new GemClient())
        {
            g.ConnectionChanged += delegate(bool on) { Console.WriteLine(on ? "GemDriver 연결" : "GemDriver 끊김"); };
            g.Received += delegate(GemEvent e)
            {
                switch (e.Type)
                {
                    case "command":
                        Console.WriteLine("서버 명령: " + e.Name); g.Reply(e, 0);                          // 0 = 수락
                        if (e.Name == "START") g.SendEvent(1000, new Dictionary<int, object> { { 1001, e.Param("LOTID") } });
                        break;
                    case "recipeReceived": Console.WriteLine("레시피 받음: " + e.Text("ppid")); break;
                    case "terminal": string t = Convert.ToString(e.Array("text")[0]); Console.WriteLine("서버 메시지: " + t); if (t == "QUIT") stop = true; break;
                    case "control": Console.WriteLine("제어 상태: " + e.Text("state")); break;
                }
            };
            g.Start(a.Length > 0 ? int.Parse(a[0]) : 5100);
            for (int i = 0; i < 600 && !stop; i++)
            {
                if (i == 30)
                {
                    GemResult r = g.Set(new Dictionary<int, object> { { 1101, "STRIP-001" }, { 6, 3 } }); Console.WriteLine("값 설정 " + (r.Ok ? "성공" : r.Error));
                    g.Alarm(10101, true); g.Alarm(10101, false);
                    r = g.MapUpload("STRIP-001", "OP10", 2, 2, 3, 1, "110111"); Console.WriteLine("맵 올리기 " + (r.Ok ? "성공 ack=" + r.Get("ack") : r.Error));
                }
                Thread.Sleep(100);
            }
        }
        return stop ? 0 : 1;
    }
}
