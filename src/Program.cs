using System;
using System.IO;
using System.Linq;
using System.Threading;

namespace GemDriver
{
    static class Program
    {
        static int Main(string[] a)
        {
            Console.OutputEncoding = System.Text.Encoding.UTF8;
            string path = Path.GetFullPath(a.Length > 0 && !a[0].StartsWith("--") ? a[0] : a.Length > 1 ? a[1] : Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "gem_config.json"));
            GemConfig c;
            try { c = GemConfig.Load(path); }
            catch (Exception e) { Console.Error.WriteLine("설정을 읽을 수 없습니다: " + path + "\r\n" + e.Message); return 2; }
            if (a.Length > 0 && a[0] == "--check") { Console.WriteLine("설정 정상: 변수 " + c.variables.Count + ", 이벤트 " + c.events.Count + ", 알람 " + c.alarms.Count); return 0; }
            if (a.Length > 0 && a[0] == "--list") // 고객사 사양서에 넣을 번호표(쉼표로 나눈 표)
            {
                Console.WriteLine("구분,번호,이름,형식,단위"); foreach (var v in c.variables.OrderBy(v => v.id)) Console.WriteLine("변수," + v.id + "," + v.name + "," + v.type + "," + v.unit); foreach (var v in c.constants.OrderBy(v => v.id)) Console.WriteLine("상수," + v.id + "," + v.name + "," + v.type + "," + v.unit);
                foreach (var v in c.events.OrderBy(v => v.id)) Console.WriteLine("이벤트," + v.id + "," + v.name + ",,"); foreach (var v in c.alarms.OrderBy(v => v.id)) Console.WriteLine("알람," + v.id + "," + v.text + ",,"); return 0;
            }
            bool mine; string key = "Local\\GemDriver_" + (c.transport == "secs1" ? c.comPort.Replace('\\', '_') : c.ip.Replace('.', '_') + "_" + c.port);
            using (new Mutex(true, key, out mine))
            {
                if (!mine) { Console.Error.WriteLine("이미 실행 중입니다."); return 3; }
                using (var log = new FileLog(c.logDir, c.logDays, true))
                {
                    AppDomain.CurrentDomain.UnhandledException += (s, e) => { log.Write("치명적 오류: " + e.ExceptionObject); log.Dispose(); };
                    try
                    {
                        using (var gem = new GemEquipment(c, log))
                        using (var gw = new Gateway(gem, c.apiPort, log))
                        {
                            var quit = new ManualResetEvent(false); Console.CancelKeyPress += (s, e) => { e.Cancel = true; quit.Set(); };
                            gem.Start(); log.Write("시작: 서버용 " + (c.transport == "secs1" ? "직렬 " + c.comPort + " " + c.baud + "bps" : "포트 " + gem.Port + " (" + c.mode + ")") + (c.gem300.enabled ? ", GEM300 사용" : "") + ", 장비 프로그램용 포트 " + gw.Port + ". 끝내려면 Ctrl+C");
                            quit.WaitOne(); log.Write("종료");
                        }
                    }
                    catch (Exception e) { log.Write("시작 실패: " + e.Message); return 1; }
                }
            }
            return 0;
        }
    }
}
