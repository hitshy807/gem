// 설정 파일, 저장 상태(재시작해도 유지되는 값), 로그 파일
#pragma once
#include "link.hpp"

namespace gem {

struct VarDef { int64 id = -1; std::string name, type = "A", unit, builtin; Json value, limitMin, limitMax; int64 limitEvent = 0; Fmt fmt = Fmt::A; }; // limitEvent: 한계값 감시(S2F45)를 허용할 때 보고할 이벤트
struct EcDef { int64 id = -1; std::string name, type = "U4", unit, builtin; Json min, max, value; Fmt fmt = Fmt::U4; };
struct EventDef { int64 id = -1; std::string name, builtin; };
struct AlarmDef { int64 id = -1; std::string text; int category = 0; int64 setEvent = 0, clearEvent = 0; bool enabled = false; };
struct CommandDef { std::string name; std::vector<std::string> parameters; };

struct PortDef { int id = 0; bool inService = true, automatic = false; std::string location; };
struct BufferDef { std::string id, type = "Process"; int capacity = 1; };
struct Gem300Config // 300mm 웨이퍼 장비용 기능(GEM300)
{
    bool enabled = false;
    int varBase = 30000, eventBase = 30000; std::map<std::string, int64> variableIds, eventIds; // 변수·이벤트 번호. 따로 정하지 않으면 시작 번호부터 차례로 붙는다. 고객사 사양서 번호로 바꾸려면 이름별로 적는다. 예: "variableIds": { "CarrierID": 5006 }
    std::vector<PortDef> loadPorts; std::vector<BufferDef> buffers;                          // buffers는 장비 안에 캐리어 보관 칸이 있을 때만
    std::vector<std::string> locations, eptModules = { "EQ" };                               // 장비 안에서 기판이 머무는 자리, 가동 상태를 따로 보고할 단위
    int slots = 25, maxProcessJobs = 50, maxControlJobs = 20, activeControlJobs = 1;
    int listOrder = 3;            // ProcessOrderMgmt에서 "적힌 순서대로"를 뜻하는 번호. 나머지 번호는 먼저 도착한 순서대로
    bool needControlJob = true;   // false면 컨트롤 잡 없이 프로세스 잡만으로 진행
    bool confirmJobs = true;      // 서버가 잡을 만들 때 장비 프로그램에 먼저 물어본다
    bool checkRecipe = true;      // 레시피가 없으면 잡을 거절한다
    bool acceptInLocal = false;   // Local 상태에서도 서버의 작업 요청을 받을지
    bool programSelects = false;  // 대기 중인 컨트롤 잡을 장비 프로그램이 골라야(cjCommand select) 시작한다. false면 들어온 순서대로 스스로 고른다
    bool programStarts = false;   // 준비가 끝난 프로세스 잡은 장비 프로그램이 처리를 시작했다고 알려야(pjState processing) 처리 중이 된다
    bool startBeforeSlotMap = false; // 캐리어 번호만 확인되면 슬롯을 읽기 전이라도 잡을 시작한다(보관 칸에서 꺼낸 뒤에 슬롯을 읽는 장비)
    std::map<std::string, int64> vars, events; // 이름 → 번호 (프로그램이 채운다)
};

struct XgemConfig // XGEM과 이름이 같은 함수(xgem 폴더)만 쓰는 설정
{
    bool askOffline = false, askOnline = false, recipeFiles = false, namedParameters = false, verifyControlJobs = false, autoSelect = false, connectAtStart = false;
    std::string recipeFolder = "XWork\\Recipe", recipeSeparator = "\\", codeType = "U2"; std::vector<std::string> messages, oneWay;
};

/// 설정 파일의 글자를 UTF-8로. 메모장에서 ANSI(이 PC의 문자 코드)나 유니코드로 저장한 것도 읽는다
std::string decoded(std::string t);

struct Config
{
    // 통신
    std::string transport = "hsms"; // hsms(이더넷) 또는 secs1(직렬)
    std::string mode = "passive", ip = "0.0.0.0"; int port = 5000, deviceId = 0; bool checkDeviceId = true;
    int t3 = 45, t5 = 10, t6 = 5, t7 = 10, t8 = 5, linktest = 60, commDelay = 10;
    std::string comPort = "COM1"; int baud = 9600, t1Ms = 500, t4 = 45, retry = 3; double t2 = 10; bool multiBlockInquire = true; // secs1 전용
    // 장비
    std::string model = "MODEL", softwareRevision = "1.0", idFormat = "U4";
    std::string initialControl = "online", onlineMode = "remote"; // online/offline, remote/local
    bool onlineCheck = true;      // 온라인 전환 때 S1F1로 서버를 확인할지. false면 통신이 열리는 즉시 온라인
    std::string clockFormat = "yyyyMMddHHmmssff"; bool setSystemClock = false;
    // 내부 접속(장비 프로그램용)
    int apiPort = 5100, hostReplySeconds = 20;
    // 레시피
    std::string recipeDir = "recipe", recipeBodyFormat = "B"; bool allowHostRecipeDelete = true; int64 recipeMaxBytes = 16000000;
    // 통신이 끊긴 동안의 보고 저장. 고객사 서버가 S6F23을 지원할 때만 켠다.
    bool spoolEnabled = false, spoolOverwrite = false; int spoolMax = 10000, spoolMaxTransmit = 0;
    Gem300Config gem300;
    // 로그
    std::string logDir = "log", dataDir = "data"; int logDays = 60, logMaxLines = 300;
    std::vector<std::string> passthrough; // 장비 프로그램이 직접 답할 메시지, 예: "S2F21"
    std::vector<std::string> askFirst;    // 실행하기 전에 장비 프로그램에 물어볼 서버 요청. S1F15 S1F17 S2F15 S3F17 S3F25 S3F27 S14F19 S16F5 S16F23 S16F25 S16F27 S16F29 중에서
    XgemConfig xgem;
    std::vector<VarDef> variables; std::vector<EcDef> constants; std::vector<EventDef> events; std::vector<AlarmDef> alarms; std::vector<CommandDef> commands;
    Fmt idFmt = Fmt::U4, recipeFmt = Fmt::B;

    static std::shared_ptr<Config> load(const std::string& path); // 틀린 곳이 있으면 모두 모아서 Error
    std::string key() const;      // 같은 포트를 쓰는 드라이버가 두 개 뜨지 않게 하는 이름
};

/// 고객사 서버가 정한 보고 설정. 정전·재시작 뒤에도 유지한다.
struct SavedState
{
    std::map<int64, std::vector<int64> > reports, links; std::vector<int64> events, alarms; bool alarmsInitialized = false; std::map<int64, std::string> constants; // constants: SECS 바이트
    std::map<int, std::vector<int> > spool; bool spoolDefined = false; std::map<int64, std::map<int, std::pair<double, double> > > limits; // 변수 → 한계 번호 → 위, 아래
    std::map<int, std::pair<bool, bool> > ports; // 로드포트 → 사용 중, 자동 반송
    static SavedState load(const std::string& file, const std::function<void(const std::string&)>& log);
    void save(const std::string& file) const;
};

/// 날짜별 로그. 쓰기는 별도 스레드에서 해서 통신을 늦추지 않는다.
class FileLog
{
    Queue<std::string> q{ 50000 }; const std::string dir; const int days; const bool echo; std::atomic<int64> lost{ 0 }; std::string day; HANDLE file = INVALID_HANDLE_VALUE; Signal ended; std::thread th; void loop(); bool put(const std::string& s); void clean();
public:
    FileLog(const std::string& dir, int days, bool echo); ~FileLog() { stop(INFINITE); }
    void write(const std::string& s); bool stop(int64 ms = 5000);  // stop: 남은 것을 쓰고 끝낸다. 디스크가 응답하지 않아 시간 안에 끝나지 않으면 false이고, 그때는 이 객체를 지우면 안 된다
};

} // namespace gem
