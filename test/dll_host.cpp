// GemDriver.dll을 GemDriver.exe처럼 보이게 하는 시험용 껍데기: GemDllHost.exe <설정 파일>
// 장비 프로그램용 포트로 온 요청은 모두 DLL의 함수로 넘기고, DLL이 부른 콜백은 접속한 곳에 보낸다. 그래서 exe용 시험을 DLL로도 그대로 돌릴 수 있다.
// 끝낼 때 gem_close가 깨끗이 끝나지 않으면 0이 아닌 코드로 끝나서 시험이 실패한다.
#include "../src/gateway.hpp"
#include "../client_c/gem_client.h"

#include <cstdio>
using namespace gem;

struct DllDoor : Door
{
    std::atomic<GemClient*> g{ 0 }; Workers slow; explicit DllDoor(Threads& t) : slow(t, 1100, 5000) {}
    static Json call(GemClient* g, const std::string& line) { char* a = gem_json_call(g, line.c_str(), -1); const std::string s = a ? a : "{\"ok\":false}"; gem_free(a); return Json::parse(s); }
    Json status() override { return *call(g, "{\"cmd\":\"status\"}").find("result"); }
    void handle(const std::string& line, const std::function<void(const Json&)>& answer, const std::function<bool()>& wanted) override // DLL의 함수는 답이 올 때까지 기다리므로, 오래 걸리는 명령은 따로 부른다
    {
        std::string cmd; try { const Json d = Json::parse(line); if (const Json* c = d.find("cmd")) cmd = c->text(); } catch (const Error&) {} bool wait = false; for (const char* x : { "send", "lotInfo", "mapDownload", "mapUpload", "terminal", "recipeUpload", "recipeRequest" }) wait = wait || cmd == x;
        if (!wait) answer(call(g, line)); else slow.run([this, line, answer, wanted] { if (wanted()) answer(call(g, line)); });
    }
    static void GEM_CC notice(GemClient* c, const char* type, const char* json, void* user)
    {
        DllDoor& me = *(DllDoor*)user; me.g = c; const std::string t = type; if (t == "connected" || t == "hello") return; const Json j = Json::parse(json); const Json* token = j.find("token"); if (token && !me.hasProgram()) gem_answer(c, (long)token->integer(), 2, ""); else me.tell(j);
    }
};

int wmain(int argc, wchar_t** argv)
{
    SetConsoleOutputCP(CP_UTF8); const auto complain = [](const std::string& s, int code) { std::fputs((s + "\n").c_str(), stderr); return code; }; if (argc < 2) return complain("설정 파일을 주세요", 2); const std::string path = fullPath(narrow(argv[1]));
    try
    {
        const auto c = Config::load(path); const std::string key = c->transport == "hsms" && c->port == 0 ? "pid_" + str(GetCurrentProcessId()) : c->key(); const HANDLE quit = CreateEventW(0, TRUE, FALSE, wide("Local\\GemDriver_stop_" + key).c_str());
        Threads threads; DllDoor door(threads); door.g = gem_start(path.c_str(), DllDoor::notice, &door); if (!door.g) { char t[4096]; gem_last_error(0, t, sizeof t); return complain(t, starts(t, "이미 실행 중") ? 3 : 1); }
        FileLog log(c->logDir, c->logDays, true); Gateway gw(door, c->apiPort, log, threads); gw.start();
        log.write("시작: 서버용 " + (c->transport == "secs1" ? "직렬 " + c->comPort : "포트 " + door.status().find("port")->text() + " (" + c->mode + ")") + ", DLL " + str(sizeof(void*) * 8) + "비트, 장비 프로그램용 포트 " + str(gw.port()));
        WaitForSingleObject(quit, INFINITE); gw.stop(); const int64 t = monotonicMs(); const int r = gem_close(door.g); if (r != GEM_OK) log.write("치명적 오류: gem_close가 " + str(r)); if (monotonicMs() - t > 4000) log.write("gem_close에 " + str(monotonicMs() - t) + "ms 걸림"); log.stop(); std::fflush(stdout); ExitProcess(r == GEM_OK ? 0 : 20);
    }
    catch (const std::exception& e) { return complain("설정을 읽을 수 없습니다: " + path + "\n" + e.what(), 2); }
}
