// 사용 예: sample_cpp.exe [포트 또는 설정 파일]  — 장비 제어 프로그램이 해야 할 일을 그대로 보여 준다. 포트를 주면 GemDriver.exe 에 붙고, 설정 파일을 주면 GemDriver.dll 로 이 프로그램 안에서 돌린다.
#include "GemClient.h"
#include <iostream>

int main(int argc, char** argv)
{
    SetConsoleOutputCP(CP_UTF8);
    gem::Client g; std::atomic<bool> stop{ false };
    g.OnConnected = [](bool on) { std::cout << (on ? "GemDriver 연결" : "GemDriver 끊김") << std::endl; };
    g.OnEvent = [&](const gem::Json& e) {
        std::string k = e["evt"].text;
        if (k == "command") {
            std::cout << "서버 명령: " << e["name"].text; for (auto& p : e["params"].items) std::cout << " / " << p["name"].text << "=" << p["value"].text; std::cout << std::endl;
            g.Reply(e["token"].Int(), 0);                                   // 0 = 수락
            if (e["name"].text == "START" && !e["params"].items.empty()) g.Event(1000, { { 1001, e["params"].items[0]["value"].text } });
        }
        else if (k == "recipeReceived") std::cout << "레시피 받음: " << e["ppid"].text << std::endl;
        else if (k == "terminal") { std::cout << "서버 메시지: " << e["text"].items[0].text << std::endl; if (e["text"].items[0].text == "QUIT") stop = true; }
        else if (k == "control") std::cout << "제어 상태: " << e["state"].text << std::endl;
    };
    const std::string a = argc > 1 ? argv[1] : "5100";
    if (atoi(a.c_str()) > 0) g.Start(atoi(a.c_str()));                              // exe 방식
    else { gem::Result s = g.Start(a); if (!s.ok) { std::cout << "시작 실패: " << s.error << std::endl; return 2; } }   // DLL 방식
    for (int i = 0; i < 600 && !stop; ++i) {
        if (i == 30) {
            gem::Result r = g.Set({ { 1101, "STRIP-001" }, { 6, "3" } }); std::cout << "값 설정 " << (r.ok ? "성공" : r.error) << std::endl;
            g.Alarm(10101, true); g.Alarm(10101, false);
            r = g.MapUpload("STRIP-001", "OP10", 2, 2, 3, 1, "110111"); std::cout << "맵 올리기 " << (!r.ok ? r.error : r.value["ack"].text == "0" ? "성공" : "서버가 거절 ack=" + r.value["ack"].text) << std::endl;
        }
        Sleep(100);
    }
    g.Stop(); return stop ? 0 : 1;
}
