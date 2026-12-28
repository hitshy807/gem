/* 장비 프로그램용 C 함수(exe 방식: GemDriver.exe 에 붙는다. DLL 방식이면 이 파일 대신 GemDriver.lib 를 넣는다). 설명은 gem_client.h */
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include <winsock2.h>
#include <windows.h>
#include <process.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gem_client.h"
#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#pragma warning(disable: 4127)
#endif

/* ---------- 늘어나는 문자열 ---------- */
typedef struct { char *p; size_t n, cap; int bad; } Buf;
static void put(Buf *b, const char *s, size_t n)
{
    char *q; size_t c;
    if (b->bad) return;
    if (b->n + n + 1 > b->cap) {
        c = b->cap ? b->cap : 256; while (c < b->n + n + 1) c *= 2;
        q = (char *)realloc(b->p, c); if (!q) { b->bad = 1; return; }
        b->p = q; b->cap = c;
    }
    memcpy(b->p + b->n, s, n); b->n += n; b->p[b->n] = 0;
}
static void puts_(Buf *b, const char *s) { put(b, s, strlen(s)); }
static void putn(Buf *b, long v) { char t[32]; sprintf(t, "%ld", v); puts_(b, t); }
static void putq(Buf *b, const char *s)
{
    char t[8]; unsigned char c;
    put(b, "\"", 1);
    for (; s && *s; ++s) {
        c = (unsigned char)*s;
        if (c == '"' || c == '\\') { t[0] = '\\'; t[1] = (char)c; put(b, t, 2); }
        else if (c < 32) { sprintf(t, "\\u%04x", c); put(b, t, 6); }
        else put(b, s, 1);
    }
    put(b, "\"", 1);
}

/* ---------- JSON 훑기(메모리 할당 없음) ---------- */
static const char *ws(const char *p) { while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p; return p; }
static const char *endstr(const char *p) { for (++p; *p; ++p) { if (*p == '\\') { if (!*++p) return 0; } else if (*p == '"') return p + 1; } return 0; }
static const char *endval(const char *p)
{
    int d = 0;
    p = ws(p);
    if (*p == '"') return endstr(p);
    if (*p != '{' && *p != '[') { const char *s = p; while (*p && !strchr(",]} \t\r\n", *p)) ++p; return p > s ? p : 0; }
    while (*p) {
        if (*p == '"') { p = endstr(p); if (!p) return 0; continue; }
        if (*p == '{' || *p == '[') ++d;
        if (*p == '}' || *p == ']') { if (--d == 0) return p + 1; }
        ++p;
    }
    return 0;
}
static const char *find(const char *p, const char *path)
{
    size_t n; const char *e; long i; int hit;
    if (!p) return 0;
    p = ws(p);
    while (path && *path) {
        e = strchr(path, '.'); n = e ? (size_t)(e - path) : strlen(path);
        if (*p == '{') {
            p = ws(p + 1);
            for (;;) {
                if (*p != '"') return 0;
                e = endstr(p); if (!e) return 0;
                hit = (size_t)(e - p) == n + 2 && memcmp(p + 1, path, n) == 0;
                p = ws(e); if (*p != ':') return 0;
                p = ws(p + 1); if (hit) break;
                p = endval(p); if (!p) return 0;
                p = ws(p); if (*p != ',') return 0;
                p = ws(p + 1);
            }
        } else if (*p == '[') {
            if (*path < '0' || *path > '9') return 0;
            i = atol(path); p = ws(p + 1); if (*p == ']') return 0;
            while (i-- > 0) { p = endval(p); if (!p) return 0; p = ws(p); if (*p != ',') return 0; p = ws(p + 1); }
        } else return 0;
        path += n; if (*path == '.') ++path;
    }
    return p;
}
static int hex4(const char *p, unsigned *v)
{
    int i; char c; *v = 0;
    for (i = 0; i < 4; ++i) { c = p[i]; *v <<= 4; if (c >= '0' && c <= '9') *v |= (unsigned)(c - '0'); else if (c >= 'a' && c <= 'f') *v |= (unsigned)(c - 'a' + 10); else if (c >= 'A' && c <= 'F') *v |= (unsigned)(c - 'A' + 10); else return 0; }
    return 1;
}
int GEM_CC gem_json_get(const char *json, const char *path, char *out, int size)
{
    const char *p = find(json, path), *e = p ? endval(p) : 0; int n = 0, k, i; unsigned u, l; char t[4];
    if (out && size > 0) out[0] = 0;
    if (!e) return GEM_NOT_FOUND;
    if (*p != '"') { n = (int)(e - p); if (!out || n >= size) return GEM_ERR_BUFFER; memcpy(out, p, (size_t)n); out[n] = 0; return n; }
    for (++p, --e; p < e; ) {
        k = 1; t[0] = *p++;
        if (t[0] == '\\') {
            t[0] = *p++;
            switch (t[0]) {
            case 'n': t[0] = '\n'; break; case 't': t[0] = '\t'; break; case 'r': t[0] = '\r'; break; case 'b': t[0] = '\b'; break; case 'f': t[0] = '\f'; break;
            case 'u':
                if (e - p < 4 || !hex4(p, &u)) return GEM_NOT_FOUND;
                p += 4;
                if (u >= 0xD800 && u < 0xDC00 && e - p >= 6 && p[0] == '\\' && p[1] == 'u' && hex4(p + 2, &l) && l >= 0xDC00 && l < 0xE000) { u = 0x10000 + ((u - 0xD800) << 10) + (l - 0xDC00); p += 6; }
                if (u < 0x80) t[0] = (char)u;
                else if (u < 0x800) { t[0] = (char)(0xC0 | u >> 6); t[1] = (char)(0x80 | (u & 63)); k = 2; }
                else if (u < 0x10000) { t[0] = (char)(0xE0 | u >> 12); t[1] = (char)(0x80 | ((u >> 6) & 63)); t[2] = (char)(0x80 | (u & 63)); k = 3; }
                else { t[0] = (char)(0xF0 | u >> 18); t[1] = (char)(0x80 | ((u >> 12) & 63)); t[2] = (char)(0x80 | ((u >> 6) & 63)); t[3] = (char)(0x80 | (u & 63)); k = 4; }
                break;
            default: break;
            }
        }
        if (!out || n + k >= size) return GEM_ERR_BUFFER;
        for (i = 0; i < k; ++i) out[n++] = t[i];
        out[n] = 0;
    }
    return n;
}
long GEM_CC gem_json_int(const char *json, const char *path, long def) { char t[40]; return gem_json_get(json, path, t, sizeof t) > 0 && (t[0] == '-' || (t[0] >= '0' && t[0] <= '9')) ? atol(t) : def; }
int GEM_CC gem_json_count(const char *json, const char *path)
{
    const char *p = find(json, path); int n = 0;
    if (!p || *p != '[') return GEM_NOT_FOUND;
    p = ws(p + 1); if (*p == ']') return 0;
    for (;;) { p = endval(p); if (!p) return GEM_NOT_FOUND; ++n; p = ws(p); if (*p == ']') return n; if (*p != ',') return GEM_NOT_FOUND; p = ws(p + 1); }
}

/* ---------- GemDriver.exe 와의 연결. DLL 안에서는 드라이버를 바로 부르므로 쓰지 않는다(dll\dll.cpp) ---------- */
#ifndef GEM_DLL_BUILD
typedef struct Wait { long id; char *json; int lost; HANDLE ev; struct Wait *next; } Wait;
typedef struct Note { char *type, *json; struct Note *next; } Note;
struct GemClient {
    int port; GemCallback cb; void *user; volatile LONG run, up; LONG id; SOCKET s; CRITICAL_SECTION sendlock, lock;
    HANDLE net, evt, wake; unsigned evt_id; Wait *waits; Note *first, *last; char err[256];
};
#ifdef _MSC_VER
#pragma comment(lib, "user32.lib")
#endif
static char *dup_(const char *s, size_t n) { char *p = (char *)malloc(n + 1); if (p) { memcpy(p, s, n); p[n] = 0; } return p; }
static void seterr(GemClient *g, const char *s) { EnterCriticalSection(&g->lock); strncpy(g->err, s, sizeof g->err - 1); g->err[sizeof g->err - 1] = 0; LeaveCriticalSection(&g->lock); }
static void note(GemClient *g, const char *type, const char *json)
{
    Note *n = (Note *)calloc(1, sizeof *n); if (!n) return;
    n->type = dup_(type, strlen(type)); n->json = dup_(json, strlen(json));
    if (!n->type || !n->json) { free(n->type); free(n->json); free(n); return; }
    EnterCriticalSection(&g->lock); if (g->last) g->last->next = n; else g->first = n; g->last = n; LeaveCriticalSection(&g->lock); SetEvent(g->wake);
}
static unsigned __stdcall event_thread(void *a)
{
    GemClient *g = (GemClient *)a; Note *n;
    for (;;) {
        EnterCriticalSection(&g->lock); n = g->first; if (n) { g->first = n->next; if (!g->first) g->last = 0; } LeaveCriticalSection(&g->lock);
        if (!n) { if (!g->run) return 0; WaitForSingleObject(g->wake, 200); continue; }
        if (g->cb && g->run) g->cb(g, n->type, n->json, g->user);
        free(n->type); free(n->json); free(n);
    }
}
static void line(GemClient *g, char *s, size_t n)
{
    char type[64]; long id; Wait *w;
    s[n] = 0;
    if (gem_json_get(s, "evt", type, sizeof type) >= 0) { note(g, type, s); return; }
    id = gem_json_int(s, "id", -1);
    EnterCriticalSection(&g->lock); for (w = g->waits; w; w = w->next) if (w->id == id) { w->json = dup_(s, n); SetEvent(w->ev); break; } LeaveCriticalSection(&g->lock);
}
static unsigned __stdcall net_thread(void *a)
{
    GemClient *g = (GemClient *)a; struct sockaddr_in ad; SOCKET s; int n, i, one = 1; char *buf = 0, *q, *nl; size_t len, cap = 0, from, b; Wait *w;
    while (g->run) {
        s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); if (s != INVALID_SOCKET) SetHandleInformation((HANDLE)s, HANDLE_FLAG_INHERIT, 0); /* 이 프로그램이 실행하는 다른 프로그램에 물려주지 않는다 */
        memset(&ad, 0, sizeof ad); ad.sin_family = AF_INET; ad.sin_port = htons((u_short)g->port); ad.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        if (s != INVALID_SOCKET && connect(s, (struct sockaddr *)&ad, sizeof ad) == 0) {
            setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (char *)&one, sizeof one);
            EnterCriticalSection(&g->sendlock); g->s = s; LeaveCriticalSection(&g->sendlock); g->up = 1; note(g, "connected", "{}"); len = 0;
            while (g->run) {
                if (len + 65537 > cap) { cap = cap ? cap * 2 : 131072; q = (char *)realloc(buf, cap); if (!q) { cap = 0; free(buf); buf = 0; break; } buf = q; }
                n = recv(s, buf + len, 65536, 0); if (n <= 0) break;
                from = len; len += (size_t)n; b = 0;
                while ((nl = (char *)memchr(buf + from, '\n', len - from)) != 0) { line(g, buf + b, (size_t)(nl - buf) - b); b = (size_t)(nl - buf) + 1; from = b; }
                memmove(buf, buf + b, len - b); len -= b;
            }
            g->up = 0; EnterCriticalSection(&g->sendlock); g->s = INVALID_SOCKET; LeaveCriticalSection(&g->sendlock); closesocket(s);
            EnterCriticalSection(&g->lock); for (w = g->waits; w; w = w->next) if (!w->json) { w->lost = 1; SetEvent(w->ev); } LeaveCriticalSection(&g->lock);
            note(g, "disconnected", "{}");
        } else if (s != INVALID_SOCKET) closesocket(s);
        for (i = 0; i < 10 && g->run; ++i) Sleep(100);
    }
    free(buf); return 0;
}
GemClient * GEM_CC gem_open(int port, GemCallback cb, void *user)
{
    WSADATA wd; GemClient *g = (GemClient *)calloc(1, sizeof *g);
    if (!g) return 0;
    if (WSAStartup(MAKEWORD(2, 2), &wd)) { free(g); return 0; }
    g->port = port; g->cb = cb; g->user = user; g->s = INVALID_SOCKET; g->run = 1; InitializeCriticalSection(&g->lock); InitializeCriticalSection(&g->sendlock);
    g->wake = CreateEvent(0, FALSE, FALSE, 0);
    g->evt = (HANDLE)_beginthreadex(0, 0, event_thread, g, 0, &g->evt_id); g->net = (HANDLE)_beginthreadex(0, 0, net_thread, g, 0, 0);
    if (!g->wake || !g->evt || !g->net) { gem_close(g); return 0; }
    return g;
}
/* gem_client.c 와 GemDriver.lib 를 함께 넣으면 두 방식의 함수가 섞인다. 그때 gem_start 는 여기로 오므로 이유를 알려 주고 시작하지 않는다 */
static int mixed;
GemClient * GEM_CC gem_start(const char *config, GemCallback cb, void *user) { (void)config; (void)cb; (void)user; mixed = 1; return 0; }
/* 콜백이 SendMessage로 이 스레드의 화면을 기다리고 있을 수 있으므로, 기다리는 동안 그런 메시지는 처리해 준다 */
static int ends(HANDLE h, DWORD ms)
{
    MSG m; DWORD from = GetTickCount(), used = 0, r;
    for (; used <= ms; used = GetTickCount() - from) { r = MsgWaitForMultipleObjectsEx(1, &h, ms - used, QS_SENDMESSAGE, MWMO_INPUTAVAILABLE); if (r != WAIT_OBJECT_0 + 1) return r == WAIT_OBJECT_0; PeekMessageW(&m, 0, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE); }
    return 0;
}
int GEM_CC gem_close(GemClient *g)
{
    Note *n;
    if (!g) return GEM_OK;
    if (GetCurrentThreadId() == g->evt_id) return GEM_ERR_STATE;
    g->run = 0; EnterCriticalSection(&g->sendlock); if (g->s != INVALID_SOCKET) shutdown(g->s, SD_BOTH); LeaveCriticalSection(&g->sendlock);
    if (g->wake) SetEvent(g->wake);
    if (g->net) { WaitForSingleObject(g->net, INFINITE); CloseHandle(g->net); }
    if (g->evt) { if (!ends(g->evt, 5000)) return GEM_ERR_TIMEOUT; CloseHandle(g->evt); } /* 콜백이 아직 돌고 있으면 g를 지우지 않고 남겨 둔다 */
    while ((n = g->first) != 0) { g->first = n->next; free(n->type); free(n->json); free(n); }
    if (g->wake) CloseHandle(g->wake);
    DeleteCriticalSection(&g->lock); DeleteCriticalSection(&g->sendlock); WSACleanup(); free(g); return GEM_OK;
}
int GEM_CC gem_connected(GemClient *g) { return g && g->up; }
void GEM_CC gem_last_error(GemClient *g, char *out, int size) { if (!out || size <= 0) return; out[0] = 0; if (!g) { if (mixed) strncat(out, "built with gem_client.c (exe mode). To use GemDriver.dll, remove gem_client.c and link GemDriver.lib", (size_t)size - 1); return; } EnterCriticalSection(&g->lock); strncpy(out, g->err, (size_t)size - 1); out[size - 1] = 0; LeaveCriticalSection(&g->lock); }

int GEM_CC gem_call(GemClient *g, const char *fields, char *out, int size, int timeout_ms)
{
    Buf b; Wait w, **q; size_t p; int k, r = GEM_OK; char t[256]; const char *s, *e;
    if (out && size > 0) out[0] = 0;
    memset(&b, 0, sizeof b); memset(&w, 0, sizeof w); w.id = InterlockedIncrement(&g->id); w.ev = CreateEvent(0, TRUE, FALSE, 0);
    puts_(&b, "{\"id\":"); putn(&b, w.id); puts_(&b, ","); puts_(&b, fields); puts_(&b, "}\n");
    if (b.bad || !w.ev) { free(b.p); if (w.ev) CloseHandle(w.ev); return GEM_ERR_MEMORY; }
    EnterCriticalSection(&g->lock); w.next = g->waits; g->waits = &w; LeaveCriticalSection(&g->lock);
    EnterCriticalSection(&g->sendlock);
    if (g->s == INVALID_SOCKET) r = GEM_ERR_CONNECT;
    for (p = 0; r == GEM_OK && p < b.n; p += (size_t)k) { k = send(g->s, b.p + p, (int)(b.n - p > 1048576 ? 1048576 : b.n - p), 0); if (k <= 0) { r = GEM_ERR_CONNECT; break; } }
    LeaveCriticalSection(&g->sendlock); free(b.p);
    if (r == GEM_OK && WaitForSingleObject(w.ev, (DWORD)timeout_ms) != WAIT_OBJECT_0) r = GEM_ERR_TIMEOUT;
    EnterCriticalSection(&g->lock); for (q = &g->waits; *q; q = &(*q)->next) if (*q == &w) { *q = w.next; break; } LeaveCriticalSection(&g->lock);
    CloseHandle(w.ev);
    if (r == GEM_OK && !w.json) r = w.lost ? GEM_ERR_CONNECT : GEM_ERR_MEMORY;
    if (r == GEM_ERR_CONNECT) seterr(g, "not connected to GemDriver"); else if (r == GEM_ERR_TIMEOUT) seterr(g, "timeout");
    if (r == GEM_OK) {
        if (gem_json_get(w.json, "ok", t, sizeof t) != 4) { r = GEM_ERR_REJECTED; gem_json_get(w.json, "error", t, sizeof t); seterr(g, t); }
        else if (out) { s = find(w.json, "result"); e = s ? endval(s) : 0; if (e) { if (e - s >= size) r = GEM_ERR_BUFFER; else { memcpy(out, s, (size_t)(e - s)); out[e - s] = 0; } } }
    }
    free(w.json); return r;
}
#endif

/* ---------- 자주 쓰는 명령 ---------- */
static void values(Buf *b, const GemValue *v, int n) { int i; puts_(b, ",\"values\":{"); for (i = 0; i < n; ++i) { if (i) puts_(b, ","); puts_(b, "\""); putn(b, v[i].id); puts_(b, "\":"); putq(b, v[i].value); } puts_(b, "}"); }
static int run(GemClient *g, Buf *b, int yes, int ms) { char t[16]; int r = b->bad ? GEM_ERR_MEMORY : gem_call(g, b->p, yes ? t : 0, yes ? (int)sizeof t : 0, ms); free(b->p); return r == GEM_OK && yes ? strcmp(t, "true") == 0 : r; }
int GEM_CC gem_set(GemClient *g, const GemValue *v, int n) { Buf b; memset(&b, 0, sizeof b); puts_(&b, "\"cmd\":\"set\""); values(&b, v, n); return run(g, &b, 0, 5000); }
int GEM_CC gem_event(GemClient *g, long id, const GemValue *v, int n) { Buf b; memset(&b, 0, sizeof b); puts_(&b, "\"cmd\":\"event\",\"ceid\":"); putn(&b, id); values(&b, v, n); return run(g, &b, 1, 5000); }
int GEM_CC gem_alarm(GemClient *g, long id, int on) { Buf b; memset(&b, 0, sizeof b); puts_(&b, "\"cmd\":\"alarm\",\"alid\":"); putn(&b, id); puts_(&b, on ? ",\"on\":true" : ",\"on\":false"); return run(g, &b, 1, 5000); }
int GEM_CC gem_reply(GemClient *g, long token, int code) { Buf b; memset(&b, 0, sizeof b); puts_(&b, "\"cmd\":\"reply\",\"token\":"); putn(&b, token); puts_(&b, ",\"code\":"); putn(&b, code); return run(g, &b, 0, 5000); }
int GEM_CC gem_answer(GemClient *g, long token, int code, const char *text) { Buf b; memset(&b, 0, sizeof b); puts_(&b, "\"cmd\":\"reply\",\"token\":"); putn(&b, token); puts_(&b, ",\"code\":"); putn(&b, code); puts_(&b, ",\"text\":"); putq(&b, text); return run(g, &b, 0, 5000); }
int GEM_CC gem_cmd(GemClient *g, char *out, int size, const char *cmd, ...)
{
    Buf b; va_list a; const char *k; int r;
    memset(&b, 0, sizeof b); puts_(&b, "\"cmd\":"); putq(&b, cmd);
    va_start(a, cmd); while ((k = va_arg(a, const char *)) != 0) { puts_(&b, ","); putq(&b, k); puts_(&b, ":"); putq(&b, va_arg(a, const char *)); } va_end(a);
    r = b.bad ? GEM_ERR_MEMORY : gem_call(g, b.p, out, size, 5000); free(b.p); return r;
}
int GEM_CC gem_online(GemClient *g, int on) { return gem_call(g, on ? "\"cmd\":\"online\"" : "\"cmd\":\"offline\"", 0, 0, 5000); }
int GEM_CC gem_remote(GemClient *g, int on) { return gem_call(g, on ? "\"cmd\":\"remote\"" : "\"cmd\":\"local\"", 0, 0, 5000); }
int GEM_CC gem_map_upload(GemClient *g, const char *strip, const char *oper, int origin, int rows, int cols, int block, const char *map)
{
    Buf b; char *t; int r; const size_t n = 65536 + (map ? strlen(map) * 160 : 0); memset(&b, 0, sizeof b); puts_(&b, "\"cmd\":\"mapUpload\",\"strip\":"); putq(&b, strip); puts_(&b, ",\"operation\":"); putq(&b, oper);
    puts_(&b, ",\"origin\":"); putn(&b, origin); puts_(&b, ",\"rows\":"); putn(&b, rows); puts_(&b, ",\"cols\":"); putn(&b, cols); puts_(&b, ",\"block\":"); putn(&b, block); puts_(&b, ",\"map\":"); putq(&b, map);
    if (b.bad || (t = (char *)malloc(n)) == 0) { free(b.p); return GEM_ERR_MEMORY; }
    r = gem_call(g, b.p, t, n > 0x7FFFFFFF ? 0x7FFFFFFF : (int)n, 60000); free(b.p); if (r == GEM_OK) r = (int)gem_json_int(t, "ack", GEM_ERR_REJECTED); free(t); return r;
}
