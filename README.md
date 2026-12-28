# GemDriver — 장비용 SECS/GEM · GEM300 통신 프로그램

장비를 고객사 서버(MES)에 연결하는 프로그램입니다. 상용 드라이버를 사지 않고 직접 만든 시험 버전입니다.

> **실제 장비와 고객사 서버에는 아직 연결해 보지 않았습니다.** SEMI 표준 원문도 보지 못하고 만들었습니다. 현장에 쓰기 전에 표준 원문, 고객사 사양서와 대조하고 고객사 확인을 받아야 합니다.

```
고객사 서버  ←(이더넷 HSMS 또는 직렬 SECS-I)→  GemDriver  ←→  장비 제어 프로그램
```

C++17로 만들었고, 따로 설치할 것이 없습니다. 장비 제어 프로그램은 C, C++, C# 어디서든 함수로 불러 씁니다. 붙이는 방법은 두 가지이고, 함수와 기능은 같습니다. **시작하는 한 줄만 다릅니다.**

| | DLL 방식 | exe 방식 |
|---|---|---|
| 쓰는 파일 | `GemDriver.dll`. 장비 프로그램 안에서 돎 | `GemDriver.exe`. 따로 켜 둠 |
| C에서 시작 | `gem_start("config\\gem_config.json", 콜백, 0)` | `gem_open(5100, 콜백, 0)` |
| C++, C#에서 시작 | `g.Start("config\\gem_config.json")` | `g.Start(5100)` |
| 장비 프로그램이 꺼지면 | 서버 연결도 끊김 | 서버 연결은 그대로. 그동안 서버의 명령은 거절 |
| 비트 수 | 장비 프로그램과 같은 것(`x64`, `x86`) | 상관없음 |
| 함께 붙는 장비 프로그램 | 1개 | 여러 개 |

같은 설정 파일로 둘을 동시에 켤 수는 없습니다. 기본 GEM과 GEM300은 설정으로 나눠 씁니다.

| 용도 | 설정 파일 |
|---|---|
| 기본 GEM | `config\gem_config.json` |
| GEM300 (300mm 웨이퍼 장비) | `config\gem_config_gem300.json` (`gem300.enabled`가 `true`) |

## XGEM을 쓰던 프로그램이라면

XGEM과 이름과 인자 순서가 같은 함수 195개, 이벤트 120개가 있습니다. 쓰던 코드를 거의 그대로 쓸 수 있습니다. 바꾸는 방법은 [`xgem\사용설명서.html`](xgem/사용설명서.html)에 있습니다(내려받아 브라우저로 엽니다).

| 언어 | 넣을 파일 | 바꿀 코드 | 예제 |
|---|---|---|---|
| C# | `XGemNet.dll` 참조, `GemDriver.dll` | `using GEM_XGem300Pro;`를 `using GEM_XGem;`과 `using XGem300ProNet = GEM_XGem.XGemNet;`으로 | `xgem\sample\SampleCs.cs` |
| VB.NET | 위와 같음 | 위와 같은 두 줄을 `Imports`로 | `xgem\sample\SampleVb.vb` |
| VC++ (MFC) | `xgem\XGem.h`, `GemDriver.dll` | `ON_EVENT` 줄을 `m_XGem.이벤트이름(this, &클래스::함수);`로 | `xgem\sample\SampleMfc.cpp` |

변수, 이벤트, 알람 번호는 `gem_config.json`에 새로 적어야 합니다. 아래 내용은 XGEM 이름을 쓰지 않고 우리 함수로 붙일 때의 설명입니다.

## 빌드와 실행

1. `build.cmd all`을 실행하면 `bin\GemDriver.exe`(64비트), `bin\x64\GemDriver.dll`, `bin\x86\GemDriver.dll`이 생깁니다. exe도 32비트로 만들려면 `build.cmd x86`입니다. Visual Studio 2019 이상의 C++ 도구가 필요하고, 만들어진 파일은 다른 PC에 복사만 하면 됩니다.
2. 설정 파일에 포트, 장비 번호(`deviceId`), 변수·이벤트·알람·명령 번호를 고객사 사양서대로 적습니다.
3. `bin\GemDriver.exe --check 설정파일`로 설정 오류를 확인합니다. `--list 설정파일`은 전체 번호표를 쉼표로 나눈 표로 보여 줍니다.
4. DLL 방식은 장비 프로그램과 함께 켜지고 꺼집니다. exe 방식은 `start.cmd 설정파일`로 실행하고, 끝낼 때는 Ctrl+C나 `bin\GemDriver.exe --stop 설정파일`입니다. 로그는 설정 파일 옆 `log` 폴더에 날짜별로 남습니다.

## 장비 프로그램 연결

| 언어 | 프로젝트에 넣을 파일 | 기본 예제 | GEM300 예제 |
|---|---|---|---|
| C | `client_c\gem_client.h`와 `GemDriver.lib`(DLL 방식) 또는 `gem_client.c`(exe 방식) | `sample.c` | `sample_gem300.c` |
| C++ (MFC 가능) | `client_cpp\GemClient.h` | `sample.cpp` | `sample_gem300.cpp` |
| C# | `client_cs\GemClient.cs` (`System.Web.Extensions` 참조 추가) | `Sample.cs` | `SampleGem300.cs` |

- DLL 방식이면 `GemDriver.dll`을 장비 프로그램의 실행 파일 옆에 둡니다.
- **장비 프로그램을 끝내기 전에 `gem_close`(C++ `Stop`, C# `Dispose`)를 부르세요.** DLL 방식은 이때 남은 보고를 3초까지 보내고, 못 보낸 것은 `spoolEnabled`가 켜져 있으면 저장했다가 다음에 보냅니다. 콜백 안에서는 부를 수 없습니다.
- `gem_close`가 `GEM_ERR_TIMEOUT`(C++ `Stop`은 false)을 돌려주면 콜백이 5초 넘게 돌고 있는 것입니다. 콜백이 쓰는 것을 지우지 마세요.
- **`hello` 알림이 오면 변수 값과 놓여 있는 캐리어를 알려 주세요.** 시작했을 때와 다시 연결됐을 때 옵니다. 드라이버가 새로 켜지면 변수 값, 알람 상태, 캐리어와 잡 목록은 비어 있고, 서버가 정한 보고 설정은 남아 있습니다.
- exe 방식은 `GemDriver.exe`가 꺼졌다 켜져도 자동으로 다시 붙습니다. 끊긴 동안 부른 함수는 오류를 돌려주므로 반환값을 확인하세요.
- C와 C++의 알림은 별도 스레드에서 옵니다. 화면을 바꿀 때는 `PostMessage`로 넘기세요. C#은 화면 스레드에서 `Start`를 부르면 화면 스레드로 옵니다.
- 예제 빌드는 `build.cmd all` 다음에 `build_samples.cmd x64` 또는 `x86`입니다. MFC 예제는 Visual Studio에 MFC가 설치되어 있을 때만 만들어집니다. C++와 C# 예제는 뒤에 포트를 주면 exe 방식, 설정 파일을 주면 DLL 방식으로 돕니다. C는 `sample_c.exe`와 `sample_c_dll.exe`로 나뉩니다.

그 밖의 언어는 한 줄에 JSON 하나씩 주고받으면 됩니다. DLL 방식은 `gem_start`, `gem_json_call`, `gem_free`, `gem_close` 네 함수(cdecl, UTF-8)로, exe 방식은 127.0.0.1:5100에 접속해서 합니다.

```
{"id":1,"cmd":"set","values":{"1101":"STRIP-1"}}                 변수 값 바꾸기
{"id":2,"cmd":"event","ceid":1000,"values":{"1001":"LOT-1"}}     이벤트 보고 (result=false면 서버가 켜지 않은 이벤트)
{"id":3,"cmd":"alarm","alid":10101,"on":true}                    알람 발생/해제
{"id":4,"cmd":"reply","token":7,"code":0}                        서버 명령에 답 (0 수락, 2 지금 불가)
{"id":5,"cmd":"send","s":1,"f":1,"body":null}                    직접 메시지 보내기
{"id":6,"cmd":"send","sml":"S1F3 W <L <U4 4>>."}                SML로 쓰기. 답도 SML로 옴
{"id":7,"cmd":"constant","ecid":5001,"value":60}                 장비 화면에서 설정값을 바꿨을 때
status, get, online, offline, hostOffline, remote, local, terminal
network{on}, eventEnable{ids,on}, alarmEnable{ids,on}, describe   통신 켜고 끄기, 보고 켜고 끄기, 설정 전체 읽기
recipes, recipeUpload, recipeRequest, recipeSave, recipeChanged  레시피
lotInfo, mapDownload, mapUpload                                  스트립 정보·맵 (S14F1/F3, 형식은 고객사마다 다름)
```

- 한글 같은 글자는 변수 형식을 `W`로 하고 `{"t":"W","v":"온도 이상"}`로 보냅니다(UTF-8). 다른 문자 코드는 `"code":1`(UCS-2), `10`(EUC-KR)처럼 붙입니다.
- 포트로 접속했다면 끊기 전에 받은 글을 끝까지 읽으세요. 읽지 않고 닫으면 Windows가 방금 보낸 것까지 버립니다.
- 알림을 처리하지 못해 5,000건 넘게 쌓이면 exe 방식은 접속을 끊고, DLL 방식은 넘친 것을 버립니다. 그 뒤에는 `hello`로 현재 상태를 다시 알려 줍니다.
- 서버의 답을 기다리는 명령(`send`, `terminal` 등)은 16개까지 동시에 처리하고 1,000개까지 줄을 세웁니다. 넘으면 오류로 답합니다.

서버가 시킨 일은 `{"evt":"command","token":7,"name":"START","params":[..]}`처럼 옵니다. 20초 안에 `reply`하지 않으면 거절로 처리됩니다.

## GEM300

장비 프로그램은 **실제로 일어난 일만** 알려 줍니다. 상태 관리, 서버 응답, 이벤트 보고는 GemDriver가 합니다. 캐리어 하나를 처리하는 순서는 이렇습니다.

| 순서 | 장비 프로그램이 보내는 것 | GemDriver가 알려 주는 것 |
|---|---|---|
| 캐리어 도착 | `carrierPlaced` `{port:1}` → `carrierId` `{port:1, carrier:"CAR1"}` | `carrier` / `idOk` (번호 확인됨) |
| 슬롯 읽기 | `slotMap` `{port:1, map:"33133"}` | `carrier` / `slotMapOk` |
| 서버가 잡 생성 | `reply` (0 수락, 그 밖은 거절. `text`에 이유) | `processJobCreate`, `controlJobCreate` |
| 준비 | `pjState` `{job:"PJ1", state:"setupDone"}` | `job` / `setup` → `job` / `start` |
| 기판 처리 | `substMove` `{at:"CAR1.01", location:"STAGE"}`, `substProcess` `{at:"STAGE", state:"Processed"}` | |
| 끝 | `pjState` `{job:"PJ1", state:"complete"}` | `job` / `completed` (컨트롤 잡) |
| 반출 | `carrierAccess` `{port:1, state:"CarrierComplete"}` → `readyToUnload` → `carrierRemoved` | `port` |

- 칸 이름은 `캐리어.두자리번호`(예: `CAR1.01`)입니다. 슬롯 상태는 0 모름, 1 없음, 2 뭔가 있음, 3 정상, 4 겹침, 5 비스듬함입니다.
- 서버가 시키는 멈춤·재개·정지·중단은 `job` 알림의 `pause`, `resume`, `stop`, `abort`로 옵니다. 실제로 멈추거나 끝난 뒤 `pjState`로 `paused`, `stopped`, `aborted`를 보내세요.
- 서버가 캐리어를 취소하면 `carrier` / `cancel`이 옵니다. 처리하지 말고 내려놓으면 됩니다.

나머지 명령입니다. 작업자가 화면에서 직접 할 때도 같은 명령을 씁니다.

| 대상 | 명령 |
|---|---|
| 로드포트 | `carrierComing{port,on}` `readyToLoad{port}` `portService{port,on}` `portAccess{port,auto}` `portReserve{port,on}` |
| 캐리어 | `carrierAction{action,carrier,port}` (ProceedWithCarrier, CancelCarrier 등), `carrierMoved{carrier,location}` (내부 보관 칸) |
| 잡 | `pjCreate{job,recipe,materials}` `pjCommand{job,command}` `cjCreate{job,jobs}` `cjCommand{job,command}` |
| 기판 | `substId{at,read}` `substConfirm{at,ok,newId}` `substCreate{substrate,location,type,usage}` `substRemove{at}` `substAtSource{at}`. `substProcess`에 `quality`(0~255)를 붙이면 품질 구분도 보고 |
| 가동 상태 | `ept{state,task}` (Idle, Busy, Blocked) |
| 전체 조회 | `gem300` |

`carrierTagRead`, `carrierTagWrite`(캐리어 꼬리표), `recipeVerify`(레시피 검사), `substrateUpdate`(서버가 기판 정보를 고치려 함)도 `reply`로 답해야 하는 물음입니다.

| `gem300` 설정 | 뜻 |
|---|---|
| `loadPorts`, `locations`, `buffers`, `slots` | 로드포트, 장비 안에서 기판이 머무는 자리, 캐리어 보관 칸, 캐리어 칸 수 |
| `varBase`, `eventBase` | 변수·이벤트 번호의 시작. 번호는 우리가 임의로 정한 것 |
| `variableIds`, `eventIds` | 고객사 사양서 번호로 바꾸기. 예: `{ "CarrierID": 5006 }` |
| `needControlJob`, `activeControlJobs` | 컨트롤 잡이 꼭 있어야 하는지, 동시에 몇 개를 진행할지 |
| `listOrder` | 잡의 실행 순서(`ProcessOrderMgmt`)에서 "적힌 순서대로"를 뜻하는 번호. 기본 3 |
| `confirmJobs`, `checkRecipe` | 잡을 받기 전에 장비 프로그램에 물어볼지, 레시피가 없으면 거절할지 |
| `acceptInLocal` | Local 상태에서도 서버의 작업 요청을 받을지 |
| `programSelects`, `programStarts` | 다음에 할 컨트롤 잡을 장비 프로그램이 고를지, 처리 시작을 장비 프로그램이 알려야 처리 중으로 바꿀지. XGEM 이름의 함수를 쓰면 저절로 켜짐 |

## 꼭 알아둘 설정

| 설정 | 뜻 |
|---|---|
| `transport`, `comPort` | `hsms`(이더넷) 또는 `secs1`(직렬). 직렬은 `comPort`에 `COM1`이나, 직렬-이더넷 변환기 주소 `tcp:주소:포트` |
| `onlineCheck` | 온라인 전환 때 서버를 확인(S1F1)할지 |
| `spoolEnabled` | 끊긴 동안의 보고를 저장했다가 재전송. **서버가 S6F23을 지원할 때만 켤 것.** 지원하지 않으면 재접속 뒤 보고가 계속 쌓이기만 합니다 |
| `allowHostRecipeDelete` | 서버가 레시피 삭제(S7F17)를 시키면 지우지 않고 `recipe\_deleted`로 옮김 |
| `setSystemClock` | 서버 시각으로 Windows 시계를 바꿀지. 기본은 프로그램 안의 시각만 맞춤 |
| 변수와 이벤트의 `builtin` | 드라이버가 값을 채우는 변수(시계, 제어 상태, 켠 이벤트, 저장 개수 등)와 스스로 내는 이벤트. 이름은 기본 설정 파일에 모두 들어 있음 |
| 변수의 `limitMin`, `limitMax`, `limitEvent` | 서버가 한계값 감시(S2F45)를 걸 수 있는 변수와, 넘었을 때 보낼 이벤트 |
| `passthrough` | 장비 프로그램이 직접 답할 메시지. 예: `["S7F19"]` |
| `askFirst` | 실행하기 전에 장비 프로그램에 물어볼 서버 요청. 예: `["S1F15","S2F15"]`. 답하지 않으면 거절 |
| `hostReplySeconds` | 장비 프로그램의 답을 기다리는 시간. 기본 20초 |
| `xgem` | XGEM과 이름이 같은 함수에만 쓰이는 설정. `xgem\사용설명서.html`의 3번 |

## 지원 범위

| 구분 | 서버가 보낼 수 있는 메시지 |
|---|---|
| 기본 | S1F1/3/11/13/15/17/21/23, S2F13/15/17/23/25/29/31/33/35/37/39/41/43/45/47/49, S5F3/5/7, S6F15/19/23, S7F1/3/5/17/19/23/25, S10F3/5 |
| GEM300 | S3F15/17/19/25/27/29/31, S14F1/9/11/19, S16F1/5/11/15/17/19/21/23/25/27/29 |

S14F19로 되는 일은 기판 번호 확인(`ProceedWithSubstrate`), 기판 취소(`CancelSubstrate`), 기판 정보 고치기(`UpdateSubstrateObject`)입니다.

장비가 보내는 것은 S1F1/13, S5F1, S6F1/11, S7F1/3/5/23/25/27, S9, S10F1, S14F1/3입니다.

**없는 것:** 여러 서버 동시 접속, 기판 여러 장을 한꺼번에 처리하는 배치 장비용 항목, S16F7/F9 잡 알림(이벤트 S6F11로 대신함), E84 반송 신호 제어

**고객사 사양서로 확인할 것**

- GEM300의 `ProcessOrderMgmt` 번호. 3은 적힌 순서대로, 1과 2는 먼저 도착한 순서대로 처리합니다. 고객사가 "적힌 순서"를 2로 쓰면 `listOrder`를 2로 바꾸세요.
- S14F20, S3F32의 세부 구조. 표준 원문이 없어 공개 자료를 보고 정했습니다.
- 온라인이 되기 전에 생긴 이벤트는 서버에 가지 않습니다. 서버가 접속 뒤 S1F3이나 S14F1로 현재 상태를 조회하는지 확인하세요.

## 시험

`test\run_all.cmd`가 이 폴더만으로 되는 시험을 `GemDriver.exe`, 64비트 DLL, 32비트 DLL 순서로 모두 돌립니다(약 16분). 결과 원본은 `test\results_20261228`에 있습니다. 시간을 재는 시험이 있으므로 PC가 한가할 때 돌리세요.

시험 프로그램은 드라이버를 실제로 띄워 놓고 고객사 서버와 장비 프로그램 역할을 합니다. 서버 역할의 통신 코드(`test\peer`)는 C#으로 따로 만든 것입니다. 드라이버와 시험이 같은 코드를 쓰면 같은 실수를 서로 눈감아 주기 때문입니다.

| 시험 (`bin\GemTest.exe 이름`) | 내용 | 통과 |
|---|---|---|
| `bin\GemUnit.exe` | C++ 부품: 본문·JSON·SML 변환, 저장 파일, 로그 | 40 |
| `codec` | 메시지를 드라이버에 보냈다가 돌려받아 비교 | 11 |
| `hsms`, `gem`, `spool` | 이더넷 통신, 기본 기능, 끊긴 동안의 보고 | 18, 69, 14 |
| `more` | 한계값 감시, 항목형 레시피, 실행 파일 명령 등 | 84 |
| `serial`, `serialnoise` | 직렬 통신, 잡음이 섞인 선로 | 31, 2 |
| `gem300` | GEM300 절차 | 186 |
| `gem300rand` | 무작위 요청을 쏟아부어 잘못된 상태 변화를 찾음 | 4 |
| `fuzz` | 엉터리 메시지와 명령을 쏟아부어 죽거나 멈추는지 봄 | 5 |
| `soak` | 연속 운전 40초. `test\run_soak.cmd 72`는 72시간 | 6 |
| `bin\x64\GemDllTest.exe` | DLL 켜고 끄기: 남은 보고 저장, 막힌 통신, 콜백, 잘못 쓴 경우, 강제 종료 | 74 |
| `bin\x64\GemXgemTest.exe` | XGEM과 이름이 같은 함수와 이벤트(C++), 예제 4개와 대화, 무작위 호출 | 309 |
| `bin\x64\xgem_net_test.exe` | 위와 같음(C#) | 28 |
| `codeclog`, `replay` | 실제 통신 로그 재생. 로그, 그 설정, 재생 결과는 고객사 정보라 저장소에 없음 | 1, 19 |

`GemTest.exe`는 보통 exe를 시험합니다. `set GEMTEST_DRIVER=x64\GemDllHost.exe`를 먼저 치면 같은 시험을 DLL로 합니다. exe에만 있는 3개(`more`)는 빠집니다.

따로 만들어진 공개 라이브러리 secsgem(`pip install secsgem==0.3.0`)을 서버 역할로 두고 예제까지 이어서 하는 시험도 있습니다.

```
python test\interop_secsgem.py bin\x64\sample_cpp.exe              기본 GEM. 언어 3 × 32/64비트. C++와 C#은 화면 프로그램처럼 쓰는 시험(11개, 13개) 포함
python test\interop_secsgem.py bin\x64\sample_c.exe bin\x64\client_c_test.exe   C 함수 집중 시험(43개) 포함
python test\interop_gem300.py  bin\x64\sample_gem300_cpp.exe       GEM300. 50개 × 언어 3 × 32/64비트 × 이더넷/직렬
python test\interop_gem300.py  bin\x64\sample_gem300_cpp.exe secs1 직렬 통신 규약(TCP 위에서)
```

끝에 `dll`을 붙이면 DLL로 합니다. C는 `sample_c_dll.exe`, `client_c_test_dll.exe`처럼 이름에 `_dll`이 붙은 것을 씁니다.

실제 COM 포트로는 시험하지 못했습니다.

## 가져다 쓴 오픈소스

JSON 읽기, 메시지 본문 변환의 뼈대, SML 읽기는 [secs4netcpp](https://github.com/735754647/secs4netcpp)(C++, MIT)의 코드를 고쳐 넣었습니다. 통신, GEM, GEM300 부분은 직접 만들었습니다. 고쳐 쓴 파일과 라이선스 전문은 `THIRD_PARTY_NOTICES.txt`에 있고, `GemDriver.exe`나 `GemDriver.dll`을 남에게 줄 때 함께 주어야 합니다.
