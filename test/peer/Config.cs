// 시험용: JSON과 설정 파일의 모양. 시험이 설정을 바꿔 파일로 쓰고 GemDriver.exe에 넘긴다
using System;
using System.Collections.Generic;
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

    public sealed class PortDef { public int id = 0; public bool inService = true, auto = false; public string location = ""; }
    public sealed class BufferDef { public string id = "", type = "Process"; public int capacity = 1; }
    public sealed class Gem300Config
    {
        public bool enabled = false; public int varBase = 30000, eventBase = 30000; public Dictionary<string, int> variableIds = new Dictionary<string, int>(), eventIds = new Dictionary<string, int>(); public List<PortDef> loadPorts = new List<PortDef>(); public List<BufferDef> buffers = new List<BufferDef>(); public string[] locations = new string[0], eptModules = { "EQ" };
        public int slots = 25, maxProcessJobs = 50, maxControlJobs = 20, activeControlJobs = 1, listOrder = 3; public bool needControlJob = true, confirmJobs = true, checkRecipe = true, acceptInLocal = false;
    }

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
    }
}
