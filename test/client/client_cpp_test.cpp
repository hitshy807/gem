// C++ 연결 코드를 화면 프로그램처럼 쓰는 시험: client_cpp_test.exe <포트 또는 설정 파일>   포트면 GemDriver.exe, 설정 파일이면 GemDriver.dll
#include "../../client_cpp/GemClient.h"
#include <iostream>

static int ok = 0, bad = 0; static std::string arg; static bool dll;
static void Ck(const char* name, bool b, const std::string& info = "") { if (b) { ok++; return; } bad++; std::cout << "FAIL " << name << "  (" << info << ")" << std::endl; }
static bool Until(const std::function<bool()>& f, int ms = 8000) { const ULONGLONG t = GetTickCount64(); while (!f()) { if (GetTickCount64() - t > (ULONGLONG)ms) return false; Sleep(5); } return true; }
static bool Begin(gem::Client& g) { if (!dll) { g.Start(atoi(arg.c_str())); return true; } const gem::Result r = g.Start(arg); if (!r.ok) std::cout << r.error << std::endl; return r.ok; }
// 이 프로그램이 실행하는 다른 프로그램에 물려주게 되어 있는 소켓의 수. 0이어야 한다
static int Lent() { int n = 0; for (std::intptr_t h = 4; h < 100000; h += 4) { DWORD f = 0; int type = 0, k = sizeof type; if (GetHandleInformation((HANDLE)h, &f) && (f & HANDLE_FLAG_INHERIT) && !getsockopt((SOCKET)h, SOL_SOCKET, SO_TYPE, (char*)&type, &k)) n++; } return n; }

int main(int argc, char** argv)
{
    SetConsoleOutputCP(CP_UTF8); if (argc < 2) return 2; arg = argv[1]; dll = arg.size() > 5 && arg.substr(arg.size() - 5) == ".json"; const HWND w = CreateWindowW(L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, 0, 0, 0); ULONGLONG t = 0; int took = 0; const auto stop = [&](gem::Client& g) { t = GetTickCount64(); const bool r = g.Stop(); took = (int)(GetTickCount64() - t); return r; };
    {
        gem::Client g; std::atomic<int> hello{ 0 }, inside{ 0 }, told{ 0 }; std::atomic<bool> in{ false }, write{ false };
        g.OnEvent = [&](const gem::Json& e) { const std::string& x = e["evt"].text; if (x == "hello") hello++; if (x != "control") return; if (write) { in = true; Sleep(200); SendMessageW(w, WM_SETTEXT, 0, (LPARAM)L"HI"); told++; } else if (!inside) inside = g.Stop() ? 1 : 2; };
        Ck("시작", Begin(g)); Ck("현재 상태가 옴", Until([&] { return hello == 1; }) && g.Connected()); Ck("값과 이벤트", g.Set({ { 1101, "STRIP-1" } }).ok && g.Event(1000).ok && !g.Set({ { 999999, "1" } }).ok); const int n = Lent(); Ck("실행한 다른 프로그램에 소켓을 물려주지 않음", n == 0, std::to_string(n) + "개");
        g.Online(false); Ck("알림 처리 함수 안에서 Stop을 부르면 끝내지 않고 알려 줌", Until([&] { return inside != 0; }) && inside == 2 && g.Status().ok); write = true; g.Online(true); Until([&] { return in.load(); }); const bool r = stop(g); wchar_t x[9] = L""; GetWindowTextW(w, x, 9); Ck("알림 처리 함수가 화면에 글자를 쓰는 중에 화면 스레드가 끝내도 서로 막히지 않음", r && told >= 1 && std::wstring(x) == L"HI" && took < 2500, std::to_string(took) + "ms");
        Ck("끝낸 뒤 명령은 오류로 돌아옴", !g.Connected() && !g.Status().ok && g.Stop()); write = false; Ck("같은 객체로 다시 시작", Begin(g) && Until([&] { return hello == 2; }) && g.Status().ok);
    }
    {
        // 알림 처리가 끝나지 않았는데 창을 닫아 객체가 지워지는 경우
        gem::Client* c = new gem::Client; auto value = std::make_shared<int>(7); const std::weak_ptr<int> watch = value; std::atomic<bool> in{ false }, go{ !dll }; std::atomic<int> got{ 0 }; std::atomic<bool>*pi = &in, *pg = &go; std::atomic<int>* pr = &got;
        c->OnEvent = [value, pi, pg, pr](const gem::Json& e) { if (e["evt"].text != "hello") return; *pi = true; Sleep(1000); while (!*pg) Sleep(5); *pr = *value; }; value.reset(); Begin(*c); Until([&] { return in.load(); }); const bool r = stop(*c); delete c;
        if (dll) Ck("알림 처리가 5초 넘게 걸리면 두고 끝냈다고 알려 줌", !r && took > 4000 && took < 6500, std::to_string(took) + "ms"); else Ck("알림 처리가 끝나기를 기다렸다가 끝냄", r && took > 500 && got == 7, std::to_string(took) + "ms"); go = true; Ck("지워진 뒤에도 돌고 있던 처리 함수가 쓰는 값은 남아 있고, 다 돌면 지워짐", Until([&] { return got == 7 && watch.expired(); }), std::to_string(got));
    }
    {
        // 다른 스레드에서 시작하는 중에 창을 닫음
        LARGE_INTEGER f, a, b; QueryPerformanceFrequency(&f); int left = 0; for (int k = 0; k < 60; k++) { gem::Client g; std::atomic<bool> go{ false }; std::thread th([&] { go = true; Begin(g); }); while (!go) {} QueryPerformanceCounter(&a); do QueryPerformanceCounter(&b); while ((b.QuadPart - a.QuadPart) * 1000000 / f.QuadPart < k * 200); g.Stop(); th.join(); g.Stop(); if (g.Connected() || g.Status().ok) left++; if (!dll) continue; gem::Client h; if (!Begin(h)) left++; } Ck("다른 스레드에서 시작하는 중에 끝내도 남는 것이 없음", left == 0, std::to_string(left) + "번");
    }
    std::cout << "== client_cpp" << (dll ? " dll" : "") << ": " << ok << " 통과, " << bad << " 실패" << std::endl; return bad;
}
