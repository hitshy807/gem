# GemDriver API 문서

부를 수 있는 함수, 오는 이벤트, 설정 항목을 모두 적은 문서입니다. 처음이면 [사용설명서](사용설명서.md)부터 보세요.

1. [읽는 법](#1-읽는-법)
2. [함수와 이벤트 목록](#2-함수와-이벤트-목록)
3. [번호의 뜻](#3-번호의-뜻)
4. [설정 항목](#4-설정-항목)
5. [XGEM 이름을 쓰지 않는 함수](#5-xgem-이름을-쓰지-않는-함수)
6. [지원하는 SECS 메시지](#6-지원하는-secs-메시지)

## 1. 읽는 법

- `On`으로 시작하면 이벤트이고, 나머지는 함수입니다.
- 함수는 모두 `long`을 돌려줍니다. 0이면 성공, 음수면 실패입니다. 실패한 까닭은 `LastError`(VC++은 `LastError()`)에 글로 나옵니다.
- 인자의 형식은 C#으로 적었습니다. `ref`가 붙은 인자는 값을 돌려받습니다. VC++에서는 배열과 돌려받는 값이 포인터입니다(`long[]` → `long*`, `ref string` → `CString*`).
- `loc`는 로드포트나 보관 칸의 이름(`LP1`), `msg`는 서버의 요청에 붙은 번호입니다. 답할 때 받은 `msg`를 그대로 넣습니다.
- `GEMRsp…`, `CMSRsp…`, `PJRsp…`, `CJRsp…`는 서버의 요청에 답하는 함수입니다.

## 2. 함수와 이벤트 목록

<!-- 함수 목록: 만들기.py가 코드 브랜치의 xgem/api.txt로 채운다. 직접 고치지 않는다 -->

함수 195개, 이벤트 120개입니다. Ctrl+F로 이름을 찾으세요.

### 시작과 끝

| 이름과 인자 | 하는 일 |
|---|---|
| `Initialize(string config)` | 설정 파일을 읽는다 |
| `Start()` | 드라이버를 켠다. 켜지면 OnXGemStateEvent로 4가 온다 |
| `Stop()` | 통신을 끊고 드라이버를 끈다. 다시 Start 할 수 있다 |
| `Close()` | 설정까지 내려놓는다 |
| `GEMSetEstablish(long on)` | 서버와의 통신을 켜거나(1) 끈다(0) |
| `GEMSetParam(string name, string value)` | 주소와 시간 설정을 바꾼다. 통신을 켜기 전에 부른다 |
| `GEMGetParam(string name, ref string value)` | 주소와 시간 설정을 읽는다 |
| `OnXGemStateEvent(long state)` | 드라이버 상태가 바뀜 |
| `OnGEMCommStateChanged(long state)` | 통신 상태가 바뀜 |
| `OnGEMErrorEvent(string function, long code)` | 함수가 0을 돌려준 뒤에 생긴 오류 |

### 제어 상태

| 이름과 인자 | 하는 일 |
|---|---|
| `GEMReqOffline()` | 장비 오프라인으로 바꾼다 |
| `GEMReqLocal()` | 온라인 Local로 바꾼다 |
| `GEMReqRemote()` | 온라인 Remote로 바꾼다 |
| `GEMReqHostOffline()` | 서버 오프라인으로 바꾼다 |
| `GEMRspOffline(long msg, long ack)` | 서버의 오프라인 요청에 답한다. 0이면 받아들임 |
| `GEMRspOnline(long msg, long ack)` | 서버의 온라인 요청에 답한다. 0이면 받아들임 |
| `OnGEMControlStateChanged(long state)` | 제어 상태가 바뀜 |
| `OnGEMReqOffline(long msg, long from, long to)` | 서버가 오프라인을 요청함. 설정에서 물어보기를 켰을 때만 |
| `OnGEMReqOnline(long msg, long from, long to)` | 서버가 온라인을 요청함. 설정에서 물어보기를 켰을 때만 |

### 변수, 이벤트, 알람

| 이름과 인자 | 하는 일 |
|---|---|
| `GEMSetVariable(long count, long[] ids, string[] values)` | 변수 값을 넣는다 |
| `GEMGetVariable(long count, ref long[] ids, ref string[] values)` | 변수 값을 읽는다 |
| `GEMSetVarName(long count, string[] names, string[] values)` | 변수를 이름으로 찾아 값을 넣는다 |
| `GEMGetVarName(long count, string[] names, string[] values)` | 변수를 이름으로 찾아 값을 읽는다 |
| `GEMSetVariables(long obj, long id)` | 만들어 둔 목록을 변수에 넣는다 |
| `GEMSetVariableEx(long obj, long id)` | GEMSetVariables와 같다 |
| `GEMGetVariables(ref long obj, long id)` | 변수의 목록을 읽을 수 있게 연다 |
| `GEMSetEvent(long id)` | 이벤트를 보고한다 |
| `GEMSetAlarm(long id, long state)` | 알람을 켜거나(1) 끈다(0) |
| `GEMSetEventEnable(long count, long[] ids, long on)` | 이벤트를 보고할지 정한다 |
| `GEMGetEventEnable(long count, long[] ids, ref long[] on)` | 이벤트를 보고하는지 읽는다 |
| `GEMSetAlarmEnable(long count, long[] ids, long on)` | 알람을 보고할지 정한다 |
| `GEMGetAlarmEnable(long count, long[] ids, ref long[] on)` | 알람을 보고하는지 읽는다 |
| `GEMGetAlarmInfo(long count, long[] ids, ref long[] codes, ref string[] texts)` | 알람의 종류와 설명을 읽는다 |
| `GEMGetSVInfo(long count, long[] ids, ref string[] mins, ref string[] maxs)` | 변수의 최솟값과 최댓값을 읽는다 |
| `GEMSetSpecificMessage(long obj, string name)` | **지원하지 않음.** 형식이 공개되어 있지 않다 |
| `GEMGetSpecificMessage(long obj, string name)` | **지원하지 않음.** 형식이 공개되어 있지 않다 |
| `GEMReqStartPolling(string name, long interval)` | **지원하지 않음.** 공유 메모리에서 값을 읽어 가는 기능은 없다 |
| `GEMReqStopPolling(string name)` | **지원하지 않음.** 공유 메모리에서 값을 읽어 가는 기능은 없다 |
| `OnGEMSpoolStateChanged(long state, long load, long unload, string fullTime, long maxTransmit, long count, long total, long failed)` | 통신이 끊긴 동안 쌓아 둔 보고의 상태가 바뀜 |
| `OnGEMNotifyPerformanceWarning(long level)` | **지원하지 않음.** 이 이벤트는 오지 않는다 |

### 설정값(EC)

| 이름과 인자 | 하는 일 |
|---|---|
| `GEMRspChangeECV(long msg, long result)` | 서버가 설정값을 바꾸려는 요청에 답한다. 0이면 받아들임 |
| `GEMSetECVChanged(long count, long[] ids, string[] values)` | 장비 화면에서 설정값을 바꿨다고 알린다 |
| `GEMGetECVInfo(long count, long[] ids, ref string[] names, ref string[] defaults, ref string[] mins, ref string[] maxs, ref string[] units)` | 설정값의 이름, 기본값, 범위, 단위를 읽는다 |
| `GEMReqAllECInfo()` | 설정값 전체를 달라고 한다. OnGEMRspAllECInfo로 온다 |
| `OnGEMReqChangeECV(long msg, long count, long[] ids, string[] values)` | 서버가 설정값을 바꾸려 함 |
| `OnGEMECVChanged(long count, long[] ids, string[] values)` | 설정값이 바뀜 |
| `OnGEMRspAllECInfo(long count, long[] ids, string[] names, string[] values, string[] defaults, string[] mins, string[] maxs, string[] units)` | 설정값 전체 |

### 원격 명령, 화면 메시지, 시각

| 이름과 인자 | 하는 일 |
|---|---|
| `GEMRspRemoteCommand(long msg, string command, long code, long count, string[] names, long[] codes)` | 원격 명령에 답한다 |
| `GEMSetTerminalMessage(long terminal, string text)` | 서버에 화면 메시지를 보낸다 |
| `GEMReqGetDateTime()` | 서버에 시각을 물어본다. OnGEMRspGetDateTime으로 온다 |
| `GEMRspGetDateTime(long msg, string time)` | 서버가 물어본 시각에 답한다 |
| `GEMRspDateTime(long msg, long result)` | 서버가 시각을 맞추라는 요청에 답한다. 0이면 받아들임 |
| `GEMReqLoopback(long count, long[] values)` | 연결 확인용 메시지를 보낸다 |
| `OnGEMReqRemoteCommand(long msg, string command, long count, string[] names, string[] values)` | 서버의 원격 명령 |
| `OnGEMTerminalMessage(long terminal, string text)` | 서버가 보낸 화면 메시지 |
| `OnGEMTerminalMultiMessage(long terminal, long count, string[] texts)` | 서버가 보낸 여러 줄의 화면 메시지 |
| `OnGEMReqGetDateTime(long msg)` | 서버가 장비 시각을 물어봄 |
| `OnGEMRspGetDateTime(string time)` | 서버가 알려 준 시각 |
| `OnGEMReqDateTime(long msg, string time)` | 서버가 시각을 맞추라고 함 |
| `OnGEMRspLoopback(long count, long[] values)` | 연결 확인용 메시지의 답 |

### 레시피

| 이름과 인자 | 하는 일 |
|---|---|
| `GEMSetPPChanged(long mode, string recipe, long length, byte[] body)` | 장비에서 레시피를 만들거나(1) 고치거나(2) 지웠다고(3) 알린다 |
| `GEMSetPPFmtChanged(long mode, string recipe, string model, string revision, long count, string[] codes, long[] paramCounts, string[] parameters)` | 위와 같다. 항목형 레시피 |
| `GEMReqPPLoadInquire(string recipe, long length)` | 레시피를 올려도 되는지 서버에 물어본다 |
| `GEMRspPPLoadInquire(long msg, string recipe, long result)` | 서버가 레시피를 내려도 되는지 물어본 것에 답한다 |
| `GEMReqPPSend(string recipe, long length, byte[] body)` | 레시피를 서버로 보낸다 |
| `GEMRspPPSend(long msg, string recipe, long result)` | 서버가 보낸 레시피를 받았는지 답한다 |
| `GEMReqPP(string recipe)` | 서버에 레시피를 달라고 한다 |
| `GEMRspPP(long msg, string recipe, long length, byte[] body)` | 서버가 달라고 한 레시피를 준다 |
| `GEMRspPPDelete(long msg, long count, string[] recipes, long result)` | 서버의 레시피 삭제 요청에 답한다 |
| `GEMRspPPList(long msg, long count, string[] recipes)` | 서버가 물어본 레시피 목록을 준다 |
| `GEMReqPPFmtSend(string recipe, string model, string revision, long count, string[] codes, long[] paramCounts, string[] parameters)` | 항목형 레시피를 서버로 보낸다 |
| `GEMReqPPFmtSend2(string recipe, string model, string revision, long count, string[] codes, long[] paramCounts, string[] names, string[] values)` | 항목마다 이름과 값이 있는 레시피를 서버로 보낸다 |
| `GEMRspPPFmtSend(long msg, string recipe, long result)` | 서버가 보낸 항목형 레시피를 받았는지 답한다 |
| `GEMReqPPFmt(string recipe)` | 서버에 항목형 레시피를 달라고 한다 |
| `GEMRspPPFmt(long msg, string recipe, string model, string revision, long count, string[] codes, long[] paramCounts, string[] parameters)` | 서버가 달라고 한 항목형 레시피를 준다 |
| `GEMRspPPFmt2(long msg, string recipe, string model, string revision, long count, string[] codes, long[] paramCounts, string[] names, string[] values)` | 위와 같다. 항목마다 이름과 값이 있는 레시피 |
| `GEMReqPPFmtVerification(string recipe, long count, long[] codes, string[] lines, string[] texts)` | 받은 레시피를 검사한 결과를 서버에 알린다 |
| `GEMReqPPSendEx(string recipe, string path)` | 레시피 파일을 서버로 보낸다 |
| `GEMRspPPSendEx(long msg, string recipe, string path, long result)` | 서버가 보낸 레시피 파일을 받았는지 답한다 |
| `GEMReqPPEx(string recipe, string path)` | 서버에 레시피를 파일로 달라고 한다 |
| `GEMRspPPEx(long msg, string recipe, string path)` | 서버가 달라고 한 레시피를 파일로 준다 |
| `OnGEMReqPPLoadInquire(long msg, string recipe, long length)` | 서버가 레시피를 내려도 되는지 물어봄 |
| `OnGEMRspPPLoadInquire(string recipe, long result)` | GEMReqPPLoadInquire의 답 |
| `OnGEMReqPPSend(long msg, string recipe, long length, byte[] body)` | 서버가 레시피를 보냄 |
| `OnGEMRspPPSend(string recipe, long result)` | GEMReqPPSend의 답 |
| `OnGEMReqPP(long msg, string recipe)` | 서버가 레시피를 달라고 함 |
| `OnGEMRspPP(string recipe, long length, byte[] body)` | GEMReqPP의 답 |
| `OnGEMReqPPDelete(long msg, long count, string[] recipes)` | 서버가 레시피를 지우라고 함 |
| `OnGEMReqPPList(long msg)` | 서버가 레시피 목록을 달라고 함 |
| `OnGEMReqPPFmtSend(long msg, string recipe, string model, string revision, long count, string[] codes, long[] paramCounts, string[] parameters)` | 서버가 항목형 레시피를 보냄 |
| `OnGEMReqPPFmtSend2(long msg, string recipe, string model, string revision, long count, string[] codes, long[] paramCounts, string[] names, string[] values)` | 위와 같다. 항목마다 이름과 값이 있는 레시피 |
| `OnGEMRspPPFmtSend(string recipe, long result)` | GEMReqPPFmtSend의 답 |
| `OnGEMReqPPFmt(long msg, string recipe)` | 서버가 항목형 레시피를 달라고 함 |
| `OnGEMRspPPFmt(string recipe, string model, string revision, long count, string[] codes, long[] paramCounts, string[] parameters)` | GEMReqPPFmt의 답 |
| `OnGEMRspPPFmt2(string recipe, string model, string revision, long count, string[] codes, long[] paramCounts, string[] names, string[] values)` | 위와 같다. 항목마다 이름과 값이 있는 레시피 |
| `OnGEMRspPPFmtVerification(string recipe, long result)` | GEMReqPPFmtVerification의 답 |
| `OnGEMReqPPSendEx(long msg, string recipe, string path)` | 서버가 레시피를 보냄. 내용은 파일로 온다 |
| `OnGEMRspPPSendEx(string recipe, string path, long result)` | GEMReqPPSendEx의 답 |
| `OnGEMReqPPEx(long msg, string recipe, string path)` | 서버가 레시피를 달라고 함. 내용은 파일로 준다 |
| `OnGEMRspPPEx(string recipe, string path)` | GEMReqPPEx의 답. 내용은 파일로 온다 |

### 메시지 직접 만들기

| 이름과 인자 | 하는 일 |
|---|---|
| `MakeObject(ref long obj)` | 빈 목록을 만든다 |
| `SetListItem(long obj, long count)` | 목록을 넣는다. 이어서 넣는 count개가 그 안에 들어간다 |
| `GetListItem(long obj, ref long count)` | 목록을 읽는다. 이어서 읽는 count개가 그 안에 든 것이다 |
| `GetCurrentItemInfo(long obj, ref long type, ref long count)` | 다음에 읽을 항목의 형식 코드와 개수 |
| `GetAllStringItem(long obj, ref string text)` | 전체를 글자 하나로 읽는다 |
| `SetAllStringItem(long obj, string text)` | 글자 하나로 전체를 넣는다 |
| `SendSECSMessage(long obj, long stream, long function, long sys)` | 만든 메시지를 보낸다 |
| `OpenGEMObject(ref long query, string type, string name)` | 캐리어, 잡, 기판의 속성을 읽을 수 있게 연다 |
| `GetAttrData(ref long obj, long query, string name)` | 연 것에서 속성 하나를 읽는다 |
| `CloseGEMObject(long query)` | 연 것을 닫는다 |
| `OnSECSMessageReceived(long obj, long stream, long function, long sys)` | 직접 처리하기로 한 메시지가 옴 |
| `OnGEMSecondaryMsgReceived(long stream, long function, long sys, string first, string second, string third)` | **지원하지 않음.** 이 이벤트는 오지 않는다 |

### 가동 상태(E116)

| 이름과 인자 | 하는 일 |
|---|---|
| `EPTSetModuleState(string module, long state, string task, long reason, string text)` | 단위 하나의 가동 상태를 알린다 |
| `EPTSetEquipmentState(long state, long reason, string text)` | 장비 전체의 가동 상태를 알린다 |

### 로드포트와 캐리어(E87)

| 이름과 인자 | 하는 일 |
|---|---|
| `CMSSetLPInfo(string loc, long transfer, long access, long reserved, long associated, string carrier)` | 로드포트의 상태를 한 번에 정한다. 처음 켰을 때 |
| `CMSSetCarrierLocationInfo(string loc, string carrier)` | 캐리어 자리에 무엇이 있는지 정한다. 처음 켰을 때 |
| `CMSSetCarrierInfo(string carrier, string loc, long idState, long mapState, long access, string map, long count, string[] lots, string[] substrates, string usage)` | 캐리어 하나의 정보를 되살린다 |
| `CMSDelCarrierInfo(string carrier)` | 캐리어 하나의 정보를 지운다 |
| `CMSDelAllCarrierInfo()` | 캐리어 정보를 모두 지운다 |
| `CMSGetAllCarrierInfo(ref long obj, ref long count)` | 캐리어 전체를 읽을 수 있게 연다 |
| `CMSSetPresenceSensor(string loc, long state)` | 캐리어 감지 센서가 켜짐(1)·꺼짐(0) |
| `CMSSetCarrierOnOff(string loc, long state)` | 캐리어가 놓임(1)·치워짐(0) |
| `CMSSetPIOSignalState(string loc, long signal, long state)` | 자동 반송 신호가 바뀜 |
| `CMSSetReadyToLoad(string loc)` | 캐리어를 놓을 수 있음 |
| `CMSSetReadyToUnload(string loc)` | 캐리어를 가져갈 수 있음 |
| `CMSSetCarrierMovement(string loc, string carrier)` | 캐리어를 이 자리로 옮겼음 |
| `CMSSetCarrierAccessing(string loc, long state, string carrier)` | 캐리어를 쓰기 시작함(1), 다 씀(2), 도중에 멈춤(3) |
| `CMSSetCarrierID(string loc, string carrier, long result)` | 캐리어 번호를 읽은 결과 |
| `CMSSetSlotMap(string loc, string map, string carrier, long result)` | 슬롯을 읽은 결과 |
| `CMSSetCarrierIDStatus(string carrier, long state)` | 번호 확인 상태를 직접 정한다 |
| `CMSSetSlotMapStatus(string carrier, long state)` | 슬롯 확인 상태를 직접 정한다 |
| `CMSSetSubstrateCount(string carrier, long count)` | 캐리어 안의 기판 수 |
| `CMSSetUsage(string carrier, string usage)` | 캐리어의 쓰임새 |
| `CMSSetCarrierOutStart(string loc, string carrier)` | 보관 칸에서 로드포트로 내보내기 시작함 |
| `CMSSetBufferCapacityChanged(string part, string type, long capacity, long free, long unprocessed)` | 보관 칸의 남은 수. 드라이버가 스스로 세므로 값은 쓰지 않는다 |
| `CMSSetMaterialArrived(string material)` | 자재가 도착했음 |
| `CMSReqBind(string loc, string carrier, string map)` | 로드포트에 올 캐리어를 정해 둔다 |
| `CMSReqCancelBind(string loc, string carrier)` | 위에서 정한 것을 없앤다 |
| `CMSReqProceedCarrier(string loc, string carrier, string map, long count, string[] lots, string[] substrates, string usage)` | 작업자가 캐리어를 확인했음 |
| `CMSReqCancelCarrier(string loc, string carrier)` | 작업자가 캐리어를 돌려보냄 |
| `CMSReqCarrierIn(string loc, string carrier)` | 작업자가 캐리어를 보관 칸에 넣으라고 함 |
| `CMSReqCarrierReCreate(string loc, string carrier)` | 같은 캐리어를 새로 온 것처럼 다시 처리한다 |
| `CMSReqChangeServiceStatus(string loc, long state)` | 작업자가 로드포트를 쓰거나 쓰지 않기로 함 |
| `CMSReqChangeAccess(long mode, string loc)` | 작업자가 반송 방식을 바꿈. 0 수동, 1 자동 |
| `CMSRspCancelCarrier(long msg, string loc, string carrier, long result, long errors, long[] codes, string[] texts)` | OnCMSReqCancelCarrier에 답한다 |
| `CMSRspCancelCarrierAtPort(long msg, string loc, long result, long errors, long[] codes, string[] texts)` | OnCMSReqCancelCarrierAtPort에 답한다 |
| `CMSRspCancelCarrierOut(long msg, string carrier, long result, long errors, long[] codes, string[] texts)` | OnCMSReqCancelCarrierOut에 답한다 |
| `CMSRspCarrierIn(long msg, string loc, string carrier, long result, long errors, long[] codes, string[] texts)` | OnCMSReqCarrierIn에 답한다 |
| `CMSRspCarrierOut(long msg, string loc, string carrier, long result, long errors, long[] codes, string[] texts)` | OnCMSReqCarrierOut에 답한다 |
| `CMSRspCarrierRelease(long msg, string loc, string carrier, long result, long errors, long[] codes, string[] texts)` | OnCMSReqCarrierRelease에 답한다 |
| `CMSRspChangeAccess(long msg, long mode, long result, long errors, string[] locs, long[] codes, string[] texts)` | OnCMSReqChangeAccess에 답한다 |
| `CMSRspChangeServiceStatus(long msg, string loc, long state, long result, long errors, long[] codes, string[] texts)` | OnCMSReqChangeServiceStatus에 답한다 |
| `CMSRspCarrierTagReadData(long msg, string loc, string carrier, string data, long result, long errors, long[] codes, string[] texts)` | OnCMSReqCarrierTagReadData에 답한다 |
| `CMSRspCarrierTagWriteData(long msg, string loc, string carrier, long result, long errors, long[] codes, string[] texts)` | OnCMSReqCarrierTagWriteData에 답한다 |
| `GetCarrierID(long obj, long index, ref string carrier)` | index번째 캐리어의 번호 |
| `GetCarrierLocID(long obj, long index, ref string loc)` | 있는 자리 |
| `GetCarrierIDStatus(long obj, long index, ref long state)` | 번호 확인 상태 |
| `GetCarrierSlotMapStatus(long obj, long index, ref long state)` | 슬롯 확인 상태 |
| `GetCarrierAccessingStatus(long obj, long index, ref long state)` | 사용 상태 |
| `GetCarrierContentsMapCount(long obj, long index, ref long count)` | 로트·기판 번호의 개수 |
| `GetCarrierContentsMap(long obj, long index, long count, ref string[] lots, ref string[] substrates)` | 로트·기판 번호 |
| `GetCarrierSlotMap(long obj, long index, ref string map)` | 슬롯 |
| `GetCarrierUsage(long obj, long index, ref string usage)` | 쓰임새 |
| `GetCarrierClose(long obj)` | 연 것을 닫는다 |
| `OnCMSTransferStateChanged(string loc, long state)` | 로드포트의 반송 상태가 바뀜 |
| `OnCMSAccessModeStateChanged(string loc, long state)` | 반송 방식이 바뀜 |
| `OnCMSReservationStateChanged(string loc, long state)` | 예약 상태가 바뀜 |
| `OnCMSAssociationStateChanged(string loc, long state)` | 로드포트와 캐리어의 짝이 바뀜 |
| `OnCMSCarrierIDStatusChanged(string loc, long state, string carrier)` | 번호 확인 상태가 바뀜 |
| `OnCMSSlotMapStatusChanged(string loc, long state, string carrier)` | 슬롯 확인 상태가 바뀜 |
| `OnCMSCarrierAccessStatusChanged(string loc, long state, string carrier)` | 사용 상태가 바뀜 |
| `OnCMSCarrierVerifySucceeded(long type, string loc, string carrier, string map, long count, string[] lots, string[] substrates, string usage)` | 서버가 확인함. type 0 번호, 1 슬롯 |
| `OnCMSCarrierVerifyFailed(long type, string loc, string carrier, long reason)` | 확인되지 않음 |
| `OnCMSCarrierIDVerifyDisplay(string loc, string carrier, long type, long result)` | 온라인 Remote가 아닐 때 작업자가 번호를 확인해야 함 |
| `OnCMSSlotMapVerifyDisplay(string loc, string carrier, long type, string map, string readMap, long result)` | 온라인 Remote가 아닐 때 작업자가 슬롯을 확인해야 함 |
| `OnCMSCarrierDeleted(string carrier)` | 캐리어 정보가 지워짐 |
| `OnCMSCarrierReCreated(string loc, string carrier)` | 캐리어를 다시 처리하게 됨 |
| `OnCMSCarrierInStart(string loc, string carrier)` | 보관 칸으로 옮기기 시작할 때 |
| `OnCMSSubstrateCountChanged(string carrier, long count)` | 기판 수가 바뀜 |
| `OnCMSUsageChanged(string carrier, string usage)` | 쓰임새가 바뀜 |
| `OnCMSCancelAllCarrierOut()` | 서버가 내보내기를 모두 취소함 |
| `OnCMSServiceReceived(long service, string loc, string carrier, string map, long count, string[] lots, string[] substrates, string usage)` | 서버의 예약(1)·예고(8) 요청을 받아들였음 |
| `OnCMSReqCancelCarrier(long msg, string loc, string carrier)` | 서버가 캐리어를 돌려보내라고 함 |
| `OnCMSReqCancelCarrierAtPort(long msg, string loc)` | 서버가 로드포트의 캐리어를 돌려보내라고 함 |
| `OnCMSReqCancelCarrierOut(long msg, string carrier)` | 서버가 내보내기를 취소함 |
| `OnCMSReqCarrierIn(long msg, string loc, string carrier)` | 서버가 보관 칸에 넣으라고 함 |
| `OnCMSReqCarrierOut(long msg, string loc, string carrier)` | 서버가 보관 칸에서 내보내라고 함 |
| `OnCMSReqCarrierRelease(long msg, string loc, string carrier)` | 서버가 고정을 풀라고 함 |
| `OnCMSReqChangeAccess(long msg, long mode, long count, string[] locs)` | 서버가 반송 방식을 바꾸라고 함 |
| `OnCMSReqChangeServiceStatus(long msg, string loc, long state)` | 서버가 로드포트를 쓰거나 쓰지 말라고 함 |
| `OnCMSReqCarrierTagReadData(long msg, string loc, string carrier, string segment, long length)` | 서버가 캐리어 꼬리표를 읽으라고 함 |
| `OnCMSReqCarrierTagWriteData(long msg, string loc, string carrier, string segment, long length, string data)` | 서버가 캐리어 꼬리표에 쓰라고 함 |
| `OnCMSRspBind(string loc, string carrier, long result)` | CMSReqBind의 결과 |
| `OnCMSRspCancelBind(string loc, string carrier, long result)` | CMSReqCancelBind의 결과 |
| `OnCMSRspProceedCarrier(string loc, string carrier, long count, string[] lots, string[] substrates, string usage, long result)` | CMSReqProceedCarrier의 결과 |
| `OnCMSRspCancelCarrier(string loc, string carrier, long result)` | CMSReqCancelCarrier의 결과 |
| `OnCMSRspCarrierIn(string loc, string carrier, long result)` | CMSReqCarrierIn의 결과 |
| `OnCMSRspCarrierReCreate(string loc, string carrier, long result)` | CMSReqCarrierReCreate의 결과 |
| `OnCMSRspChangeServiceStatus(string loc, long state, long result)` | CMSReqChangeServiceStatus의 결과 |
| `OnCMSRspChangeAccess(long mode, string loc, long result)` | CMSReqChangeAccess의 결과 |

### 프로세스 잡(E40)

| 이름과 인자 | 하는 일 |
|---|---|
| `PJReqCreate(string job, long format, long autoStart, long order, long count, string[] materials, string[] slots, long method, string recipe, long paramCount, string[] names, string[] values)` | 장비에서 잡을 만든다 |
| `PJReqCommand(long command, string job)` | 장비에서 잡에 명령한다 |
| `PJReqGetJob(string job)` | 잡 하나를 달라고 한다. OnPJRspGetJob으로 온다 |
| `PJReqGetAllJobID()` | 잡 번호 전체를 달라고 한다. OnPJRspGetAllJobID로 온다 |
| `PJSettingUpStart(string job)` | 준비를 시작했음 |
| `PJSettingUpCompt(string job)` | 준비가 끝났음 |
| `PJSetState(string job, long state)` | 잡의 상태를 알린다 |
| `PJSetJobInfo(string job, long format, long autoStart, long order, long count, string[] materials, string[] slots, long method, string recipe, long paramCount, string[] names, string[] values)` | 잡 하나를 되살린다 |
| `PJDelJobInfo(string job)` | 잡 하나를 지운다 |
| `PJDelAllJobInfo()` | 잡을 모두 지운다 |
| `PJGetAllJobInfo(ref long obj, ref long count)` | 잡 전체를 읽을 수 있게 연다 |
| `PJRspVerify(long msg, long count, string[] jobs, long result, long errors, long[] codes, string[] texts)` | OnPJReqVerify에 답한다. 0이면 받아들임 |
| `PJRspCommand(long msg, long command, string job, long result, long errors, long[] codes, string[] texts)` | OnPJReqCommand에 답한다. 1이면 받아들임 |
| `PJRspSetRcpVariable(long msg, string job, long result, long errors, long[] codes, string[] texts)` | OnPJReqSetRecipeVariable에 답한다. 1이면 받아들임 |
| `PJRspSetStartMethod(long msg, long count, string[] jobs, long result, long errors, long[] codes, string[] texts)` | OnPJReqSetStartMethod에 답한다. 1이면 받아들임 |
| `PJRspSetMtrlOrder(long msg, long result)` | OnPJReqSetMtrlOrder에 답한다. 1이면 받아들임 |
| `GetPRJobID(long obj, long index, ref string job)` | index번째 잡의 번호 |
| `GetPRJobState(long obj, long index, ref long state)` | 상태 |
| `GetPRJobAutoStart(long obj, long index, ref long autoStart)` | 자동 시작인지 |
| `GetPRJobMtrlOrder(long obj, long index, ref long order)` | 처리 순서 |
| `GetPRJobMtrlFormat(long obj, long index, ref long format)` | 자재 형식 |
| `GetPRJobCarrierCount(long obj, long index, ref long count)` | 자재 수 |
| `GetPRJobCarrier(long obj, long index, long count, ref string[] carriers, ref string[] slots)` | 자재와 슬롯 |
| `GetPRJobRcpID(long obj, long index, ref string recipe)` | 레시피 |
| `GetPRJobRcpParamCount(long obj, long index, ref long count)` | 레시피 변수의 수 |
| `GetPRJobRcpParam(long obj, long index, long count, ref string[] names, ref string[] values)` | 레시피 변수 |
| `GetPRJobClose(long obj)` | 연 것을 닫는다 |
| `OnPJReqVerify(long msg, long count, string[] jobs, long[] formats, long[] autos, long[] orders, long[] materialCounts, string[] materials, string[] slots, long[] methods, string[] recipes, long[] paramCounts, string[] names, string[] values)` | 서버가 잡을 만들려고 함 |
| `OnPJCreated(string job, long format, long autoStart, long order, long count, string[] materials, string[] slots, long method, string recipe, long paramCount, string[] names, string[] values)` | 잡이 만들어짐 |
| `OnPJStateChanged(string job, long state)` | 잡의 상태가 바뀜 |
| `OnPJSettingUpStart(string job)` | 준비를 시작할 차례가 됨 |
| `OnPJManualStartDisplay(string job)` | 온라인 Remote가 아닐 때 작업자가 시작해야 함 |
| `OnPJDeleted(string job)` | 잡이 지워짐 |
| `OnPJReqCommand(long msg, string job, long command)` | 서버의 명령, 또는 시작할 차례가 됨 |
| `OnPJReqSetRecipeVariable(long msg, string job, long paramCount, string[] names, string[] values)` | 서버가 레시피 변수를 바꾸려고 함 |
| `OnPJReqSetStartMethod(long msg, long count, string[] jobs, long autoStart)` | 서버가 자동 시작인지를 바꾸려고 함 |
| `OnPJReqSetMtrlOrder(long msg, long order)` | 서버가 처리 순서를 바꾸려고 함 |
| `OnPJRspCreate(string job, long result)` | PJReqCreate의 결과 |
| `OnPJRspCommand(string job, long command, long result)` | PJReqCommand의 결과 |
| `OnPJRspGetJob(string job, long format, long autoStart, long order, long count, string[] materials, string[] slots, long method, string recipe, long paramCount, string[] names, string[] values)` | PJReqGetJob의 답 |
| `OnPJRspGetAllJobID(long count, string[] jobs)` | PJReqGetAllJobID의 답 |

### 컨트롤 잡(E94)

| 이름과 인자 | 하는 일 |
|---|---|
| `CJReqCreate(string job, long autoStart, long count, string[] processJobs)` | 장비에서 잡을 만든다 |
| `CJReqCommand(string job, long command, string name, string value)` | 장비에서 잡에 명령한다 |
| `CJReqSelect(string job)` | 이 잡을 진행하기로 고른다 |
| `CJReqHOQJob(string job)` | 맨 앞으로 옮긴다 |
| `CJGetHOQJob()` | 맨 앞의 잡을 달라고 한다. OnCJGetHOQJob으로 온다 |
| `CJReqGetJob(string job)` | 잡 하나를 달라고 한다. OnCJRspGetJob으로 온다 |
| `CJReqGetAllJobID()` | 잡 번호 전체를 달라고 한다. OnCJRspGetAllJobID로 온다 |
| `CJSetJobInfo(string job, long state, long autoStart, long count, string[] processJobs)` | 잡 하나를 되살린다 |
| `CJDelJobInfo(string job)` | 잡 하나를 지운다 |
| `CJDelAllJobInfo()` | 잡을 모두 지운다 |
| `CJGetAllJobInfo(ref long obj, ref long count)` | 잡 전체를 읽을 수 있게 연다 |
| `CJRspVerify(long msg, string job, long result, long errors, long[] codes, string[] texts)` | OnCJReqVerify에 답한다. 0이면 받아들임 |
| `CJRspCommand(long msg, string job, long result, long errors, long[] codes, string[] texts)` | OnCJReqCommand에 답한다. 1이면 받아들임 |
| `GetCtrlJobID(long obj, long index, ref string job)` | index번째 잡의 번호 |
| `GetCtrlJobState(long obj, long index, ref long state)` | 상태 |
| `GetCtrlJobStartMethod(long obj, long index, ref long autoStart)` | 자동 시작인지 |
| `GetCtrlJobPRJobCount(long obj, long index, ref long count)` | 프로세스 잡의 수 |
| `GetCtrlJobPRJobIDs(long obj, long index, long count, ref string[] jobs)` | 프로세스 잡의 번호 |
| `GetCtrlJobClose(long obj)` | 연 것을 닫는다 |
| `OnCJCreated(string job, long autoStart, long count, string[] processJobs)` | 잡이 만들어짐 |
| `OnCJStateChanged(string job, long state)` | 잡의 상태가 바뀜 |
| `OnCJManualStartDisplay(string job)` | 온라인 Remote가 아닐 때 작업자가 시작해야 함 |
| `OnCJDeleted(string job)` | 잡이 지워짐 |
| `OnCJHOQJobChanged(string job)` | 맨 앞의 잡이 바뀜 |
| `OnCJReqVerify(long msg, string job, long carriers, string[] carrierIds, long count, string[] processJobs, long order, long autoStart)` | 서버가 잡을 만들려고 함. 설정에서 물어보기를 켰을 때만 |
| `OnCJReqCommand(long msg, string job, long command)` | 서버의 명령. 설정에서 물어보기를 켰을 때만 |
| `OnCJRspCreate(string job, long result)` | CJReqCreate의 결과 |
| `OnCJRspCommand(string job, long command, long result)` | CJReqCommand의 결과 |
| `OnCJRspSelect(string job, long result)` | CJReqSelect의 결과 |
| `OnCJRspHOQJob(string job, long result)` | CJReqHOQJob의 결과 |
| `OnCJGetHOQJob(string job)` | CJGetHOQJob의 답 |
| `OnCJRspGetJob(string job, long autoStart, long count, string[] processJobs, long result)` | CJReqGetJob의 답 |
| `OnCJRspGetAllJobID(long count, string[] jobs)` | CJReqGetAllJobID의 답 |

### 기판(E90)

| 이름과 인자 | 하는 일 |
|---|---|
| `STSSetSubstLocationInfo(string loc, string substrate)` | 기판 자리에 무엇이 있는지 정한다. 처음 켰을 때 |
| `STSSetBatchLocationInfo(string loc, string substrate)` | 위와 같다. 여러 장을 한꺼번에 처리하는 자리 |
| `STSSetSubstrateInfo(string loc, string substrate, long transport, long processing, long reading)` | 기판 하나의 정보를 되살린다 |
| `STSDelSubstrateInfo(string substrate)` | 기판 하나의 정보를 지운다 |
| `STSDelAllSubstrateInfo()` | 기판 정보를 모두 지운다 |
| `STSGetAllSubstrateInfo(ref long obj, ref long count)` | 기판 전체를 읽을 수 있게 연다 |
| `STSSetTransport(string loc, string substrate, long state)` | 기판을 이 자리로 옮겼음 |
| `STSSetBatchTransport(long count, string[] locs, string[] substrates, long state)` | 위와 같다. 여러 장 |
| `STSSetProcessing(string loc, string substrate, long state)` | 기판의 처리 상태 |
| `STSSetBatchProcessing(long count, string[] locs, string[] substrates, long state)` | 위와 같다. 여러 장 |
| `STSSetSubstrateID(string loc, string substrate, string read, long result)` | 기판 번호를 읽은 결과 |
| `STSSetMaterialArrived(string material)` | 자재가 도착했음 |
| `STSReqCreateSubstrate(string loc, string substrate)` | 장비에서 기판을 등록한다 |
| `STSReqProceedSubstrate(string loc, string substrate, string read)` | 작업자가 기판을 확인했음 |
| `STSReqCancelSubstrate(string loc, string substrate)` | 작업자가 기판을 확인하지 않음 |
| `STSReqDeleteSubstrate(string loc, string substrate)` | 장비에서 기판 등록을 지운다 |
| `STSRspCreateSubstrate(long msg, string loc, string substrate, long result, long errors, long[] codes, string[] texts)` | OnSTSReqCreateSubstrate에 답한다 |
| `STSRspCancelSubstrate(long msg, string loc, string substrate, long result, long errors, long[] codes, string[] texts)` | OnSTSReqCancelSubstrate에 답한다 |
| `STSRspUpdateSubstrate(long msg, string loc, string substrate, long result, long errors, long[] codes, string[] texts)` | OnSTSReqUpdateSubstrate에 답한다 |
| `STSRspDeleteSubstrate(long msg, string loc, string substrate, long result)` | OnSTSReqDeleteSubstrate에 답한다 |
| `GetSubstrateID(long obj, long index, ref string substrate)` | index번째 기판의 번호 |
| `GetSubstrateState(long obj, long index, ref long transport, ref long processing, ref long reading)` | 위치, 처리, 번호 확인 상태 |
| `GetSubstrateLocID(long obj, long index, ref string loc)` | 있는 자리 |
| `GetSubstrateClose(long obj)` | 연 것을 닫는다 |
| `OnSTSSubstLocStateChanged(string loc, long state)` | 기판 자리가 비거나(0) 참(1) |
| `OnSTSBatchLocStateChanged(string loc, long state)` | 위와 같다. 여러 장을 한꺼번에 처리하는 자리 |
| `OnSTSTransportChanged(string loc, string substrate, long state)` | 기판의 위치 상태가 바뀜 |
| `OnSTSProcessingChanged(string loc, string substrate, long state)` | 기판의 처리 상태가 바뀜 |
| `OnSTSReadingChanged(string loc, string substrate, long state)` | 기판 번호의 확인 상태가 바뀜 |
| `OnSTSSubstrateCreated(string loc, string substrate, long type, long transport, long processing)` | 기판이 등록됨 |
| `OnSTSSubstrateDeleted(string substrate)` | 기판 등록이 지워짐 |
| `OnSTSConfirmSucceeded(string loc, string substrate, string read)` | 기판 번호가 확인됨 |
| `OnSTSConfirmFailed(string loc, string substrate)` | 기판 번호가 확인되지 않음 |
| `OnSTSConfirmDisplay(string loc, string substrate, string read)` | 온라인 Remote가 아닐 때 작업자가 기판 번호를 확인해야 함 |
| `OnSTSReqCreateSubstrate(long msg, string loc, string substrate)` | 서버가 기판을 등록하려고 함 |
| `OnSTSReqCancelSubstrate(long msg, string loc, string substrate)` | 서버가 기판을 확인하지 않음 |
| `OnSTSReqUpdateSubstrate(long msg, string loc, string substrate, long type, long transport, long processing)` | 서버가 기판 정보를 바꾸려고 함 |
| `OnSTSReqDeleteSubstrate(long msg, string loc, string substrate)` | 서버가 기판 등록을 지우려고 함 |
| `OnSTSRspCreateSubstrate(string loc, string substrate, long result)` | STSReqCreateSubstrate의 결과 |
| `OnSTSRspCancelSubstrate(string loc, string substrate, long result)` | STSReqCancelSubstrate의 결과 |
| `OnSTSRspDeleteSubstrate(string loc, string substrate, long result)` | STSReqDeleteSubstrate의 결과 |

<!-- 함수 목록 끝 -->

## 3. 번호의 뜻

### 드라이버, 통신, 제어 상태

| 이벤트 | 번호 |
|---|---|
| `OnXGemStateEvent` | 0 처음, 1 설정을 읽음, 2 준비 중, 3 준비됨, 4 켜짐 |
| `OnGEMCommStateChanged` | 1 꺼짐, 2 서버의 S1F13을 기다림, 3 연결되지 않음, 4 S1F13의 답을 기다림, 5 통신 중 |
| `OnGEMControlStateChanged` | 1 장비 오프라인, 2 온라인으로 가는 중, 3 서버 오프라인, 4 온라인 Local, 5 온라인 Remote |

### 서버에 주는 답

| 함수 | 번호 |
|---|---|
| `GEMRspRemoteCommand` | 0 받아들임, 1 없는 명령, 2 지금 못 함, 3 값이 틀림, 4 받아들이고 끝나면 이벤트로 알림 |
| `GEMRspOnline`, `GEMRspOffline`, `GEMRspDateTime` | 0 받아들임, 1 거절 |
| `GEMRspChangeECV` | 0 받아들임, 1 없는 번호, 2 지금 못 함, 3 범위를 벗어남 |
| `GEMRspPPLoadInquire` | 0 보내도 됨, 1 이미 있음, 2 자리 없음, 3 이름이 틀림, 4 지금 바쁨, 5 받지 않음 |
| `GEMRspPPSend`, `GEMRspPPDelete` | 0 받아들임, 1 허락하지 않음, 2 길이가 틀림, 3 자리 없음, 4 없는 레시피, 5 지원하지 않는 방식 |
| `CMSRsp…`의 `result` | 0 받아들임, 그 밖은 거절 |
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
| 컨트롤 잡 상태 | 0 대기, 1 골라짐, 2 시작 기다림, 3 진행 중, 4 멈춤, 5 끝, 6 취소됨, 7 고르기 취소됨, 8 정지됨, 9 중단됨, 10 지워짐, 11 맨 앞으로 옮김, 12 만들어짐, 13 다시 시작 |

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
| -10034 | 켜지 못함. `GemDriver.dll`이 없거나 비트 수가 다름, 같은 설정을 쓰는 프로그램이 이미 켜져 있음 |
| -10999 | 지원하지 않음. GEM300을 켜지 않고 GEM300 함수를 불렀을 때도 |
| -30010, -30011 | 온라인이 아님, 지금은 제어 상태를 바꿀 수 없음 |
| -30023 | 레시피 파일이 없음 |
| -30251, -30252, -30253, -30263 | 설정에 없는 변수, 알람, 이벤트, 설정값 번호 |
| -30264, -30274 | 값의 형식이 다름, 범위를 벗어남 |
| -30267, -30270 | 없는 로드포트, 잘못된 레시피 이름 |
| -30271 | 지금 상태에서는 할 수 없음. `GEMSetEstablish`에서는 포트를 열 수 없음 |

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
| 레시피를 파일로 주고받기(이름이 Ex로 끝나는 함수) | `xgem.recipeFiles`. 폴더는 `xgem.recipeFolder`(기본 `XWork\Recipe`) |
| 항목형 레시피의 값에 이름 붙이기(이름이 2로 끝나는 함수) | `xgem.namedParameters` |
| 프로그램이 직접 처리할 메시지 | `xgem.messages`. 예: `["S2F21"]`. 답이 없는 메시지는 `xgem.oneWay` |
| 컨트롤 잡을 저절로 고를지, 만들 때 물어볼지 | `xgem.autoSelect`, `xgem.verifyControlJobs` |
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

### 장비

| 항목 | 기본값 | 뜻 |
|---|---|---|
| `model`, `softwareRevision` | `MODEL`, `1.0` | S1F2, S1F14에 실리는 장비 이름과 버전 |
| `idFormat` | `U4` | 보고에 싣는 번호의 형식 |
| `initialControl`, `onlineMode` | `online`, `remote` | 켜졌을 때 `online`·`offline`, 온라인이면 `remote`·`local` |
| `onlineCheck` | true | 온라인으로 갈 때 S1F1로 서버를 확인할지. false면 통신이 열리면 바로 온라인 |
| `clockFormat` | `yyyyMMddHHmmssff` | 시각의 모양 |
| `setSystemClock` | false | 서버가 준 시각으로 Windows 시계도 바꿀지. false면 드라이버 안의 시각만 맞춤 |
| `hostReplySeconds` | 20 | 장비 프로그램의 답을 기다리는 시간(초). 지나면 거절 |
| `logDir`, `logDays`, `logMaxLines` | `log`, 60, 300 | 로그 폴더, 남겨 둘 날수, 메시지 하나를 몇 줄까지 적을지 |
| `dataDir` | `data` | 서버가 정한 보고 설정과 쌓아 둔 보고를 두는 폴더 |

### 번호

| 항목 | 적는 것 |
|---|---|
| `variables` | `id`, `name`, `type`, `unit`, `value`(처음 값). 서버가 한계값 감시(S2F45)를 걸 수 있게 하려면 `limitMin`, `limitMax`, `limitEvent`(넘었을 때 보낼 이벤트) |
| `constants` | `id`, `name`, `type`, `unit`, `min`, `max`, `value` |
| `events` | `id`, `name` |
| `alarms` | `id`, `text`, `category`, `enabled`(서버가 켜지 않아도 보고할지), `setEvent`·`clearEvent`(켜지고 꺼질 때 함께 보낼 이벤트) |
| `commands` | `name`, `parameters`(인자 이름). 여기에 없는 명령과 인자는 거절 |

`type`은 A, W, B, BL, U1, U2, U4, U8, I1, I2, I4, I8, F4, F8, L 가운데 하나입니다. 한글은 W에 넣습니다.

`builtin`을 적으면 드라이버가 스스로 채우거나 보냅니다. 기본 설정 파일에 모두 들어 있으니 번호만 바꾸면 됩니다.

- 변수: `clock`, `controlState`, `previousControlState`, `model`, `softwareRevision`, `eventsEnabled`, `alarmsEnabled`, `alarmsSet`, `alarmId`, `spoolCount`, `spoolTotal`, `spoolStart`, `spoolFull`, `recipeName`, `recipeChange`, `changedConstant`, `limitVariable`, `eventLimit`, `transitionType`
- 이벤트: `offline`, `local`, `remote`, `recipeChanged`, `constantChanged`

### 끊긴 동안의 보고

| 항목 | 기본값 | 뜻 |
|---|---|---|
| `spoolEnabled` | false | 끊긴 동안의 보고를 쌓았다가 서버가 S6F23으로 달라고 하면 보냄. **서버가 S6F23을 보낼 때만 켬** |
| `spoolMax`, `spoolOverwrite` | 10000, false | 쌓을 수 있는 수, 가득 차면 오래된 것부터 버릴지 |
| `spoolMaxTransmit` | 0 | 한 번에 보낼 수. 0이면 모두 |

### GEM300

`gem300` 안에 적습니다.

| 항목 | 기본값 | 뜻 |
|---|---|---|
| `enabled` | false | GEM300을 쓸지 |
| `loadPorts` | | 로드포트. `id`, `location`(이름), `inService`, `auto` |
| `locations` | | 장비 안에서 기판이 머무는 자리 |
| `buffers` | | 장비 안의 캐리어 보관 칸. `id`, `type`, `capacity` |
| `slots` | 25 | 캐리어의 칸 수 |
| `eptModules` | `["EQ"]` | 가동 상태(E116)를 따로 보고할 단위 |
| `varBase`, `eventBase` | 30000 | GEM300 변수와 이벤트 번호의 시작. 우리가 임의로 정한 것 |
| `variableIds`, `eventIds` | | 고객사 사양서의 번호로 바꾸기. 예: `{ "CarrierID": 5006 }`. 이름은 `GemDriver.exe --list 설정파일`로 봄 |
| `maxProcessJobs`, `maxControlJobs`, `activeControlJobs` | 50, 20, 1 | 받을 수 있는 잡의 수, 동시에 진행할 컨트롤 잡의 수 |
| `listOrder` | 3 | `ProcessOrderMgmt`에서 "적힌 순서대로"를 뜻하는 번호. 나머지 번호는 먼저 온 자재부터 |
| `needControlJob` | true | false면 컨트롤 잡 없이 프로세스 잡만으로 진행 |
| `acceptInLocal` | false | 온라인 Local에서도 서버의 작업 요청을 받을지 |
| `confirmJobs`, `checkRecipe` | true | 잡을 받기 전에 프로그램에 물어볼지, 레시피가 없으면 거절할지. XGEM 이름의 함수를 쓰면 항상 묻고, 레시피는 프로그램이 판단함 |
| `programSelects`, `programStarts`, `startBeforeSlotMap` | false | 컨트롤 잡을 프로그램이 고를지, 처리 시작을 프로그램이 알릴지, 슬롯을 읽기 전에 잡을 시작할지. XGEM 이름의 함수를 쓰면 저절로 정해짐 |

### 레시피와 그 밖

XGEM 이름의 함수를 쓰면 레시피와 메시지는 이벤트로 프로그램에 옵니다. 아래는 5번의 함수를 쓸 때의 항목입니다.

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

한글은 변수 형식을 `W`로 하고 `{"t":"W","v":"온도 이상"}`처럼 넣습니다(UTF-8). 다른 문자 코드는 `"code":1`(UCS-2), `"code":10`(EUC-KR)을 붙입니다. 포트로 접속했다면 끊기 전에 받은 글을 끝까지 읽으세요. 읽지 않고 닫으면 Windows가 방금 보낸 것까지 버립니다.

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
| `processJobCreate` `controlJobCreate` `substrateUpdate` `recipeVerify` `carrierTagRead` `carrierTagWrite` (`token`) | 서버가 잡을 만들거나, 기판 정보를 고치거나, 레시피 검사나 캐리어 꼬리표 읽기·쓰기를 시킴 |

GEM300에서 캐리어 하나를 처리하는 순서입니다.

| 순서 | 보내는 명령 | 오는 알림 |
|---|---|---|
| 캐리어 도착 | `carrierPlaced{port:1}` → `carrierId{port:1, carrier:"CAR1"}` | `carrier` / `idOk` |
| 슬롯 읽기 | `slotMap{port:1, map:"33133"}` | `carrier` / `slotMapOk` |
| 서버가 잡을 만듦 | `reply` (0 받아들임. 거절이면 `text`에 까닭) | `processJobCreate`, `controlJobCreate` |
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
| 장비가 보내는 것 | S1F1, F13 · S5F1 · S6F1, F11 · S7F1, F3, F5, F23, F25, F27 · S9 · S10F1 · S14F1, F3 |

S14F19로 되는 일은 기판 번호 확인(`ProceedWithSubstrate`), 기판 취소(`CancelSubstrate`), 기판 정보 고치기(`UpdateSubstrateObject`)입니다.

목록에 없는 메시지는 `xgem.messages`(5번의 함수는 `passthrough`)에 적으면 프로그램이 직접 처리할 수 있습니다.

**없는 것:** 여러 서버에 동시에 접속하기, 기판 여러 장을 한꺼번에 처리하는 배치 장비용 항목, 잡 상태를 따로 알리는 S16F7·F9(이벤트 S6F11로 대신 알림), 자동 반송 장치와 주고받는 신호(E84) 제어
