/* 장비 프로그램용 C 함수. 두 가지 방식이 있고, 시작하는 함수만 다르다.
   - DLL 방식: 이 파일과 GemDriver.lib 를 프로젝트에 넣고 GemDriver.dll 을 실행 파일 옆에 둔다. gem_start(설정 파일)로 시작한다. GemDriver.exe 와 gem_client.c 는 필요 없다.
   - exe 방식: GemDriver.exe 를 따로 켜 두고, 이 파일과 gem_client.c 를 프로젝트에 넣는다. gem_open(포트)으로 시작한다.
   Windows 전용, 외부 라이브러리 없음, C89 문법(구형 컴파일러용). C++ 에서도 쓸 수 있다.
   - 값은 영문·숫자(ASCII)로 준다. SECS 문자열에는 한글을 넣을 수 없다.
   - 콜백은 별도 스레드에서 불린다. 화면을 바꾸려면 PostMessage 로 넘긴다. 콜백 안에서 gem_event, gem_reply 등을 불러도 되지만 gem_close 는 안 된다. */
#ifndef GEM_CLIENT_H
#define GEM_CLIENT_H
#ifdef __cplusplus
extern "C" {
#endif

#ifndef GEM_CC
#define GEM_CC __cdecl
#endif
typedef struct GemClient GemClient;
typedef struct GemValue { long id; const char *value; } GemValue;   /* 변수 번호와 값. 숫자도 문자열로 준다 */

/* type: "connected", "disconnected"(GemDriver.exe와의 연결. DLL 방식은 시작할 때 connected 한 번), "hello"(현재 상태), "command", "control", "link", "terminal", "recipeReceived" ... */
typedef void (GEM_CC *GemCallback)(GemClient *g, const char *type, const char *json, void *user);

#define GEM_OK               0
#define GEM_ERR_CONNECT    (-1)   /* GemDriver에 연결되지 않음 */
#define GEM_ERR_TIMEOUT    (-2)
#define GEM_ERR_REJECTED   (-3)   /* 요청이 거절됨. 이유는 gem_last_error */
#define GEM_ERR_BUFFER     (-4)   /* 받을 공간이 모자람 */
#define GEM_ERR_MEMORY     (-5)
#define GEM_ERR_STATE      (-6)   /* 지금 할 수 없음: 콜백 안에서 gem_close, 시작하지 않았거나 이미 끝낸 뒤의 호출 */
#define GEM_NOT_FOUND      (-7)

/* DLL 방식. 설정 파일로 드라이버를 이 프로그램 안에서 시작한다. 실패하면 0이고 이유는 gem_last_error(0, ...). 상대 경로는 작업 폴더에서 찾고, 없으면 실행 파일 옆에서 찾는다 */
GemClient * GEM_CC gem_start(const char *config, GemCallback cb, void *user);
/* exe 방식. 끊기면 자동으로 다시 붙는다. 보통 포트 5100 */
GemClient * GEM_CC gem_open(int port, GemCallback cb, void *user);
/* 프로그램을 끝내기 전에 부른다. DLL 방식은 남은 보고를 3초까지 보내고, 못 보낸 것은 spoolEnabled가 켜져 있으면 저장했다가 다음에 보낸다.
   GEM_ERR_TIMEOUT: 콜백이 5초 넘게 돌아오지 않아 두고 끝냄. 이때는 콜백이 쓰는 것을 지우면 안 된다.
   FreeLibrary로 DLL을 내리려면 gem_close가 GEM_OK를 돌려주고, 이 함수들을 부르던 다른 스레드도 모두 돌아온 뒤에 한다. */
int  GEM_CC gem_close(GemClient *g);
int  GEM_CC gem_connected(GemClient *g);
void GEM_CC gem_last_error(GemClient *g, char *out, int size);      /* UTF-8 */

int GEM_CC gem_set(GemClient *g, const GemValue *v, int count);            /* 변수 값 바꾸기 */
int GEM_CC gem_event(GemClient *g, long ceid, const GemValue *v, int count); /* 이벤트 보고. 1=보냄, 0=서버가 켜지 않은 이벤트, 음수=오류 */
int GEM_CC gem_alarm(GemClient *g, long alid, int on);                     /* 1=보냄, 0=보낼 필요 없음, 음수=오류 */
int GEM_CC gem_reply(GemClient *g, long token, int code);                  /* "command"에 답. 0=수락 2=지금 불가 4=나중에 완료 */
int GEM_CC gem_online(GemClient *g, int on);
int GEM_CC gem_remote(GemClient *g, int on);
/* map: 1행 1열부터 가로로 rows*cols 글자. 반환: 서버 응답 코드(0=정상) 또는 음수 */
int GEM_CC gem_map_upload(GemClient *g, const char *strip, const char *operation, int origin, int rows, int cols, int block, const char *map);
/* fields 예: "\"cmd\":\"lotInfo\",\"strip\":\"S1\"" . 결과 JSON을 out에 담는다(out은 NULL 가능) */
int GEM_CC gem_call(GemClient *g, const char *fields, char *out, int size, int timeout_ms);

/* GEM300 명령 등. 이름과 값을 번갈아 주고 끝에 (char *)0 을 붙인다. 값은 모두 문자열로 준다("1", "true", "33133"). 결과 JSON은 out에(0 가능).
   예: gem_cmd(g, 0, 0, "carrierId", "port", "1", "carrier", "CAR1", (char *)0) */
int GEM_CC gem_cmd(GemClient *g, char *out, int size, const char *cmd, ...);
int GEM_CC gem_answer(GemClient *g, long token, int code, const char *text); /* gem_reply 와 같고 거절 이유나 읽은 내용을 함께 보낸다 */

/* JSON에서 값 꺼내기. path 예: "name", "params.0.value", "attrs.Lot_No". 반환: 길이 또는 음수 */
int  GEM_CC gem_json_get(const char *json, const char *path, char *out, int size);
long GEM_CC gem_json_int(const char *json, const char *path, long def);
int  GEM_CC gem_json_count(const char *json, const char *path);     /* 배열 개수 */

/* DLL 방식에만 있음. 다른 언어에서 쓰기 쉬운 형태: 요청 JSON 한 줄을 주면 답 JSON 한 줄을 돌려준다. 예: {"cmd":"status"} → {"id":null,"result":{...},"ok":true}. 다 읽은 답은 gem_free 로 돌려준다 */
char * GEM_CC gem_json_call(GemClient *g, const char *request, int timeout_ms);
void   GEM_CC gem_free(char *text);

#ifdef __cplusplus
}
#endif
#endif
