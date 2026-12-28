// GemDriver.exe [설정 파일]            드라이버 시작
// GemDriver.exe --check [설정 파일]    설정만 검사
// GemDriver.exe --list [설정 파일]     고객사 사양서에 넣을 번호표(쉼표로 나눈 표)
// GemDriver.exe --stop [설정 파일]     같은 설정으로 돌고 있는 드라이버를 끝낸다
#include "gateway.hpp"

#include <cstdio>
#include <exception>

using namespace gem;

static HANDLE quitEvent = 0; static Signal finished; static FileLog* theLog = 0;
static void out(const std::string& s) { std::fputs((s + "\n").c_str(), stdout); std::fflush(stdout); }
static int complain(const std::string& s, int code) { std::fputs((s + "\n").c_str(), stderr); return code; }
static BOOL WINAPI onConsole(DWORD kind) { SetEvent(quitEvent); if (kind == CTRL_CLOSE_EVENT || kind == CTRL_LOGOFF_EVENT || kind == CTRL_SHUTDOWN_EVENT) finished.wait(4000); return TRUE; } // 창을 닫을 때는 정리가 끝날 때까지 기다린다
static LONG WINAPI onCrash(EXCEPTION_POINTERS* e)
{
    static std::atomic<bool> once{ false }; if (!once.exchange(true) && theLog) { char b[96]; std::snprintf(b, sizeof b, "0x%08lX, 위치 GemDriver+0x%llX", (unsigned long)e->ExceptionRecord->ExceptionCode, (unsigned long long)((char*)e->ExceptionRecord->ExceptionAddress - (char*)GetModuleHandleW(0))); theLog->write(std::string("치명적 오류: ") + b); theLog->stop(); } return EXCEPTION_EXECUTE_HANDLER;
}

int wmain(int argc, wchar_t** argv)
{
    SetConsoleOutputCP(CP_UTF8); std::vector<std::string> a; for (int i = 1; i < argc; i++) a.push_back(narrow(argv[i])); std::string option; if (!a.empty() && starts(a[0], "--")) { option = a[0]; a.erase(a.begin()); } const std::string path = fullPath(a.empty() ? combine(exeFolder(), "gem_config.json") : a[0]);
    if (!option.empty() && option != "--check" && option != "--list" && option != "--stop") return complain("모르는 옵션 " + option + " (쓸 수 있는 것: --check, --list, --stop)", 2); if (a.size() > 1) return complain("남는 인자 " + a[1] + " (옵션, 설정 파일의 순서로 적습니다. 예: GemDriver.exe --check gem_config.json)", 2);
    std::shared_ptr<Config> c; try { c = Config::load(path); } catch (const std::exception& e) { return complain("설정을 읽을 수 없습니다: " + path + "\n" + e.what(), 2); }
    if (option == "--check") { out("설정 정상: 변수 " + str(c->variables.size()) + ", 이벤트 " + str(c->events.size()) + ", 알람 " + str(c->alarms.size()) + " (" + path + ")"); return 0; }
    if (option == "--list")
    {
        std::map<int64, std::string> v, k, e, l; for (const auto& x : c->variables) v[x.id] = "변수," + str(x.id) + "," + x.name + "," + x.type + "," + x.unit; for (const auto& x : c->constants) k[x.id] = "상수," + str(x.id) + "," + x.name + "," + x.type + "," + x.unit; for (const auto& x : c->events) e[x.id] = "이벤트," + str(x.id) + "," + x.name + ",,"; for (const auto& x : c->alarms) l[x.id] = "알람," + str(x.id) + "," + x.text + ",,";
        out("구분,번호,이름,형식,단위"); for (const auto* t : { &v, &k, &e, &l }) for (const auto& x : *t) out(x.second); return 0;
    }
    const std::string key = c->transport == "hsms" && c->port == 0 ? "pid_" + str(GetCurrentProcessId()) : c->key(); const std::wstring mutexName = wide("Local\\GemDriver_" + key), eventName = wide("Local\\GemDriver_stop_" + key);
    if (option == "--stop")
    {
        HANDLE e = OpenEventW(EVENT_MODIFY_STATE, FALSE, eventName.c_str()); if (!e) return complain("실행 중이 아닙니다.", 4); SetEvent(e); CloseHandle(e); for (int i = 0; i < 100; i++) { Sleep(100); HANDLE h = OpenMutexW(SYNCHRONIZE, FALSE, mutexName.c_str()); if (!h) { out("끝냈습니다."); return 0; } CloseHandle(h); } return complain("10초 안에 끝나지 않았습니다.", 5);
    }
    if (!CreateMutexW(0, TRUE, mutexName.c_str()) || GetLastError() == ERROR_ALREADY_EXISTS) return complain("이미 실행 중입니다.", 3); // 0이면 관리자 권한으로 돌고 있는 것
    quitEvent = CreateEventW(0, TRUE, FALSE, eventName.c_str()); int code = 0;
    try
    {
        FileLog log(c->logDir, c->logDays, true); theLog = &log; Threads* threads = new Threads(); threads->onError = [&log](const std::string& s) { log.write("스레드 오류: " + s); }; SetUnhandledExceptionFilter(onCrash); std::set_terminate([] { if (theLog) { theLog->write("치명적 오류: 처리되지 않은 예외"); theLog->stop(); } ExitProcess(9); });
        try
        {
            // 이 객체들은 일부러 지우지 않는다. 끝낼 때 다른 스레드가 아직 쓰고 있을 수 있고, 프로그램이 끝나면 함께 사라진다
            Equipment* eq = new Equipment(c, log, *threads); Api* api = new Api(*eq, log, *threads); Gateway* gw = new Gateway(*api, c->apiPort, log, *threads); SetConsoleCtrlHandler(onConsole, TRUE); eq->start(); gw->start();
            log.write("시작: 서버용 " + (c->transport == "secs1" ? "직렬 " + c->comPort + " " + str(c->baud) + "bps" : "포트 " + str(eq->port()) + " (" + c->mode + ")") + (c->gem300.enabled ? ", GEM300 사용" : "") + ", 장비 프로그램용 포트 " + str(gw->port()) + ". 끝내려면 Ctrl+C");
            WaitForSingleObject(quitEvent, INFINITE); log.write("종료"); gw->stop(); eq->flush(2000); api->stop(); eq->stop(); threads->join(1500);
        }
        catch (const std::exception& e) { log.write(std::string("시작 실패: ") + e.what()); code = 1; }
        log.stop(); theLog = 0; finished.set(); std::fflush(stdout); ExitProcess((UINT)code); // 남은 스레드를 기다리지 않고 끝낸다
    }
    catch (const std::exception& e) { return complain(std::string("시작 실패: ") + e.what(), 1); }
}
