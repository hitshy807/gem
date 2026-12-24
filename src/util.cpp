#include "util.hpp"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <process.h>

namespace gem {

// ---------------- 글자 ----------------
std::wstring wide(const std::string& s)
{
    if (s.empty()) return std::wstring(); int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), 0, 0); std::wstring w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n); return w;
}
std::string narrow(const std::wstring& w)
{
    if (w.empty()) return std::string(); int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), 0, 0, 0, 0); std::string s(n, 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, 0, 0); return s;
}
std::string toLatin1(const std::string& s, bool strict)
{
    std::size_t i = 0; while (i < s.size() && (byte)s[i] < 0x80) i++; if (i == s.size()) return s; // 대부분은 여기서 끝난다
    std::string r; for (wchar_t c : wide(s)) { if (c < 256) r.push_back((char)c); else if (!strict) r.push_back('?'); else throw FormatError("ASCII 항목에 넣을 수 없는 문자: " + narrow(std::wstring(1, c))); } return r;
}
std::string fromLatin1(const std::string& b)
{
    std::size_t i = 0; while (i < b.size() && (byte)b[i] < 0x80) i++; if (i == b.size()) return b;
    std::string r; r.reserve(b.size() + 16); for (char x : b) { byte c = (byte)x; if (c < 0x80) r.push_back(x); else { r.push_back((char)(0xC0 | (c >> 6))); r.push_back((char)(0x80 | (c & 0x3F))); } } return r;
}
std::string upper(std::string s) { for (char& c : s) if (c >= 'a' && c <= 'z') c = (char)(c - 32); return s; }
std::string trim(const std::string& s) { std::size_t a = 0, b = s.size(); while (a < b && std::isspace((byte)s[a])) a++; while (b > a && std::isspace((byte)s[b - 1])) b--; return s.substr(a, b - a); }
bool same(const std::string& a, const std::string& b) { return a.size() == b.size() && upper(a) == upper(b); }
bool starts(const std::string& s, const std::string& h) { return s.size() >= h.size() && s.compare(0, h.size(), h) == 0; }
bool ends(const std::string& s, const std::string& t) { return s.size() >= t.size() && s.compare(s.size() - t.size(), t.size(), t) == 0; }
std::vector<std::string> split(const std::string& s, char c) { std::vector<std::string> r; std::size_t p = 0; while (true) { std::size_t e = s.find(c, p); r.push_back(s.substr(p, e == std::string::npos ? e : e - p)); if (e == std::string::npos) return r; p = e + 1; } }
std::string join(const std::vector<std::string>& v, const std::string& sep) { std::string r; for (std::size_t i = 0; i < v.size(); i++) { if (i) r += sep; r += v[i]; } return r; }
bool parseInt(const std::string& text, int64& out)
{
    std::string s = trim(text); std::size_t i = !s.empty() && (s[0] == '-' || s[0] == '+') ? 1 : 0; if (i == s.size()) return false; for (std::size_t k = i; k < s.size(); k++) if (!std::isdigit((byte)s[k])) return false;
    errno = 0; out = std::strtoll(s.c_str(), 0, 10); return errno == 0;
}
bool parseReal(const std::string& text, double& out)
{
    std::string s = trim(text); if (s.empty()) return false; if (s == "NaN" || s == "Infinity" || s == "-Infinity") { out = s == "NaN" ? std::nan("") : s[0] == '-' ? -HUGE_VAL : HUGE_VAL; return true; }
    for (char c : s) if (!std::isdigit((byte)c) && !std::strchr("+-.eE", c)) return false; char* e = 0; out = std::strtod(s.c_str(), &e); return *e == 0;
}
std::string hex2(unsigned v, bool cap) { const char* d = cap ? "0123456789ABCDEF" : "0123456789abcdef"; return std::string() + d[(v >> 4) & 15] + d[v & 15]; }
static const char* B64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
std::string base64(const std::string& b)
{
    std::string r; for (std::size_t i = 0; i < b.size(); i += 3) { unsigned v = (byte)b[i] << 16 | (i + 1 < b.size() ? (byte)b[i + 1] << 8 : 0) | (i + 2 < b.size() ? (byte)b[i + 2] : 0); r += B64[v >> 18]; r += B64[(v >> 12) & 63]; r += i + 1 < b.size() ? B64[(v >> 6) & 63] : '='; r += i + 2 < b.size() ? B64[v & 63] : '='; } return r;
}
std::string unbase64(const std::string& t)
{
    std::string r; unsigned v = 0; int n = 0; for (char c : t) { if (c == '=') break; const char* p = std::strchr(B64, c); if (!p || !c) throw Error("base64 형식이 아님"); v = v << 6 | (unsigned)(p - B64); if (++n == 4) { r += (char)(v >> 16); r += (char)(v >> 8); r += (char)v; n = 0; v = 0; } }
    if (n == 2) r += (char)(v >> 4); else if (n == 3) { r += (char)(v >> 10); r += (char)(v >> 2); } return r;
}
std::string system(DWORD code)
{
    wchar_t* w = 0; DWORD n = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, 0, code, 0, (LPWSTR)&w, 0, 0); std::string s = n ? trim(narrow(std::wstring(w, n))) : ""; if (w) LocalFree(w); return (s.empty() ? "오류" : s) + " (" + str(code) + ")";
}

// ---------------- 시각 ----------------
int64 localTicks() { FILETIME u, l; GetSystemTimeAsFileTime(&u); FileTimeToLocalFileTime(&u, &l); SYSTEMTIME su, sl; FileTimeToSystemTime(&u, &su); if (SystemTimeToTzSpecificLocalTime(0, &su, &sl)) { SystemTimeToFileTime(&sl, &l); return ((int64)l.dwHighDateTime << 32 | l.dwLowDateTime) + (((int64)u.dwHighDateTime << 32 | u.dwLowDateTime) % 10000); } return (int64)l.dwHighDateTime << 32 | l.dwLowDateTime; }
Stamp toStamp(int64 t) { FILETIME f; f.dwHighDateTime = (DWORD)(t >> 32); f.dwLowDateTime = (DWORD)t; SYSTEMTIME s; if (!FileTimeToSystemTime(&f, &s)) std::memset(&s, 0, sizeof s); Stamp r = { s.wYear, s.wMonth, s.wDay, s.wHour, s.wMinute, s.wSecond, s.wMilliseconds }; return r; }
bool toTicks(const Stamp& a, int64& t)
{
    SYSTEMTIME s; std::memset(&s, 0, sizeof s); s.wYear = (WORD)a.y; s.wMonth = (WORD)a.mo; s.wDay = (WORD)a.d; s.wHour = (WORD)a.h; s.wMinute = (WORD)a.mi; s.wSecond = (WORD)a.s; s.wMilliseconds = (WORD)a.ms; FILETIME f;
    if (a.y < 1601 || a.mo < 1 || a.mo > 12 || a.d < 1 || a.d > 31 || a.h > 23 || a.mi > 59 || a.s > 59 || !SystemTimeToFileTime(&s, &f)) return false; t = (int64)f.dwHighDateTime << 32 | f.dwLowDateTime; return true;
}
static std::string pad(int64 v, int n) { std::string s = str(v); while ((int)s.size() < n) s = "0" + s; return s; }
static int zoneMinutes() { TIME_ZONE_INFORMATION z; DWORD r = GetTimeZoneInformation(&z); return -(int)(z.Bias + (r == TIME_ZONE_ID_DAYLIGHT ? z.DaylightBias : r == TIME_ZONE_ID_STANDARD ? z.StandardBias : 0)); }
std::string formatTime(int64 t, const std::string& p)
{
    Stamp a = toStamp(t); std::string r;
    for (std::size_t i = 0; i < p.size();)
    {
        char c = p[i]; std::size_t n = 1; while (i + n < p.size() && p[i + n] == c) n++; int k = (int)n;
        if (c == '\'' || c == '"') { std::size_t e = p.find(c, i + 1); if (e == std::string::npos) e = p.size(); r += p.substr(i + 1, e - i - 1); i = e + 1; continue; }
        switch (c)
        {
            case 'y': r += k <= 2 ? pad(a.y % 100, k) : pad(a.y, k); break; case 'M': r += pad(a.mo, std::min(k, 2)); break; case 'd': r += pad(a.d, std::min(k, 2)); break;
            case 'H': r += pad(a.h, std::min(k, 2)); break; case 'h': r += pad(a.h % 12 == 0 ? 12 : a.h % 12, std::min(k, 2)); break; case 'm': r += pad(a.mi, std::min(k, 2)); break; case 's': r += pad(a.s, std::min(k, 2)); break;
            case 'f': { std::string f = pad(t % 10000000, 7); r += f.substr(0, std::min(n, (std::size_t)7)); break; } case 't': r += std::string(a.h < 12 ? "AM" : "PM").substr(0, std::min(k, 2)); break;
            case 'K': case 'z': { int z = zoneMinutes(); r += (z < 0 ? "-" : "+") + pad(std::abs(z) / 60, 2); if (c == 'K' || k > 2) r += ":" + pad(std::abs(z) % 60, 2); break; }
            default: r.append(n, c);
        }
        i += n;
    }
    return r;
}
bool parseClock(const std::string& text, int64& ticks)
{
    std::string s = trim(text); Stamp a = {}; bool digits = !s.empty(); for (char c : s) digits = digits && std::isdigit((byte)c); auto num = [&](std::size_t p, int n) { return std::atoi(s.substr(p, n).c_str()); };
    if (digits)
    {
        if (s.size() == 12) s = "20" + s; if (s.size() != 14 && s.size() != 16) return false;
        a.y = num(0, 4); a.mo = num(4, 2); a.d = num(6, 2); a.h = num(8, 2); a.mi = num(10, 2); a.s = num(12, 2); if (s.size() == 16) a.ms = num(14, 2) * 10; return toTicks(a, ticks);
    }
    const char* shape = "0000-00-00T00:00:00"; if (s.size() < 19) return false; for (int i = 0; i < 19; i++) if (shape[i] == '0' ? !std::isdigit((byte)s[i]) : s[i] != shape[i]) return false;
    a.y = num(0, 4); a.mo = num(5, 2); a.d = num(8, 2); a.h = num(11, 2); a.mi = num(14, 2); a.s = num(17, 2); std::size_t p = 19;
    if (p < s.size() && s[p] == '.') { std::size_t e = p + 1; while (e < s.size() && std::isdigit((byte)s[e])) e++; int n = (int)(e - p - 1); if (n < 2 || n > 3) return false; a.ms = num(p + 1, n) * (n == 2 ? 10 : 1); p = e; }
    if (!toTicks(a, ticks)) return false; if (p == s.size()) return true; int off = 0; // 지역 시각 표시가 있으면 이 PC의 시각으로 바꾼다
    if (s[p] == 'Z') { if (p + 1 != s.size()) return false; }
    else { if (s.size() != p + 6 || (s[p] != '+' && s[p] != '-') || s[p + 3] != ':') return false; for (std::size_t k : { p + 1, p + 2, p + 4, p + 5 }) if (!std::isdigit((byte)s[k])) return false; off = (num(p + 1, 2) * 60 + num(p + 4, 2)) * (s[p] == '-' ? -1 : 1); }
    ticks += (int64)(zoneMinutes() - off) * 600000000; return true;
}
int64 monotonicMs() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// ---------------- 파일 ----------------
static Error fileError(const std::string& what, const std::string& f) { DWORD e = GetLastError(); return Error(what + " " + f + ": " + system(e)); }
std::string combine(const std::string& dir, const std::string& name) { if (dir.empty() || (name.size() > 1 && name[1] == ':') || starts(name, "\\") || starts(name, "/")) return name; return dir.back() == '\\' || dir.back() == '/' ? dir + name : dir + "\\" + name; }
std::string fullPath(const std::string& p) { std::wstring w = wide(p); DWORD n = GetFullPathNameW(w.c_str(), 0, 0, 0); std::wstring r(n, 0); n = GetFullPathNameW(w.c_str(), n, &r[0], 0); r.resize(n); return narrow(r); }
std::string folderOf(const std::string& p) { std::size_t i = p.find_last_of("\\/"); return i == std::string::npos ? "." : p.substr(0, i == 2 && p[1] == ':' ? 3 : i); }
std::string exeFolder() { std::wstring w(1024, 0); DWORD n = GetModuleFileNameW(0, &w[0], (DWORD)w.size()); w.resize(n); return folderOf(narrow(w)); }
bool exists(const std::string& f) { DWORD a = GetFileAttributesW(wide(f).c_str()); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }
void makeFolders(const std::string& d)
{
    DWORD a = GetFileAttributesW(wide(d).c_str()); if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY)) return; std::string up = folderOf(d); if (up != d && up != "." && up.size() > 3) makeFolders(up);
    if (!CreateDirectoryW(wide(d).c_str(), 0) && GetLastError() != ERROR_ALREADY_EXISTS) throw fileError("폴더를 만들 수 없음", d);
}
namespace { struct Handle { HANDLE h; explicit Handle(HANDLE x) : h(x) {} ~Handle() { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); } Handle(const Handle&) = delete; Handle& operator=(const Handle&) = delete; }; }
std::string readFile(const std::string& f)
{
    Handle h(CreateFileW(wide(f).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0, 0)); if (h.h == INVALID_HANDLE_VALUE) throw fileError("파일을 읽을 수 없음", f);
    std::string r; char b[65536]; DWORD n; while (true) { if (!ReadFile(h.h, b, sizeof b, &n, 0)) throw fileError("파일을 읽을 수 없음", f); if (n == 0) return r; r.append(b, n); }
}
void writeFile(const std::string& f, const std::string& bytes, const std::string& backup)
{
    std::string t = f + ".tmp";
    {
        Handle h(CreateFileW(wide(t).c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0)); if (h.h == INVALID_HANDLE_VALUE) throw fileError("파일을 쓸 수 없음", t);
        for (std::size_t p = 0; p < bytes.size();) { DWORD n = 0; if (!WriteFile(h.h, bytes.data() + p, (DWORD)std::min(bytes.size() - p, (std::size_t)1 << 24), &n, 0)) throw fileError("파일을 쓸 수 없음", t); p += n; } if (!FlushFileBuffers(h.h)) throw fileError("파일을 쓸 수 없음", t);
    }
    if (!backup.empty() && exists(f)) { if (!ReplaceFileW(wide(f).c_str(), wide(t).c_str(), wide(backup).c_str(), 0, 0, 0)) throw fileError("파일을 바꿀 수 없음", f); return; }
    if (!MoveFileExW(wide(t).c_str(), wide(f).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) throw fileError("파일을 바꿀 수 없음", f);
}
void moveFile(const std::string& a, const std::string& b) { if (!MoveFileExW(wide(a).c_str(), wide(b).c_str(), 0)) throw fileError("파일을 옮길 수 없음", a); }
bool removeFile(const std::string& f) { return DeleteFileW(wide(f).c_str()) != 0; }
std::vector<std::string> listFiles(const std::string& dir, const std::string& pattern)
{
    std::vector<std::string> r; WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW(wide(combine(dir, pattern)).c_str(), &d); if (h == INVALID_HANDLE_VALUE) return r;
    do if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) r.push_back(narrow(d.cFileName)); while (FindNextFileW(h, &d)); FindClose(h); return r;
}

// ---------------- 스레드 ----------------
namespace { struct Task { std::function<void()> f; Threads* owner; }; }
static unsigned __stdcall threadMain(void* p)
{
    std::unique_ptr<Task> t((Task*)p); try { t->f(); } catch (const std::exception& e) { if (t->owner->onError) t->owner->onError(e.what()); } return 0;
}
void Threads::run(const std::function<void()>& f)
{
    std::unique_ptr<Task> t(new Task{ f, this }); std::lock_guard<std::mutex> l(m);
    if (!joining) v.erase(std::remove_if(v.begin(), v.end(), [](HANDLE x) { if (WaitForSingleObject(x, 0) != WAIT_OBJECT_0) return false; CloseHandle(x); return true; }), v.end()); // 이미 끝난 것은 치운다
    v.reserve(v.size() + 1); const HANDLE h = (HANDLE)_beginthreadex(0, 1 << 20, threadMain, t.get(), STACK_SIZE_PARAM_IS_A_RESERVATION, 0); if (!h) throw Error("스레드를 만들 수 없음"); t.release(); v.push_back(h); // 스택 크기는 장비 프로그램의 설정과 상관없이 1MB로 한다
}
bool Threads::join(int64 ms, DWORD (*wait)(HANDLE, DWORD))
{
    const int64 until = monotonicMs() + ms;
    while (true)
    {
        HANDLE h; { std::lock_guard<std::mutex> l(m); joining = true; if (v.empty()) return true; h = v.back(); } const DWORD left = (DWORD)std::max<int64>(0, until - monotonicMs()); if ((wait ? wait(h, left) : WaitForSingleObject(h, left)) != WAIT_OBJECT_0) return false; // 기다리는 동안 새로 생긴 스레드도 기다린다
        std::lock_guard<std::mutex> l(m); v.erase(std::find(v.begin(), v.end(), h)); CloseHandle(h);
    }
}
Threads::~Threads() { for (HANDLE h : v) CloseHandle(h); }
bool Workers::run(const std::function<void()>& f)
{
    {
        std::lock_guard<std::mutex> l(m); if (closed || q.size() >= limit) return false; q.push_back(f); if (idle >= (int)q.size() || count >= max) { c.notify_one(); return true; } count++;
    }
    try { threads.run([this] { loop(); }); } catch (const std::exception&) { std::lock_guard<std::mutex> l(m); count--; if (count == 0) { q.pop_back(); return false; } } return true;
}
void Workers::loop()
{
    while (true)
    {
        std::function<void()> f; { std::unique_lock<std::mutex> l(m); while (q.empty() && !closed) { idle++; c.wait(l); idle--; } if (closed) return; f = std::move(q.front()); q.pop_front(); }
        try { f(); } catch (const std::exception& e) { if (threads.onError) threads.onError(e.what()); }
    }
}
void Workers::close() { std::deque<std::function<void()> > rest; { std::lock_guard<std::mutex> l(m); closed = true; rest.swap(q); } c.notify_all(); }
int64 Timers::add(int64 ms, int64 every, const std::function<void()>& f)
{
    std::lock_guard<std::mutex> l(m); if (closed) return 0; if (!started) { threads.run([this] { loop(); }); started = true; } int64 id = ++last, at = monotonicMs() + ms; Job j = { every, f }; jobs[std::make_pair(at, id)] = j; due[id] = at; c.notify_one(); return id;
}
void Timers::cancel(int64 id) { std::lock_guard<std::mutex> l(m); auto i = due.find(id); if (i == due.end()) return; jobs.erase(std::make_pair(i->second, id)); due.erase(i); }
void Timers::close() { std::map<std::pair<int64, int64>, Job> rest; { std::lock_guard<std::mutex> l(m); closed = true; rest.swap(jobs); due.clear(); } c.notify_all(); }
void Timers::loop()
{
    std::unique_lock<std::mutex> l(m);
    while (!closed)
    {
        if (jobs.empty()) { c.wait(l); continue; } auto i = jobs.begin(); int64 now = monotonicMs(), at = i->first.first, id = i->first.second; if (at > now) { c.wait_for(l, std::chrono::milliseconds(at - now)); continue; }
        Job j = i->second; jobs.erase(i); if (j.every > 0) { at += j.every; if (at < now) at = now; jobs[std::make_pair(at, id)] = j; due[id] = at; } else due.erase(id); // 늦어졌으면 밀린 횟수를 몰아서 부르지 않는다
        l.unlock(); try { j.f(); } catch (const std::exception& e) { if (threads.onError) threads.onError(e.what()); } l.lock();
    }
}

} // namespace gem
