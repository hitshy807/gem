/* 사용 예(C, GEM300): sample_gem300_c.exe [포트] 또는 sample_gem300_c_dll.exe [설정 파일]    설정은 config\gem_config_gem300.json
   로드포트 2개, 정렬기(ALIGNER), 스테이지(STAGE)가 있는 검사 장비를 흉내 낸다. 실제 장비에서는 load, unload, one_wafer 안을 센서·로봇 제어로 바꾸면 된다.
   시험용 입력은 서버의 글자 메시지(S10F3)로 받는다: "LOAD 1 CAR1 33133" = 1번 포트에 CAR1 도착(숫자는 칸별 상태, 3 = 기판 있음), "QUIT" = 끝 */
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gem_client.h"

#define PORTS 2
typedef struct Note { char *type, *json; struct Note *next; } Note;
typedef struct { char id[84], map[256]; int used; } Port;             /* used: 이 캐리어의 기판을 꺼내기 시작했는지 */
typedef struct { char slot[96]; int port; } Wafer;

static CRITICAL_SECTION lock_; static Note *first_, *last_; static HANDLE wake_;
static GemClient *g; static Port port_[PORTS + 1]; static Wafer wafer_[256]; static int count_, next_, quit_;
static char job_[84]; static int go_, bad_; static char want_;         /* want_: 서버가 시킨 일. p 멈춤, w 멈춰서 기다리는 중, s 정지, a 중단 */

/* ---------- GemDriver 가 알려 준 일은 쌓아 두기만 하고, 장비 동작은 main 한 곳에서 차례로 한다 ---------- */
static char *copy(const char *s) { char *p = (char *)malloc(strlen(s) + 1); if (p) strcpy(p, s); return p; }
static void on_gem(GemClient *c, const char *type, const char *json, void *user)
{
    Note *n = (Note *)calloc(1, sizeof *n); (void)c; (void)user; if (!n) return;
    n->type = copy(type); n->json = copy(json); if (!n->type || !n->json) { free(n->type); free(n->json); free(n); return; }
    EnterCriticalSection(&lock_); if (last_) last_->next = n; else first_ = n; last_ = n; LeaveCriticalSection(&lock_); SetEvent(wake_);
}

static int call(const char *cmd, const char *k1, const char *v1, const char *k2, const char *v2)
{
    char e[256]; int r = gem_cmd(g, 0, 0, cmd, k1, v1, k2, v2, (char *)0);   /* k2 가 0이면 거기서 끝난다 */
    if (r < 0) { gem_last_error(g, e, sizeof e); printf("%s refused: %s\n", cmd, e); }
    return r;
}
static const char *num(int n) { static char t[16]; sprintf(t, "%d", n); return t; }

/* ---------- 장비 동작 ---------- */
static void arrive(int p)                                               /* 캐리어가 놓임 → 번호 읽기. 칸 읽기는 서버가 번호를 확인해 준 뒤(idOk) */
{
    if (call("carrierPlaced", "port", num(p), 0, 0) == GEM_OK) { port_[p].used = 0; call("carrierId", "port", num(p), "carrier", port_[p].id); }
}
static void unload(int p, const char *result)                           /* 다 썼음 → 가져가도 됨 → 반송 장치가 가져감 */
{
    if (port_[p].used) call("carrierAccess", "port", num(p), "state", result);
    call("readyToUnload", "port", num(p), 0, 0); Sleep(100); call("carrierRemoved", "port", num(p), 0, 0); memset(&port_[p], 0, sizeof port_[p]);
}
static void one_wafer(const Wafer *w)
{
    if (!port_[w->port].used) { port_[w->port].used = 1; call("carrierAccess", "port", num(w->port), "state", "InAccess"); }
    call("substMove", "at", w->slot, "location", "ALIGNER"); Sleep(10); call("substMove", "at", "ALIGNER", "location", "STAGE");
    call("substProcess", "at", "STAGE", "state", "InProcess"); Sleep(40); call("substProcess", "at", "STAGE", "state", "Processed");
    call("substMove", "at", "STAGE", "location", w->slot);
}
static void finish(const char *state) { call("pjState", "job", job_, "state", state); printf("job %s %s\n", job_, state); if (strcmp(state, "complete")) bad_ = 1; job_[0] = 0; go_ = 0; want_ = 0; }
static int step(void)                                                   /* 기판을 하나 끝낼 때마다 서버가 시킨 일이 있는지 본다. 할 일이 없으면 0 */
{
    if (!job_[0]) return 0;
    if (want_ == 'a') { finish("aborted"); return 1; }
    if (want_ == 's') { finish("stopped"); return 1; }
    if (want_ == 'p') { call("pjState", "job", job_, "state", "paused"); want_ = 'w'; return 1; }
    if (want_ == 'w' || !go_) return 0;
    if (next_ < count_) one_wafer(&wafer_[next_++]); else finish("complete");
    return 1;
}
static void setup(const char *json)                                     /* 잡에 적힌 캐리어와 칸으로 작업 목록을 만든다 */
{
    char path[40], id[84]; int i, k, p, s, n; count_ = next_ = go_ = 0; want_ = 0; gem_json_get(json, "job", job_, sizeof job_);
    for (i = 0; i < gem_json_count(json, "materials"); ++i) {
        sprintf(path, "materials.%d.id", i); gem_json_get(json, path, id, sizeof id); for (p = 1; p <= PORTS && strcmp(port_[p].id, id); ++p) {}
        if (p > PORTS) continue;
        sprintf(path, "materials.%d.slots", i); n = gem_json_count(json, path);
        for (k = 0; k < (n > 0 ? n : (int)strlen(port_[p].map)) && count_ < 256; ++k) {
            if (n > 0) { sprintf(path, "materials.%d.slots.%d", i, k); s = (int)gem_json_int(json, path, 0); } else { if (port_[p].map[k] != '3') continue; s = k + 1; }   /* 칸을 안 적었으면 전부 */
            sprintf(wafer_[count_].slot, "%s.%02d", id, s); wafer_[count_++].port = p;
        }
    }
    printf("job %s: %d wafers\n", job_, count_); call("pjState", "job", job_, "state", "setupDone");
}

/* ---------- 알림 처리 ---------- */
static void handle(const char *type, const char *json)
{
    char act[32], id[84], t[256]; int p; long token = gem_json_int(json, "token", 0); gem_json_get(json, "action", act, sizeof act);
    if (!strcmp(type, "hello")) {                                       /* GemDriver 와 (다시) 연결됨. 다시 켜진 것이면 잡과 캐리어 목록이 비어 있다 */
        static char all[262144]; if (job_[0] && gem_cmd(g, all, sizeof all, "gem300", (char *)0) == GEM_OK && !strstr(all, job_)) { printf("job %s lost\n", job_); job_[0] = 0; go_ = 0; want_ = 0; }
        for (p = 1; p <= PORTS; ++p) if (port_[p].id[0]) arrive(p);      /* 놓여 있는 캐리어를 다시 알린다. 이미 아는 캐리어면 거절되고 끝난다 */
    }
    else if (!strcmp(type, "terminal")) {
        gem_json_get(json, "text.0", t, sizeof t); if (!strcmp(t, "QUIT")) quit_ = 1;
        else if (sscanf(t, "LOAD %d %83s", &p, id) == 2 && p >= 1 && p <= PORTS && !port_[p].id[0]) { strcpy(port_[p].id, id); sscanf(t, "%*s %*d %*s %255s", port_[p].map); arrive(p); }
    }
    else if (!strcmp(type, "carrier")) {
        p = (int)gem_json_int(json, "port", 0); if (p < 1 || p > PORTS) return;
        if (!strcmp(act, "idOk")) call("slotMap", "port", num(p), "map", port_[p].map); else if (!strcmp(act, "cancel")) unload(p, "CarrierStopped");
    }
    else if (!strcmp(type, "job")) {
        gem_json_get(json, "kind", t, sizeof t); gem_json_get(json, "job", id, sizeof id);
        if (!strcmp(t, "cj")) { if (!strcmp(act, "completed")) { for (p = 1; p <= PORTS; ++p) if (port_[p].used) unload(p, bad_ ? "CarrierStopped" : "CarrierComplete"); bad_ = 0; } }
        else if (!strcmp(act, "setup")) setup(json);
        else if (strcmp(id, job_)) return;
        else if (!strcmp(act, "start")) go_ = 1; else if (!strcmp(act, "pause")) want_ = 'p'; else if (!strcmp(act, "resume")) want_ = 0; else if (!strcmp(act, "stop")) want_ = 's'; else if (!strcmp(act, "abort")) want_ = 'a';
    }
    else if (!strcmp(type, "processJobCreate") && gem_json_count(json, "jobs.0.materials") > PORTS) gem_answer(g, token, 1, "TOO MANY CARRIERS");   /* 받을 수 없으면 0이 아닌 값과 이유 */
    else if (!strcmp(type, "carrierTagRead")) { gem_json_get(json, "carrier", id, sizeof id); sprintf(t, "TAG-%s", id); gem_answer(g, token, 0, t); }
    else if (token > 0) gem_reply(g, token, 0);                          /* 그 밖의 물음은 수락 */
    else printf("%s\n", type);
    fflush(stdout);
}

int main(int argc, char **argv)
{
    Note *n; char e[1024]; InitializeCriticalSection(&lock_); wake_ = CreateEvent(0, FALSE, FALSE, 0);
#ifdef GEM_USE_DLL
    g = gem_start(argc > 1 ? argv[1] : "config\\gem_config_gem300.json", on_gem, 0);     /* GemDriver.dll 방식 */
#else
    g = gem_open(argc > 1 ? atoi(argv[1]) : 5100, on_gem, 0);                             /* GemDriver.exe 방식 */
#endif
    if (!g) { gem_last_error(0, e, sizeof e); printf("start failed: %s\n", e); return 2; }
    while (!quit_) {
        EnterCriticalSection(&lock_); n = first_; if (n) { first_ = n->next; if (!first_) last_ = 0; } LeaveCriticalSection(&lock_);
        if (n) { handle(n->type, n->json); free(n->type); free(n->json); free(n); }
        else if (!step()) WaitForSingleObject(wake_, 200);
    }
    gem_close(g); return 0;
}
