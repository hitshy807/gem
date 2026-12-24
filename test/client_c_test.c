/* C 함수 집중 시험: client_c_test.exe [포트]  (포트를 주면 실행 중인 GemDriver.exe로 동시 호출도 시험)
                    client_c_test_dll.exe [설정 파일]  (GemDriver.dll 의 같은 함수를 시험) */
#define _CRT_SECURE_NO_WARNINGS
#include <winsock2.h>
#include <windows.h>
#include <process.h>
#pragma comment(lib, "ws2_32.lib")
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../client_c/gem_client.h"
static int ok, bad;
static void ck(const char *n, int b) { if (b) ++ok; else { ++bad; printf("FAIL %s\n", n); } }
static int get(const char *j, const char *p, const char *want) { char t[200]; int n = gem_json_get(j, p, t, sizeof t); return n == (int)strlen(want) && strcmp(t, want) == 0; }
static volatile LONG errs;
static unsigned __stdcall hammer(void *a)
{
    GemClient *g = (GemClient *)a; int i; GemValue v; char t[32], out[2048], small_[8];
    for (i = 0; i < 400; ++i) {
        sprintf(t, "S%lu-%d", GetCurrentThreadId(), i); v.id = 1101; v.value = t;
        if (gem_set(g, &v, 1) != GEM_OK) InterlockedIncrement(&errs);
        if (gem_call(g, "\"cmd\":\"status\"", out, sizeof out, 5000) != GEM_OK || gem_json_count(out, "eventsEnabled") < 0) InterlockedIncrement(&errs);
        if (gem_call(g, "\"cmd\":\"status\"", small_, sizeof small_, 5000) != GEM_ERR_BUFFER) InterlockedIncrement(&errs);
    }
    return 0;
}
/* 이 프로그램이 실행하는 다른 프로그램에 물려주게 되어 있는 소켓의 수. 0이어야 한다 */
static int lent(void) { size_t h; int n = 0; for (h = 4; h < 100000; h += 4) { DWORD f = 0; int type = 0, k = sizeof type; if (GetHandleInformation((HANDLE)h, &f) && (f & HANDLE_FLAG_INHERIT) && !getsockopt((SOCKET)h, SOL_SOCKET, SO_TYPE, (char *)&type, &k)) ++n; } return n; }
int main(int argc, char **argv)
{
    const char *j = " { \"a\" : \"x\\\"y\\\\z\\u0027\\uD55C\\ud83d\\ude00\" , \"n\":-12.5,\"b\":true,\"z\":null,\"e\":[],\"o\":{\"in}\":\"]\",\"deep\":[[1,2],[3,{\"k\":\"v,]\"}]]},\"last\":7}";
    char t[64]; int i, n; GemClient *g; HANDLE h[8]; GemValue v; const char *broken[] = { "", "{", "{\"a", "{\"a\"", "{\"a\":", "{\"a\":\"", "{\"a\":\"\\", "{\"a\":\"\\u12", "[1,", "{\"a\":[", "nul", "}", "{\"b\":1,\"a\"}" };
    ck("escape/unicode", get(j, "a", "x\"y\\z'\xED\x95\x9C\xF0\x9F\x98\x80")); ck("number", get(j, "n", "-12.5") && gem_json_int(j, "n", 0) == -12); ck("last key", gem_json_int(j, "last", 0) == 7);
    ck("nested", get(j, "o.deep.1.1.k", "v,]") && get(j, "o.deep.0.1", "2")); ck("raw array", get(j, "o.deep.0", "[1,2]")); ck("bracket in key", gem_json_get(j, "o.in}", t, sizeof t) == 1);
    ck("missing", gem_json_get(j, "nope", t, sizeof t) == GEM_NOT_FOUND && gem_json_get(j, "o.deep.9", t, sizeof t) == GEM_NOT_FOUND && gem_json_get(j, "e.0", t, sizeof t) == GEM_NOT_FOUND && gem_json_get(j, "n.x", t, sizeof t) == GEM_NOT_FOUND);
    ck("count", gem_json_count(j, "e") == 0 && gem_json_count(j, "o.deep") == 2 && gem_json_count(j, "a") == GEM_NOT_FOUND); ck("prefix key", gem_json_get("{\"ab\":1,\"a\":2}", "a", t, sizeof t) == 1 && t[0] == '2');
    for (i = 1; i < 12; ++i) { memset(t, 'Q', sizeof t); n = gem_json_get("{\"a\":\"0123456789\"}", "a", t, i); ck("small buffer", t[i] == 'Q' && (i > 10 ? n == 10 : n == GEM_ERR_BUFFER) && memchr(t, 0, (size_t)i) != 0); }
    for (i = 0; i < (int)(sizeof broken / sizeof *broken); ++i) { gem_json_get(broken[i], "a", t, sizeof t); gem_json_count(broken[i], "a"); ck("broken json", gem_json_get(broken[i], "a.b", t, sizeof t) < 0); }
#ifdef GEM_USE_DLL
    g = gem_start("no_such_file.json", 0, 0); v.id = 1; v.value = "x"; ck("no config file", !g && gem_event(g, 1, &v, 1) == GEM_ERR_STATE && !gem_connected(g)); gem_last_error(0, t, sizeof t); ck("last error", strlen(t) > 0); ck("close nothing", gem_close(g) == GEM_OK);
#else
    g = gem_open(1, 0, 0); v.id = 1; v.value = "x"; ck("no server", gem_event(g, 1, &v, 1) == GEM_ERR_CONNECT && !gem_connected(g)); gem_last_error(g, t, sizeof t); ck("last error", strlen(t) > 0); ck("close while connecting", gem_close(g) == GEM_OK);
#endif
    if (argc > 1) {
#ifdef GEM_USE_DLL
#define OPEN() gem_start(argv[1], 0, 0)
#else
#define OPEN() gem_open(atoi(argv[1]), 0, 0)
#endif
        g = OPEN(); for (i = 0; i < 50 && !gem_connected(g); ++i) Sleep(100);
        ck("no inheritable socket", gem_connected(g) && lent() == 0);
        for (i = 0; i < 8; ++i) h[i] = (HANDLE)_beginthreadex(0, 0, hammer, g, 0, 0);
        WaitForMultipleObjects(8, h, TRUE, 40000); ck("8 threads x 1200 calls", errs == 0); v.id = 999999; ck("rejected", gem_set(g, &v, 1) == GEM_ERR_REJECTED); gem_last_error(g, t, sizeof t); ck("reject reason", strlen(t) > 0);
        v.id = 1101; v.value = "q\"\\\t{}"; ck("special characters", gem_set(g, &v, 1) == GEM_OK && gem_call(g, "\"cmd\":\"get\",\"vid\":1101", t, sizeof t, 5000) == GEM_OK && get(t, "v", "q\"\\\t{}")); v.value = "\xED\x95\x9C"; ck("korean refused", gem_set(g, &v, 1) == GEM_ERR_REJECTED);
#ifdef GEM_USE_DLL
        ck("same config twice refused", !OPEN()); ck("close", gem_close(g) == GEM_OK); for (n = i = 0; i < 30; ++i) { g = OPEN(); Sleep(i % 4 * 5); if (gem_call(g, "\"cmd\":\"status\"", 0, 0, 5000) == GEM_OK && gem_close(g) == GEM_OK) ++n; } ck("30 start/close", n == 30);
#else
        for (i = 0; i < 30; ++i) { GemClient *k = OPEN(); Sleep(i % 4 * 5); gem_close(k); } ck("still alive after 30 open/close", gem_call(g, "\"cmd\":\"status\"", 0, 0, 5000) == GEM_OK); gem_close(g);
#endif
    }
    printf("== client_c: %d pass, %d fail\n", ok, bad); return bad != 0;
}
