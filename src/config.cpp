#include "config.hpp"
#include "gem300.hpp"

#include <cctype>
#include <cstdio>
#include <cstring>

namespace gem {

// ---------------- 설정 ----------------
namespace {
void take(const Json& j, std::string& v) { v = j.text(); }
void take(const Json& j, int& v) { int64 n = j.integer(); if (n < INT32_MIN || n > INT32_MAX) throw Error("값이 너무 큼: " + j.text()); v = (int)n; }
void take(const Json& j, int64& v) { v = j.integer(); }
void take(const Json& j, double& v) { v = j.real(); }
void take(const Json& j, bool& v) { v = j.truth(); }
void take(const Json& j, Json& v) { v = j; }
bool isNote(const std::string& name) { return !name.empty() && std::strchr("_/#", name[0]) != 0; } // 이런 글자로 시작하는 이름은 설명글로 보고 넘어간다
void take(const Json& j, std::map<std::string, int64>& v) { for (const auto& m : j.members()) if (!isNote(m.first)) v[m.first] = m.second.integer(); }
void take(const Json& j, VarDef& v); void take(const Json& j, EcDef& v); void take(const Json& j, EventDef& v); void take(const Json& j, AlarmDef& v); void take(const Json& j, CommandDef& v); void take(const Json& j, PortDef& v); void take(const Json& j, BufferDef& v); void take(const Json& j, Gem300Config& v); void take(const Json& j, XgemConfig& v);
template<class T> void take(const Json& j, std::vector<T>& v) { v.clear(); int n = 0; for (const auto& x : j.items()) { n++; T t; try { take(x, t); } catch (const Error& e) { throw Error(str(n) + "번째: " + e.what()); } v.push_back(t); } }
/// 설정의 객체 하나를 읽는다. 적지 않은 항목은 기본값이고, 모르는 이름이 적혀 있으면 잘못 적은 것으로 본다
struct Reader
{
    const Json& j; std::set<std::string> asked; explicit Reader(const Json& x) : j(x) {}
    template<class T> void field(const char* name, T& v) { asked.insert(upper(name)); const Json* x = j.findAnyCase(name); if (x) try { take(*x, v); } catch (const Error& e) { throw Error(std::string(name) + ": " + e.what()); } }
    void end() const { std::vector<std::string> bad; for (const auto& m : j.members()) if (!asked.count(upper(m.first)) && !isNote(m.first)) bad.push_back("'" + m.first + "'"); if (!bad.empty()) throw Error("모르는 항목 " + join(bad, ", ") + ". 이름을 잘못 적었는지 보세요"); }
};
#define F(name) r.field(#name, v.name)
void take(const Json& j, VarDef& v) { Reader r(j); F(id); F(name); F(type); F(unit); F(builtin); F(value); F(limitMin); F(limitMax); F(limitEvent); r.end(); }
void take(const Json& j, EcDef& v) { Reader r(j); F(id); F(name); F(type); F(unit); F(builtin); F(min); F(max); F(value); r.end(); }
void take(const Json& j, EventDef& v) { Reader r(j); F(id); F(name); F(builtin); r.end(); }
void take(const Json& j, AlarmDef& v) { Reader r(j); F(id); F(text); F(category); F(setEvent); F(clearEvent); F(enabled); r.end(); }
void take(const Json& j, CommandDef& v) { Reader r(j); F(name); F(parameters); r.end(); }
void take(const Json& j, PortDef& v) { Reader r(j); F(id); F(inService); r.field("auto", v.automatic); F(location); r.end(); }
void take(const Json& j, BufferDef& v) { Reader r(j); F(id); F(type); F(capacity); r.end(); }
void take(const Json& j, Gem300Config& v) { Reader r(j); F(enabled); F(varBase); F(eventBase); F(variableIds); F(eventIds); F(loadPorts); F(buffers); F(locations); F(eptModules); F(slots); F(maxProcessJobs); F(maxControlJobs); F(activeControlJobs); F(listOrder); F(needControlJob); F(confirmJobs); F(checkRecipe); F(acceptInLocal); F(programSelects); F(programStarts); F(startBeforeSlotMap); r.end(); }
void take(const Json& j, XgemConfig& v) { Reader r(j); F(askOffline); F(askOnline); F(recipeFiles); F(namedParameters); F(verifyControlJobs); F(autoSelect); F(connectAtStart); F(recipeFolder); F(recipeSeparator); F(codeType); F(messages); F(oneWay); r.end(); }
void take(const Json& j, Config& v)
{
    Reader r(j);
    F(transport); F(mode); F(ip); F(port); F(deviceId); F(checkDeviceId); F(t3); F(t5); F(t6); F(t7); F(t8); F(linktest); F(commDelay); F(comPort); F(baud); F(t1Ms); F(t4); F(retry); F(t2); F(multiBlockInquire); F(model); F(softwareRevision); F(idFormat); F(initialControl); F(onlineMode); F(onlineCheck); F(clockFormat); F(setSystemClock);
    F(apiPort); F(hostReplySeconds); F(recipeDir); F(recipeBodyFormat); F(allowHostRecipeDelete); F(recipeMaxBytes); F(spoolEnabled); F(spoolOverwrite); F(spoolMax); F(spoolMaxTransmit); F(gem300); F(logDir); F(dataDir); F(logDays); F(logMaxLines); F(passthrough); F(askFirst); F(xgem); F(variables); F(constants); F(events); F(alarms); F(commands); r.end();
}
#undef F

typedef std::vector<std::string> Errors;
void duplicates(Errors& err, const std::string& what, const std::vector<int64>& ids) { std::map<int64, int> n; for (int64 i : ids) if (i >= 0 && ++n[i] == 2) err.push_back(what + " 번호 중복: " + str(i)); }
void tryValue(Errors& err, const std::string& who, Fmt f, const Json& v) { try { Item::make(f, v); } catch (const Error& e) { err.push_back(who + " 값 오류: " + e.what()); } }
bool among(const std::string& s, std::initializer_list<const char*> l) { for (auto x : l) if (s == x) return true; return false; }
bool isNumeric(Fmt f) { return f != Fmt::L && f != Fmt::A && f != Fmt::B && f != Fmt::BL && f != Fmt::J && f != Fmt::W; }

void check(Config& c)
{
    Errors err; std::vector<int64> ids; for (const auto& v : c.variables) ids.push_back(v.id); for (const auto& v : c.constants) ids.push_back(v.id); duplicates(err, "변수/상수", ids); ids.clear(); for (const auto& v : c.events) ids.push_back(v.id); duplicates(err, "이벤트", ids); std::set<int64> ev(ids.begin(), ids.end()); ids.clear(); for (const auto& v : c.alarms) ids.push_back(v.id); duplicates(err, "알람", ids);
    int64 top = 0; auto number = [&err, &top](const char* what, int64 id, const std::string& name) { if (id < 0) err.push_back(std::string(what) + " '" + name + "'의 id가 없거나 0보다 작음"); top = std::max(top, id); }; for (const auto& v : c.variables) number("변수", v.id, v.name); for (const auto& v : c.constants) number("상수", v.id, v.name); for (const auto& v : c.events) number("이벤트", v.id, v.name); for (const auto& v : c.alarms) number("알람", v.id, v.text);
    if (!parseFmt(c.idFormat, c.idFmt)) err.push_back("idFormat 오류: " + c.idFormat); else if (c.idFmt == Fmt::L || c.idFmt == Fmt::BL || c.idFmt == Fmt::F4 || c.idFmt == Fmt::F8 || c.idFmt == Fmt::J || c.idFmt == Fmt::W) err.push_back("idFormat은 U4, U2, A 같은 번호의 형식: " + c.idFormat); else if (top > 0) try { Item::make(c.idFmt, Json(top)); } catch (const Error&) { err.push_back("번호 " + str(top) + "을 idFormat " + c.idFormat + "(으)로 보낼 수 없음"); } if (!parseFmt(c.recipeBodyFormat, c.recipeFmt)) err.push_back("recipeBodyFormat 오류: " + c.recipeBodyFormat);
    for (auto& v : c.variables) { if (!parseFmt(v.type, v.fmt)) err.push_back("변수 " + str(v.id) + " 형식 오류: " + v.type); else if (v.value) tryValue(err, "변수 " + str(v.id), v.fmt, v.value); }
    for (auto& v : c.constants) { if (!parseFmt(v.type, v.fmt)) err.push_back("상수 " + str(v.id) + " 형식 오류: " + v.type); else tryValue(err, "상수 " + str(v.id), v.fmt, v.value); }
    for (const auto& v : c.constants) if (isNumeric(v.fmt) && v.value && (v.min || v.max)) try { const Item i = Item::make(v.fmt, v.value); if (i.count() == 1 && ((v.min && i.real() < v.min.real()) || (v.max && i.real() > v.max.real()))) err.push_back("상수 " + str(v.id) + "의 value가 min~max를 벗어남: " + i.text()); } catch (const Error&) {} // 값이 틀린 것은 위에서 알렸다
    // 값을 드라이버가 채우는 변수와, 드라이버가 스스로 내는 이벤트
    for (const auto& v : c.variables) if (!v.builtin.empty() && !starts(v.builtin, "g300:") && !among(v.builtin, { "clock", "controlState", "previousControlState", "model", "softwareRevision", "eventsEnabled", "alarmsEnabled", "alarmsSet", "alarmId", "spoolCount", "spoolTotal", "spoolStart", "spoolFull", "recipeName", "recipeChange", "changedConstant", "limitVariable", "eventLimit", "transitionType" })) err.push_back("변수 " + str(v.id) + "의 builtin을 모름: " + v.builtin);
    for (const auto& e : c.events) if (!e.builtin.empty() && !among(e.builtin, { "offline", "local", "remote", "recipeChanged", "constantChanged" })) err.push_back("이벤트 " + str(e.id) + "의 builtin을 모름: " + e.builtin);
    if (!among(c.transport, { "hsms", "secs1" })) err.push_back("transport는 hsms 또는 secs1"); if (!among(c.mode, { "passive", "active" })) err.push_back("mode는 passive 또는 active"); if (c.deviceId < 0 || c.deviceId > 32767) err.push_back("deviceId는 0~32767");
    if (!among(c.initialControl, { "online", "offline" })) err.push_back("initialControl은 online 또는 offline"); if (!among(c.onlineMode, { "remote", "local" })) err.push_back("onlineMode는 remote 또는 local");
    auto range = [&err](const char* n, double v, double lo, double hi) { if (!(v >= lo && v <= hi)) err.push_back(std::string(n) + "의 범위는 " + shortest(lo) + "~" + shortest(hi)); };
    range("apiPort", c.apiPort, 0, 65535); range("t3", c.t3, 1, 600); range("commDelay", c.commDelay, 1, 3600); range("hostReplySeconds", c.hostReplySeconds, 1, 3600); range("logDays", c.logDays, 1, 100000); if (c.spoolEnabled) range("spoolMax", c.spoolMax, 1, 1000000); // 쓰지 않는 항목은 보지 않는다
    if (c.transport == "secs1") { range("t1Ms", c.t1Ms, 10, 10000); range("t2", c.t2, 0.1, 25); range("t4", c.t4, 1, 120); range("retry", c.retry, 0, 31); } else { range("port", c.port, 0, 65535); range("t5", c.t5, 1, 600); range("t6", c.t6, 1, 600); range("t7", c.t7, 1, 600); range("t8", c.t8, 1, 600); range("linktest", c.linktest, 0, 86400); }
    bool quoted = false, half = false, mark = false; char q = 0; std::string odd; for (char ch : c.clockFormat) { if (quoted) { quoted = ch != q; continue; } if (ch == '\'' || ch == '"') { quoted = true; q = ch; continue; } if (std::isalpha((byte)ch) && !std::strchr("yMdHhmsftKzTZ", ch)) odd.push_back(ch); half = half || ch == 'h'; mark = mark || ch == 't'; } if (!odd.empty() || (half && !mark)) err.push_back("clockFormat은 yyyyMMddHHmmssff처럼 적음(연 yyyy, 일 dd, 24시간 HH, 1/100초 ff): " + c.clockFormat);
    for (const auto& a : c.alarms) for (int64 e : { a.setEvent, a.clearEvent }) if (e != 0 && !ev.count(e)) err.push_back("알람 " + str(a.id) + "의 이벤트 " + str(e) + " 없음");
    for (const auto& v : c.variables) if (v.limitEvent != 0) { if (!ev.count(v.limitEvent)) err.push_back("변수 " + str(v.id) + "의 limitEvent " + str(v.limitEvent) + " 없음"); if (!isNumeric(v.fmt)) err.push_back("변수 " + str(v.id) + ": 숫자 변수만 한계값을 감시할 수 있음"); }
    for (const auto& x : c.askFirst) if (!among(x, { "S1F15", "S1F17", "S2F15", "S3F17", "S3F25", "S3F27", "S14F19", "S16F5", "S16F23", "S16F25", "S16F27", "S16F29" })) err.push_back("askFirst에 쓸 수 없는 메시지: " + x);
    Fmt f = Fmt::A; if (!parseFmt(c.xgem.codeType, f) || f == Fmt::L) err.push_back("xgem.codeType은 U2, U4, A 같은 형식 이름: " + c.xgem.codeType); if (c.xgem.recipeSeparator.empty()) err.push_back("xgem.recipeSeparator가 비어 있음");
    for (auto* names : { &c.passthrough, &c.xgem.messages, &c.xgem.oneWay }) for (auto& n : *names) { int64 s = 0, k = 0; const auto p = split(upper(trim(n)), 'F'); if (p.size() != 2 || p[0].size() < 2 || p[0][0] != 'S' || !parseInt(p[0].substr(1), s) || !parseInt(p[1], k) || s < 1 || s > 127 || k < 1 || k > 255 || k % 2 == 0) err.push_back("passthrough, xgem.messages, xgem.oneWay에는 S2F21처럼 묻는 쪽 메시지(홀수)를 적음: " + n); else n = "S" + str(s) + "F" + str(k); }
    for (const auto* p : { &c.recipeDir, &c.logDir, &c.dataDir, &c.xgem.recipeFolder }) if (std::any_of(p->begin(), p->end(), [](char ch) { return (byte)ch < 32; })) err.push_back("폴더 경로에 쓸 수 없는 글자가 있음. 경로의 \\는 \\\\나 /로 적으세요");
    const Gem300Config& g = c.gem300;
    if (g.enabled)
    {
        ids.clear(); for (const auto& p : g.loadPorts) ids.push_back(p.id); duplicates(err, "로드포트", ids); for (const auto& p : g.loadPorts) if (p.id < 1 || p.id > 255) err.push_back("로드포트 번호는 1~255: " + str(p.id));
        for (const auto& k : g.variableIds) if (!g.vars.count(k.first)) err.push_back("gem300.variableIds에 모르는 이름: " + k.first); for (const auto& k : g.eventIds) if (!g.events.count(k.first)) err.push_back("gem300.eventIds에 모르는 이름: " + k.first);
        if (g.slots < 1 || g.slots > 255) err.push_back("gem300.slots는 1~255"); if (g.listOrder < 1 || g.listOrder > 3) err.push_back("gem300.listOrder는 1~3"); if (g.activeControlJobs < 1) err.push_back("gem300.activeControlJobs는 1 이상"); if (g.eptModules.empty() || std::set<std::string>(g.eptModules.begin(), g.eptModules.end()).size() != g.eptModules.size()) err.push_back("gem300.eptModules가 비어 있거나 같은 이름이 두 번 있음");
    }
    if (!err.empty()) throw Error("설정 오류\r\n - " + join(err, "\r\n - "));
}
} // namespace

std::string decoded(std::string t)
{
    const bool big = starts(t, "\xFE\xFF"); if (big) for (std::size_t i = 0; i + 1 < t.size(); i += 2) std::swap(t[i], t[i + 1]); if (big || starts(t, "\xFF\xFE")) return narrow(std::wstring((const wchar_t*)(t.data() + 2), (t.size() - 2) / 2));
    const int n = (int)t.size(); if (n == 0 || starts(t, "\xEF\xBB\xBF") || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, t.data(), n, 0, 0) > 0) return t;
    int good = 0, bad = 0; for (std::size_t i = 0; i < t.size();) { const byte ch = (byte)t[i]; const std::size_t len = ch < 0x80 ? 1 : ch >= 0xC2 && ch < 0xE0 ? 2 : ch >= 0xE0 && ch < 0xF0 ? 3 : 0; bool ok = len > 0 && i + len <= t.size(); for (std::size_t k = 1; ok && k < len; k++) ok = ((byte)t[i + k] & 0xC0) == 0x80; if (ch >= 0x80) (ok ? good : bad)++; i += ok ? len : 1; }
    if (good > bad) return t; // 몇 바이트만 깨진 UTF-8. ANSI로 읽으면 멀쩡한 한글까지 깨진다
    std::wstring w((std::size_t)MultiByteToWideChar(CP_ACP, 0, t.data(), n, 0, 0), 0); MultiByteToWideChar(CP_ACP, 0, t.data(), n, &w[0], (int)w.size()); return narrow(w);
}

std::shared_ptr<Config> Config::load(const std::string& path)
{
    auto c = std::make_shared<Config>(); take(Json::parse(decoded(readFile(path))), *c); std::string dir = folderOf(fullPath(path)); c->recipeDir = combine(dir, c->recipeDir); c->logDir = combine(dir, c->logDir); c->dataDir = combine(dir, c->dataDir); registerGem300(*c); check(*c); return c;
}
std::string Config::key() const { std::string s = transport == "secs1" ? comPort : ip + "_" + str(port); for (char& ch : s) if (ch == '\\' || ch == '.' || ch == ':') ch = '_'; return s; }

// ---------------- 저장 상태 ----------------
namespace {
Json numbers(const std::vector<int64>& v) { return Json(v); }
int64 keyOf(const std::string& s) { int64 n; if (!parseInt(s, n)) throw Error("번호가 아님: " + s); return n; }
std::vector<int64> longs(const Json& j) { std::vector<int64> r; for (const auto& x : j.items()) r.push_back(x.integer()); return r; }
}
SavedState SavedState::load(const std::string& file, const std::function<void(const std::string&)>& log)
{
    for (const std::string& f : { file, file + ".bak" })
        if (exists(f)) try
            {
                Json j = Json::parse(readFile(f)); j.members(); SavedState s; const Json* x;
                if ((x = j.find("reports")) != 0) for (const auto& m : x->members()) s.reports[keyOf(m.first)] = longs(m.second); if ((x = j.find("links")) != 0) for (const auto& m : x->members()) s.links[keyOf(m.first)] = longs(m.second); if ((x = j.find("events")) != 0) s.events = longs(*x); if ((x = j.find("alarms")) != 0) s.alarms = longs(*x); if ((x = j.find("alarmsInitialized")) != 0) s.alarmsInitialized = x->truth();
                if ((x = j.find("constants")) != 0) for (const auto& m : x->members()) s.constants[keyOf(m.first)] = unbase64(m.second.text()); if ((x = j.find("spool")) != 0) for (const auto& m : x->members()) for (int64 n : longs(m.second)) s.spool[(int)keyOf(m.first)].push_back((int)n); if (x) for (const auto& m : x->members()) s.spool[(int)keyOf(m.first)]; if ((x = j.find("spoolDefined")) != 0) s.spoolDefined = x->truth();
                if ((x = j.find("limits")) != 0) for (const auto& m : x->members()) for (const auto& l : m.second.members()) { const auto& p = l.second.items(); if (p.size() == 2) s.limits[keyOf(m.first)][(int)keyOf(l.first)] = std::make_pair(p[0].real(), p[1].real()); }
                if ((x = j.find("ports")) != 0) for (const auto& m : x->members()) { const auto& p = m.second.items(); if (p.size() == 2) s.ports[(int)keyOf(m.first)] = std::make_pair(p[0].truth(), p[1].truth()); } return s;
            }
            catch (const Error& e) { log("저장 상태 읽기 실패 " + f + ": " + e.what()); }
    return SavedState();
}
void SavedState::save(const std::string& file) const
{
    Json r = Json::object(), l = r, c = r, s = r, m = r, p = r; for (const auto& x : reports) r.set(str(x.first), numbers(x.second)); for (const auto& x : links) l.set(str(x.first), numbers(x.second)); for (const auto& x : constants) c.set(str(x.first), base64(x.second)); for (const auto& x : spool) s.set(str(x.first), Json(x.second));
    for (const auto& x : limits) { Json v = Json::object(); for (const auto& y : x.second) v.set(str(y.first), Json(std::vector<Json>{ y.second.first, y.second.second })); m.set(str(x.first), v); } for (const auto& x : ports) p.set(str(x.first), Json(std::vector<Json>{ x.second.first, x.second.second }));
    writeFile(file, Json::object({ { "reports", r }, { "links", l }, { "events", numbers(events) }, { "alarms", numbers(alarms) }, { "alarmsInitialized", alarmsInitialized }, { "constants", c }, { "spool", s }, { "spoolDefined", spoolDefined }, { "limits", m }, { "ports", p } }).dump(), file + ".bak");
}

// ---------------- 로그 ----------------
FileLog::FileLog(const std::string& d, int n, bool e) : dir(d), days(n), echo(e) { makeFolders(dir); th = std::thread([this] { loop(); }); }
void FileLog::write(const std::string& s) { if (!q.put(formatTime(localTicks(), "HH:mm:ss.fff ") + s)) lost++; }
bool FileLog::stop(int64 ms) { q.close(); ended.set(); if (!th.joinable()) return true; if (WaitForSingleObject(th.native_handle(), (DWORD)ms) != WAIT_OBJECT_0) return false; th.join(); return true; }
bool FileLog::put(const std::string& s)
{
    const std::string d = formatTime(localTicks(), "yyyyMMdd"); if (d != day || file == INVALID_HANDLE_VALUE) { if (file != INVALID_HANDLE_VALUE) CloseHandle(file); file = CreateFileW(wide(combine(dir, "GEM_" + d + ".log")).c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_ALWAYS, 0, 0); if (day != d) clean(); day = d; }
    DWORD k = 0; if (file == INVALID_HANDLE_VALUE) return false; if (WriteFile(file, s.data(), (DWORD)s.size(), &k, 0)) return true; CloseHandle(file); file = INVALID_HANDLE_VALUE; return false;
}
void FileLog::loop()
{
    std::string s, buf; bool failed = false;
    while (q.take(s)) try
    {
        const int64 n = lost.exchange(0); if (n > 0) buf += "(로그 " + str(n) + "건 유실)\r\n"; buf += s + "\r\n";
        if (echo) { std::string e = s; if (e.size() > 300) { std::size_t k = 300; while (k > 0 && ((byte)e[k] & 0xC0) == 0x80) k--; e = e.substr(0, k) + " ..."; } std::fputs((e + "\n").c_str(), stdout); std::fflush(stdout); }
        if (q.size() > 0 && (buf.size() < 65536 || (failed && ended.isSet() && buf.size() < 4000000))) continue; // 끝내는 중에 쓰지 못하고 있으면 한 줄마다 다시 해 보지 않는다
        failed = !put(buf); if (!failed || buf.size() >= 4000000) buf.clear(); if (failed) ended.wait(200); // 디스크 문제로 통신을 멈추지 않는다. 쌓아 두었다가 다시 쓴다
    }
    catch (const std::exception&) { std::string().swap(buf); lost++; }
    if (!buf.empty()) put(buf); if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
}
void FileLog::clean()
{
    std::vector<std::string> v; for (const auto& f : listFiles(dir, "GEM_????????.log")) if (f.size() == 16 && f.substr(4, 8).find_first_not_of("0123456789") == std::string::npos) v.push_back(f); std::sort(v.begin(), v.end()); for (std::size_t i = 0; i + days < v.size(); i++) removeFile(combine(dir, v[i])); // 날짜가 아니라 개수로 센다. 시계가 잠깐 틀려도 지우지 않는다
}

} // namespace gem
