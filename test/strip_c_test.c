/* C 연결 코드로 스트립 정보와 맵을 주고받는 시험. 서버 노릇을 하는 test\strip_bindings.py 가 실행한다.
   strip_c_test.exe 포트          exe 방식
   strip_c_test_dll.exe 설정파일  DLL 방식. 서버가 어떻게 답할지는 스트립 ID로 고른다 */
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../client_c/gem_client.h"
static int ok, bad; static GemClient *g; static char out[400000], why[2048];
static void ck(const char *n, int b) { if (b) ++ok; else { ++bad; printf("FAIL %s / %.200s / %.200s\n", n, out, why); } }
static int is(const char *path, const char *want) { char t[300]; int n = gem_json_get(out, path, t, sizeof t); return n == (int)strlen(want) && !strcmp(t, want); }
static int ask(const char *cmd, const char *strip) { char q[300]; int r; sprintf(q, "\"cmd\":\"%s\",\"strip\":\"%s\"", cmd, strip); out[0] = why[0] = 0; r = gem_call(g, q, out, sizeof out, 60000); gem_last_error(g, why, sizeof why); return r; }
static int upload(const char *strip, int origin, int rows, int cols, const char *map) { int r = gem_map_upload(g, strip, "1000", origin, rows, cols, 1, map); out[0] = why[0] = 0; gem_last_error(g, why, sizeof why); return r; }
static int ready(int ms) { DWORD t = GetTickCount(); do { out[0] = 0; if (gem_call(g, "\"cmd\":\"status\"", out, sizeof out, 3000) == GEM_OK && is("communicating", "true") && is("controlCode", "5")) return 1; Sleep(50); } while (GetTickCount() - t < (DWORD)ms); return 0; }
static volatile LONG mixed;
static unsigned __stdcall one(void *a) { char q[100], t[4096], v[64], want[64]; sprintf(q, "\"cmd\":\"lotInfo\",\"strip\":\"P%d\"", (int)(size_t)a); sprintf(want, "LOT-P%d", (int)(size_t)a); if (gem_call(g, q, t, sizeof t, 60000) != GEM_OK || gem_json_get(t, "attrs.Lot_No", v, sizeof v) < 0 || strcmp(v, want)) InterlockedIncrement(&mixed); return 0; }
static int late; static DWORD took;
static unsigned __stdcall waiting(void *a) { char t[4096]; DWORD b = GetTickCount(); (void)a; late = gem_call(g, "\"cmd\":\"lotInfo\",\"strip\":\"LAST\"", t, sizeof t, 60000); took = GetTickCount() - b; return 0; }
int main(int argc, char **argv)
{
    char big[5201], small_[300]; int i, r; HANDLE h[8]; DWORD t; SetConsoleOutputCP(65001); if (argc < 2) return 2;
#ifdef GEM_USE_DLL
    g = gem_start(argv[1], 0, 0);
#else
    g = gem_open(atoi(argv[1]), 0, 0);
#endif
    ck("온라인", g && ready(10000));
    r = ask("lotInfo", "OK1"); ck("스트립 정보", r == GEM_OK && is("ack", "0") && is("id", "OK1") && is("attrs.Lot_No", "LOT-OK1") && is("attrs.Dcc", "D1") && is("attrs.Operation_Code", "1000"));
    r = ask("mapDownload", "OK1"); ck("맵 받기", r == GEM_OK && is("ack", "0") && is("attrs.Rows", "2") && is("attrs.Columns", "3") && is("attrs.OriginLocation", "2") && gem_json_count(out, "attrs.CellGrade") == 6 && is("attrs.CellGrade.3", "2"));
    ck("맵 보내기", upload("OK1", 2, 2, 3, "1A0101") == 0);
    r = ask("lotInfo", "NO"); ck("스트립 정보를 서버가 거절: ack 1", r == GEM_OK && is("ack", "1") && gem_json_count(out, "attrs") <= 0);
    ck("맵 보내기를 서버가 거절: 1을 돌려줌", upload("NO", 2, 2, 3, "110101") == 1);
    t = GetTickCount(); r = ask("lotInfo", "QUIET"); t = GetTickCount() - t; ck("서버가 답하지 않음: T3 뒤에 오류", r == GEM_ERR_REJECTED && strstr(why, "T3") && t > 2500 && t < 4500);
    ck("서버가 S14F0으로 끊음", ask("lotInfo", "ABORT") == GEM_ERR_REJECTED && why[0]); ck("맵 보내기에 S14F0", upload("ABORT", 2, 2, 3, "110101") == GEM_ERR_REJECTED && why[0]);
    ck("본문이 없는 답", ask("lotInfo", "EMPTY") == GEM_ERR_REJECTED && why[0]); ck("모양이 다른 답", ask("mapDownload", "SHAPE") == GEM_ERR_REJECTED && why[0]);
    ck("칸 수가 다름: 보내지 않고 오류", upload("BADSEND", 2, 2, 2, "111") == GEM_ERR_REJECTED && strstr(why, "2x2 / 3")); ck("행이 0", upload("BADSEND", 2, 0, 3, "") == GEM_ERR_REJECTED && why[0]); ck("행이 음수", upload("BADSEND", 2, -1, 3, "111") == GEM_ERR_REJECTED && why[0]); ck("원점 번호가 300", upload("BADSEND", 300, 1, 3, "111") == GEM_ERR_REJECTED && why[0]);
    ck("블록 크기가 음수: 보내지 않고 오류", gem_map_upload(g, "BADSEND", "1000", 2, 1, 3, -1, "111") == GEM_ERR_REJECTED); ck("영문 자리에 한글: 보내지 않고 오류", ask("lotInfo", "한글") == GEM_ERR_REJECTED && why[0]); ck("맵 칸에 한글", upload("BADSEND", 2, 1, 3, "1한1") == GEM_ERR_REJECTED && why[0]);
    r = ask("mapDownload", "BIG"); ck("5200칸 맵 받기", r == GEM_OK && gem_json_count(out, "attrs.CellGrade") == 5200 && is("attrs.CellGrade.5199", "1")); ck("받을 공간이 모자람", gem_call(g, "\"cmd\":\"mapDownload\",\"strip\":\"BIG\"", small_, sizeof small_, 60000) == GEM_ERR_BUFFER);
    for (i = 0; i < 5200; ++i) big[i] = "01"[i % 3 == 0]; big[5200] = 0; ck("5200칸 맵 보내기", upload("BIG", 2, 40, 130, big) == 0);
    r = upload("ECHO", 2, 40, 130, big); if (r) printf("     gem_map_upload = %d\n", r); ck("서버가 받은 맵을 답에 그대로 돌려줌", r == 0); // E39는 S14F4에 속성을 담아 돌려줄 수 있게 한다
    for (i = 0; i < 8; ++i) h[i] = (HANDLE)_beginthreadex(0, 0, one, (void *)(size_t)i, 0, 0); WaitForMultipleObjects(8, h, TRUE, 20000); ck("8개를 한꺼번에: 답이 뒤섞이지 않음", mixed == 0);
    ck("오프라인", gem_online(g, 0) == GEM_OK); t = GetTickCount(); ck("오프라인일 때 스트립 정보", ask("lotInfo", "OFF") == GEM_ERR_REJECTED && why[0]); ck("오프라인일 때 맵 보내기", upload("OFF", 2, 2, 3, "110101") == GEM_ERR_REJECTED && GetTickCount() - t < 500); gem_online(g, 1); ck("다시 온라인", ready(5000) && ask("lotInfo", "OK2") == GEM_OK && is("attrs.Lot_No", "LOT-OK2"));
    t = GetTickCount(); ck("답을 기다리는 중에 서버가 끊음", ask("lotInfo", "CUT") == GEM_ERR_REJECTED && why[0] && GetTickCount() - t < 1500); ck("서버와 끊긴 동안", ask("mapDownload", "OFF") == GEM_ERR_REJECTED && why[0]); ck("다시 붙은 뒤", ready(8000) && ask("mapDownload", "OK3") == GEM_OK && is("attrs.Columns", "3"));
    h[0] = (HANDLE)_beginthreadex(0, 0, waiting, 0, 0, 0);
#ifdef GEM_USE_DLL
    Sleep(300); t = GetTickCount(); r = gem_close(g); ck("답을 기다리는 중에 gem_close", r == GEM_OK && GetTickCount() - t < 4000); WaitForSingleObject(h[0], 10000); ck("기다리던 호출도 오류로 돌아옴", late < 0 && took < 4500);
#else
    WaitForSingleObject(h[0], 10000); ck("답을 기다리는 중에 GemDriver.exe 가 끝남", late == GEM_ERR_CONNECT && took < 2500); ck("GemDriver.exe 가 없을 때", ask("lotInfo", "OFF") == GEM_ERR_CONNECT && upload("OFF", 2, 2, 3, "110101") == GEM_ERR_CONNECT); gem_close(g);
#endif
    printf("%d 통과, %d 실패\n", ok, bad); return bad ? 1 : 0;
}
