// GEM 장비 동작: 통신/제어 상태, 변수, 보고, 알람, 원격 명령, 레시피, 시계, 저장 후 재전송, 추적, 한계값
#pragma once
#include "config.hpp"
#include "gem300.hpp"

#include <unordered_map>

namespace gem {

enum class Control { EquipmentOffline = 1, AttemptOnline = 2, HostOffline = 3, OnlineLocal = 4, OnlineRemote = 5 };
const char* nameOf(Control c);

/// 이벤트와 함께 보낼 값. 이미 만든 항목이거나, 변수 형식에 맞춰 바꿀 값
struct Val
{
    Item item; Json json;
    Val(const Item& i) : item(i) {} Val(const Json& j) : json(j) {} Val(int v) : json(v) {} Val(int64 v) : json(v) {} Val(bool v) : json(v) {} Val(const std::string& v) : json(v) {} Val(const char* v) : json(v) {}
    Item as(Fmt f) const { return item ? item : json.isObject() ? Item::fromJson(json) : Item::make(f, json); }
};
typedef std::vector<std::pair<int64, Val> > Values;

/// 장비 프로그램의 답을 기다리는 서버 요청. 한 번만 답할 수 있고 시간이 지나면 자동으로 답한다.
struct HostRequest
{
    enum Kind { Command, Passthrough, Ask } kind = Ask; std::string name; std::vector<std::pair<std::string, Item> > params; Message message;
    Json data;                                              // Ask: 장비 프로그램에 물어볼 내용
    std::string text; std::vector<Json> errors;             // 장비 프로그램이 답할 때 붙인 이유
    std::function<void(int, const Item&)> answer; std::atomic<bool> done{ false }; Timers* timers = 0; std::atomic<int64> timer{ 0 };
    bool reply(int code, const Item& body = Item()) { if (done.exchange(true)) return false; if (timers) timers->cancel(timer); answer(code, body); return true; }
};
typedef std::shared_ptr<HostRequest> HostRequestP;

/// 보내지 못한 보고를 파일에 쌓는다. 파일 구조: [길이4][S][F][본문]... 앞에서 읽은 위치는 별도 파일
class Spool
{
    const std::string posFile; const int max; const bool overwrite; std::recursive_mutex sync; std::deque<int64> index; HANDLE h; int64 head = 0;
    int64 length(); void read(int64 at, char* b, std::size_t n); void write(int64 at, const std::string& b, bool sure = true); void cut(int64 n); void savePos(int64 p); void compact();
public:
    Spool(const std::string& file, int max, bool overwrite, const std::function<void(const std::string&)>& log); ~Spool(); Spool(const Spool&) = delete; Spool& operator=(const Spool&) = delete;
    int count(); bool add(int s, int f, const std::string& body, bool sure = true); void settle(); bool peek(int& s, int& f, std::string& body, int at = 0); void pop(); void clear();
};

class Equipment
{
public:
    Equipment(const std::shared_ptr<Config>& c, FileLog& log, Threads& t); ~Equipment();
    void start(); void stop();                                                 // stop은 끝내라고 알리기만 한다. 지우려면 그 뒤에 t.join()으로 스레드가 모두 끝난 것을 확인한다
    void flush(int64 ms);                                                      // 부르기 전에 받아 둔 보고와 답을 다 보낼 때까지 기다린다. 연결되어 있지 않으면 바로 돌아온다. 못 보낸 보고는 stop이 저장한다
    // 장비 프로그램에 알리는 일. start 전에 정한다
    std::function<bool()> hasProgram = [] { return true; };                   // 접속한 장비 프로그램이 있는지
    std::function<void(const HostRequestP&)> onHostRequest;                    // 원격 명령, 통과 메시지, 물어볼 일
    std::function<void(const std::string&, const Json&)> onNotify;             // 그 밖의 알림

    // ---- 장비 프로그램이 부르는 기능. 틀린 값이면 Error, 서버와의 통신 실패는 RequestError ----
    Json status(); Control control(); bool online(); int port();
    void goOnline(); void goOffline(); void goHostOffline(); void setRemote(bool remote);
    void useNetwork(bool on); bool networkOn() const { return network; }       // 통신을 켜고 끈다. 끄면 서버와 연결을 끊고, 다시 켤 때까지 연결하지 않는다. start 전에 꺼 두면 꺼진 채로 시작한다. 켤 때 포트를 열 수 없으면 Error
    void changeNetwork(const std::function<void(Config&)>& edit);              // 통신을 꺼 둔 동안에 주소와 시간 설정을 바꾼다. HSMS만 된다
    Json describe();                                                           // 정의된 변수, 상수, 이벤트, 알람의 목록
    int switchEvents(std::vector<int64> ids, bool on); int switchAlarms(std::vector<int64> ids, bool on); // 서버로 보고할지. 번호가 없으면 전체, 모르는 번호가 있으면 아무것도 바꾸지 않고 1
    void setValue(int64 id, const Val& v); Item getValue(int64 id);
    bool sendEvent(int64 ceid, const Values& v);                               // 값은 부르는 순간의 것으로 고정된다. 서버가 켜지 않은 이벤트는 보내지 않고 false
    bool setAlarm(int64 id, bool on, const std::string* text = 0);             // 상태가 바뀔 때만 보고한다
    Message request(int s, int f, const Item& body); void send(int s, int f, const Item& body);
    std::vector<std::string> recipeNames(); int uploadRecipe(const std::string& pp); int uploadFormatted(const std::string& pp); bool requestRecipe(const std::string& pp, bool formatted);
    void saveFormattedLocal(const std::string& pp, const Json& commands); void recipeChanged(const std::string& pp, int status, const std::string& wide = ""); void changeConstant(int64 id, const Json& v, bool dry = false); // dry: 넣을 수 있는 값인지만 본다

    // ---- GEM300 부분이 쓰는 기능 ----
    std::recursive_mutex sync; std::unique_ptr<Gem300> g300; SavedState saved;
    void hold(); void release();                                               // 서버 요청을 처리하면서 난 이벤트는 답을 보낸 뒤에 나가게 한다. 그동안 난 다른 이벤트도 순서대로 뒤에 붙는다
    void replyTo(const Message& m, const Item& body) { link->reply(m, m.function + 1, body); } void refuse(const Message& m) { link->reply(m, 0, Item()); }
    void askProgram(const std::string& what, const Json& data, const std::function<void(int, HostRequest&)>& answer); // 답이 없거나 접속한 프로그램이 없으면 코드 2
    bool asks(const Message& m) const; void askFirst(const Message& m, const std::string& what, const Json& data, const std::function<void(int, HostRequest&)>& next); // 설정의 askFirst에 있는 메시지면 물어보고, 아니면 바로 코드 0으로 이어서 한다
    void notify(const std::string& what, const Json& d); void say(const std::string& s) { log.write(s); }
    std::string clockText(); bool hasEvent(int64 id) const { return evs.count(id) != 0; } Item idItem(int64 id) const { return Item::make(cfg->idFmt, Json(id)); } void saveNow(); bool recipeExists(const std::string& n);
    static std::string ascii(const std::string& s);                            // 오류 설명용: 영문 80자까지
    static bool nameOk(const std::string& n);                                  // 파일 이름으로 써도 되는지. 서버가 보낸 이름으로 다른 폴더에 쓰지 못하게 한다

private:
    struct Outgoing { int s = 0, f = 0; Item body; bool unload = false; std::string what; };
    struct Trace { int64 timer = 0; std::vector<int64> ids; int64 total = 0, count = 0, group = 1; Item id; std::vector<Item> buf; };
    const std::shared_ptr<Config> cfg; FileLog& log; Threads& threads; Timers timers{ threads }; std::shared_ptr<SecsLink> link; const std::string stateFile;
    std::map<int64, const VarDef*> vars; std::map<int64, const EcDef*> ecs; std::map<int64, const EventDef*> evs; std::map<int64, const AlarmDef*> als;
    std::unordered_map<int64, Item> values; std::set<int64> alarmSet, evOn, alOn; Queue<Outgoing> outbox{ 20000 }; Workers replies{ threads, 2, 20000 }, reports{ threads, 2, 1000 }; std::unique_ptr<Spool> spool; std::string stuck; int tries = 0; std::atomic<int> retryAt{ -1 }; int64 spoolTotal = 0; std::string spoolStart, spoolFull; std::map<std::string, std::shared_ptr<Trace> > traces;
    Control state, previous = (Control)0; std::atomic<bool> communicating{ false }, commPending{ false }, stopping{ false }, network{ true }; std::atomic<int> commEpoch{ 0 }; std::uint32_t dataId = 0; std::atomic<int64> clockOffset{ 0 }, settleDue{ 0 }; std::atomic<int64> dropped{ 0 }; std::atomic<int64> queued{ 0 }, handled{ 0 }; Signal stopped; std::mutex kickLock; std::condition_variable kicked; bool kick = false;
    std::vector<Outgoing> held; int holds = 0; std::map<std::pair<int64, int>, int> zones; // zones: 0 모름, 1 위, 2 아래

    bool hasVar(int64 id) const { return vars.count(id) || ecs.count(id); } int64 nowTicks() const { return localTicks() + clockOffset; } int64 nextId() { return ++dataId; }
    Control onlineState() { Lock l(sync); return cfg->onlineMode == "local" ? Control::OnlineLocal : Control::OnlineRemote; } void kickComm(); void onLink(LinkState s, const std::string& why); void commLoop(); void setCommunicating(); void settle(); void noReply(const RequestError& e); void tryOnline(); void enterOnline(); void setControl(Control s);
    void fireBuiltin(const std::string& b); std::vector<Item> reportItems(int64 ceid, const std::map<int64, Item>* dv); Item reportValues(int64 r, const std::map<int64, Item>* dv);
    Item alarmItem(const AlarmDef& a, bool on, const std::string* text = 0); bool queue(int s, int f, const Item& body, const std::string& what); bool enqueue(const Outgoing& o); bool spoolable(int s, int f); void sendLoop(); bool keep(const Outgoing& o); void unload(bool own); void retryLater(); bool hostAnswers(); bool answersOthers(int s, int f, const Item& body); bool granted(int s, int f, const Item& body);
    void onPrimary(const Message& m); bool answerFor(const Message& m, int sf, Item& r); void s1f17(const Message& m); Item eventNames(const Item& b); void save();
    int defineReports(const Item& b); int linkEvents(const Item& b); int enableEvents(const Item& b); int enableAlarms(const Item& b); Item ecName(int64 i); int readConstants(const Item& b, std::map<int64, Item>& set); void applyConstants(const std::map<int64, Item>& set); void tellSpool(int unloading, bool failed = false);
    void remoteCommand(const Message& m, const Item& name, const Item& pars); void ask(const HostRequestP& q, const std::function<void(int, const Item&)>& answer); int setClock(const std::string& s); void s6f23(const Message& m); Item setSpool(const Item& b);
    int startTrace(const Item& b); void sample(const std::string& key, const std::shared_ptr<Trace>& t); void stopTraces();
    Item setLimits(const Item& b); void startZones(); void checkLimits(int64 id, const Item& now); Item limitList(const Item& b);
    std::string recipePath(const std::string& n) const; std::string formattedPath(const std::string& n) const; Item recipeBody(const std::string& b) const { return Item::raw(cfg->recipeFmt, b); } int saveRecipe(const Item& b); int deleteRecipes(const Item& b); int saveFormatted(const Item& b); void verifyFormatted(const Item& b); Item loadFormatted(const std::string& pp);
};

} // namespace gem
