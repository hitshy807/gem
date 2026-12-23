// 설정 파일과 저장 상태(재시작해도 유지되는 값)
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Web.Script.Serialization;

namespace GemDriver
{
    public static class Json
    {
        public static JavaScriptSerializer New() { return new JavaScriptSerializer { MaxJsonLength = int.MaxValue, RecursionLimit = 200 }; }
        public static object Parse(string s) { return New().DeserializeObject(s); }
        public static T Parse<T>(string s) { return New().Deserialize<T>(s); }
        public static string Text(object o) { return New().Serialize(o); }
    }

    public sealed class VarDef { public long id; public string name = "", type = "A", unit = "", builtin = ""; public object value, limitMin, limitMax; public long limitEvent; /* 한계값 감시(S2F45)를 허용할 때 보고할 이벤트 */ }
    public sealed class EcDef { public long id; public string name = "", type = "U4", unit = "", builtin = ""; public object min, max, value; }
    public sealed class EventDef { public long id; public string name = "", builtin = ""; }
    public sealed class AlarmDef { public long id; public string text = ""; public int category; public long setEvent, clearEvent; public bool enabled; }
    public sealed class CommandDef { public string name = ""; public string[] parameters = new string[0]; }

    public sealed class GemConfig
    {
        // 통신
        public string transport = "hsms"; // hsms(이더넷) 또는 secs1(직렬)
        public string mode = "passive", ip = "0.0.0.0"; public int port = 5000; public int deviceId = 0; public bool checkDeviceId = true;
        public int t3 = 45, t5 = 10, t6 = 5, t7 = 10, t8 = 5, linktest = 60, commDelay = 10;
        public string comPort = "COM1"; public int baud = 9600, t1Ms = 500, t4 = 45, retry = 3; public double t2 = 10; public bool multiBlockInquire = true; // secs1 전용
        // 장비
        public string model = "MODEL", softwareRevision = "1.0", idFormat = "U4";
        public string initialControl = "online", onlineMode = "remote"; // online/offline, remote/local
        public bool onlineCheck = true; // 온라인 전환 때 S1F1로 서버를 확인할지. false면 통신이 열리는 즉시 온라인
        public string clockFormat = "yyyyMMddHHmmssff"; public bool setSystemClock = false;
        // 내부 접속(장비 프로그램용)
        public int apiPort = 5100; public int hostReplySeconds = 20;
        // 레시피
        public string recipeDir = "recipe", recipeBodyFormat = "B"; public bool allowHostRecipeDelete = true; public int recipeMaxBytes = 16000000;
        // 통신이 끊긴 동안의 보고 저장. 고객사 서버가 S6F23을 지원할 때만 켠다.
        public bool spoolEnabled = false, spoolOverwrite = false; public int spoolMax = 10000, spoolMaxTransmit = 0;
        // 300mm 웨이퍼 장비용 기능(GEM300)
        public Gem300Config gem300 = new Gem300Config();
        // 로그
        public string logDir = "log", dataDir = "data"; public int logDays = 60, logMaxLines = 300;
        public string[] passthrough = new string[0]; // 장비 프로그램이 직접 답할 메시지, 예: "S2F21"
        public List<VarDef> variables = new List<VarDef>(); public List<EcDef> constants = new List<EcDef>();
        public List<EventDef> events = new List<EventDef>(); public List<AlarmDef> alarms = new List<AlarmDef>(); public List<CommandDef> commands = new List<CommandDef>();

        public static GemConfig Load(string path)
        {
            var c = Json.Parse<GemConfig>(File.ReadAllText(path, Encoding.UTF8)); string dir = Path.GetDirectoryName(Path.GetFullPath(path));
            c.recipeDir = Path.Combine(dir, c.recipeDir); c.logDir = Path.Combine(dir, c.logDir); c.dataDir = Path.Combine(dir, c.dataDir);
            Gem300.Register(c); c.Check(); return c;
        }
        // 값을 드라이버가 채우는 변수와, 드라이버가 스스로 내는 이벤트
        public static readonly string[] VarBuiltins = { "clock", "controlState", "previousControlState", "model", "softwareRevision", "eventsEnabled", "alarmsEnabled", "alarmsSet", "alarmId", "spoolCount", "spoolTotal", "spoolStart", "spoolFull", "recipeName", "recipeChange", "changedConstant", "limitVariable", "eventLimit", "transitionType" };
        public static readonly string[] EventBuiltins = { "offline", "local", "remote", "recipeChanged", "constantChanged" };
        public void Check()
        {
            var err = new List<string>();
            Action<string, IEnumerable<long>> dup = (n, ids) => { foreach (var g in ids.GroupBy(x => x).Where(g => g.Count() > 1)) err.Add(n + " 번호 중복: " + g.Key); };
            dup("변수/상수", variables.Select(v => v.id).Concat(constants.Select(v => v.id))); dup("이벤트", events.Select(v => v.id)); dup("알람", alarms.Select(v => v.id));
            Fmt f;
            if (!Enum.TryParse(idFormat, out f)) err.Add("idFormat 오류: " + idFormat);
            if (!Enum.TryParse(recipeBodyFormat, out f)) err.Add("recipeBodyFormat 오류: " + recipeBodyFormat);
            foreach (var v in variables) { if (!Enum.TryParse(v.type, out f)) err.Add("변수 " + v.id + " 형식 오류: " + v.type); else if (v.value != null) Try(err, "변수 " + v.id, f, v.value); }
            foreach (var v in constants) { if (!Enum.TryParse(v.type, out f)) err.Add("상수 " + v.id + " 형식 오류: " + v.type); else Try(err, "상수 " + v.id, f, v.value); }
            foreach (var v in variables) if (v.builtin != "" && !v.builtin.StartsWith("g300:") && !VarBuiltins.Contains(v.builtin)) err.Add("변수 " + v.id + "의 builtin을 모름: " + v.builtin);
            foreach (var e in events) if (e.builtin != "" && !EventBuiltins.Contains(e.builtin)) err.Add("이벤트 " + e.id + "의 builtin을 모름: " + e.builtin);
            if (transport != "hsms" && transport != "secs1") err.Add("transport는 hsms 또는 secs1");
            if (mode != "passive" && mode != "active") err.Add("mode는 passive 또는 active");
            if (deviceId < 0 || deviceId > 32767) err.Add("deviceId는 0~32767");
            var ev = new HashSet<long>(events.Select(e => e.id));
            foreach (var a in alarms) foreach (long e in new[] { a.setEvent, a.clearEvent }) if (e != 0 && !ev.Contains(e)) err.Add("알람 " + a.id + "의 이벤트 " + e + " 없음");
            foreach (var v in variables.Where(v => v.limitEvent != 0)) { if (!ev.Contains(v.limitEvent)) err.Add("변수 " + v.id + "의 limitEvent " + v.limitEvent + " 없음"); if (Enum.TryParse(v.type, out f) && (f == Fmt.L || f == Fmt.A || f == Fmt.B || f == Fmt.BL || f == Fmt.J || f == Fmt.W)) err.Add("변수 " + v.id + ": 숫자 변수만 한계값을 감시할 수 있음"); }
            gem300.Check(err);
            if (err.Count > 0) throw new InvalidDataException("설정 오류\r\n - " + string.Join("\r\n - ", err));
        }
        static void Try(List<string> err, string who, Fmt f, object v) { try { Item.Make(f, v); } catch (Exception e) { err.Add(who + " 값 오류: " + e.Message); } }
        public SecsISettings SecsI() { return new SecsISettings { Port = comPort, Baud = baud, DeviceId = (ushort)deviceId, CheckDeviceId = checkDeviceId, T1 = t1Ms, T2 = (int)(t2 * 1000), T3 = t3 * 1000, T4 = t4 * 1000, Retry = retry }; }
        public HsmsSettings Hsms()
        {
            return new HsmsSettings { Active = mode == "active", Ip = ip, Port = port, DeviceId = (ushort)deviceId, CheckDeviceId = checkDeviceId,
                T3 = t3 * 1000, T5 = t5 * 1000, T6 = t6 * 1000, T7 = t7 * 1000, T8 = t8 * 1000, LinktestMs = linktest * 1000 };
        }
    }

    /// <summary>고객사 서버가 정한 보고 설정. 정전·재시작 뒤에도 유지한다.</summary>
    public sealed class SavedState
    {
        public Dictionary<string, long[]> reports = new Dictionary<string, long[]>(), links = new Dictionary<string, long[]>();
        public List<long> events = new List<long>(), alarms = new List<long>(); public bool alarmsInitialized;
        public Dictionary<string, string> constants = new Dictionary<string, string>(); // SECS 바이트(base64)
        public Dictionary<string, int[]> spool = new Dictionary<string, int[]>(); public bool spoolDefined;
        public Dictionary<string, Dictionary<string, double[]>> limits = new Dictionary<string, Dictionary<string, double[]>>(); // 변수 → 한계 번호 → [위, 아래]
        public Dictionary<string, bool[]> ports = new Dictionary<string, bool[]>(); // 로드포트 → [사용 중, 자동 반송]

        public static SavedState Load(string file, Action<string> log)
        {
            foreach (var f in new[] { file, file + ".bak" })
                if (File.Exists(f)) try { var s = Json.Parse<SavedState>(File.ReadAllText(f, Encoding.UTF8)); if (s != null) return s; } catch (Exception e) { log("저장 상태 읽기 실패 " + f + ": " + e.Message); }
            return new SavedState();
        }
        public void Save(string file)
        {
            string t = file + ".tmp"; var b = Encoding.UTF8.GetBytes(Json.Text(this));
            using (var fs = new FileStream(t, FileMode.Create)) { fs.Write(b, 0, b.Length); fs.Flush(true); }
            if (File.Exists(file)) File.Replace(t, file, file + ".bak"); else File.Move(t, file);
        }
    }

    /// <summary>날짜별 로그. 쓰기는 별도 스레드에서 해서 통신을 늦추지 않는다.</summary>
    public sealed class FileLog : IDisposable
    {
        readonly System.Collections.Concurrent.BlockingCollection<string> q = new System.Collections.Concurrent.BlockingCollection<string>(50000);
        readonly System.Threading.Thread th; readonly string dir; readonly int days; readonly bool echo; long lost;
        public FileLog(string dir, int days, bool echo)
        {
            this.dir = dir; this.days = days; this.echo = echo; Directory.CreateDirectory(dir);
            th = new System.Threading.Thread(Loop) { IsBackground = true, Name = "log" }; th.Start();
        }
        public void Write(string s) { try { if (!q.TryAdd(DateTime.Now.ToString("HH:mm:ss.fff ") + s)) System.Threading.Interlocked.Increment(ref lost); } catch (InvalidOperationException) { } }
        void Loop()
        {
            string day = null; StreamWriter w = null;
            foreach (var s in q.GetConsumingEnumerable())
            {
                try
                {
                    string d = DateTime.Now.ToString("yyyyMMdd");
                    if (d != day) { if (w != null) w.Dispose(); w = new StreamWriter(new FileStream(Path.Combine(dir, "GEM_" + d + ".log"), FileMode.Append, FileAccess.Write, FileShare.ReadWrite), new UTF8Encoding(false)); day = d; Clean(); }
                    long n = System.Threading.Interlocked.Exchange(ref lost, 0); if (n > 0) w.WriteLine("(로그 " + n + "건 유실)");
                    w.WriteLine(s); if (q.Count == 0) w.Flush();
                    if (echo) Console.WriteLine(s.Length > 300 ? s.Substring(0, 300) + " ..." : s);
                }
                catch (Exception) { day = null; System.Threading.Thread.Sleep(200); } // 디스크 문제로 통신을 멈추지 않는다
            }
            if (w != null) try { w.Dispose(); } catch { }
        }
        void Clean()
        {
            foreach (var f in Directory.GetFiles(dir, "GEM_????????.log"))
            {
                DateTime t; string n = Path.GetFileNameWithoutExtension(f).Substring(4);
                if (DateTime.TryParseExact(n, "yyyyMMdd", null, System.Globalization.DateTimeStyles.None, out t) && t < DateTime.Today.AddDays(-days)) try { File.Delete(f); } catch { }
            }
        }
        public void Dispose() { q.CompleteAdding(); th.Join(3000); }
    }
}
