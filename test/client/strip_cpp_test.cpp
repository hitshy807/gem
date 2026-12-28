// C++ 연결 코드(GemClient.h)로 스트립 정보와 맵을 주고받는 시험. 서버 노릇을 하는 test\strip_bindings.py 가 실행한다.
// strip_cpp_test.exe 포트(exe 방식) 또는 설정 파일(DLL 방식). 서버가 어떻게 답할지는 스트립 ID로 고른다
#include "../../client_cpp/GemClient.h"
#include <cstdio>
using namespace gem; static int ok, bad;
static void ck(const char* n, bool b, const Result& r = Result()) { if (b) ++ok; else { ++bad; printf("FAIL %s / ok=%d / %s\n", n, r.ok, r.error.c_str()); } }
static bool attr(const Result& r, const char* k, const char* v) { return r.value["attrs"][k].text == v; }
static bool no(const Result& r) { return !r.ok && !r.error.empty(); }
int main(int argc, char** argv)
{
    SetConsoleOutputCP(65001); if (argc < 2) return 2; const std::string a = argv[1]; const bool dll = a.find_first_not_of("0123456789") != std::string::npos; Client c; Result r;
    if (dll) { r = c.Start(a); ck("시작", r.ok, r); } else c.Start(atoi(argv[1]));
    auto ready = [&](int ms) { for (const DWORD t = GetTickCount(); GetTickCount() - t < (DWORD)ms; Sleep(50)) { const Result s = c.Status(); if (s.ok && s.value["communicating"].True() && s.value["controlCode"].text == "5") return true; } return false; };
    auto timed = [&](const std::function<Result()>& f, DWORD& t) { t = GetTickCount(); const Result x = f(); t = GetTickCount() - t; return x; }; DWORD t;
    ck("온라인", ready(10000));
    r = c.LotInfo("OK1"); ck("스트립 정보", r.ok && r.value["ack"].text == "0" && r.value["id"].text == "OK1" && attr(r, "Lot_No", "LOT-OK1") && attr(r, "Dcc", "D1") && attr(r, "Operation_Code", "1000"), r);
    r = c.MapDownload("OK1"); ck("맵 받기", r.ok && attr(r, "Rows", "2") && attr(r, "Columns", "3") && attr(r, "OriginLocation", "2") && r.value["attrs"]["CellGrade"].items.size() == 6 && r.value["attrs"]["CellGrade"].items[3].text == "2", r);
    r = c.MapUpload("OK1", "1000", 2, 2, 3, 1, "1A0101"); ck("맵 보내기", r.ok && r.value["ack"].text == "0", r);
    r = c.LotInfo("NO"); ck("스트립 정보를 서버가 거절: ok는 true, ack 1", r.ok && r.value["ack"].text == "1", r); r = c.MapUpload("NO", "1000", 2, 2, 3, 1, "110101"); ck("맵 보내기를 서버가 거절: ok는 true, ack 1", r.ok && r.value["ack"].text == "1", r);
    r = timed([&] { return c.LotInfo("QUIET"); }, t); ck("서버가 답하지 않음: T3 뒤에 오류", no(r) && r.error.find("T3") != std::string::npos && t > 2500 && t < 4500, r);
    for (const char* s : { "ABORT", "EMPTY", "SHAPE" }) { r = c.LotInfo(s); ck(s, no(r), r); r = c.MapDownload(s); ck(s, no(r), r); r = c.MapUpload(s, "1000", 2, 2, 3, 1, "110101"); ck(s, no(r), r); }
    r = c.MapUpload("BADSEND", "1000", 2, 2, 2, 1, "111"); ck("칸 수가 다름: 보내지 않고 오류", no(r) && r.error.find("2x2 / 3") != std::string::npos, r); r = c.MapUpload("BADSEND", "1000", 2, 0, 3, 1, ""); ck("행이 0", no(r), r); r = c.MapUpload("BADSEND", "1000", 2, -1, 3, 1, "111"); ck("행이 음수", no(r), r); r = c.MapUpload("BADSEND", "1000", 300, 1, 3, 1, "111"); ck("원점 번호가 300", no(r), r);
    std::string big(5200, '0'); for (std::size_t i = 0; i < big.size(); i += 3) big[i] = '1'; r = c.MapDownload("BIG"); ck("5200칸 맵 받기", r.ok && r.value["attrs"]["CellGrade"].items.size() == 5200 && r.value["attrs"]["CellGrade"].items[5199].text == "1", r);
    r = c.MapUpload("BIG", "1000", 2, 40, 130, 1, big); ck("5200칸 맵 보내기", r.ok && r.value["ack"].text == "0", r); r = c.MapUpload("ECHO", "1000", 2, 40, 130, 1, big); ck("서버가 받은 맵을 답에 그대로 돌려줌", r.ok && r.value["ack"].text == "0", r);
    { std::atomic<int> mixed{ 0 }; std::vector<std::thread> w; for (int i = 0; i < 8; i++) w.emplace_back([&, i] { const std::string s = "P" + std::to_string(i); const Result x = c.LotInfo(s); if (!x.ok || x.value["attrs"]["Lot_No"].text != "LOT-" + s) mixed++; }); for (auto& x : w) x.join(); ck("8개를 한꺼번에: 답이 뒤섞이지 않음", mixed == 0); }
    r = c.Online(false); ck("오프라인", r.ok, r); r = timed([&] { return c.LotInfo("OFF"); }, t); ck("오프라인일 때 스트립 정보", no(r) && t < 500, r); r = timed([&] { return c.MapUpload("OFF", "1000", 2, 2, 3, 1, "110101"); }, t); ck("오프라인일 때 맵 보내기", no(r) && t < 500, r); c.Online(true); ck("다시 온라인", ready(5000)); r = c.LotInfo("OK2"); ck("다시 온라인이 된 뒤", r.ok && attr(r, "Lot_No", "LOT-OK2"), r);
    r = timed([&] { return c.LotInfo("CUT"); }, t); ck("답을 기다리는 중에 서버가 끊음", no(r) && t < 1500, r); r = c.MapDownload("OFF"); ck("서버와 끊긴 동안", no(r), r); ck("다시 붙음", ready(8000)); r = c.MapDownload("OK3"); ck("다시 붙은 뒤", r.ok && attr(r, "Columns", "3"), r);
    Result last; DWORD took = 0; std::thread w([&] { last = timed([&] { return c.LotInfo("LAST"); }, took); });
    if (dll) { Sleep(300); t = GetTickCount(); const bool ended = c.Stop(); ck("답을 기다리는 중에 Stop", ended && GetTickCount() - t < 4000); w.join(); ck("기다리던 호출도 오류로 돌아옴", no(last) && took < 4500, last); r = c.LotInfo("OFF"); ck("끝낸 뒤의 호출", no(r), r); }
    else { w.join(); ck("답을 기다리는 중에 GemDriver.exe 가 끝남", no(last) && took < 2500, last); r = timed([&] { return c.MapUpload("OFF", "1000", 2, 2, 3, 1, "110101"); }, t); ck("GemDriver.exe 가 없을 때", no(r) && t < 500, r); c.Stop(); }
    printf("%d 통과, %d 실패\n", ok, bad); return bad ? 1 : 0;
}
