/* GemDriver.exe 에 붙는 C 연결 코드. gem_client.c 와 이 파일 두 개만 프로젝트에 넣으면 된다.
   Windows 전용, 외부 라이브러리 없음, C89 문법(구형 컴파일러용). C++ 에서도 쓸 수 있다.
   - 값은 영문·숫자(ASCII)로 준다. SECS 문자열에는 한글을 넣을 수 없다.
   - 콜백은 별도 스레드에서 불린다. 콜백 안에서 gem_event, gem_reply 등을 불러도 되지만 gem_close 는 안 된다. */
#ifndef GEM_CLIENT_H
#define GEM_CLIENT_H
#ifdef __cplusplus
extern "C" {
#endif

typedef struct GemClient GemClient;
typedef struct GemValue { long id; const char *value; } GemValue;   /* 변수 번호와 값. 숫자도 문자열로 준다 */

/* type: "connected", "disconnected"(GemDriver와의 연결), "command", "control", "link", "terminal", "recipeReceived" ... */
typedef void (*GemCallback)(GemClient *g, const char *type, const char *json, void *user);

#define GEM_OK               0
#define GEM_ERR_CONNECT    (-1)   /* GemDriver에 연결되지 않음 */
#define GEM_ERR_TIMEOUT    (-2)
#define GEM_ERR_REJECTED   (-3)   /* 요청이 거절됨. 이유는 gem_last_error */
#define GEM_ERR_BUFFER     (-4)   /* 받을 공간이 모자람 */
#define GEM_ERR_MEMORY     (-5)
#define GEM_ERR_STATE      (-6)
#define GEM_NOT_FOUND      (-7)

GemClient *gem_open(int port, GemCallback cb, void *user);          /* 끊기면 자동으로 다시 붙는다. 보통 포트 5100 */
int  gem_close(GemClient *g);
int  gem_connected(GemClient *g);
void gem_last_error(GemClient *g, char *out, int size);

int gem_set(GemClient *g, const GemValue *v, int count);            /* 변수 값 바꾸기 */
int gem_event(GemClient *g, long ceid, const GemValue *v, int count); /* 이벤트 보고. 1=보냄, 0=서버가 켜지 않은 이벤트, 음수=오류 */
int gem_alarm(GemClient *g, long alid, int on);                     /* 1=보냄, 0=보낼 필요 없음, 음수=오류 */
int gem_reply(GemClient *g, long token, int code);                  /* "command"에 답. 0=수락 2=지금 불가 4=나중에 완료 */
int gem_online(GemClient *g, int on);
int gem_remote(GemClient *g, int on);
/* map: 1행 1열부터 가로로 rows*cols 글자. 반환: 서버 응답 코드(0=정상) 또는 음수 */
int gem_map_upload(GemClient *g, const char *strip, const char *operation, int origin, int rows, int cols, int block, const char *map);
/* fields 예: "\"cmd\":\"lotInfo\",\"strip\":\"S1\"" . 결과 JSON을 out에 담는다(out은 NULL 가능) */
int gem_call(GemClient *g, const char *fields, char *out, int size, int timeout_ms);

/* GEM300 명령 등. 이름과 값을 번갈아 주고 끝에 (char *)0 을 붙인다. 값은 모두 문자열로 준다("1", "true", "33133"). 결과 JSON은 out에(0 가능).
   예: gem_cmd(g, 0, 0, "carrierId", "port", "1", "carrier", "CAR1", (char *)0) */
int gem_cmd(GemClient *g, char *out, int size, const char *cmd, ...);
int gem_answer(GemClient *g, long token, int code, const char *text); /* gem_reply 와 같고 거절 이유나 읽은 내용을 함께 보낸다 */

/* JSON에서 값 꺼내기. path 예: "name", "params.0.value", "attrs.Lot_No". 반환: 길이 또는 음수 */
int  gem_json_get(const char *json, const char *path, char *out, int size);
long gem_json_int(const char *json, const char *path, long def);
int  gem_json_count(const char *json, const char *path);            /* 배열 개수 */

#ifdef __cplusplus
}
#endif
#endif
