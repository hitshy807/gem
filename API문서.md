# GemDriver API 문서

부를 수 있는 함수, 오는 이벤트, 설정 항목을 모두 적은 문서입니다. 처음이면 [사용설명서](사용설명서.md)부터 보세요.

1. [읽는 법](#1-읽는-법)
2. [함수와 이벤트 목록](#2-함수와-이벤트-목록)
3. [번호의 뜻](#3-번호의-뜻)
4. [설정 항목](#4-설정-항목)
5. [XGEM 이름을 쓰지 않는 함수](#5-xgem-이름을-쓰지-않는-함수)
6. [지원하는 SECS 메시지](#6-지원하는-secs-메시지)

## 1. 읽는 법

함수와 이벤트마다 요청, 응답, 예시를 같은 순서로 적었습니다. `On`으로 시작하면 이벤트이고, 나머지는 함수입니다.

| 함수 | 이벤트 |
|---|---|
| 요청 형식, 요청 파라미터, 요청 예시 | 이벤트 형식, 이벤트 파라미터 |
| 응답 파라미터, 응답 상태 코드, 응답 예시 | 받는 예시, 답하는 함수 |

**필수 여부**는 이렇게 적었습니다.

| 적은 것 | 뜻 |
|---|---|
| 필수 | 값을 꼭 넣음 |
| 선택 | 빈 글자나 0, `NULL`로 둘 수 있음 |
| 쓰지 않음 | 드라이버가 쓰지 않음. XGEM과 자리를 맞추려고 있는 인자라, 자리는 채워야 함 |

- 예시는 MFC입니다. `CMyDlg`는 장비 프로그램의 대화상자이고, 그 안에 `CXGem m_XGem;`이 있습니다. 넣는 방법은 [사용설명서 2번](사용설명서.md#2-내-프로그램에-넣기)에 있습니다.
- 함수는 모두 `long`을 돌려줍니다. 0이면 성공, 음수면 실패입니다. 실패한 까닭은 `m_XGem.LastError()`에 글로 나옵니다.
- `const`가 없는 포인터(`long*`, `CString*`)는 값을 돌려받는 자리입니다. 배열이면 개수만큼 자리를 만들어 놓고 부릅니다.
- 이벤트로 받은 배열은 그 함수가 끝나면 지워집니다. 나중에 쓸 값은 복사해 둡니다.
- `GEMRsp…`, `CMSRsp…`, `PJRsp…`, `CJRsp…`, `STSRsp…`는 서버의 요청에 답하는 함수입니다. 이벤트로 받은 `nMsgId`를 그대로 넣습니다. 보통 바로 돌아오지만, 서버가 읽지 않아 줄이 막혀 있으면 3초까지 기다립니다.
- 이벤트는 `Initialize`를 부른 화면 스레드로 옵니다. 화면이 없는 스레드에서 부르면 드라이버의 스레드에서 오므로, 화면을 바꿀 때는 `PostMessage`로 넘깁니다.
- 예시의 번호(변수 1001, 이벤트 1000 등)는 기본 설정 파일 `config\gem_config.json`에 있는 것입니다.
- C#과 VB.NET도 함수 이름과 인자 순서가 같습니다. 글자는 `string`, 배열은 `long[]`과 `string[]`, 돌려받는 값은 `ref`입니다.

## 2. 함수와 이벤트 목록

<!-- 함수 목록: 만들기.py가 코드 브랜치의 xgem/api.txt와 API설명.txt로 채운다. 직접 고치지 않는다 -->

함수 195개, 이벤트 120개입니다. 이름을 누르면 인자의 뜻, 예시, 오류 번호가 나옵니다.

### 시작과 끝

| 이름 | 하는 일 |
|---|---|
| [`Initialize`](API/01-시작과-끝.md#initialize) | 설정 파일을 읽습니다. 가장 먼저 부릅니다. |
| [`Start`](API/01-시작과-끝.md#start) | 드라이버를 켭니다. 켜지면 `OnXGemStateEvent`로 4가 옵니다. |
| [`Stop`](API/01-시작과-끝.md#stop) | 통신을 끊고 드라이버를 끕니다. 다시 `Start`를 부를 수 있습니다. |
| [`Close`](API/01-시작과-끝.md#close) | 설정까지 내려놓습니다. 다시 쓰려면 `Initialize`부터 부릅니다. |
| [`GEMSetEstablish`](API/01-시작과-끝.md#gemsetestablish) | 서버와의 통신을 켜거나 끕니다. |
| [`GEMSetParam`](API/01-시작과-끝.md#gemsetparam) | 주소와 시간 설정을 바꿉니다. 통신을 켜기 전에 부릅니다. |
| [`GEMGetParam`](API/01-시작과-끝.md#gemgetparam) | 주소와 시간 설정을 읽습니다. |
| [`OnXGemStateEvent`](API/01-시작과-끝.md#onxgemstateevent) | 드라이버 상태가 바뀜 |
| [`OnGEMCommStateChanged`](API/01-시작과-끝.md#ongemcommstatechanged) | 통신 상태가 바뀜 |
| [`OnGEMErrorEvent`](API/01-시작과-끝.md#ongemerrorevent) | 서버에 묻는 함수가 0을 돌려준 뒤에 실패함. 서버가 답하지 않았거나 답이 틀렸을 때 |

### 제어 상태

| 이름 | 하는 일 |
|---|---|
| [`GEMReqOffline`](API/02-제어-상태.md#gemreqoffline) | 장비 오프라인으로 바꿉니다. |
| [`GEMReqLocal`](API/02-제어-상태.md#gemreqlocal) | 온라인 Local로 바꿉니다. 보고는 하지만 서버의 원격 명령은 받지 않습니다. |
| [`GEMReqRemote`](API/02-제어-상태.md#gemreqremote) | 온라인 Remote로 바꿉니다. 서버의 원격 명령을 받습니다. |
| [`GEMReqHostOffline`](API/02-제어-상태.md#gemreqhostoffline) | 서버 오프라인으로 바꿉니다. 서버가 온라인을 요청할 때까지 기다립니다. |
| [`GEMRspOffline`](API/02-제어-상태.md#gemrspoffline) | 서버의 오프라인 요청에 답합니다. 0이면 받아들임 |
| [`GEMRspOnline`](API/02-제어-상태.md#gemrsponline) | 서버의 온라인 요청에 답합니다. 0이면 받아들임 |
| [`OnGEMControlStateChanged`](API/02-제어-상태.md#ongemcontrolstatechanged) | 제어 상태가 바뀜 |
| [`OnGEMReqOffline`](API/02-제어-상태.md#ongemreqoffline) | 서버가 오프라인을 요청함. 설정의 `xgem.askOffline`을 켰을 때만 옴 |
| [`OnGEMReqOnline`](API/02-제어-상태.md#ongemreqonline) | 서버가 온라인을 요청함. 설정의 `xgem.askOnline`을 켰을 때만 옴 |

### 변수, 이벤트, 알람

| 이름 | 하는 일 |
|---|---|
| [`GEMSetVariable`](API/03-변수-이벤트-알람.md#gemsetvariable) | 변수 값을 넣습니다. 여러 개를 한 번에 넣을 수 있습니다. |
| [`GEMGetVariable`](API/03-변수-이벤트-알람.md#gemgetvariable) | 변수 값을 읽습니다. |
| [`GEMSetVarName`](API/03-변수-이벤트-알람.md#gemsetvarname) | 변수를 이름으로 찾아 값을 넣습니다. |
| [`GEMGetVarName`](API/03-변수-이벤트-알람.md#gemgetvarname) | 변수를 이름으로 찾아 값을 읽습니다. |
| [`GEMSetVariables`](API/03-변수-이벤트-알람.md#gemsetvariables) | 만들어 둔 목록을 변수에 넣습니다. 목록 형식(L)의 변수에 씁니다. |
| [`GEMSetVariableEx`](API/03-변수-이벤트-알람.md#gemsetvariableex) | GEMSetVariables와 같습니다. |
| [`GEMGetVariables`](API/03-변수-이벤트-알람.md#gemgetvariables) | 변수의 목록을 읽을 수 있게 엽니다. |
| [`GEMSetEvent`](API/03-변수-이벤트-알람.md#gemsetevent) | 이벤트를 서버에 보고합니다. |
| [`GEMSetAlarm`](API/03-변수-이벤트-알람.md#gemsetalarm) | 알람을 켜거나 끕니다. |
| [`GEMSetEventEnable`](API/03-변수-이벤트-알람.md#gemseteventenable) | 이벤트를 보고할지 정합니다. |
| [`GEMGetEventEnable`](API/03-변수-이벤트-알람.md#gemgeteventenable) | 이벤트를 보고하는지 읽습니다. |
| [`GEMSetAlarmEnable`](API/03-변수-이벤트-알람.md#gemsetalarmenable) | 알람을 보고할지 정합니다. |
| [`GEMGetAlarmEnable`](API/03-변수-이벤트-알람.md#gemgetalarmenable) | 알람을 보고하는지 읽습니다. |
| [`GEMGetAlarmInfo`](API/03-변수-이벤트-알람.md#gemgetalarminfo) | 알람의 종류와 설명을 읽습니다. |
| [`GEMGetSVInfo`](API/03-변수-이벤트-알람.md#gemgetsvinfo) | 변수의 최솟값과 최댓값을 읽습니다. |
| [`GEMSetSpecificMessage`](API/03-변수-이벤트-알람.md#gemsetspecificmessage) | 지원하지 않습니다. 형식이 공개되어 있지 않습니다 |
| [`GEMGetSpecificMessage`](API/03-변수-이벤트-알람.md#gemgetspecificmessage) | 지원하지 않습니다. 형식이 공개되어 있지 않습니다 |
| [`GEMReqStartPolling`](API/03-변수-이벤트-알람.md#gemreqstartpolling) | 지원하지 않습니다. 공유 메모리에서 값을 읽어 가는 기능은 없습니다 |
| [`GEMReqStopPolling`](API/03-변수-이벤트-알람.md#gemreqstoppolling) | 지원하지 않습니다. 공유 메모리에서 값을 읽어 가는 기능은 없습니다 |
| [`OnGEMSpoolStateChanged`](API/03-변수-이벤트-알람.md#ongemspoolstatechanged) | 통신이 끊긴 동안 쌓아 둔 보고의 상태가 바뀜 |
| [`OnGEMNotifyPerformanceWarning`](API/03-변수-이벤트-알람.md#ongemnotifyperformancewarning) | 지원하지 않습니다. 이 이벤트는 오지 않습니다 |

### 설정값(EC)

| 이름 | 하는 일 |
|---|---|
| [`GEMRspChangeECV`](API/04-설정값.md#gemrspchangeecv) | 서버가 설정값을 바꾸려는 요청에 답합니다. |
| [`GEMSetECVChanged`](API/04-설정값.md#gemsetecvchanged) | 장비 화면에서 설정값을 바꿨다고 알립니다. |
| [`GEMGetECVInfo`](API/04-설정값.md#gemgetecvinfo) | 설정값의 이름, 기본값, 범위, 단위를 읽습니다. |
| [`GEMReqAllECInfo`](API/04-설정값.md#gemreqallecinfo) | 설정값 전체를 달라고 합니다. 답은 `OnGEMRspAllECInfo`로 옵니다. |
| [`OnGEMReqChangeECV`](API/04-설정값.md#ongemreqchangeecv) | 서버가 설정값을 바꾸려 함 |
| [`OnGEMECVChanged`](API/04-설정값.md#ongemecvchanged) | 서버가 설정값을 바꿨음. `GEMRspChangeECV`로 받아들인 뒤에 옴 |
| [`OnGEMRspAllECInfo`](API/04-설정값.md#ongemrspallecinfo) | `GEMReqAllECInfo`의 답. 설정값 전체가 옴 |

### 원격 명령, 화면 메시지, 시각

| 이름 | 하는 일 |
|---|---|
| [`GEMRspRemoteCommand`](API/05-원격-명령-화면-메시지-시각.md#gemrspremotecommand) | 원격 명령에 답합니다. |
| [`GEMSetTerminalMessage`](API/05-원격-명령-화면-메시지-시각.md#gemsetterminalmessage) | 서버에 화면 메시지를 보냅니다. |
| [`GEMReqGetDateTime`](API/05-원격-명령-화면-메시지-시각.md#gemreqgetdatetime) | 서버에 시각을 물어봅니다. 답은 `OnGEMRspGetDateTime`으로 옵니다. |
| [`GEMRspGetDateTime`](API/05-원격-명령-화면-메시지-시각.md#gemrspgetdatetime) | 서버가 물어본 장비 시각에 답합니다. |
| [`GEMRspDateTime`](API/05-원격-명령-화면-메시지-시각.md#gemrspdatetime) | 서버가 시각을 맞추라는 요청에 답합니다. |
| [`GEMReqLoopback`](API/05-원격-명령-화면-메시지-시각.md#gemreqloopback) | 연결 확인용 메시지(S2F25)를 보냅니다. 서버가 같은 값을 돌려주면 정상입니다. |
| [`OnGEMReqRemoteCommand`](API/05-원격-명령-화면-메시지-시각.md#ongemreqremotecommand) | 서버가 원격 명령을 보냄 |
| [`OnGEMTerminalMessage`](API/05-원격-명령-화면-메시지-시각.md#ongemterminalmessage) | 서버가 화면 메시지 한 줄을 보냄. 답하지 않아도 됨 |
| [`OnGEMTerminalMultiMessage`](API/05-원격-명령-화면-메시지-시각.md#ongemterminalmultimessage) | 서버가 화면 메시지 여러 줄을 보냄. 답하지 않아도 됨 |
| [`OnGEMReqGetDateTime`](API/05-원격-명령-화면-메시지-시각.md#ongemreqgetdatetime) | 서버가 장비 시각을 물어봄 |
| [`OnGEMRspGetDateTime`](API/05-원격-명령-화면-메시지-시각.md#ongemrspgetdatetime) | `GEMReqGetDateTime`의 답. 서버의 시각이 옴 |
| [`OnGEMReqDateTime`](API/05-원격-명령-화면-메시지-시각.md#ongemreqdatetime) | 서버가 시각을 맞추라고 함 |
| [`OnGEMRspLoopback`](API/05-원격-명령-화면-메시지-시각.md#ongemrsploopback) | 연결 확인용 메시지의 답 |

### 레시피

| 이름 | 하는 일 |
|---|---|
| [`GEMSetPPChanged`](API/06-레시피.md#gemsetppchanged) | 장비에서 레시피를 만들거나 고치거나 지웠다고 알립니다. |
| [`GEMSetPPFmtChanged`](API/06-레시피.md#gemsetppfmtchanged) | 장비에서 항목형 레시피를 만들거나 고치거나 지웠다고 알립니다. |
| [`GEMReqPPLoadInquire`](API/06-레시피.md#gemreqpploadinquire) | 레시피를 올려도 되는지 서버에 물어봅니다. |
| [`GEMRspPPLoadInquire`](API/06-레시피.md#gemrsppploadinquire) | 서버가 레시피를 내려도 되는지 물어본 것에 답합니다. |
| [`GEMReqPPSend`](API/06-레시피.md#gemreqppsend) | 레시피를 서버로 보냅니다. |
| [`GEMRspPPSend`](API/06-레시피.md#gemrspppsend) | 서버가 보낸 레시피를 받았는지 답합니다. |
| [`GEMReqPP`](API/06-레시피.md#gemreqpp) | 서버에 레시피를 달라고 합니다. 답은 `OnGEMRspPP`로 옵니다. |
| [`GEMRspPP`](API/06-레시피.md#gemrsppp) | 서버가 달라고 한 레시피를 줍니다. |
| [`GEMRspPPDelete`](API/06-레시피.md#gemrspppdelete) | 서버의 레시피 삭제 요청에 답합니다. |
| [`GEMRspPPList`](API/06-레시피.md#gemrsppplist) | 서버가 물어본 레시피 목록을 줍니다. |
| [`GEMReqPPFmtSend`](API/06-레시피.md#gemreqppfmtsend) | 항목형 레시피를 서버로 보냅니다. |
| [`GEMReqPPFmtSend2`](API/06-레시피.md#gemreqppfmtsend2) | 항목마다 이름과 값이 있는 레시피를 서버로 보냅니다. |
| [`GEMRspPPFmtSend`](API/06-레시피.md#gemrspppfmtsend) | 서버가 보낸 항목형 레시피를 받았는지 답합니다. |
| [`GEMReqPPFmt`](API/06-레시피.md#gemreqppfmt) | 서버에 항목형 레시피를 달라고 합니다. |
| [`GEMRspPPFmt`](API/06-레시피.md#gemrspppfmt) | 서버가 달라고 한 항목형 레시피를 줍니다. |
| [`GEMRspPPFmt2`](API/06-레시피.md#gemrspppfmt2) | 서버가 달라고 한 레시피를 줍니다. 항목마다 이름과 값이 있을 때 씁니다. |
| [`GEMReqPPFmtVerification`](API/06-레시피.md#gemreqppfmtverification) | 받은 항목형 레시피를 검사한 결과를 서버에 알립니다. |
| [`GEMReqPPSendEx`](API/06-레시피.md#gemreqppsendex) | 레시피 파일을 서버로 보냅니다. |
| [`GEMRspPPSendEx`](API/06-레시피.md#gemrspppsendex) | 서버가 보낸 레시피 파일을 받았는지 답합니다. |
| [`GEMReqPPEx`](API/06-레시피.md#gemreqppex) | 서버에 레시피를 파일로 달라고 합니다. |
| [`GEMRspPPEx`](API/06-레시피.md#gemrspppex) | 서버가 달라고 한 레시피를 파일로 줍니다. |
| [`OnGEMReqPPLoadInquire`](API/06-레시피.md#ongemreqpploadinquire) | 서버가 레시피를 내려도 되는지 물어봄 |
| [`OnGEMRspPPLoadInquire`](API/06-레시피.md#ongemrsppploadinquire) | `GEMReqPPLoadInquire`의 답 |
| [`OnGEMReqPPSend`](API/06-레시피.md#ongemreqppsend) | 서버가 레시피를 보냄. 설정의 `xgem.recipeFiles`를 켰으면 `OnGEMReqPPSendEx`가 옴 |
| [`OnGEMRspPPSend`](API/06-레시피.md#ongemrspppsend) | `GEMReqPPSend`의 답 |
| [`OnGEMReqPP`](API/06-레시피.md#ongemreqpp) | 서버가 레시피를 달라고 함. 설정의 `xgem.recipeFiles`를 켰으면 `OnGEMReqPPEx`가 옴 |
| [`OnGEMRspPP`](API/06-레시피.md#ongemrsppp) | `GEMReqPP`의 답 |
| [`OnGEMReqPPDelete`](API/06-레시피.md#ongemreqppdelete) | 서버가 레시피를 지우라고 함. 이름이 하나도 없으면 모두 지우라는 뜻 |
| [`OnGEMReqPPList`](API/06-레시피.md#ongemreqpplist) | 서버가 레시피 목록을 달라고 함 |
| [`OnGEMReqPPFmtSend`](API/06-레시피.md#ongemreqppfmtsend) | 서버가 항목형 레시피를 보냄 |
| [`OnGEMReqPPFmtSend2`](API/06-레시피.md#ongemreqppfmtsend2) | 서버가 항목마다 이름과 값이 있는 레시피를 보냄. 설정의 `xgem.namedParameters`를 켰을 때 |
| [`OnGEMRspPPFmtSend`](API/06-레시피.md#ongemrspppfmtsend) | `GEMReqPPFmtSend`, `GEMReqPPFmtSend2`의 답 |
| [`OnGEMReqPPFmt`](API/06-레시피.md#ongemreqppfmt) | 서버가 항목형 레시피를 달라고 함. `GEMRspPPFmt`나 `GEMRspPPFmt2`로 답함 |
| [`OnGEMRspPPFmt`](API/06-레시피.md#ongemrspppfmt) | `GEMReqPPFmt`의 답 |
| [`OnGEMRspPPFmt2`](API/06-레시피.md#ongemrspppfmt2) | `GEMReqPPFmt`의 답. 설정의 `xgem.namedParameters`를 켰을 때 |
| [`OnGEMRspPPFmtVerification`](API/06-레시피.md#ongemrspppfmtverification) | `GEMReqPPFmtVerification`의 답. 서버가 받았다는 뜻 |
| [`OnGEMReqPPSendEx`](API/06-레시피.md#ongemreqppsendex) | 서버가 레시피를 보냄. 내용은 `xgem.recipeFolder`에 레시피 이름의 파일로 들어옴 |
| [`OnGEMRspPPSendEx`](API/06-레시피.md#ongemrspppsendex) | `GEMReqPPSendEx`의 답 |
| [`OnGEMReqPPEx`](API/06-레시피.md#ongemreqppex) | 서버가 레시피를 달라고 함. 파일로 줌 |
| [`OnGEMRspPPEx`](API/06-레시피.md#ongemrspppex) | `GEMReqPPEx`의 답. 내용은 `xgem.recipeFolder`에 파일로 들어옴 |

### 메시지 직접 만들기

| 이름 | 하는 일 |
|---|---|
| [`MakeObject`](API/07-메시지-직접-만들기.md#makeobject) | 빈 메시지를 만듭니다. |
| [`SetListItem`](API/07-메시지-직접-만들기.md#setlistitem) | 목록을 넣습니다. 이어서 넣는 `count`개가 그 안에 들어갑니다. |
| [`GetListItem`](API/07-메시지-직접-만들기.md#getlistitem) | 목록을 읽습니다. 이어서 읽는 `count`개가 그 안에 든 것입니다. |
| [`GetCurrentItemInfo`](API/07-메시지-직접-만들기.md#getcurrentiteminfo) | 다음에 읽을 항목의 형식과 개수를 봅니다. 읽은 것으로 치지 않습니다. |
| [`GetAllStringItem`](API/07-메시지-직접-만들기.md#getallstringitem) | 메시지 전체를 글자 하나로 읽습니다. 모양은 JSON입니다. |
| [`SetAllStringItem`](API/07-메시지-직접-만들기.md#setallstringitem) | 글자 하나로 메시지 전체를 넣습니다. 모양은 `GetAllStringItem`이 돌려주는 JSON입니다. |
| [`SendSECSMessage`](API/07-메시지-직접-만들기.md#sendsecsmessage) | 만든 메시지를 보냅니다. |
| [`OpenGEMObject`](API/07-메시지-직접-만들기.md#opengemobject) | 캐리어, 잡, 기판의 속성을 읽을 수 있게 엽니다. |
| [`GetAttrData`](API/07-메시지-직접-만들기.md#getattrdata) | 연 것에서 속성 하나를 읽습니다. |
| [`CloseGEMObject`](API/07-메시지-직접-만들기.md#closegemobject) | `OpenGEMObject`로 연 것을 닫습니다. |
| [`OnSECSMessageReceived`](API/07-메시지-직접-만들기.md#onsecsmessagereceived) | 직접 처리하기로 한 메시지가 옴. 또는 `SendSECSMessage`로 물은 것의 답 |
| [`OnGEMSecondaryMsgReceived`](API/07-메시지-직접-만들기.md#ongemsecondarymsgreceived) | 지원하지 않습니다. 이 이벤트는 오지 않습니다 |
| [`SetStringItem` 등 28개](API/07-메시지-직접-만들기.md#값-넣고-읽기) | 메시지에 값 하나를 넣거나 읽습니다 |

### 가동 상태(E116)

| 이름 | 하는 일 |
|---|---|
| [`EPTSetModuleState`](API/08-가동-상태.md#eptsetmodulestate) | 장비의 단위 하나가 쉬는지, 일하는지, 막혔는지 알립니다. |
| [`EPTSetEquipmentState`](API/08-가동-상태.md#eptsetequipmentstate) | 장비 전체가 쉬는지, 일하는지, 막혔는지 알립니다. |

### 로드포트와 캐리어(E87)

| 이름 | 하는 일 |
|---|---|
| [`CMSSetLPInfo`](API/09-로드포트와-캐리어.md#cmssetlpinfo) | 로드포트의 상태를 한 번에 정합니다. 프로그램을 처음 켰을 때 씁니다. |
| [`CMSSetCarrierLocationInfo`](API/09-로드포트와-캐리어.md#cmssetcarrierlocationinfo) | 캐리어 자리에 무엇이 있는지 정합니다. 프로그램을 처음 켰을 때 씁니다. |
| [`CMSSetCarrierInfo`](API/09-로드포트와-캐리어.md#cmssetcarrierinfo) | 캐리어 하나의 정보를 되살립니다. 프로그램을 다시 켰는데 장비에 캐리어가 남아 있을 때 씁니다. |
| [`CMSDelCarrierInfo`](API/09-로드포트와-캐리어.md#cmsdelcarrierinfo) | 캐리어 하나의 정보를 지웁니다. |
| [`CMSDelAllCarrierInfo`](API/09-로드포트와-캐리어.md#cmsdelallcarrierinfo) | 캐리어 정보를 모두 지웁니다. |
| [`CMSGetAllCarrierInfo`](API/09-로드포트와-캐리어.md#cmsgetallcarrierinfo) | 캐리어 전체를 읽을 수 있게 엽니다. |
| [`CMSSetPresenceSensor`](API/09-로드포트와-캐리어.md#cmssetpresencesensor) | 캐리어 감지 센서가 켜지거나 꺼졌다고 알립니다. |
| [`CMSSetCarrierOnOff`](API/09-로드포트와-캐리어.md#cmssetcarrieronoff) | 캐리어가 놓였거나 치워졌다고 알립니다. |
| [`CMSSetPIOSignalState`](API/09-로드포트와-캐리어.md#cmssetpiosignalstate) | 자동 반송 신호(E84)가 바뀌었다고 알립니다. |
| [`CMSSetReadyToLoad`](API/09-로드포트와-캐리어.md#cmssetreadytoload) | 로드포트에 캐리어를 놓을 수 있다고 알립니다. |
| [`CMSSetReadyToUnload`](API/09-로드포트와-캐리어.md#cmssetreadytounload) | 로드포트의 캐리어를 가져갈 수 있다고 알립니다. |
| [`CMSSetCarrierMovement`](API/09-로드포트와-캐리어.md#cmssetcarriermovement) | 캐리어를 다른 자리로 옮겼다고 알립니다. |
| [`CMSSetCarrierAccessing`](API/09-로드포트와-캐리어.md#cmssetcarrieraccessing) | 캐리어를 쓰기 시작했거나 다 썼다고 알립니다. |
| [`CMSSetCarrierID`](API/09-로드포트와-캐리어.md#cmssetcarrierid) | 캐리어 번호를 읽은 결과를 알립니다. |
| [`CMSSetSlotMap`](API/09-로드포트와-캐리어.md#cmssetslotmap) | 캐리어의 슬롯을 읽은 결과를 알립니다. |
| [`CMSSetCarrierIDStatus`](API/09-로드포트와-캐리어.md#cmssetcarrieridstatus) | 캐리어 번호의 확인 상태를 직접 정합니다. |
| [`CMSSetSlotMapStatus`](API/09-로드포트와-캐리어.md#cmssetslotmapstatus) | 슬롯의 확인 상태를 직접 정합니다. |
| [`CMSSetSubstrateCount`](API/09-로드포트와-캐리어.md#cmssetsubstratecount) | 캐리어 안의 기판 수를 알립니다. |
| [`CMSSetUsage`](API/09-로드포트와-캐리어.md#cmssetusage) | 캐리어의 쓰임새를 알립니다. |
| [`CMSSetCarrierOutStart`](API/09-로드포트와-캐리어.md#cmssetcarrieroutstart) | 캐리어를 보관 칸에서 로드포트로 내보내기 시작했다고 알립니다. |
| [`CMSSetBufferCapacityChanged`](API/09-로드포트와-캐리어.md#cmssetbuffercapacitychanged) | 보관 칸의 남은 수를 알립니다. 드라이버가 스스로 세므로 부르지 않아도 됩니다. |
| [`CMSSetMaterialArrived`](API/09-로드포트와-캐리어.md#cmssetmaterialarrived) | 자재가 도착했다고 알립니다. |
| [`CMSReqBind`](API/09-로드포트와-캐리어.md#cmsreqbind) | 로드포트에 올 캐리어를 미리 정해 둡니다. |
| [`CMSReqCancelBind`](API/09-로드포트와-캐리어.md#cmsreqcancelbind) | `CMSReqBind`로 정한 것을 없앱니다. |
| [`CMSReqProceedCarrier`](API/09-로드포트와-캐리어.md#cmsreqproceedcarrier) | 작업자가 캐리어를 확인하고 진행하기로 했다고 알립니다. |
| [`CMSReqCancelCarrier`](API/09-로드포트와-캐리어.md#cmsreqcancelcarrier) | 작업자가 캐리어를 돌려보내기로 했다고 알립니다. |
| [`CMSReqCarrierIn`](API/09-로드포트와-캐리어.md#cmsreqcarrierin) | 작업자가 캐리어를 보관 칸에 넣으라고 했다고 알립니다. |
| [`CMSReqCarrierReCreate`](API/09-로드포트와-캐리어.md#cmsreqcarrierrecreate) | 같은 캐리어를 새로 온 것처럼 다시 처리합니다. |
| [`CMSReqChangeServiceStatus`](API/09-로드포트와-캐리어.md#cmsreqchangeservicestatus) | 작업자가 로드포트의 상태를 바꿨다고 알립니다. |
| [`CMSReqChangeAccess`](API/09-로드포트와-캐리어.md#cmsreqchangeaccess) | 작업자가 반송 방식을 바꿨다고 알립니다. |
| [`CMSRspCancelCarrier`](API/09-로드포트와-캐리어.md#cmsrspcancelcarrier) | OnCMSReqCancelCarrier에 답합니다 |
| [`CMSRspCancelCarrierAtPort`](API/09-로드포트와-캐리어.md#cmsrspcancelcarrieratport) | OnCMSReqCancelCarrierAtPort에 답합니다 |
| [`CMSRspCancelCarrierOut`](API/09-로드포트와-캐리어.md#cmsrspcancelcarrierout) | OnCMSReqCancelCarrierOut에 답합니다 |
| [`CMSRspCarrierIn`](API/09-로드포트와-캐리어.md#cmsrspcarrierin) | OnCMSReqCarrierIn에 답합니다 |
| [`CMSRspCarrierOut`](API/09-로드포트와-캐리어.md#cmsrspcarrierout) | OnCMSReqCarrierOut에 답합니다 |
| [`CMSRspCarrierRelease`](API/09-로드포트와-캐리어.md#cmsrspcarrierrelease) | OnCMSReqCarrierRelease에 답합니다 |
| [`CMSRspChangeAccess`](API/09-로드포트와-캐리어.md#cmsrspchangeaccess) | OnCMSReqChangeAccess에 답합니다 |
| [`CMSRspChangeServiceStatus`](API/09-로드포트와-캐리어.md#cmsrspchangeservicestatus) | OnCMSReqChangeServiceStatus에 답합니다 |
| [`CMSRspCarrierTagReadData`](API/09-로드포트와-캐리어.md#cmsrspcarriertagreaddata) | OnCMSReqCarrierTagReadData에 답합니다 |
| [`CMSRspCarrierTagWriteData`](API/09-로드포트와-캐리어.md#cmsrspcarriertagwritedata) | OnCMSReqCarrierTagWriteData에 답합니다 |
| [`GetCarrierID`](API/09-로드포트와-캐리어.md#getcarrierid) | `index`번째 캐리어의 번호를 읽습니다. |
| [`GetCarrierLocID`](API/09-로드포트와-캐리어.md#getcarrierlocid) | `index`번째 캐리어가 있는 자리를 읽습니다. |
| [`GetCarrierIDStatus`](API/09-로드포트와-캐리어.md#getcarrieridstatus) | `index`번째 캐리어의 번호 확인 상태를 읽습니다. |
| [`GetCarrierSlotMapStatus`](API/09-로드포트와-캐리어.md#getcarrierslotmapstatus) | `index`번째 캐리어의 슬롯 확인 상태를 읽습니다. |
| [`GetCarrierAccessingStatus`](API/09-로드포트와-캐리어.md#getcarrieraccessingstatus) | `index`번째 캐리어의 사용 상태를 읽습니다. |
| [`GetCarrierContentsMapCount`](API/09-로드포트와-캐리어.md#getcarriercontentsmapcount) | `index`번째 캐리어에 적힌 로트·기판 번호의 개수를 읽습니다. |
| [`GetCarrierContentsMap`](API/09-로드포트와-캐리어.md#getcarriercontentsmap) | `index`번째 캐리어의 로트·기판 번호를 읽습니다. |
| [`GetCarrierSlotMap`](API/09-로드포트와-캐리어.md#getcarrierslotmap) | `index`번째 캐리어의 슬롯을 읽습니다. |
| [`GetCarrierUsage`](API/09-로드포트와-캐리어.md#getcarrierusage) | `index`번째 캐리어의 쓰임새를 읽습니다. |
| [`GetCarrierClose`](API/09-로드포트와-캐리어.md#getcarrierclose) | `CMSGetAllCarrierInfo`로 연 것을 닫습니다. |
| [`OnCMSTransferStateChanged`](API/09-로드포트와-캐리어.md#oncmstransferstatechanged) | 로드포트의 반송 상태가 바뀜 |
| [`OnCMSAccessModeStateChanged`](API/09-로드포트와-캐리어.md#oncmsaccessmodestatechanged) | 반송 방식이 바뀜 |
| [`OnCMSReservationStateChanged`](API/09-로드포트와-캐리어.md#oncmsreservationstatechanged) | 예약 상태가 바뀜 |
| [`OnCMSAssociationStateChanged`](API/09-로드포트와-캐리어.md#oncmsassociationstatechanged) | 로드포트와 캐리어의 짝이 바뀜 |
| [`OnCMSCarrierIDStatusChanged`](API/09-로드포트와-캐리어.md#oncmscarrieridstatuschanged) | 번호 확인 상태가 바뀜 |
| [`OnCMSSlotMapStatusChanged`](API/09-로드포트와-캐리어.md#oncmsslotmapstatuschanged) | 슬롯 확인 상태가 바뀜 |
| [`OnCMSCarrierAccessStatusChanged`](API/09-로드포트와-캐리어.md#oncmscarrieraccessstatuschanged) | 캐리어의 사용 상태가 바뀜 |
| [`OnCMSCarrierVerifySucceeded`](API/09-로드포트와-캐리어.md#oncmscarrierverifysucceeded) | 캐리어의 번호나 슬롯이 확인됨. 이어서 진행하면 됨 |
| [`OnCMSCarrierVerifyFailed`](API/09-로드포트와-캐리어.md#oncmscarrierverifyfailed) | 캐리어의 번호나 슬롯이 확인되지 않음. 진행하지 않음 |
| [`OnCMSCarrierIDVerifyDisplay`](API/09-로드포트와-캐리어.md#oncmscarrieridverifydisplay) | 온라인 Remote가 아닐 때 작업자가 번호를 확인해야 함 |
| [`OnCMSSlotMapVerifyDisplay`](API/09-로드포트와-캐리어.md#oncmsslotmapverifydisplay) | 온라인 Remote가 아닐 때 작업자가 슬롯을 확인해야 함 |
| [`OnCMSCarrierDeleted`](API/09-로드포트와-캐리어.md#oncmscarrierdeleted) | 캐리어 정보가 지워짐 |
| [`OnCMSCarrierReCreated`](API/09-로드포트와-캐리어.md#oncmscarrierrecreated) | 캐리어를 다시 처리하게 됨 |
| [`OnCMSCarrierInStart`](API/09-로드포트와-캐리어.md#oncmscarrierinstart) | 캐리어를 보관 칸으로 옮기기 시작할 차례가 됨. 다 옮기면 `CMSSetCarrierMovement`를 부름 |
| [`OnCMSSubstrateCountChanged`](API/09-로드포트와-캐리어.md#oncmssubstratecountchanged) | 캐리어 안의 기판 수가 바뀜 |
| [`OnCMSUsageChanged`](API/09-로드포트와-캐리어.md#oncmsusagechanged) | 캐리어의 쓰임새가 바뀜 |
| [`OnCMSCancelAllCarrierOut`](API/09-로드포트와-캐리어.md#oncmscancelallcarrierout) | 서버가 내보내기를 모두 취소함 |
| [`OnCMSServiceReceived`](API/09-로드포트와-캐리어.md#oncmsservicereceived) | 서버가 캐리어를 예약하거나 미리 알려 줌. 드라이버가 이미 받아들였으므로 답하지 않음 |
| [`OnCMSReqCancelCarrier`](API/09-로드포트와-캐리어.md#oncmsreqcancelcarrier) | 서버가 캐리어를 돌려보내라고 함 |
| [`OnCMSReqCancelCarrierAtPort`](API/09-로드포트와-캐리어.md#oncmsreqcancelcarrieratport) | 서버가 로드포트의 캐리어를 돌려보내라고 함 |
| [`OnCMSReqCancelCarrierOut`](API/09-로드포트와-캐리어.md#oncmsreqcancelcarrierout) | 서버가 캐리어 내보내기를 취소함 |
| [`OnCMSReqCarrierIn`](API/09-로드포트와-캐리어.md#oncmsreqcarrierin) | 서버가 캐리어를 보관 칸에 넣으라고 함 |
| [`OnCMSReqCarrierOut`](API/09-로드포트와-캐리어.md#oncmsreqcarrierout) | 서버가 캐리어를 보관 칸에서 로드포트로 내보내라고 함 |
| [`OnCMSReqCarrierRelease`](API/09-로드포트와-캐리어.md#oncmsreqcarrierrelease) | 서버가 캐리어의 고정을 풀라고 함 |
| [`OnCMSReqChangeAccess`](API/09-로드포트와-캐리어.md#oncmsreqchangeaccess) | 서버가 반송 방식을 바꾸라고 함 |
| [`OnCMSReqChangeServiceStatus`](API/09-로드포트와-캐리어.md#oncmsreqchangeservicestatus) | 서버가 로드포트를 쓰거나 쓰지 말라고 함 |
| [`OnCMSReqCarrierTagReadData`](API/09-로드포트와-캐리어.md#oncmsreqcarriertagreaddata) | 서버가 캐리어 꼬리표를 읽으라고 함 |
| [`OnCMSReqCarrierTagWriteData`](API/09-로드포트와-캐리어.md#oncmsreqcarriertagwritedata) | 서버가 캐리어 꼬리표에 쓰라고 함 |
| [`OnCMSRspBind`](API/09-로드포트와-캐리어.md#oncmsrspbind) | CMSReqBind의 결과 |
| [`OnCMSRspCancelBind`](API/09-로드포트와-캐리어.md#oncmsrspcancelbind) | CMSReqCancelBind의 결과 |
| [`OnCMSRspProceedCarrier`](API/09-로드포트와-캐리어.md#oncmsrspproceedcarrier) | CMSReqProceedCarrier의 결과 |
| [`OnCMSRspCancelCarrier`](API/09-로드포트와-캐리어.md#oncmsrspcancelcarrier) | CMSReqCancelCarrier의 결과 |
| [`OnCMSRspCarrierIn`](API/09-로드포트와-캐리어.md#oncmsrspcarrierin) | CMSReqCarrierIn의 결과 |
| [`OnCMSRspCarrierReCreate`](API/09-로드포트와-캐리어.md#oncmsrspcarrierrecreate) | CMSReqCarrierReCreate의 결과 |
| [`OnCMSRspChangeServiceStatus`](API/09-로드포트와-캐리어.md#oncmsrspchangeservicestatus) | CMSReqChangeServiceStatus의 결과 |
| [`OnCMSRspChangeAccess`](API/09-로드포트와-캐리어.md#oncmsrspchangeaccess) | CMSReqChangeAccess의 결과 |

### 프로세스 잡(E40)

| 이름 | 하는 일 |
|---|---|
| [`PJReqCreate`](API/10-프로세스-잡.md#pjreqcreate) | 장비에서 프로세스 잡을 만듭니다. 서버 없이 장비만으로 작업할 때 씁니다. |
| [`PJReqCommand`](API/10-프로세스-잡.md#pjreqcommand) | 장비에서 프로세스 잡에 명령합니다. |
| [`PJReqGetJob`](API/10-프로세스-잡.md#pjreqgetjob) | 프로세스 잡 하나를 달라고 합니다. 답은 `OnPJRspGetJob`으로 옵니다. |
| [`PJReqGetAllJobID`](API/10-프로세스-잡.md#pjreqgetalljobid) | 프로세스 잡 번호 전체를 달라고 합니다. 답은 `OnPJRspGetAllJobID`로 옵니다. |
| [`PJSettingUpStart`](API/10-프로세스-잡.md#pjsettingupstart) | 잡의 준비를 시작했다고 알립니다. `OnPJSettingUpStart`가 온 뒤에 부릅니다. |
| [`PJSettingUpCompt`](API/10-프로세스-잡.md#pjsettingupcompt) | 잡의 준비가 끝났다고 알립니다. 시작할 차례가 되면 `OnPJReqCommand`로 1이 옵니다. |
| [`PJSetState`](API/10-프로세스-잡.md#pjsetstate) | 잡이 실제로 어떤 상태가 되었는지 알립니다. |
| [`PJSetJobInfo`](API/10-프로세스-잡.md#pjsetjobinfo) | 프로세스 잡 하나를 되살립니다. 프로그램을 다시 켰는데 하던 잡이 남아 있을 때 씁니다. |
| [`PJDelJobInfo`](API/10-프로세스-잡.md#pjdeljobinfo) | 프로세스 잡 하나를 지웁니다. |
| [`PJDelAllJobInfo`](API/10-프로세스-잡.md#pjdelalljobinfo) | 프로세스 잡을 모두 지웁니다. |
| [`PJGetAllJobInfo`](API/10-프로세스-잡.md#pjgetalljobinfo) | 프로세스 잡 전체를 읽을 수 있게 엽니다. |
| [`PJRspVerify`](API/10-프로세스-잡.md#pjrspverify) | 서버가 프로세스 잡을 만들려는 요청에 답합니다. |
| [`PJRspCommand`](API/10-프로세스-잡.md#pjrspcommand) | 잡에 온 명령에 답합니다. |
| [`PJRspSetRcpVariable`](API/10-프로세스-잡.md#pjrspsetrcpvariable) | 서버가 레시피 변수를 바꾸려는 요청에 답합니다. |
| [`PJRspSetStartMethod`](API/10-프로세스-잡.md#pjrspsetstartmethod) | 서버가 자동 시작인지를 바꾸려는 요청에 답합니다. |
| [`PJRspSetMtrlOrder`](API/10-프로세스-잡.md#pjrspsetmtrlorder) | 서버가 처리 순서를 바꾸려는 요청에 답합니다. |
| [`GetPRJobID`](API/10-프로세스-잡.md#getprjobid) | `index`번째 잡의 번호를 읽습니다. |
| [`GetPRJobState`](API/10-프로세스-잡.md#getprjobstate) | `index`번째 잡의 상태를 읽습니다. |
| [`GetPRJobAutoStart`](API/10-프로세스-잡.md#getprjobautostart) | `index`번째 잡이 저절로 시작하는지 읽습니다. |
| [`GetPRJobMtrlOrder`](API/10-프로세스-잡.md#getprjobmtrlorder) | `index`번째 잡의 처리 순서를 읽습니다. |
| [`GetPRJobMtrlFormat`](API/10-프로세스-잡.md#getprjobmtrlformat) | `index`번째 잡의 자재 형식을 읽습니다. |
| [`GetPRJobCarrierCount`](API/10-프로세스-잡.md#getprjobcarriercount) | `index`번째 잡의 자재 수를 읽습니다. |
| [`GetPRJobCarrier`](API/10-프로세스-잡.md#getprjobcarrier) | `index`번째 잡의 자재와 슬롯을 읽습니다. |
| [`GetPRJobRcpID`](API/10-프로세스-잡.md#getprjobrcpid) | `index`번째 잡의 레시피 이름을 읽습니다. |
| [`GetPRJobRcpParamCount`](API/10-프로세스-잡.md#getprjobrcpparamcount) | `index`번째 잡의 레시피 변수가 몇 개인지 읽습니다. |
| [`GetPRJobRcpParam`](API/10-프로세스-잡.md#getprjobrcpparam) | `index`번째 잡의 레시피 변수를 읽습니다. |
| [`GetPRJobClose`](API/10-프로세스-잡.md#getprjobclose) | `PJGetAllJobInfo`로 연 것을 닫습니다. |
| [`OnPJReqVerify`](API/10-프로세스-잡.md#onpjreqverify) | 서버가 프로세스 잡을 만들려고 함. 여러 개가 한 번에 올 수 있음 |
| [`OnPJCreated`](API/10-프로세스-잡.md#onpjcreated) | 프로세스 잡이 만들어짐 |
| [`OnPJStateChanged`](API/10-프로세스-잡.md#onpjstatechanged) | 프로세스 잡의 상태가 바뀜 |
| [`OnPJSettingUpStart`](API/10-프로세스-잡.md#onpjsettingupstart) | 잡의 준비를 시작할 차례가 됨. `PJSettingUpStart`를 부르고 준비함 |
| [`OnPJManualStartDisplay`](API/10-프로세스-잡.md#onpjmanualstartdisplay) | 온라인 Remote가 아닐 때 작업자가 잡을 시작해야 함. 작업자가 누르면 `PJReqCommand(1, …)`을 부름 |
| [`OnPJDeleted`](API/10-프로세스-잡.md#onpjdeleted) | 프로세스 잡이 지워짐 |
| [`OnPJReqCommand`](API/10-프로세스-잡.md#onpjreqcommand) | 서버가 잡에 명령함. 시작할 차례가 되었을 때도 1로 옴 |
| [`OnPJReqSetRecipeVariable`](API/10-프로세스-잡.md#onpjreqsetrecipevariable) | 서버가 레시피 변수를 바꾸려고 함 |
| [`OnPJReqSetStartMethod`](API/10-프로세스-잡.md#onpjreqsetstartmethod) | 서버가 자동 시작인지를 바꾸려고 함 |
| [`OnPJReqSetMtrlOrder`](API/10-프로세스-잡.md#onpjreqsetmtrlorder) | 서버가 처리 순서를 바꾸려고 함 |
| [`OnPJRspCreate`](API/10-프로세스-잡.md#onpjrspcreate) | PJReqCreate의 결과 |
| [`OnPJRspCommand`](API/10-프로세스-잡.md#onpjrspcommand) | PJReqCommand의 결과 |
| [`OnPJRspGetJob`](API/10-프로세스-잡.md#onpjrspgetjob) | PJReqGetJob의 답 |
| [`OnPJRspGetAllJobID`](API/10-프로세스-잡.md#onpjrspgetalljobid) | PJReqGetAllJobID의 답 |

### 컨트롤 잡(E94)

| 이름 | 하는 일 |
|---|---|
| [`CJReqCreate`](API/11-컨트롤-잡.md#cjreqcreate) | 장비에서 컨트롤 잡을 만듭니다. 프로세스 잡을 먼저 만들어 둡니다. |
| [`CJReqCommand`](API/11-컨트롤-잡.md#cjreqcommand) | 장비에서 컨트롤 잡에 명령합니다. |
| [`CJReqSelect`](API/11-컨트롤-잡.md#cjreqselect) | 이 컨트롤 잡을 진행하기로 고릅니다. 고르면 준비할 차례가 된 프로세스 잡의 `OnPJSettingUpStart`가 옵니다. |
| [`CJReqHOQJob`](API/11-컨트롤-잡.md#cjreqhoqjob) | 이 컨트롤 잡을 대기 줄의 맨 앞으로 옮깁니다. |
| [`CJGetHOQJob`](API/11-컨트롤-잡.md#cjgethoqjob) | 대기 줄 맨 앞의 컨트롤 잡을 달라고 합니다. 답은 `OnCJGetHOQJob`으로 옵니다. |
| [`CJReqGetJob`](API/11-컨트롤-잡.md#cjreqgetjob) | 컨트롤 잡 하나를 달라고 합니다. 답은 `OnCJRspGetJob`으로 옵니다. |
| [`CJReqGetAllJobID`](API/11-컨트롤-잡.md#cjreqgetalljobid) | 컨트롤 잡 번호 전체를 달라고 합니다. 답은 `OnCJRspGetAllJobID`로 옵니다. |
| [`CJSetJobInfo`](API/11-컨트롤-잡.md#cjsetjobinfo) | 컨트롤 잡 하나를 되살립니다. 프로세스 잡을 먼저 되살려 둡니다. |
| [`CJDelJobInfo`](API/11-컨트롤-잡.md#cjdeljobinfo) | 컨트롤 잡 하나를 지웁니다. |
| [`CJDelAllJobInfo`](API/11-컨트롤-잡.md#cjdelalljobinfo) | 컨트롤 잡을 모두 지웁니다. |
| [`CJGetAllJobInfo`](API/11-컨트롤-잡.md#cjgetalljobinfo) | 컨트롤 잡 전체를 읽을 수 있게 엽니다. |
| [`CJRspVerify`](API/11-컨트롤-잡.md#cjrspverify) | 서버가 컨트롤 잡을 만들려는 요청에 답합니다. |
| [`CJRspCommand`](API/11-컨트롤-잡.md#cjrspcommand) | 컨트롤 잡에 온 명령에 답합니다. |
| [`GetCtrlJobID`](API/11-컨트롤-잡.md#getctrljobid) | `index`번째 잡의 번호를 읽습니다. |
| [`GetCtrlJobState`](API/11-컨트롤-잡.md#getctrljobstate) | `index`번째 잡의 상태를 읽습니다. |
| [`GetCtrlJobStartMethod`](API/11-컨트롤-잡.md#getctrljobstartmethod) | `index`번째 잡이 저절로 시작하는지 읽습니다. |
| [`GetCtrlJobPRJobCount`](API/11-컨트롤-잡.md#getctrljobprjobcount) | `index`번째 잡에 든 프로세스 잡의 수를 읽습니다. |
| [`GetCtrlJobPRJobIDs`](API/11-컨트롤-잡.md#getctrljobprjobids) | `index`번째 잡에 든 프로세스 잡의 번호를 읽습니다. |
| [`GetCtrlJobClose`](API/11-컨트롤-잡.md#getctrljobclose) | `CJGetAllJobInfo`로 연 것을 닫습니다. |
| [`OnCJCreated`](API/11-컨트롤-잡.md#oncjcreated) | 컨트롤 잡이 만들어짐 |
| [`OnCJStateChanged`](API/11-컨트롤-잡.md#oncjstatechanged) | 컨트롤 잡의 상태가 바뀜 |
| [`OnCJManualStartDisplay`](API/11-컨트롤-잡.md#oncjmanualstartdisplay) | 온라인 Remote가 아닐 때 작업자가 컨트롤 잡을 시작해야 함. 작업자가 누르면 `CJReqCommand(…, 1, "", "")`을 부름 |
| [`OnCJDeleted`](API/11-컨트롤-잡.md#oncjdeleted) | 컨트롤 잡이 지워짐 |
| [`OnCJHOQJobChanged`](API/11-컨트롤-잡.md#oncjhoqjobchanged) | 대기 줄 맨 앞의 컨트롤 잡이 바뀜 |
| [`OnCJReqVerify`](API/11-컨트롤-잡.md#oncjreqverify) | 서버가 컨트롤 잡을 만들려고 함. 설정의 `xgem.verifyControlJobs`를 켰을 때만 옴 |
| [`OnCJReqCommand`](API/11-컨트롤-잡.md#oncjreqcommand) | 서버가 컨트롤 잡에 명령함. 설정의 `xgem.verifyControlJobs`를 켰을 때만 옴 |
| [`OnCJRspCreate`](API/11-컨트롤-잡.md#oncjrspcreate) | CJReqCreate의 결과 |
| [`OnCJRspCommand`](API/11-컨트롤-잡.md#oncjrspcommand) | CJReqCommand의 결과 |
| [`OnCJRspSelect`](API/11-컨트롤-잡.md#oncjrspselect) | CJReqSelect의 결과 |
| [`OnCJRspHOQJob`](API/11-컨트롤-잡.md#oncjrsphoqjob) | CJReqHOQJob의 결과 |
| [`OnCJGetHOQJob`](API/11-컨트롤-잡.md#oncjgethoqjob) | CJGetHOQJob의 답 |
| [`OnCJRspGetJob`](API/11-컨트롤-잡.md#oncjrspgetjob) | CJReqGetJob의 답 |
| [`OnCJRspGetAllJobID`](API/11-컨트롤-잡.md#oncjrspgetalljobid) | CJReqGetAllJobID의 답 |

### 기판(E90)

| 이름 | 하는 일 |
|---|---|
| [`STSSetSubstLocationInfo`](API/12-기판.md#stssetsubstlocationinfo) | 기판 자리에 무엇이 있는지 정합니다. 프로그램을 처음 켰을 때 씁니다. |
| [`STSSetBatchLocationInfo`](API/12-기판.md#stssetbatchlocationinfo) | 여러 장을 한꺼번에 처리하는 자리에 무엇이 있는지 정합니다. 프로그램을 처음 켰을 때 씁니다. |
| [`STSSetSubstrateInfo`](API/12-기판.md#stssetsubstrateinfo) | 기판 하나의 정보를 되살립니다. 프로그램을 다시 켰는데 장비에 기판이 남아 있을 때 씁니다. |
| [`STSDelSubstrateInfo`](API/12-기판.md#stsdelsubstrateinfo) | 기판 하나의 정보를 지웁니다. |
| [`STSDelAllSubstrateInfo`](API/12-기판.md#stsdelallsubstrateinfo) | 기판 정보를 모두 지웁니다. |
| [`STSGetAllSubstrateInfo`](API/12-기판.md#stsgetallsubstrateinfo) | 기판 전체를 읽을 수 있게 엽니다. |
| [`STSSetTransport`](API/12-기판.md#stssettransport) | 기판을 옮겼다고 알립니다. |
| [`STSSetBatchTransport`](API/12-기판.md#stssetbatchtransport) | 기판 여러 장을 옮겼다고 한 번에 알립니다. |
| [`STSSetProcessing`](API/12-기판.md#stssetprocessing) | 기판의 처리 상태가 바뀌었다고 알립니다. |
| [`STSSetBatchProcessing`](API/12-기판.md#stssetbatchprocessing) | 기판 여러 장의 처리 상태가 바뀌었다고 한 번에 알립니다. |
| [`STSSetSubstrateID`](API/12-기판.md#stssetsubstrateid) | 기판에서 번호를 읽은 결과를 알립니다. |
| [`STSSetMaterialArrived`](API/12-기판.md#stssetmaterialarrived) | 자재가 도착했다고 알립니다. `CMSSetMaterialArrived`와 같습니다. |
| [`STSReqCreateSubstrate`](API/12-기판.md#stsreqcreatesubstrate) | 장비에서 기판을 등록합니다. 캐리어 없이 들어온 기판에 씁니다. |
| [`STSReqProceedSubstrate`](API/12-기판.md#stsreqproceedsubstrate) | 작업자가 기판 번호를 확인했다고 알립니다. |
| [`STSReqCancelSubstrate`](API/12-기판.md#stsreqcancelsubstrate) | 작업자가 기판 번호를 확인하지 않기로 했다고 알립니다. |
| [`STSReqDeleteSubstrate`](API/12-기판.md#stsreqdeletesubstrate) | 장비에서 기판 등록을 지웁니다. |
| [`STSRspCreateSubstrate`](API/12-기판.md#stsrspcreatesubstrate) | OnSTSReqCreateSubstrate에 답합니다 |
| [`STSRspCancelSubstrate`](API/12-기판.md#stsrspcancelsubstrate) | OnSTSReqCancelSubstrate에 답합니다 |
| [`STSRspUpdateSubstrate`](API/12-기판.md#stsrspupdatesubstrate) | OnSTSReqUpdateSubstrate에 답합니다 |
| [`STSRspDeleteSubstrate`](API/12-기판.md#stsrspdeletesubstrate) | OnSTSReqDeleteSubstrate에 답합니다 |
| [`GetSubstrateID`](API/12-기판.md#getsubstrateid) | `index`번째 기판의 번호를 읽습니다. |
| [`GetSubstrateState`](API/12-기판.md#getsubstratestate) | `index`번째 기판의 위치, 처리, 번호 확인 상태를 읽습니다. |
| [`GetSubstrateLocID`](API/12-기판.md#getsubstratelocid) | `index`번째 기판이 있는 자리를 읽습니다. |
| [`GetSubstrateClose`](API/12-기판.md#getsubstrateclose) | `STSGetAllSubstrateInfo`로 연 것을 닫습니다. |
| [`OnSTSSubstLocStateChanged`](API/12-기판.md#onstssubstlocstatechanged) | 기판 자리가 비거나 참 |
| [`OnSTSBatchLocStateChanged`](API/12-기판.md#onstsbatchlocstatechanged) | 여러 장을 한꺼번에 처리하는 자리가 비거나 참 |
| [`OnSTSTransportChanged`](API/12-기판.md#onststransportchanged) | 기판의 위치 상태가 바뀜 |
| [`OnSTSProcessingChanged`](API/12-기판.md#onstsprocessingchanged) | 기판의 처리 상태가 바뀜 |
| [`OnSTSReadingChanged`](API/12-기판.md#onstsreadingchanged) | 기판 번호의 확인 상태가 바뀜 |
| [`OnSTSSubstrateCreated`](API/12-기판.md#onstssubstratecreated) | 기판이 등록됨 |
| [`OnSTSSubstrateDeleted`](API/12-기판.md#onstssubstratedeleted) | 기판 등록이 지워짐 |
| [`OnSTSConfirmSucceeded`](API/12-기판.md#onstsconfirmsucceeded) | 기판 번호가 확인됨 |
| [`OnSTSConfirmFailed`](API/12-기판.md#onstsconfirmfailed) | 기판 번호가 확인되지 않음 |
| [`OnSTSConfirmDisplay`](API/12-기판.md#onstsconfirmdisplay) | 온라인 Remote가 아닐 때 작업자가 기판 번호를 확인해야 함 |
| [`OnSTSReqCreateSubstrate`](API/12-기판.md#onstsreqcreatesubstrate) | 서버가 기판을 등록하려고 함 |
| [`OnSTSReqCancelSubstrate`](API/12-기판.md#onstsreqcancelsubstrate) | 서버가 기판을 확인하지 않음 |
| [`OnSTSReqUpdateSubstrate`](API/12-기판.md#onstsrequpdatesubstrate) | 서버가 기판 정보를 바꾸려고 함 |
| [`OnSTSReqDeleteSubstrate`](API/12-기판.md#onstsreqdeletesubstrate) | 서버가 기판 등록을 지우려고 함 |
| [`OnSTSRspCreateSubstrate`](API/12-기판.md#onstsrspcreatesubstrate) | STSReqCreateSubstrate의 결과 |
| [`OnSTSRspCancelSubstrate`](API/12-기판.md#onstsrspcancelsubstrate) | STSReqCancelSubstrate의 결과 |
| [`OnSTSRspDeleteSubstrate`](API/12-기판.md#onstsrspdeletesubstrate) | STSReqDeleteSubstrate의 결과 |

<!-- 함수 목록 끝 -->

## 3. 번호의 뜻

### 드라이버, 통신, 제어 상태

| 이벤트 | 번호 |
|---|---|
| `OnXGemStateEvent` | 0 처음, 1 설정을 읽음, 2 준비 중, 3 준비됨, 4 켜짐 |
| `OnGEMCommStateChanged` | 1 꺼짐, 3 연결되지 않음, 4 S1F13의 답을 기다림, 5 통신 중 |
| `OnGEMControlStateChanged` | 1 장비 오프라인, 2 온라인으로 가는 중, 3 서버 오프라인, 4 온라인 Local, 5 온라인 Remote |

### 서버에 주는 답

| 함수 | 번호 |
|---|---|
| `GEMRspRemoteCommand` | 0 받아들임, 1 없는 명령, 2 지금 못 함, 3 값이 틀림, 4 받아들이고 끝나면 이벤트로 알림 |
| `GEMRspOnline`, `GEMRspOffline`, `GEMRspDateTime` | 0 받아들임, 1 거절 |
| `GEMRspChangeECV` | 0 받아들임, 1 없는 번호, 2 지금 못 함, 3 범위를 벗어남 |
| `GEMRspPPLoadInquire` | 0 보내도 됨, 1 이미 있음, 2 자리 없음, 3 이름이 틀림, 4 지금 바쁨, 5 받지 않음 |
| `GEMRspPPSend`, `GEMRspPPDelete` | 0 받아들임, 1 허락하지 않음, 2 길이가 틀림, 3 자리 없음, 4 없는 레시피, 5 지원하지 않는 방식 |
| `CMSRsp…`의 `nResult` | 0 받아들임, 4 받아들였고 나중에 끝남, 그 밖은 거절. 꼬리표 읽기·쓰기(`CMSRspCarrierTag…`)는 0만 받아들임 |
| `PJRspVerify`, `CJRspVerify` | **0이 받아들임** |
| `PJRspCommand`, `CJRspCommand`, `PJRspSet…` | **1이 받아들임**. 위와 반대이고 XGEM과 같음 |

### 로드포트와 캐리어

| | 번호 |
|---|---|
| 반송 상태 | 0 쓰지 않음, 1 막힘, 2 놓을 수 있음, 3 가져갈 수 있음 |
| 반송 방식 | 0 수동, 1 자동 |
| 번호·슬롯 확인 상태 | 0 읽지 않음, 1 확인 기다림, 2 확인됨, 3 확인 실패 |
| 사용 상태 | 0 쓰기 전, 1 쓰는 중, 2 다 씀, 3 도중에 멈춤 |
| 슬롯 글자 | 0 모름, 1 비어 있음, 2 비어 있지 않음, 3 바르게 들어 있음, 4 두 장이 겹침, 5 비스듬히 들어감 |

### 프로세스 잡과 컨트롤 잡

| | 번호 |
|---|---|
| 프로세스 잡 명령 | 1 시작, 2 멈춤, 3 다시 시작, 4 정지, 5 중단, 6 취소 |
| 프로세스 잡 상태 | 0 대기, 1 준비 중, 2 시작 기다림, 3 처리 중, 4 처리 끝, 6 멈추는 중, 7 멈춤, 8 정지하는 중, 9 중단하는 중, 10 정지됨, 11 중단됨, 12 취소됨, 17 잡 끝 |
| 컨트롤 잡 명령 | 1 시작, 2 멈춤, 3 다시 시작, 4 취소, 5 고르기 취소, 6 정지, 7 중단, 8 맨 앞으로 |
| 컨트롤 잡 상태 | 0 대기, 1 골라짐, 2 시작 기다림, 3 진행 중, 4 멈춤, 5 끝, 6 취소됨, 7 고르기 취소됨, 8 정지됨, 9 중단됨, 13 다시 시작. 만들어짐, 맨 앞으로 옮김, 지워짐은 `OnCJCreated`, `OnCJHOQJobChanged`, `OnCJDeleted`로 옴 |

### 기판과 가동 상태

| | 번호 |
|---|---|
| 기판 위치 | 0 처음 자리, 1 장비 안, 2 도착한 자리 |
| 기판 처리 | 0 처리해야 함, 1 처리 중, 2 처리됨, 3 중단됨, 4 멈춤, 5 불량, 6 잃어버림, 7 건너뜀 |
| 기판 번호 확인 | 0 확인 안 됨, 1 기다림, 2 확인됨, 3 실패 |
| `EPTSet…`의 상태 | 0 쉬는 중, 1 일하는 중, 2 막힘 |

### 오류 번호

| 번호 | 뜻 |
|---|---|
| -10001 | `Initialize`를 이미 불렀음 |
| -10007 | 인자가 잘못됨 |
| -10008, -10009, -10010 | 켜져 있지 않음, `Initialize`를 안 부름, `Start`를 안 부름 |
| -10012, -10013 | 설정 파일을 읽을 수 없음, 내용이 틀림 |
| -10015 ~ -10018, -10020 | 메시지나 이름, 개수가 틀림 |
| -10034 | `Initialize`에서는 `GemDriver.dll`이 없거나 비트 수가 다름, `Start`에서는 같은 설정을 쓰는 프로그램이 이미 켜져 있음 |
| -10999 | 지원하지 않음. GEM300을 켜지 않고 GEM300 함수를 불렀을 때도 |
| -30010, -30011 | 온라인이 아님, 지금은 제어 상태를 바꿀 수 없음 |
| -30023 | 레시피 파일이 없음 |
| -30251, -30252, -30253, -30263 | 설정에 없는 변수, 알람, 이벤트, 설정값 번호 |
| -30264, -30274 | 값의 형식이 다름, 범위를 벗어남 |
| -30267, -30270 | 없는 로드포트, 잘못된 레시피 이름 |
| -30271 | 지금 상태에서는 할 수 없음. `GEMSetEstablish`에서는 포트를 열 수 없음, `OnGEMErrorEvent`에서는 서버가 답하지 않았거나 답하기를 거절함(SxF0) |

## 4. 설정 항목

`gem_config.json`에 적습니다. 적지 않은 항목은 기본값입니다. 이름을 잘못 적으면 시작하지 않고 알려 줍니다. `_`나 `/`로 시작하는 이름은 설명글로 보고 넘어갑니다. 기본 설정 파일은 `config\gem_config.json`, GEM300용은 `config\gem_config_gem300.json`입니다.

### XGEM 설정 도구에서 정하던 것

| 정하던 것 | 적는 곳 |
|---|---|
| 주소, 포트, 장비 번호, Active/Passive | `ip`, `port`, `deviceId`, `mode` |
| T3, T5, T6, T7, T8, 연결 확인 간격 | `t3`, `t5`, `t6`, `t7`, `t8`, `linktest` |
| 변수, 설정값(EC), 이벤트, 알람, 원격 명령 | `variables`, `constants`, `events`, `alarms`, `commands` |
| 통신이 끊긴 동안 보고 쌓아 두기(Spool) | `spoolEnabled`, `spoolMax`, `spoolOverwrite` |
| 온라인으로 갈 때 S1F1을 보낼지 | `onlineCheck` |
| 서버의 오프라인·온라인 요청을 프로그램에 물어볼지 | `xgem.askOffline`, `xgem.askOnline` |
| 레시피를 파일로 주고받기(이름이 Ex로 끝나는 함수) | `xgem.recipeFiles`. 폴더는 `xgem.recipeFolder`(기본 `XWork\Recipe`, `gem_config.json`이 있는 폴더 기준) |
| 레시피 이름에서 폴더와 이름을 나누는 글자 | `xgem.recipeSeparator`(기본 `\`). 설정 파일에는 `"\\"`로 적음 |
| 항목형 레시피의 값에 이름 붙이기(이름이 2로 끝나는 함수) | `xgem.namedParameters` |
| 항목형 레시피의 명령 번호 형식 | `xgem.codeType`(기본 `U2`). 숫자가 아닌 명령은 A로 보냄 |
| 프로그램이 직접 처리할 메시지 | `xgem.messages`. 예: `["S2F21"]`. 답이 없는 메시지는 `xgem.oneWay` |
| 컨트롤 잡을 저절로 고를지, 만들 때 물어볼지 | `xgem.autoSelect`, `xgem.verifyControlJobs` |
| `Start`에서 통신까지 켤지 | `xgem.connectAtStart`(기본 false) |
| 로드포트, 기판 자리, 보관 칸 | `gem300`의 `loadPorts`, `locations`, `buffers` |
| 로드포트 이름(함수의 `loc`) | `loadPorts` 안의 `location`. 안 적으면 `LP1`, `LP2`… |
| GEM300 변수와 이벤트의 번호 | `gem300`의 `variableIds`, `eventIds` |

점이 있는 것은 묶어서 적습니다. `xgem.recipeFiles`는 `"xgem": { "recipeFiles": true }`입니다.

### 통신

| 항목 | 기본값 | 뜻 |
|---|---|---|
| `transport` | `hsms` | `hsms` 이더넷, `secs1` 직렬 |
| `mode` | `passive` | `passive` 서버가 접속해 옴, `active` 서버로 접속함 |
| `ip`, `port` | `0.0.0.0`, 5000 | passive면 기다릴 주소와 포트, active면 서버의 주소와 포트 |
| `deviceId`, `checkDeviceId` | 0, true | 장비 번호, 다른 번호로 온 메시지를 S9F1로 거절할지 |
| `t3`, `t5`, `t6`, `t7`, `t8` | 45, 10, 5, 10, 5 | 제한 시간(초) |
| `linktest`, `commDelay` | 60, 10 | 연결 확인 간격, 통신 열기를 다시 하는 간격(초) |
| `comPort`, `baud` | `COM1`, 9600 | 직렬 포트. 직렬-이더넷 변환기는 `tcp:주소:포트` |
| `t1Ms`, `t2`, `t4`, `retry` | 500, 10, 45, 3 | 직렬의 제한 시간(`t1Ms`만 1/1000초)과 다시 보내는 횟수 |
| `multiBlockInquire` | true | 직렬에서 긴 보고를 보내기 전에 물어볼지(S6F5) |

- 케이블이 빠지는 것처럼 줄이 조용히 끊기면 최대 `linktest` + `t6` 뒤에 알아챕니다(기본 65초). 그때까지는 통신 중으로 보이고 보고 함수도 0을 돌려줍니다. 저장 기능을 켜지 않았으면 그동안의 보고는 버려지고 로그에 남습니다. 더 빨리 알아야 하면 `linktest`를 줄입니다.
- 느린 회선에서 큰 레시피를 주고받으면 `t3`과 `t6`을 가장 큰 메시지가 지나가는 시간보다 길게 잡습니다. 예를 들어 100 KB를 초당 2 KB로 보내면 51초이므로 `t3`은 90, `t6`은 60으로 합니다. `t6`이 짧으면 보내는 중에 연결을 끊고, `t3`이 짧으면 답을 받지 못한 것으로 봅니다.

### 장비

| 항목 | 기본값 | 뜻 |
|---|---|---|
| `model`, `softwareRevision` | `MODEL`, `1.0` | S1F2, S1F14에 실리는 장비 이름과 버전 |
| `idFormat` | `U4` | 보고에 싣는 번호의 형식 |
| `initialControl`, `onlineMode` | `online`, `remote` | 켜졌을 때 `online`·`offline`, 온라인이면 `remote`·`local` |
| `onlineCheck` | true | 온라인으로 갈 때 S1F1로 서버를 확인할지. false면 통신이 열리면 바로 온라인 |
| `clockFormat` | `yyyyMMddHHmmssff` | 시각의 모양 |
| `setSystemClock` | false | 서버가 준 시각으로 Windows 시계도 바꿀지. false면 서버 시각과의 차이만 기억하므로, 그 뒤에 PC 시계를 바꾸면 그만큼 틀림. XGEM 이름의 함수를 쓰면 쓰이지 않고, `OnGEMReqDateTime`을 받은 프로그램이 시계를 맞춤 |
| `hostReplySeconds` | 20 | 장비 프로그램의 답을 기다리는 시간(초). 지나면 거절 |
| `logDir`, `logDays`, `logMaxLines` | `log`, 60, 300 | 로그 폴더, 남겨 둘 파일 수(하루에 하나), 메시지 하나를 몇 줄까지 적을지 |
| `dataDir` | `data` | 서버가 정한 보고 설정, 바뀐 설정값(EC), 로드포트의 상태, 쌓아 둔 보고를 두는 폴더 |

### 번호

| 항목 | 적는 것 |
|---|---|
| `variables` | `id`, `name`, `type`, `unit`, `value`(처음 값). 서버가 한계값 감시(S2F45)를 걸 수 있게 하려면 `limitMin`, `limitMax`, `limitEvent`(넘었을 때 보낼 이벤트) |
| `constants` | `id`, `name`, `type`, `unit`, `min`, `max`, `value`(처음 값. 한 번 바뀐 값은 `dataDir`에 남아 다음에도 쓰임) |
| `events` | `id`, `name` |
| `alarms` | `id`, `text`, `category`, `enabled`(서버가 켜지 않아도 보고할지), `setEvent`·`clearEvent`(켜지고 꺼질 때 함께 보낼 이벤트) |
| `commands` | `name`, `parameters`(인자 이름). 여기에 없는 명령과 인자는 거절 |

`type`은 A, W, B, BL, U1, U2, U4, U8, I1, I2, I4, I8, F4, F8, L 가운데 하나입니다. 한글은 W에 넣습니다. XGEM 이름의 함수를 쓰면 A에 넣은 한글과 한글 알람 문구도 이 PC의 문자 코드(EUC-KR)로 갑니다. 5번의 함수나 exe로 쓰면 알람 문구와 이름은 영문과 숫자로 적습니다. 한글은 `?`로 바뀌어 갑니다.

`builtin`을 적으면 드라이버가 스스로 채우거나 보냅니다. 기본 설정 파일에 모두 들어 있으니 번호만 바꾸면 됩니다.

- 변수: `clock`, `controlState`, `previousControlState`, `model`, `softwareRevision`, `eventsEnabled`, `alarmsEnabled`, `alarmsSet`, `alarmId`, `spoolCount`, `spoolTotal`, `spoolStart`, `spoolFull`, `recipeName`, `recipeChange`, `changedConstant`, `limitVariable`, `eventLimit`, `transitionType`
- 이벤트: `offline`, `local`, `remote`, `recipeChanged`, `constantChanged`

### 끊긴 동안의 보고

| 항목 | 기본값 | 뜻 |
|---|---|---|
| `spoolEnabled` | false | 끊긴 동안의 보고를 쌓았다가 서버가 S6F23으로 달라고 하면 보냄. **서버가 S6F23을 보낼 때만 켬**. 끄면 서버가 저장을 정해도(S2F43) 저장하지 않음 |
| `spoolMax`, `spoolOverwrite` | 10000, false | 쌓을 수 있는 수, 가득 차면 오래된 것부터 버릴지 |
| `spoolMaxTransmit` | 0 | 한 번에 보낼 수. 0이면 모두. 드라이버가 스스로 다시 보낼 때도 지킴 |

연결은 그대로인데 서버가 답하지 않은 보고도 쌓아 둡니다. 이것은 `commDelay`마다 드라이버가 스스로 다시 보냅니다. 서버가 다른 보고에는 답하면서 그 보고에만 세 번 이어서 답하지 않으면, 그 보고만 버리고 로그에 남깁니다.

### GEM300

`gem300` 안에 적습니다.

| 항목 | 기본값 | 뜻 |
|---|---|---|
| `enabled` | false | GEM300을 쓸지 |
| `loadPorts` | | 로드포트. `id`, `location`(이름), `inService`, `auto` |
| `locations` | | 장비 안에서 기판이 머무는 자리 |
| `buffers` | | 장비 안의 캐리어 보관 칸. `id`, `type`, `capacity`. 자리 이름은 `id`나, `id` 뒤에 점과 번호를 붙인 것(`BUFFER.1`) |
| `slots` | 25 | 캐리어의 칸 수 |
| `eptModules` | `["EQ"]` | 가동 상태(E116)를 따로 보고할 단위 |
| `varBase`, `eventBase` | 30000 | GEM300 변수와 이벤트 번호의 시작. 우리가 임의로 정한 것 |
| `variableIds`, `eventIds` | | 고객사 사양서의 번호로 바꾸기. 예: `{ "CarrierID": 5006 }`. 이름은 `GemDriver.exe --list 설정파일`로 봄 |
| `maxProcessJobs`, `maxControlJobs`, `activeControlJobs` | 50, 20, 1 | 받을 수 있는 잡의 수, 동시에 진행할 컨트롤 잡의 수. XGEM 이름의 함수에서는 `xgem.autoSelect`를 켰을 때만 지키고, 끄면(기본) `CJReqSelect`로 고른 것을 모두 진행함 |
| `listOrder` | 3 | `ProcessOrderMgmt`에서 "적힌 순서대로"를 뜻하는 번호. 나머지 번호는 먼저 온 자재부터 |
| `needControlJob` | true | false면 컨트롤 잡 없이 프로세스 잡만으로 진행 |
| `acceptInLocal` | false | 온라인 Local에서도 서버의 작업 요청을 받을지 |
| `confirmJobs`, `checkRecipe` | true | 잡을 받기 전에 프로그램에 물어볼지, 레시피가 없으면 거절할지. XGEM 이름의 함수를 쓰면 항상 묻고, 레시피는 프로그램이 판단함 |
| `programSelects`, `programStarts`, `startBeforeSlotMap` | false | 컨트롤 잡을 프로그램이 고를지, 처리 시작을 프로그램이 알릴지, 슬롯을 읽기 전에 잡을 시작할지. XGEM 이름의 함수를 쓰면 저절로 정해짐 |

### 레시피와 그 밖

XGEM 이름의 함수를 쓰면 레시피와 메시지는 이벤트로 프로그램에 옵니다. 아래는 5번의 함수를 쓸 때의 항목입니다. 단, `recipeBodyFormat`은 XGEM 이름의 함수가 레시피를 보낼 때(`GEMReqPPSend`, `GEMRspPP` 등)도 쓰입니다.

| 항목 | 기본값 | 뜻 |
|---|---|---|
| `recipeDir`, `recipeBodyFormat`, `recipeMaxBytes` | `recipe`, `B`, 16000000 | 레시피 폴더, 본문의 형식(`A` 또는 `B`), 최대 크기 |
| `allowHostRecipeDelete` | true | 서버가 레시피를 지울 수 있는지. 지운 것은 `recipe\_deleted`로 옮김 |
| `passthrough` | | 프로그램이 직접 답할 메시지. 예: `["S7F19"]` |
| `askFirst` | | 실행하기 전에 프로그램에 물어볼 서버 요청. 예: `["S1F15", "S2F15"]` |
| `apiPort` | 5100 | exe로 쓸 때 장비 프로그램이 접속하는 포트 |

## 5. XGEM 이름을 쓰지 않는 함수

XGEM을 쓴 적이 없다면 이쪽이 더 단순합니다. 레시피 저장과 상태 관리를 드라이버가 더 많이 맡습니다. 두 가지 방식이 있고, **시작하는 한 줄만 다릅니다.**

| | DLL 방식 | exe 방식 |
|---|---|---|
| 쓰는 파일 | `GemDriver.dll`. 장비 프로그램 안에서 돎 | `GemDriver.exe`. 따로 켜 둠. 켜기 `start.cmd 설정파일`, 끄기 Ctrl+C 또는 `bin\GemDriver.exe --stop 설정파일` |
| 장비 프로그램이 꺼지면 | 서버 연결도 끊김 | 서버 연결은 그대로. 그동안 서버의 명령은 거절 |
| 비트 수 | 장비 프로그램과 같은 것 | 상관없음 |
| 함께 붙는 장비 프로그램 | 1개 | 여러 개 |

같은 설정 파일로 둘을 동시에 켤 수는 없습니다.

| 언어 | 프로젝트에 넣을 파일 | 예제 |
|---|---|---|
| C | `client_c\gem_client.h`와 `GemDriver.lib`(DLL) 또는 `gem_client.c`(exe) | `client_c\sample.c`, `sample_gem300.c` |
| C++ | `client_cpp\GemClient.h` | `client_cpp\sample.cpp`, `sample_gem300.cpp` |
| C# | `client_cs\GemClient.cs`(`System.Web.Extensions` 참조 추가) | `client_cs\Sample.cs`, `SampleGem300.cs` |

빌드한 C++와 C# 예제는 뒤에 설정 파일을 주면 DLL 방식, 포트를 주면 exe 방식으로 돕니다. C는 `sample_c_dll.exe`와 `sample_c.exe`로 나뉩니다.

| 하는 일 | C | C++ (`gem::Client`) | C# (`GemClientLib.GemClient`) |
|---|---|---|---|
| 시작, DLL 방식 | `gem_start(설정파일, 콜백, 0)` | `Start(설정파일)` | `Start(설정파일)` |
| 시작, exe 방식 | `gem_open(5100, 콜백, 0)` | `Start(5100)` | `Start(5100)` |
| 끝내기 | `gem_close` | `Stop` | `Dispose` |
| 변수 값 넣기 | `gem_set` | `Set` | `Set` |
| 이벤트 보고 | `gem_event` | `Event` | `SendEvent` |
| 알람 | `gem_alarm` | `Alarm` | `Alarm` |
| 서버의 명령에 답하기 | `gem_reply`, `gem_answer` | `Reply` | `Reply` |
| 온라인·오프라인, Remote·Local | `gem_online`, `gem_remote` | `Online`, `Remote` | `Online`, `Remote` |
| 현재 상태 | `gem_connected` | `Connected`, `Status` | `Connected`, `Status` |
| 스트립 정보와 맵 (S14F1, S14F3) | `gem_map_upload` | `LotInfo`, `MapDownload`, `MapUpload` | `LotInfo`, `MapDownload`, `MapUpload` |
| 그 밖의 명령 | `gem_cmd`, `gem_call` | `Command`, `Call` | `Call` |
| 알림 받기 | 콜백 | `OnEvent`, `OnConnected` | `Received`, `ConnectionChanged` |
| 받은 글에서 값 꺼내기 | `gem_json_get`, `gem_json_int`, `gem_json_count` | `Json` | `GemEvent` |
| 실패한 까닭 | `gem_last_error` | `Result.error` | `GemResult.Error` |

- 장비 프로그램을 끝내기 전에 끝내기 함수를 꼭 부릅니다. DLL 방식은 이때 남은 보고를 3초까지 보냅니다. 알림을 받는 함수 안에서는 부를 수 없습니다.
- `gem_close`가 `GEM_ERR_TIMEOUT`(C++ `Stop`은 false)을 돌려주면 알림을 받는 함수가 5초 넘게 돌고 있는 것입니다. 그 함수가 쓰는 것을 지우지 마세요.
- `hello` 알림이 오면 변수 값과 놓여 있는 캐리어를 다시 알려 주세요. 시작했을 때와 다시 연결됐을 때 옵니다. 드라이버가 새로 켜지면 변수 값, 알람 상태, 캐리어와 잡은 비어 있고, 서버가 정한 보고 설정만 남아 있습니다.
- exe 방식은 `GemDriver.exe`가 꺼졌다 켜져도 저절로 다시 붙습니다. 끊긴 동안 부른 함수는 실패하므로 돌려준 값을 확인하세요.
- 알림을 처리하지 못해 5,000건 넘게 쌓이면 exe 방식은 접속을 끊고, DLL 방식은 넘친 것을 버립니다. 그 뒤에 `hello`로 현재 상태를 다시 알려 줍니다.
- 서버의 답을 기다리는 명령(`send`, `terminal` 등)은 16개까지 동시에 처리하고 1,000개까지 줄을 세웁니다. 넘으면 실패합니다.
- C와 C++의 알림은 별도 스레드에서 옵니다. 화면을 바꿀 때는 `PostMessage`로 넘기세요. C#은 화면 스레드에서 `Start`를 부르면 화면 스레드로 옵니다.

### 다른 언어에서 쓰기 (JSON)

한 줄에 JSON 하나씩 주고받습니다. DLL 방식은 `gem_start`, `gem_json_call`, `gem_free`, `gem_close` 네 함수(cdecl, UTF-8)로, exe 방식은 127.0.0.1:5100에 접속해서 합니다.

```
{"id":1,"cmd":"set","values":{"1101":"STRIP-1"}}                 변수 값 넣기
{"id":2,"cmd":"event","ceid":1000,"values":{"1001":"LOT-1"}}     이벤트 보고. result가 false면 서버가 켜지 않은 이벤트
{"id":3,"cmd":"alarm","alid":10101,"on":true}                    알람 켜기
{"id":4,"cmd":"reply","token":7,"code":0}                        서버의 명령에 답하기. 0 받아들임, 2 지금 못 함
{"id":5,"cmd":"send","sml":"S1F3 W <L <U4 4>>."}                 메시지를 SML로 직접 보내기. 답도 SML로 옴
{"id":6,"cmd":"send","s":1,"f":1,"body":null}                    위와 같음. JSON으로
```

한글은 변수 형식을 `W`로 하고 `{"t":"W","v":"온도 이상"}`처럼 넣습니다(UTF-8). 다른 문자 코드는 `"code":1`(UCS-2), `"code":10`(EUC-KR)을 붙입니다. 화면 메시지, 레시피 이름, 스트립 번호처럼 영문만 되는 자리에 한글을 넣으면 실패합니다. 포트로 접속했다면 끊기 전에 받은 글을 끝까지 읽으세요. 읽지 않고 닫으면 Windows가 방금 보낸 것까지 버립니다.

| 하는 일 | 명령 |
|---|---|
| 상태, 값 읽기, 설정 전체 | `status` `get{vid}` `describe` |
| 제어 상태, 통신 켜고 끄기 | `online` `offline` `hostOffline` `remote` `local` `network{on}` |
| 보고 켜고 끄기 | `eventEnable{ids,on}` `alarmEnable{ids,on}` |
| 화면에서 설정값을 바꿈, 서버에 글 보내기 | `constant{ecid,value}` `terminal{tid,text}` |
| 레시피 | `recipes` `recipeUpload{ppid,formatted}` `recipeRequest{ppid,formatted}` `recipeSave{ppid,commands}` `recipeChanged{ppid,status}` |
| 스트립 정보와 맵 | `lotInfo{strip}` `mapDownload{strip}` `mapUpload{strip,operation,origin,rows,cols,block,map}` |
| 로드포트 | `carrierComing{port,on}` `readyToLoad{port}` `readyToUnload{port}` `portService{port,on}` `portAccess{port,auto}` `portReserve{port,on}` |
| 캐리어 | `carrierPlaced{port}` `carrierId{port,carrier}` `slotMap{port,map}` `carrierAccess{port,state}` `carrierRemoved{port}` `carrierMoved{carrier,location}` `carrierAction{action,carrier,port}` |
| 잡 | `pjState{job,state}` `pjCreate{job,recipe,materials}` `pjCommand{job,command}` `cjCreate{job,jobs}` `cjCommand{job,command}` |
| 기판 | `substMove{at,location}` `substProcess{at,state,quality}` `substId{at,read}` `substConfirm{at,ok,newId}` `substCreate{substrate,location,type,usage}` `substRemove{at}` `substAtSource{at}` |
| 가동 상태, GEM300 전체 조회 | `ept{state,task}` `gem300` |

스트립 명령의 결과는 `ack`(서버의 답. 0이면 정상), `id`(스트립 번호), `attrs`(받은 값), `errors`(거절한 까닭)입니다. 맵은 `attrs`의 `Rows`, `Columns`, `CellGrade`에 옵니다. `ok`(C는 `GEM_OK`)는 서버가 답했다는 뜻일 뿐이므로 `ack`가 0인지 꼭 보세요. 받은 맵의 칸 수가 행×열과 맞는지는 프로그램이 봅니다.

```
{"ack":0,"id":"S1","attrs":{"Lot_No":"L1","Dcc":"D1","Operation_Code":"1000"}}
```

드라이버가 알려 주는 것은 `evt`로 옵니다. `token`이 있으면 `reply`로 답해야 하고, 20초가 지나면 거절합니다.

| 알림 | 언제 |
|---|---|
| `hello` | 시작했을 때와 다시 연결됐을 때. 현재 상태가 들어 있음 |
| `link` `communicating` `control` | 서버와의 연결, 통신, 제어 상태가 바뀜 |
| `command` (`token`) | 서버의 원격 명령. `name`, `params` |
| `message` (`token`) | `passthrough`에 적은 메시지 |
| `terminal` | 서버가 보낸 화면 메시지 |
| `recipeReceived` `recipeDeleted` `constant` `clock` | 서버가 레시피를 보내거나 지움, 설정값을 바꿈, 시각을 맞춤 |
| `dropped` `spool` `hostError` | 보내지 못한 보고, 쌓아 둔 보고의 상태, 서버가 보낸 S9 오류 |
| `port` `carrier` `job` `substrate` | GEM300 상태가 바뀜. `action`이 무슨 일인지 알려 줌 |
| `processJobCreate` `controlJobCreate` `substrateCreate` `substrateDelete` `substrateUpdate` `recipeVerify` `carrierTagRead` `carrierTagWrite` (`token`) | 서버가 잡을 만들거나, 기판을 등록·삭제하거나, 기판 정보를 고치거나, 레시피 검사나 캐리어 꼬리표 읽기·쓰기를 시킴 |
| `offlineRequest` `onlineRequest` `constantRequest` `carrierRequest` `portRequest` `accessRequest` `substrateService` `jobCommand` `jobParams` `jobStart` `jobOrder` (`token`) | `askFirst`에 적은 요청. 차례로 S1F15, S1F17, S2F15, S3F17, S3F25, S3F27, S14F19, S16F5·F27, S16F23, S16F25, S16F29 |

GEM300에서 캐리어 하나를 처리하는 순서입니다.

| 순서 | 보내는 명령 | 오는 알림 |
|---|---|---|
| 캐리어 도착 | `carrierPlaced{port:1}` → `carrierId{port:1, carrier:"CAR1"}` | `carrier` / `idOk` |
| 슬롯 읽기 | `slotMap{port:1, map:"33133"}` | `carrier` / `slotMapOk` |
| 서버가 잡을 만듦 | `reply` (0 받아들임. 거절이면 `text`에 까닭을 영문으로) | `processJobCreate`, `controlJobCreate` |
| 준비 | `pjState{job:"PJ1", state:"setupDone"}` | `job` / `setup` → `job` / `start` |
| 기판 처리 | `substMove{at:"CAR1.01", location:"STAGE"}`, `substProcess{at:"STAGE", state:"Processed"}` | |
| 끝 | `pjState{job:"PJ1", state:"complete"}` | `job` / `completed` |
| 내보냄 | `carrierAccess{port:1, state:"CarrierComplete"}` → `readyToUnload` → `carrierRemoved` | `port` |

서버가 시키는 멈춤, 재개, 정지, 중단은 `job` 알림의 `pause`, `resume`, `stop`, `abort`로 옵니다. 실제로 그렇게 된 뒤 `pjState`로 `paused`, `stopped`, `aborted`를 보냅니다. 서버가 캐리어를 돌려보내라고 하면 `carrier` 알림의 `cancel`이 옵니다. 처리하지 않고 내려놓습니다.

## 6. 지원하는 SECS 메시지

| | 메시지 |
|---|---|
| 서버가 보내는 것, 기본 | S1F1, F3, F11, F13, F15, F17, F21, F23 · S2F13, F15, F17, F23, F25, F29, F31, F33, F35, F37, F39, F41, F43, F45, F47, F49 · S5F3, F5, F7 · S6F15, F19, F23 · S7F1, F3, F5, F17, F19, F23, F25 · S10F3, F5 |
| 서버가 보내는 것, GEM300 | S3F15, F17, F19, F25, F27, F29, F31 · S14F1, F9, F11, F19 · S16F1, F5, F11, F15, F17, F19, F21, F23, F25, F27, F29 |
| 장비가 보내는 것 | S1F1, F13 · S2F17, F25 · S5F1 · S6F1, F5(직렬), F11 · S7F1, F3, F5, F23, F25, F27 · S9 · S10F1 · S14F1, F3 |

S14F19로 되는 일은 기판 번호 확인(`ProceedWithSubstrate`), 기판 취소(`CancelSubstrate`), 기판 정보 고치기(`UpdateSubstrateObject`)입니다.

목록에 없는 메시지는 `xgem.messages`(5번의 함수는 `passthrough`)에 적으면 프로그램이 직접 처리할 수 있습니다.

**없는 것:** 여러 서버에 동시에 접속하기, 기판 여러 장을 한꺼번에 처리하는 배치 장비용 항목, 잡 상태를 따로 알리는 S16F7·F9(이벤트 S6F11로 대신 알림), 자동 반송 장치와 주고받는 신호(E84) 제어
