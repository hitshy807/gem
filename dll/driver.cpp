#include "driver.hpp"

namespace gem {

std::string locate(const char* given)
{
    std::string p = given && *given ? given : "gem_config.json"; if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, p.data(), (int)p.size(), 0, 0)) { const int n = MultiByteToWideChar(CP_ACP, 0, p.data(), (int)p.size(), 0, 0); std::wstring w(n, 0); MultiByteToWideChar(CP_ACP, 0, p.data(), (int)p.size(), &w[0], n); p = narrow(w); } // 완성형 한글(CP949)로 준 경로도 받는다
    const std::string here = fullPath(p), beside = fullPath(combine(exeFolder(), p)); return !exists(here) && exists(beside) ? beside : here;
}
std::shared_ptr<Config> loadConfig(const std::string& path) { try { return Config::load(path); } catch (const std::exception& e) { throw Error("설정을 읽을 수 없습니다: " + path + "\n" + e.what()); } }
/// 그러지 않으면 콜백과 서로 기다리게 된다. 화면이 있는 프로그램이면 user32.dll이 이미 올라와 있다.
DWORD waitServing(HANDLE h, DWORD ms)
{
    typedef DWORD(WINAPI * Wait)(DWORD, const HANDLE*, DWORD, DWORD, DWORD); typedef BOOL(WINAPI * Peek)(MSG*, HWND, UINT, UINT, UINT); const HMODULE u = GetModuleHandleW(L"user32.dll"); const Wait wait = u ? (Wait)GetProcAddress(u, "MsgWaitForMultipleObjectsEx") : 0; const Peek peek = u ? (Peek)GetProcAddress(u, "PeekMessageW") : 0; if (!wait || !peek) return WaitForSingleObject(h, ms);
    for (const int64 until = monotonicMs() + ms;;) { const DWORD r = wait(1, &h, (DWORD)std::max<int64>(0, until - monotonicMs()), QS_SENDMESSAGE, MWMO_INPUTAVAILABLE); if (r != WAIT_OBJECT_0 + 1) return r; MSG m; peek(&m, 0, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE); if (monotonicMs() > until) return WAIT_TIMEOUT; }
}
void stay() { HMODULE self; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&waitServing, &self); }

DriverP boot(const std::shared_ptr<Config>& cfg)
{
    static std::atomic<int> last{ 0 }; const DriverP d = std::make_shared<Driver>(); d->cfg = cfg; const Config& c = *cfg; const std::string key = c.transport == "hsms" && c.port == 0 ? "pid_" + str(GetCurrentProcessId()) + "_" + str(++last) : c.key();
    d->name = CreateMutexW(0, FALSE, wide("Local\\GemDriver_" + key).c_str()); if (!d->name || GetLastError() == ERROR_ALREADY_EXISTS) throw Error("이미 실행 중입니다. 같은 설정을 쓰는 프로그램이나 GemDriver.exe가 켜져 있는지 확인하세요.");
    FileLog* log = (d->log.reset(new FileLog(c.logDir, c.logDays, false)), d->log.get()); d->threads.onError = d->caller.onError = [log](const std::string& s) { log->write("스레드 오류: " + s); };
    d->eq.reset(new Equipment(cfg, *log, d->threads)); d->api.reset(new Api(*d->eq, *log, d->threads, true)); return d;
}
void started(const DriverP& d, const std::string& path)
{
    const Config& c = *d->cfg; d->log->write("시작: 서버용 " + (c.transport == "secs1" ? "직렬 " + c.comPort + " " + str(c.baud) + "bps" : "포트 " + str(d->eq->port()) + " (" + c.mode + ")") + (c.gem300.enabled ? ", GEM300 사용" : "") + ", 장비 프로그램 안에서 실행(GemDriver.dll), 설정 " + path);
}
bool shut(const DriverP& d)
{
    if (d->closing) d->closing(); d->log->write("종료"); d->api->stop(); d->eq->stop(); bool ended = d->threads.join(20000); const bool called = d->caller.join(5000, waitServing);
    for (int i = 0; i < 1000 && ended && d.use_count() > 1; i++) Sleep(10); if (d.use_count() > 1) ended = false; // 다른 스레드가 부르던 함수가 돌아가기를 기다린다
    ended = ended && d->threads.join(5000); if (ended) { d->api.reset(); d->eq.reset(); } else d->log->write("끝나지 않은 일이 있어 남겨 둠"); ended = d->log->stop() && ended; // 그 함수가 돌아가기 직전에 만든 스레드가 있으면 그것도 기다린다
    if (!ended || !called) stay(); if (!ended) { CloseHandle(d->name); d->name = 0; new DriverP(d); } return ended && called; // 이름은 놓아 준다. 포트와 파일이 닫혀 있으면 같은 설정으로 다시 시작할 수 있다
}

} // namespace gem
