/* 사용 예(C): sample_c.exe [포트]                GemDriver.exe 에 붙는 방식(gem_client.c 와 함께 컴파일)
              sample_c_dll.exe [설정 파일]       GemDriver.dll 방식(GEM_USE_DLL 을 정의하고 GemDriver.lib 와 링크) */
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gem_client.h"

static volatile LONG stop_ = 0;

static void on_gem(GemClient *g, const char *type, const char *json, void *user)
{
    char name[64], v[128]; GemValue val; (void)user;
    if (strcmp(type, "command") == 0) {
        gem_json_get(json, "name", name, sizeof name); gem_json_get(json, "params.0.value", v, sizeof v);
        printf("command: %s = %s\n", name, v);
        gem_reply(g, gem_json_int(json, "token", 0), 0);              /* 0 = 수락 */
        if (strcmp(name, "START") == 0) { val.id = 1001; val.value = v; gem_event(g, 1000, &val, 1); }
    }
    else if (strcmp(type, "recipeReceived") == 0) { gem_json_get(json, "ppid", v, sizeof v); printf("recipe: %s\n", v); }
    else if (strcmp(type, "terminal") == 0) { gem_json_get(json, "text.0", v, sizeof v); printf("message: %s\n", v); if (strcmp(v, "QUIT") == 0) stop_ = 1; }
    else printf("%s\n", type);
    fflush(stdout);
}

int main(int argc, char **argv)
{
    GemValue v[2]; int i, r; char e[1024];
#ifdef GEM_USE_DLL
    GemClient *g = gem_start(argc > 1 ? argv[1] : "config\\gem_config.json", on_gem, 0);
#else
    GemClient *g = gem_open(argc > 1 ? atoi(argv[1]) : 5100, on_gem, 0);
#endif
    if (!g) { gem_last_error(0, e, sizeof e); printf("start failed: %s\n", e); return 2; }
    for (i = 0; i < 600 && !stop_; ++i) {
        if (i == 30) {
            v[0].id = 1101; v[0].value = "STRIP-001"; v[1].id = 6; v[1].value = "3";
            r = gem_set(g, v, 2); if (r < 0) { gem_last_error(g, e, sizeof e); printf("set failed: %s\n", e); }
            gem_alarm(g, 10101, 1); gem_alarm(g, 10101, 0);
            printf("map upload: %d\n", gem_map_upload(g, "STRIP-001", "OP10", 2, 2, 3, 1, "110111")); fflush(stdout);
        }
        Sleep(100);
    }
    gem_close(g); return stop_ ? 0 : 1;
}
