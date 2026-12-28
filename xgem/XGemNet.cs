// XGEM을 쓰던 C#, VB 프로그램을 위한 연결 코드. 클래스를 쓰는 순서와 함수, 이벤트의 이름, 인자 순서가 XGEM과 같다. 통신은 실행 파일 옆의 GemDriver.dll이 한다.
// 바꿀 곳은 두 군데다.
//   1. XGEM 참조를 지우고 XGemNet.dll을 참조한다(또는 이 파일을 프로젝트에 넣는다). GemDriver.dll은 실행 파일 옆에 둔다. 비트 수(32/64)는 프로그램과 같아야 한다.
//   2. using GEM_XGem300Pro; 줄을 아래 두 줄로 바꾼다. 나머지 코드는 그대로 둔다.
//        using GEM_XGem;
//        using XGem300ProNet = GEM_XGem.XGemNet;
//      VB는 Imports GEM_XGem 과 Imports XGem300ProNet = GEM_XGem.XGemNet
// 이벤트는 Initialize를 부른 스레드가 화면 스레드(WinForms, WPF)면 그 스레드로 오고, 아니면 드라이버의 스레드 하나에서 차례로 온다.
// '만들어진 부분'은 generate.py가 api.txt로 만든다. 직접 고치지 않는다. .NET Framework 3.5 이상.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;

namespace GEM_XGem
{
    // <만들어진 부분: 이벤트 형식>
    /// <summary>드라이버 상태가 바뀜</summary>
    public delegate void OnXGemStateEvent(long state);
    /// <summary>통신 상태가 바뀜</summary>
    public delegate void OnGEMCommStateChanged(long state);
    /// <summary>함수가 0을 돌려준 뒤에 생긴 오류</summary>
    public delegate void OnGEMErrorEvent(string function, long code);
    /// <summary>제어 상태가 바뀜</summary>
    public delegate void OnGEMControlStateChanged(long state);
    /// <summary>서버가 오프라인을 요청함. 설정에서 물어보기를 켰을 때만</summary>
    public delegate void OnGEMReqOffline(long msg, long from, long to);
    /// <summary>서버가 온라인을 요청함. 설정에서 물어보기를 켰을 때만</summary>
    public delegate void OnGEMReqOnline(long msg, long from, long to);
    /// <summary>통신이 끊긴 동안 쌓아 둔 보고의 상태가 바뀜</summary>
    public delegate void OnGEMSpoolStateChanged(long state, long load, long unload, string fullTime, long maxTransmit, long count, long total, long failed);
    /// <summary>이 이벤트는 오지 않는다</summary>
    public delegate void OnGEMNotifyPerformanceWarning(long level);
    /// <summary>서버가 설정값을 바꾸려 함</summary>
    public delegate void OnGEMReqChangeECV(long msg, long count, long[] ids, string[] values);
    /// <summary>설정값이 바뀜</summary>
    public delegate void OnGEMECVChanged(long count, long[] ids, string[] values);
    /// <summary>설정값 전체</summary>
    public delegate void OnGEMRspAllECInfo(long count, long[] ids, string[] names, string[] values, string[] defaults, string[] mins, string[] maxs, string[] units);
    /// <summary>서버의 원격 명령</summary>
    public delegate void OnGEMReqRemoteCommand(long msg, string command, long count, string[] names, string[] values);
    /// <summary>서버가 보낸 화면 메시지</summary>
    public delegate void OnGEMTerminalMessage(long terminal, string text);
    /// <summary>서버가 보낸 여러 줄의 화면 메시지</summary>
    public delegate void OnGEMTerminalMultiMessage(long terminal, long count, string[] texts);
    /// <summary>서버가 장비 시각을 물어봄</summary>
    public delegate void OnGEMReqGetDateTime(long msg);
    /// <summary>서버가 알려 준 시각</summary>
    public delegate void OnGEMRspGetDateTime(string time);
    /// <summary>서버가 시각을 맞추라고 함</summary>
    public delegate void OnGEMReqDateTime(long msg, string time);
    /// <summary>연결 확인용 메시지의 답</summary>
    public delegate void OnGEMRspLoopback(long count, long[] values);
    /// <summary>서버가 레시피를 내려도 되는지 물어봄</summary>
    public delegate void OnGEMReqPPLoadInquire(long msg, string recipe, long length);
    /// <summary>GEMReqPPLoadInquire의 답</summary>
    public delegate void OnGEMRspPPLoadInquire(string recipe, long result);
    /// <summary>서버가 레시피를 보냄</summary>
    public delegate void OnGEMReqPPSend(long msg, string recipe, long length, byte[] body);
    /// <summary>GEMReqPPSend의 답</summary>
    public delegate void OnGEMRspPPSend(string recipe, long result);
    /// <summary>서버가 레시피를 달라고 함</summary>
    public delegate void OnGEMReqPP(long msg, string recipe);
    /// <summary>GEMReqPP의 답</summary>
    public delegate void OnGEMRspPP(string recipe, long length, byte[] body);
    /// <summary>서버가 레시피를 지우라고 함</summary>
    public delegate void OnGEMReqPPDelete(long msg, long count, string[] recipes);
    /// <summary>서버가 레시피 목록을 달라고 함</summary>
    public delegate void OnGEMReqPPList(long msg);
    /// <summary>서버가 항목형 레시피를 보냄</summary>
    public delegate void OnGEMReqPPFmtSend(long msg, string recipe, string model, string revision, long count, string[] codes, long[] paramCounts, string[] parameters);
    /// <summary>위와 같다. 항목마다 이름과 값이 있는 레시피</summary>
    public delegate void OnGEMReqPPFmtSend2(long msg, string recipe, string model, string revision, long count, string[] codes, long[] paramCounts, string[] names, string[] values);
    /// <summary>GEMReqPPFmtSend의 답</summary>
    public delegate void OnGEMRspPPFmtSend(string recipe, long result);
    /// <summary>서버가 항목형 레시피를 달라고 함</summary>
    public delegate void OnGEMReqPPFmt(long msg, string recipe);
    /// <summary>GEMReqPPFmt의 답</summary>
    public delegate void OnGEMRspPPFmt(string recipe, string model, string revision, long count, string[] codes, long[] paramCounts, string[] parameters);
    /// <summary>위와 같다. 항목마다 이름과 값이 있는 레시피</summary>
    public delegate void OnGEMRspPPFmt2(string recipe, string model, string revision, long count, string[] codes, long[] paramCounts, string[] names, string[] values);
    /// <summary>GEMReqPPFmtVerification의 답</summary>
    public delegate void OnGEMRspPPFmtVerification(string recipe, long result);
    /// <summary>서버가 레시피를 보냄. 내용은 파일로 온다</summary>
    public delegate void OnGEMReqPPSendEx(long msg, string recipe, string path);
    /// <summary>GEMReqPPSendEx의 답</summary>
    public delegate void OnGEMRspPPSendEx(string recipe, string path, long result);
    /// <summary>서버가 레시피를 달라고 함. 내용은 파일로 준다</summary>
    public delegate void OnGEMReqPPEx(long msg, string recipe, string path);
    /// <summary>GEMReqPPEx의 답. 내용은 파일로 온다</summary>
    public delegate void OnGEMRspPPEx(string recipe, string path);
    /// <summary>직접 처리하기로 한 메시지가 옴</summary>
    public delegate void OnSECSMessageReceived(long obj, long stream, long function, long sys);
    /// <summary>이 이벤트는 오지 않는다</summary>
    public delegate void OnGEMSecondaryMsgReceived(long stream, long function, long sys, string first, string second, string third);
    /// <summary>로드포트의 반송 상태가 바뀜</summary>
    public delegate void OnCMSTransferStateChanged(string loc, long state);
    /// <summary>반송 방식이 바뀜</summary>
    public delegate void OnCMSAccessModeStateChanged(string loc, long state);
    /// <summary>예약 상태가 바뀜</summary>
    public delegate void OnCMSReservationStateChanged(string loc, long state);
    /// <summary>로드포트와 캐리어의 짝이 바뀜</summary>
    public delegate void OnCMSAssociationStateChanged(string loc, long state);
    /// <summary>번호 확인 상태가 바뀜</summary>
    public delegate void OnCMSCarrierIDStatusChanged(string loc, long state, string carrier);
    /// <summary>슬롯 확인 상태가 바뀜</summary>
    public delegate void OnCMSSlotMapStatusChanged(string loc, long state, string carrier);
    /// <summary>사용 상태가 바뀜</summary>
    public delegate void OnCMSCarrierAccessStatusChanged(string loc, long state, string carrier);
    /// <summary>서버가 확인함. type 0 번호, 1 슬롯</summary>
    public delegate void OnCMSCarrierVerifySucceeded(long type, string loc, string carrier, string map, long count, string[] lots, string[] substrates, string usage);
    /// <summary>확인되지 않음</summary>
    public delegate void OnCMSCarrierVerifyFailed(long type, string loc, string carrier, long reason);
    /// <summary>온라인 Remote가 아닐 때 작업자가 번호를 확인해야 함</summary>
    public delegate void OnCMSCarrierIDVerifyDisplay(string loc, string carrier, long type, long result);
    /// <summary>온라인 Remote가 아닐 때 작업자가 슬롯을 확인해야 함</summary>
    public delegate void OnCMSSlotMapVerifyDisplay(string loc, string carrier, long type, string map, string readMap, long result);
    /// <summary>캐리어 정보가 지워짐</summary>
    public delegate void OnCMSCarrierDeleted(string carrier);
    /// <summary>캐리어를 다시 처리하게 됨</summary>
    public delegate void OnCMSCarrierReCreated(string loc, string carrier);
    /// <summary>보관 칸으로 옮기기 시작할 때</summary>
    public delegate void OnCMSCarrierInStart(string loc, string carrier);
    /// <summary>기판 수가 바뀜</summary>
    public delegate void OnCMSSubstrateCountChanged(string carrier, long count);
    /// <summary>쓰임새가 바뀜</summary>
    public delegate void OnCMSUsageChanged(string carrier, string usage);
    /// <summary>서버가 내보내기를 모두 취소함</summary>
    public delegate void OnCMSCancelAllCarrierOut();
    /// <summary>서버의 예약(1)·예고(8) 요청을 받아들였음</summary>
    public delegate void OnCMSServiceReceived(long service, string loc, string carrier, string map, long count, string[] lots, string[] substrates, string usage);
    /// <summary>서버가 캐리어를 돌려보내라고 함</summary>
    public delegate void OnCMSReqCancelCarrier(long msg, string loc, string carrier);
    /// <summary>서버가 로드포트의 캐리어를 돌려보내라고 함</summary>
    public delegate void OnCMSReqCancelCarrierAtPort(long msg, string loc);
    /// <summary>서버가 내보내기를 취소함</summary>
    public delegate void OnCMSReqCancelCarrierOut(long msg, string carrier);
    /// <summary>서버가 보관 칸에 넣으라고 함</summary>
    public delegate void OnCMSReqCarrierIn(long msg, string loc, string carrier);
    /// <summary>서버가 보관 칸에서 내보내라고 함</summary>
    public delegate void OnCMSReqCarrierOut(long msg, string loc, string carrier);
    /// <summary>서버가 고정을 풀라고 함</summary>
    public delegate void OnCMSReqCarrierRelease(long msg, string loc, string carrier);
    /// <summary>서버가 반송 방식을 바꾸라고 함</summary>
    public delegate void OnCMSReqChangeAccess(long msg, long mode, long count, string[] locs);
    /// <summary>서버가 로드포트를 쓰거나 쓰지 말라고 함</summary>
    public delegate void OnCMSReqChangeServiceStatus(long msg, string loc, long state);
    /// <summary>서버가 캐리어 꼬리표를 읽으라고 함</summary>
    public delegate void OnCMSReqCarrierTagReadData(long msg, string loc, string carrier, string segment, long length);
    /// <summary>서버가 캐리어 꼬리표에 쓰라고 함</summary>
    public delegate void OnCMSReqCarrierTagWriteData(long msg, string loc, string carrier, string segment, long length, string data);
    /// <summary>CMSReqBind의 결과</summary>
    public delegate void OnCMSRspBind(string loc, string carrier, long result);
    /// <summary>CMSReqCancelBind의 결과</summary>
    public delegate void OnCMSRspCancelBind(string loc, string carrier, long result);
    /// <summary>CMSReqProceedCarrier의 결과</summary>
    public delegate void OnCMSRspProceedCarrier(string loc, string carrier, long count, string[] lots, string[] substrates, string usage, long result);
    /// <summary>CMSReqCancelCarrier의 결과</summary>
    public delegate void OnCMSRspCancelCarrier(string loc, string carrier, long result);
    /// <summary>CMSReqCarrierIn의 결과</summary>
    public delegate void OnCMSRspCarrierIn(string loc, string carrier, long result);
    /// <summary>CMSReqCarrierReCreate의 결과</summary>
    public delegate void OnCMSRspCarrierReCreate(string loc, string carrier, long result);
    /// <summary>CMSReqChangeServiceStatus의 결과</summary>
    public delegate void OnCMSRspChangeServiceStatus(string loc, long state, long result);
    /// <summary>CMSReqChangeAccess의 결과</summary>
    public delegate void OnCMSRspChangeAccess(long mode, string loc, long result);
    /// <summary>서버가 잡을 만들려고 함</summary>
    public delegate void OnPJReqVerify(long msg, long count, string[] jobs, long[] formats, long[] autos, long[] orders, long[] materialCounts, string[] materials, string[] slots, long[] methods, string[] recipes, long[] paramCounts, string[] names, string[] values);
    /// <summary>잡이 만들어짐</summary>
    public delegate void OnPJCreated(string job, long format, long autoStart, long order, long count, string[] materials, string[] slots, long method, string recipe, long paramCount, string[] names, string[] values);
    /// <summary>잡의 상태가 바뀜</summary>
    public delegate void OnPJStateChanged(string job, long state);
    /// <summary>준비를 시작할 차례가 됨</summary>
    public delegate void OnPJSettingUpStart(string job);
    /// <summary>온라인 Remote가 아닐 때 작업자가 시작해야 함</summary>
    public delegate void OnPJManualStartDisplay(string job);
    /// <summary>잡이 지워짐</summary>
    public delegate void OnPJDeleted(string job);
    /// <summary>서버의 명령, 또는 시작할 차례가 됨</summary>
    public delegate void OnPJReqCommand(long msg, string job, long command);
    /// <summary>서버가 레시피 변수를 바꾸려고 함</summary>
    public delegate void OnPJReqSetRecipeVariable(long msg, string job, long paramCount, string[] names, string[] values);
    /// <summary>서버가 자동 시작인지를 바꾸려고 함</summary>
    public delegate void OnPJReqSetStartMethod(long msg, long count, string[] jobs, long autoStart);
    /// <summary>서버가 처리 순서를 바꾸려고 함</summary>
    public delegate void OnPJReqSetMtrlOrder(long msg, long order);
    /// <summary>PJReqCreate의 결과</summary>
    public delegate void OnPJRspCreate(string job, long result);
    /// <summary>PJReqCommand의 결과</summary>
    public delegate void OnPJRspCommand(string job, long command, long result);
    /// <summary>PJReqGetJob의 답</summary>
    public delegate void OnPJRspGetJob(string job, long format, long autoStart, long order, long count, string[] materials, string[] slots, long method, string recipe, long paramCount, string[] names, string[] values);
    /// <summary>PJReqGetAllJobID의 답</summary>
    public delegate void OnPJRspGetAllJobID(long count, string[] jobs);
    /// <summary>잡이 만들어짐</summary>
    public delegate void OnCJCreated(string job, long autoStart, long count, string[] processJobs);
    /// <summary>잡의 상태가 바뀜</summary>
    public delegate void OnCJStateChanged(string job, long state);
    /// <summary>온라인 Remote가 아닐 때 작업자가 시작해야 함</summary>
    public delegate void OnCJManualStartDisplay(string job);
    /// <summary>잡이 지워짐</summary>
    public delegate void OnCJDeleted(string job);
    /// <summary>맨 앞의 잡이 바뀜</summary>
    public delegate void OnCJHOQJobChanged(string job);
    /// <summary>서버가 잡을 만들려고 함. 설정에서 물어보기를 켰을 때만</summary>
    public delegate void OnCJReqVerify(long msg, string job, long carriers, string[] carrierIds, long count, string[] processJobs, long order, long autoStart);
    /// <summary>서버의 명령. 설정에서 물어보기를 켰을 때만</summary>
    public delegate void OnCJReqCommand(long msg, string job, long command);
    /// <summary>CJReqCreate의 결과</summary>
    public delegate void OnCJRspCreate(string job, long result);
    /// <summary>CJReqCommand의 결과</summary>
    public delegate void OnCJRspCommand(string job, long command, long result);
    /// <summary>CJReqSelect의 결과</summary>
    public delegate void OnCJRspSelect(string job, long result);
    /// <summary>CJReqHOQJob의 결과</summary>
    public delegate void OnCJRspHOQJob(string job, long result);
    /// <summary>CJGetHOQJob의 답</summary>
    public delegate void OnCJGetHOQJob(string job);
    /// <summary>CJReqGetJob의 답</summary>
    public delegate void OnCJRspGetJob(string job, long autoStart, long count, string[] processJobs, long result);
    /// <summary>CJReqGetAllJobID의 답</summary>
    public delegate void OnCJRspGetAllJobID(long count, string[] jobs);
    /// <summary>기판 자리가 비거나(0) 참(1)</summary>
    public delegate void OnSTSSubstLocStateChanged(string loc, long state);
    /// <summary>위와 같다. 여러 장을 한꺼번에 처리하는 자리</summary>
    public delegate void OnSTSBatchLocStateChanged(string loc, long state);
    /// <summary>기판의 위치 상태가 바뀜</summary>
    public delegate void OnSTSTransportChanged(string loc, string substrate, long state);
    /// <summary>기판의 처리 상태가 바뀜</summary>
    public delegate void OnSTSProcessingChanged(string loc, string substrate, long state);
    /// <summary>기판 번호의 확인 상태가 바뀜</summary>
    public delegate void OnSTSReadingChanged(string loc, string substrate, long state);
    /// <summary>기판이 등록됨</summary>
    public delegate void OnSTSSubstrateCreated(string loc, string substrate, long type, long transport, long processing);
    /// <summary>기판 등록이 지워짐</summary>
    public delegate void OnSTSSubstrateDeleted(string substrate);
    /// <summary>기판 번호가 확인됨</summary>
    public delegate void OnSTSConfirmSucceeded(string loc, string substrate, string read);
    /// <summary>기판 번호가 확인되지 않음</summary>
    public delegate void OnSTSConfirmFailed(string loc, string substrate);
    /// <summary>온라인 Remote가 아닐 때 작업자가 기판 번호를 확인해야 함</summary>
    public delegate void OnSTSConfirmDisplay(string loc, string substrate, string read);
    /// <summary>서버가 기판을 등록하려고 함</summary>
    public delegate void OnSTSReqCreateSubstrate(long msg, string loc, string substrate);
    /// <summary>서버가 기판을 확인하지 않음</summary>
    public delegate void OnSTSReqCancelSubstrate(long msg, string loc, string substrate);
    /// <summary>서버가 기판 정보를 바꾸려고 함</summary>
    public delegate void OnSTSReqUpdateSubstrate(long msg, string loc, string substrate, long type, long transport, long processing);
    /// <summary>서버가 기판 등록을 지우려고 함</summary>
    public delegate void OnSTSReqDeleteSubstrate(long msg, string loc, string substrate);
    /// <summary>STSReqCreateSubstrate의 결과</summary>
    public delegate void OnSTSRspCreateSubstrate(string loc, string substrate, long result);
    /// <summary>STSReqCancelSubstrate의 결과</summary>
    public delegate void OnSTSRspCancelSubstrate(string loc, string substrate, long result);
    /// <summary>STSReqDeleteSubstrate의 결과</summary>
    public delegate void OnSTSRspDeleteSubstrate(string loc, string substrate, long result);
    // </만들어진 부분: 이벤트 형식>

    /// <summary>XGEM과 같은 순서로 쓴다: Initialize → Start → OnXGemStateEvent(4) → GEMSetEstablish(1) → ... → Stop → Close. 모든 함수는 성공하면 0, 실패하면 음수를 돌려준다.</summary>
    public class XGemNet : IDisposable
    {
        // <만들어진 부분: 이벤트>
        /// <summary>드라이버 상태가 바뀜</summary>
        public event OnXGemStateEvent OnXGemStateEvent;
        /// <summary>통신 상태가 바뀜</summary>
        public event OnGEMCommStateChanged OnGEMCommStateChanged;
        /// <summary>함수가 0을 돌려준 뒤에 생긴 오류</summary>
        public event OnGEMErrorEvent OnGEMErrorEvent;
        /// <summary>제어 상태가 바뀜</summary>
        public event OnGEMControlStateChanged OnGEMControlStateChanged;
        /// <summary>서버가 오프라인을 요청함. 설정에서 물어보기를 켰을 때만</summary>
        public event OnGEMReqOffline OnGEMReqOffline;
        /// <summary>서버가 온라인을 요청함. 설정에서 물어보기를 켰을 때만</summary>
        public event OnGEMReqOnline OnGEMReqOnline;
        /// <summary>통신이 끊긴 동안 쌓아 둔 보고의 상태가 바뀜</summary>
        public event OnGEMSpoolStateChanged OnGEMSpoolStateChanged;
        /// <summary>이 이벤트는 오지 않는다</summary>
        public event OnGEMNotifyPerformanceWarning OnGEMNotifyPerformanceWarning;
        /// <summary>서버가 설정값을 바꾸려 함</summary>
        public event OnGEMReqChangeECV OnGEMReqChangeECV;
        /// <summary>설정값이 바뀜</summary>
        public event OnGEMECVChanged OnGEMECVChanged;
        /// <summary>설정값 전체</summary>
        public event OnGEMRspAllECInfo OnGEMRspAllECInfo;
        /// <summary>서버의 원격 명령</summary>
        public event OnGEMReqRemoteCommand OnGEMReqRemoteCommand;
        /// <summary>서버가 보낸 화면 메시지</summary>
        public event OnGEMTerminalMessage OnGEMTerminalMessage;
        /// <summary>서버가 보낸 여러 줄의 화면 메시지</summary>
        public event OnGEMTerminalMultiMessage OnGEMTerminalMultiMessage;
        /// <summary>서버가 장비 시각을 물어봄</summary>
        public event OnGEMReqGetDateTime OnGEMReqGetDateTime;
        /// <summary>서버가 알려 준 시각</summary>
        public event OnGEMRspGetDateTime OnGEMRspGetDateTime;
        /// <summary>서버가 시각을 맞추라고 함</summary>
        public event OnGEMReqDateTime OnGEMReqDateTime;
        /// <summary>연결 확인용 메시지의 답</summary>
        public event OnGEMRspLoopback OnGEMRspLoopback;
        /// <summary>서버가 레시피를 내려도 되는지 물어봄</summary>
        public event OnGEMReqPPLoadInquire OnGEMReqPPLoadInquire;
        /// <summary>GEMReqPPLoadInquire의 답</summary>
        public event OnGEMRspPPLoadInquire OnGEMRspPPLoadInquire;
        /// <summary>서버가 레시피를 보냄</summary>
        public event OnGEMReqPPSend OnGEMReqPPSend;
        /// <summary>GEMReqPPSend의 답</summary>
        public event OnGEMRspPPSend OnGEMRspPPSend;
        /// <summary>서버가 레시피를 달라고 함</summary>
        public event OnGEMReqPP OnGEMReqPP;
        /// <summary>GEMReqPP의 답</summary>
        public event OnGEMRspPP OnGEMRspPP;
        /// <summary>서버가 레시피를 지우라고 함</summary>
        public event OnGEMReqPPDelete OnGEMReqPPDelete;
        /// <summary>서버가 레시피 목록을 달라고 함</summary>
        public event OnGEMReqPPList OnGEMReqPPList;
        /// <summary>서버가 항목형 레시피를 보냄</summary>
        public event OnGEMReqPPFmtSend OnGEMReqPPFmtSend;
        /// <summary>위와 같다. 항목마다 이름과 값이 있는 레시피</summary>
        public event OnGEMReqPPFmtSend2 OnGEMReqPPFmtSend2;
        /// <summary>GEMReqPPFmtSend의 답</summary>
        public event OnGEMRspPPFmtSend OnGEMRspPPFmtSend;
        /// <summary>서버가 항목형 레시피를 달라고 함</summary>
        public event OnGEMReqPPFmt OnGEMReqPPFmt;
        /// <summary>GEMReqPPFmt의 답</summary>
        public event OnGEMRspPPFmt OnGEMRspPPFmt;
        /// <summary>위와 같다. 항목마다 이름과 값이 있는 레시피</summary>
        public event OnGEMRspPPFmt2 OnGEMRspPPFmt2;
        /// <summary>GEMReqPPFmtVerification의 답</summary>
        public event OnGEMRspPPFmtVerification OnGEMRspPPFmtVerification;
        /// <summary>서버가 레시피를 보냄. 내용은 파일로 온다</summary>
        public event OnGEMReqPPSendEx OnGEMReqPPSendEx;
        /// <summary>GEMReqPPSendEx의 답</summary>
        public event OnGEMRspPPSendEx OnGEMRspPPSendEx;
        /// <summary>서버가 레시피를 달라고 함. 내용은 파일로 준다</summary>
        public event OnGEMReqPPEx OnGEMReqPPEx;
        /// <summary>GEMReqPPEx의 답. 내용은 파일로 온다</summary>
        public event OnGEMRspPPEx OnGEMRspPPEx;
        /// <summary>직접 처리하기로 한 메시지가 옴</summary>
        public event OnSECSMessageReceived OnSECSMessageReceived;
        /// <summary>이 이벤트는 오지 않는다</summary>
        public event OnGEMSecondaryMsgReceived OnGEMSecondaryMsgReceived;
        /// <summary>로드포트의 반송 상태가 바뀜</summary>
        public event OnCMSTransferStateChanged OnCMSTransferStateChanged;
        /// <summary>반송 방식이 바뀜</summary>
        public event OnCMSAccessModeStateChanged OnCMSAccessModeStateChanged;
        /// <summary>예약 상태가 바뀜</summary>
        public event OnCMSReservationStateChanged OnCMSReservationStateChanged;
        /// <summary>로드포트와 캐리어의 짝이 바뀜</summary>
        public event OnCMSAssociationStateChanged OnCMSAssociationStateChanged;
        /// <summary>번호 확인 상태가 바뀜</summary>
        public event OnCMSCarrierIDStatusChanged OnCMSCarrierIDStatusChanged;
        /// <summary>슬롯 확인 상태가 바뀜</summary>
        public event OnCMSSlotMapStatusChanged OnCMSSlotMapStatusChanged;
        /// <summary>사용 상태가 바뀜</summary>
        public event OnCMSCarrierAccessStatusChanged OnCMSCarrierAccessStatusChanged;
        /// <summary>서버가 확인함. type 0 번호, 1 슬롯</summary>
        public event OnCMSCarrierVerifySucceeded OnCMSCarrierVerifySucceeded;
        /// <summary>확인되지 않음</summary>
        public event OnCMSCarrierVerifyFailed OnCMSCarrierVerifyFailed;
        /// <summary>온라인 Remote가 아닐 때 작업자가 번호를 확인해야 함</summary>
        public event OnCMSCarrierIDVerifyDisplay OnCMSCarrierIDVerifyDisplay;
        /// <summary>온라인 Remote가 아닐 때 작업자가 슬롯을 확인해야 함</summary>
        public event OnCMSSlotMapVerifyDisplay OnCMSSlotMapVerifyDisplay;
        /// <summary>캐리어 정보가 지워짐</summary>
        public event OnCMSCarrierDeleted OnCMSCarrierDeleted;
        /// <summary>캐리어를 다시 처리하게 됨</summary>
        public event OnCMSCarrierReCreated OnCMSCarrierReCreated;
        /// <summary>보관 칸으로 옮기기 시작할 때</summary>
        public event OnCMSCarrierInStart OnCMSCarrierInStart;
        /// <summary>기판 수가 바뀜</summary>
        public event OnCMSSubstrateCountChanged OnCMSSubstrateCountChanged;
        /// <summary>쓰임새가 바뀜</summary>
        public event OnCMSUsageChanged OnCMSUsageChanged;
        /// <summary>서버가 내보내기를 모두 취소함</summary>
        public event OnCMSCancelAllCarrierOut OnCMSCancelAllCarrierOut;
        /// <summary>서버의 예약(1)·예고(8) 요청을 받아들였음</summary>
        public event OnCMSServiceReceived OnCMSServiceReceived;
        /// <summary>서버가 캐리어를 돌려보내라고 함</summary>
        public event OnCMSReqCancelCarrier OnCMSReqCancelCarrier;
        /// <summary>서버가 로드포트의 캐리어를 돌려보내라고 함</summary>
        public event OnCMSReqCancelCarrierAtPort OnCMSReqCancelCarrierAtPort;
        /// <summary>서버가 내보내기를 취소함</summary>
        public event OnCMSReqCancelCarrierOut OnCMSReqCancelCarrierOut;
        /// <summary>서버가 보관 칸에 넣으라고 함</summary>
        public event OnCMSReqCarrierIn OnCMSReqCarrierIn;
        /// <summary>서버가 보관 칸에서 내보내라고 함</summary>
        public event OnCMSReqCarrierOut OnCMSReqCarrierOut;
        /// <summary>서버가 고정을 풀라고 함</summary>
        public event OnCMSReqCarrierRelease OnCMSReqCarrierRelease;
        /// <summary>서버가 반송 방식을 바꾸라고 함</summary>
        public event OnCMSReqChangeAccess OnCMSReqChangeAccess;
        /// <summary>서버가 로드포트를 쓰거나 쓰지 말라고 함</summary>
        public event OnCMSReqChangeServiceStatus OnCMSReqChangeServiceStatus;
        /// <summary>서버가 캐리어 꼬리표를 읽으라고 함</summary>
        public event OnCMSReqCarrierTagReadData OnCMSReqCarrierTagReadData;
        /// <summary>서버가 캐리어 꼬리표에 쓰라고 함</summary>
        public event OnCMSReqCarrierTagWriteData OnCMSReqCarrierTagWriteData;
        /// <summary>CMSReqBind의 결과</summary>
        public event OnCMSRspBind OnCMSRspBind;
        /// <summary>CMSReqCancelBind의 결과</summary>
        public event OnCMSRspCancelBind OnCMSRspCancelBind;
        /// <summary>CMSReqProceedCarrier의 결과</summary>
        public event OnCMSRspProceedCarrier OnCMSRspProceedCarrier;
        /// <summary>CMSReqCancelCarrier의 결과</summary>
        public event OnCMSRspCancelCarrier OnCMSRspCancelCarrier;
        /// <summary>CMSReqCarrierIn의 결과</summary>
        public event OnCMSRspCarrierIn OnCMSRspCarrierIn;
        /// <summary>CMSReqCarrierReCreate의 결과</summary>
        public event OnCMSRspCarrierReCreate OnCMSRspCarrierReCreate;
        /// <summary>CMSReqChangeServiceStatus의 결과</summary>
        public event OnCMSRspChangeServiceStatus OnCMSRspChangeServiceStatus;
        /// <summary>CMSReqChangeAccess의 결과</summary>
        public event OnCMSRspChangeAccess OnCMSRspChangeAccess;
        /// <summary>서버가 잡을 만들려고 함</summary>
        public event OnPJReqVerify OnPJReqVerify;
        /// <summary>잡이 만들어짐</summary>
        public event OnPJCreated OnPJCreated;
        /// <summary>잡의 상태가 바뀜</summary>
        public event OnPJStateChanged OnPJStateChanged;
        /// <summary>준비를 시작할 차례가 됨</summary>
        public event OnPJSettingUpStart OnPJSettingUpStart;
        /// <summary>온라인 Remote가 아닐 때 작업자가 시작해야 함</summary>
        public event OnPJManualStartDisplay OnPJManualStartDisplay;
        /// <summary>잡이 지워짐</summary>
        public event OnPJDeleted OnPJDeleted;
        /// <summary>서버의 명령, 또는 시작할 차례가 됨</summary>
        public event OnPJReqCommand OnPJReqCommand;
        /// <summary>서버가 레시피 변수를 바꾸려고 함</summary>
        public event OnPJReqSetRecipeVariable OnPJReqSetRecipeVariable;
        /// <summary>서버가 자동 시작인지를 바꾸려고 함</summary>
        public event OnPJReqSetStartMethod OnPJReqSetStartMethod;
        /// <summary>서버가 처리 순서를 바꾸려고 함</summary>
        public event OnPJReqSetMtrlOrder OnPJReqSetMtrlOrder;
        /// <summary>PJReqCreate의 결과</summary>
        public event OnPJRspCreate OnPJRspCreate;
        /// <summary>PJReqCommand의 결과</summary>
        public event OnPJRspCommand OnPJRspCommand;
        /// <summary>PJReqGetJob의 답</summary>
        public event OnPJRspGetJob OnPJRspGetJob;
        /// <summary>PJReqGetAllJobID의 답</summary>
        public event OnPJRspGetAllJobID OnPJRspGetAllJobID;
        /// <summary>잡이 만들어짐</summary>
        public event OnCJCreated OnCJCreated;
        /// <summary>잡의 상태가 바뀜</summary>
        public event OnCJStateChanged OnCJStateChanged;
        /// <summary>온라인 Remote가 아닐 때 작업자가 시작해야 함</summary>
        public event OnCJManualStartDisplay OnCJManualStartDisplay;
        /// <summary>잡이 지워짐</summary>
        public event OnCJDeleted OnCJDeleted;
        /// <summary>맨 앞의 잡이 바뀜</summary>
        public event OnCJHOQJobChanged OnCJHOQJobChanged;
        /// <summary>서버가 잡을 만들려고 함. 설정에서 물어보기를 켰을 때만</summary>
        public event OnCJReqVerify OnCJReqVerify;
        /// <summary>서버의 명령. 설정에서 물어보기를 켰을 때만</summary>
        public event OnCJReqCommand OnCJReqCommand;
        /// <summary>CJReqCreate의 결과</summary>
        public event OnCJRspCreate OnCJRspCreate;
        /// <summary>CJReqCommand의 결과</summary>
        public event OnCJRspCommand OnCJRspCommand;
        /// <summary>CJReqSelect의 결과</summary>
        public event OnCJRspSelect OnCJRspSelect;
        /// <summary>CJReqHOQJob의 결과</summary>
        public event OnCJRspHOQJob OnCJRspHOQJob;
        /// <summary>CJGetHOQJob의 답</summary>
        public event OnCJGetHOQJob OnCJGetHOQJob;
        /// <summary>CJReqGetJob의 답</summary>
        public event OnCJRspGetJob OnCJRspGetJob;
        /// <summary>CJReqGetAllJobID의 답</summary>
        public event OnCJRspGetAllJobID OnCJRspGetAllJobID;
        /// <summary>기판 자리가 비거나(0) 참(1)</summary>
        public event OnSTSSubstLocStateChanged OnSTSSubstLocStateChanged;
        /// <summary>위와 같다. 여러 장을 한꺼번에 처리하는 자리</summary>
        public event OnSTSBatchLocStateChanged OnSTSBatchLocStateChanged;
        /// <summary>기판의 위치 상태가 바뀜</summary>
        public event OnSTSTransportChanged OnSTSTransportChanged;
        /// <summary>기판의 처리 상태가 바뀜</summary>
        public event OnSTSProcessingChanged OnSTSProcessingChanged;
        /// <summary>기판 번호의 확인 상태가 바뀜</summary>
        public event OnSTSReadingChanged OnSTSReadingChanged;
        /// <summary>기판이 등록됨</summary>
        public event OnSTSSubstrateCreated OnSTSSubstrateCreated;
        /// <summary>기판 등록이 지워짐</summary>
        public event OnSTSSubstrateDeleted OnSTSSubstrateDeleted;
        /// <summary>기판 번호가 확인됨</summary>
        public event OnSTSConfirmSucceeded OnSTSConfirmSucceeded;
        /// <summary>기판 번호가 확인되지 않음</summary>
        public event OnSTSConfirmFailed OnSTSConfirmFailed;
        /// <summary>온라인 Remote가 아닐 때 작업자가 기판 번호를 확인해야 함</summary>
        public event OnSTSConfirmDisplay OnSTSConfirmDisplay;
        /// <summary>서버가 기판을 등록하려고 함</summary>
        public event OnSTSReqCreateSubstrate OnSTSReqCreateSubstrate;
        /// <summary>서버가 기판을 확인하지 않음</summary>
        public event OnSTSReqCancelSubstrate OnSTSReqCancelSubstrate;
        /// <summary>서버가 기판 정보를 바꾸려고 함</summary>
        public event OnSTSReqUpdateSubstrate OnSTSReqUpdateSubstrate;
        /// <summary>서버가 기판 등록을 지우려고 함</summary>
        public event OnSTSReqDeleteSubstrate OnSTSReqDeleteSubstrate;
        /// <summary>STSReqCreateSubstrate의 결과</summary>
        public event OnSTSRspCreateSubstrate OnSTSRspCreateSubstrate;
        /// <summary>STSReqCancelSubstrate의 결과</summary>
        public event OnSTSRspCancelSubstrate OnSTSRspCancelSubstrate;
        /// <summary>STSReqDeleteSubstrate의 결과</summary>
        public event OnSTSRspDeleteSubstrate OnSTSRspDeleteSubstrate;
        // </만들어진 부분: 이벤트>

        /// <summary>마지막으로 실패한 까닭. XGEM에는 없다</summary>
        public string LastError { get { if (wrong != null) return wrong; List<object> r; return handle != IntPtr.Zero && Ask("LastError", "[]", out r) == 0 ? S(r, 0) : ""; } }

        // <만들어진 부분: 함수>
        // ---- 시작과 끝 ----
        /// <summary>설정 파일을 읽는다</summary>
        public long Initialize(string config) { return Run("Initialize", new Args().S(config)); }
        /// <summary>드라이버를 켠다. 켜지면 OnXGemStateEvent로 4가 온다</summary>
        public long Start() { return Run("Start", new Args()); }
        /// <summary>통신을 끊고 드라이버를 끈다. 다시 Start 할 수 있다</summary>
        public long Stop() { return Run("Stop", new Args()); }
        /// <summary>설정까지 내려놓는다</summary>
        public long Close() { return Run("Close", new Args()); }
        /// <summary>서버와의 통신을 켜거나(1) 끈다(0)</summary>
        public long GEMSetEstablish(long on) { return Run("GEMSetEstablish", new Args().I(on)); }
        /// <summary>주소와 시간 설정을 바꾼다. 통신을 켜기 전에 부른다</summary>
        public long GEMSetParam(string name, string value) { return Run("GEMSetParam", new Args().S(name).S(value)); }
        /// <summary>주소와 시간 설정을 읽는다</summary>
        public long GEMGetParam(string name, ref string value) { List<object> r; long code = Run("GEMGetParam", new Args().S(name), out r); if (code == 0) { value = S(r, 0); } return code; }
        // ---- 제어 상태 ----
        /// <summary>장비 오프라인으로 바꾼다</summary>
        public long GEMReqOffline() { return Run("GEMReqOffline", new Args()); }
        /// <summary>온라인 Local로 바꾼다</summary>
        public long GEMReqLocal() { return Run("GEMReqLocal", new Args()); }
        /// <summary>온라인 Remote로 바꾼다</summary>
        public long GEMReqRemote() { return Run("GEMReqRemote", new Args()); }
        /// <summary>서버 오프라인으로 바꾼다</summary>
        public long GEMReqHostOffline() { return Run("GEMReqHostOffline", new Args()); }
        /// <summary>서버의 오프라인 요청에 답한다. 0이면 받아들임</summary>
        public long GEMRspOffline(long msg, long ack) { return Run("GEMRspOffline", new Args().I(msg).I(ack)); }
        /// <summary>서버의 온라인 요청에 답한다. 0이면 받아들임</summary>
        public long GEMRspOnline(long msg, long ack) { return Run("GEMRspOnline", new Args().I(msg).I(ack)); }
        // ---- 변수, 이벤트, 알람 ----
        /// <summary>변수 값을 넣는다</summary>
        public long GEMSetVariable(long count, long[] ids, string[] values) { return Run("GEMSetVariable", new Args().I(count).Is(ids, count).Ss(values, count)); }
        /// <summary>변수 값을 읽는다</summary>
        public long GEMGetVariable(long count, ref long[] ids, ref string[] values) { List<object> r; long code = Run("GEMGetVariable", new Args().I(count).Is(ids, count), out r); if (code == 0) { values = Ss(r, 0); } return code; }
        /// <summary>변수를 이름으로 찾아 값을 넣는다</summary>
        public long GEMSetVarName(long count, string[] names, string[] values) { return Run("GEMSetVarName", new Args().I(count).Ss(names, count).Ss(values, count)); }
        /// <summary>변수를 이름으로 찾아 값을 읽는다</summary>
        public long GEMGetVarName(long count, string[] names, string[] values) { List<object> r; long code = Run("GEMGetVarName", new Args().I(count).Ss(names, count), out r); if (code == 0) { Fill(r, 0, values); } return code; }
        /// <summary>만들어 둔 목록을 변수에 넣는다</summary>
        public long GEMSetVariables(long obj, long id) { return Run("GEMSetVariables", new Args().I(obj).I(id)); }
        /// <summary>GEMSetVariables와 같다</summary>
        public long GEMSetVariableEx(long obj, long id) { return Run("GEMSetVariableEx", new Args().I(obj).I(id)); }
        /// <summary>변수의 목록을 읽을 수 있게 연다</summary>
        public long GEMGetVariables(ref long obj, long id) { List<object> r; long code = Run("GEMGetVariables", new Args().I(id), out r); if (code == 0) { obj = I(r, 0); } return code; }
        /// <summary>이벤트를 보고한다</summary>
        public long GEMSetEvent(long id) { return Run("GEMSetEvent", new Args().I(id)); }
        /// <summary>알람을 켜거나(1) 끈다(0)</summary>
        public long GEMSetAlarm(long id, long state) { return Run("GEMSetAlarm", new Args().I(id).I(state)); }
        /// <summary>이벤트를 보고할지 정한다</summary>
        public long GEMSetEventEnable(long count, long[] ids, long on) { return Run("GEMSetEventEnable", new Args().I(count).Is(ids, count).I(on)); }
        /// <summary>이벤트를 보고하는지 읽는다</summary>
        public long GEMGetEventEnable(long count, long[] ids, ref long[] on) { List<object> r; long code = Run("GEMGetEventEnable", new Args().I(count).Is(ids, count), out r); if (code == 0) { on = Is(r, 0); } return code; }
        /// <summary>알람을 보고할지 정한다</summary>
        public long GEMSetAlarmEnable(long count, long[] ids, long on) { return Run("GEMSetAlarmEnable", new Args().I(count).Is(ids, count).I(on)); }
        /// <summary>알람을 보고하는지 읽는다</summary>
        public long GEMGetAlarmEnable(long count, long[] ids, ref long[] on) { List<object> r; long code = Run("GEMGetAlarmEnable", new Args().I(count).Is(ids, count), out r); if (code == 0) { on = Is(r, 0); } return code; }
        /// <summary>알람의 종류와 설명을 읽는다</summary>
        public long GEMGetAlarmInfo(long count, long[] ids, ref long[] codes, ref string[] texts) { List<object> r; long code = Run("GEMGetAlarmInfo", new Args().I(count).Is(ids, count), out r); if (code == 0) { codes = Is(r, 0); texts = Ss(r, 1); } return code; }
        /// <summary>변수의 최솟값과 최댓값을 읽는다</summary>
        public long GEMGetSVInfo(long count, long[] ids, ref string[] mins, ref string[] maxs) { List<object> r; long code = Run("GEMGetSVInfo", new Args().I(count).Is(ids, count), out r); if (code == 0) { mins = Ss(r, 0); maxs = Ss(r, 1); } return code; }
        /// <summary>형식이 공개되어 있지 않다</summary>
        public long GEMSetSpecificMessage(long obj, string name) { return Run("GEMSetSpecificMessage", new Args().I(obj).S(name)); }
        /// <summary>형식이 공개되어 있지 않다</summary>
        public long GEMGetSpecificMessage(long obj, string name) { return Run("GEMGetSpecificMessage", new Args().I(obj).S(name)); }
        /// <summary>공유 메모리에서 값을 읽어 가는 기능은 없다</summary>
        public long GEMReqStartPolling(string name, long interval) { return Run("GEMReqStartPolling", new Args().S(name).I(interval)); }
        /// <summary>공유 메모리에서 값을 읽어 가는 기능은 없다</summary>
        public long GEMReqStopPolling(string name) { return Run("GEMReqStopPolling", new Args().S(name)); }
        // ---- 설정값(EC) ----
        /// <summary>서버가 설정값을 바꾸려는 요청에 답한다. 0이면 받아들임</summary>
        public long GEMRspChangeECV(long msg, long result) { return Run("GEMRspChangeECV", new Args().I(msg).I(result)); }
        /// <summary>장비 화면에서 설정값을 바꿨다고 알린다</summary>
        public long GEMSetECVChanged(long count, long[] ids, string[] values) { return Run("GEMSetECVChanged", new Args().I(count).Is(ids, count).Ss(values, count)); }
        /// <summary>설정값의 이름, 기본값, 범위, 단위를 읽는다</summary>
        public long GEMGetECVInfo(long count, long[] ids, ref string[] names, ref string[] defaults, ref string[] mins, ref string[] maxs, ref string[] units) { List<object> r; long code = Run("GEMGetECVInfo", new Args().I(count).Is(ids, count), out r); if (code == 0) { names = Ss(r, 0); defaults = Ss(r, 1); mins = Ss(r, 2); maxs = Ss(r, 3); units = Ss(r, 4); } return code; }
        /// <summary>설정값 전체를 달라고 한다. OnGEMRspAllECInfo로 온다</summary>
        public long GEMReqAllECInfo() { return Run("GEMReqAllECInfo", new Args()); }
        // ---- 원격 명령, 화면 메시지, 시각 ----
        /// <summary>원격 명령에 답한다</summary>
        public long GEMRspRemoteCommand(long msg, string command, long code, long count, string[] names, long[] codes) { return Run("GEMRspRemoteCommand", new Args().I(msg).S(command).I(code).I(count).Ss(names, count).Is(codes, count)); }
        /// <summary>서버에 화면 메시지를 보낸다</summary>
        public long GEMSetTerminalMessage(long terminal, string text) { return Run("GEMSetTerminalMessage", new Args().I(terminal).S(text)); }
        /// <summary>서버에 시각을 물어본다. OnGEMRspGetDateTime으로 온다</summary>
        public long GEMReqGetDateTime() { return Run("GEMReqGetDateTime", new Args()); }
        /// <summary>서버가 물어본 시각에 답한다</summary>
        public long GEMRspGetDateTime(long msg, string time) { return Run("GEMRspGetDateTime", new Args().I(msg).S(time)); }
        /// <summary>서버가 시각을 맞추라는 요청에 답한다. 0이면 받아들임</summary>
        public long GEMRspDateTime(long msg, long result) { return Run("GEMRspDateTime", new Args().I(msg).I(result)); }
        /// <summary>연결 확인용 메시지를 보낸다</summary>
        public long GEMReqLoopback(long count, long[] values) { return Run("GEMReqLoopback", new Args().I(count).Is(values, count)); }
        // ---- 레시피 ----
        /// <summary>장비에서 레시피를 만들거나(1) 고치거나(2) 지웠다고(3) 알린다</summary>
        public long GEMSetPPChanged(long mode, string recipe, long length, byte[] body) { return Run("GEMSetPPChanged", new Args().I(mode).S(recipe).I(length).B(body, length)); }
        /// <summary>위와 같다. 항목형 레시피</summary>
        public long GEMSetPPFmtChanged(long mode, string recipe, string model, string revision, long count, string[] codes, long[] paramCounts, string[] parameters) { return Run("GEMSetPPFmtChanged", new Args().I(mode).S(recipe).S(model).S(revision).I(count).Ss(codes, count).Is(paramCounts, count).Ss(parameters, Total(paramCounts))); }
        /// <summary>레시피를 올려도 되는지 서버에 물어본다</summary>
        public long GEMReqPPLoadInquire(string recipe, long length) { return Run("GEMReqPPLoadInquire", new Args().S(recipe).I(length)); }
        /// <summary>서버가 레시피를 내려도 되는지 물어본 것에 답한다</summary>
        public long GEMRspPPLoadInquire(long msg, string recipe, long result) { return Run("GEMRspPPLoadInquire", new Args().I(msg).S(recipe).I(result)); }
        /// <summary>레시피를 서버로 보낸다</summary>
        public long GEMReqPPSend(string recipe, long length, byte[] body) { return Run("GEMReqPPSend", new Args().S(recipe).I(length).B(body, length)); }
        /// <summary>서버가 보낸 레시피를 받았는지 답한다</summary>
        public long GEMRspPPSend(long msg, string recipe, long result) { return Run("GEMRspPPSend", new Args().I(msg).S(recipe).I(result)); }
        /// <summary>서버에 레시피를 달라고 한다</summary>
        public long GEMReqPP(string recipe) { return Run("GEMReqPP", new Args().S(recipe)); }
        /// <summary>서버가 달라고 한 레시피를 준다</summary>
        public long GEMRspPP(long msg, string recipe, long length, byte[] body) { return Run("GEMRspPP", new Args().I(msg).S(recipe).I(length).B(body, length)); }
        /// <summary>서버의 레시피 삭제 요청에 답한다</summary>
        public long GEMRspPPDelete(long msg, long count, string[] recipes, long result) { return Run("GEMRspPPDelete", new Args().I(msg).I(count).Ss(recipes, count).I(result)); }
        /// <summary>서버가 물어본 레시피 목록을 준다</summary>
        public long GEMRspPPList(long msg, long count, string[] recipes) { return Run("GEMRspPPList", new Args().I(msg).I(count).Ss(recipes, count)); }
        /// <summary>항목형 레시피를 서버로 보낸다</summary>
        public long GEMReqPPFmtSend(string recipe, string model, string revision, long count, string[] codes, long[] paramCounts, string[] parameters) { return Run("GEMReqPPFmtSend", new Args().S(recipe).S(model).S(revision).I(count).Ss(codes, count).Is(paramCounts, count).Ss(parameters, Total(paramCounts))); }
        /// <summary>항목마다 이름과 값이 있는 레시피를 서버로 보낸다</summary>
        public long GEMReqPPFmtSend2(string recipe, string model, string revision, long count, string[] codes, long[] paramCounts, string[] names, string[] values) { return Run("GEMReqPPFmtSend2", new Args().S(recipe).S(model).S(revision).I(count).Ss(codes, count).Is(paramCounts, count).Ss(names, Total(paramCounts)).Ss(values, Total(paramCounts))); }
        /// <summary>서버가 보낸 항목형 레시피를 받았는지 답한다</summary>
        public long GEMRspPPFmtSend(long msg, string recipe, long result) { return Run("GEMRspPPFmtSend", new Args().I(msg).S(recipe).I(result)); }
        /// <summary>서버에 항목형 레시피를 달라고 한다</summary>
        public long GEMReqPPFmt(string recipe) { return Run("GEMReqPPFmt", new Args().S(recipe)); }
        /// <summary>서버가 달라고 한 항목형 레시피를 준다</summary>
        public long GEMRspPPFmt(long msg, string recipe, string model, string revision, long count, string[] codes, long[] paramCounts, string[] parameters) { return Run("GEMRspPPFmt", new Args().I(msg).S(recipe).S(model).S(revision).I(count).Ss(codes, count).Is(paramCounts, count).Ss(parameters, Total(paramCounts))); }
        /// <summary>위와 같다. 항목마다 이름과 값이 있는 레시피</summary>
        public long GEMRspPPFmt2(long msg, string recipe, string model, string revision, long count, string[] codes, long[] paramCounts, string[] names, string[] values) { return Run("GEMRspPPFmt2", new Args().I(msg).S(recipe).S(model).S(revision).I(count).Ss(codes, count).Is(paramCounts, count).Ss(names, Total(paramCounts)).Ss(values, Total(paramCounts))); }
        /// <summary>받은 레시피를 검사한 결과를 서버에 알린다</summary>
        public long GEMReqPPFmtVerification(string recipe, long count, long[] codes, string[] lines, string[] texts) { return Run("GEMReqPPFmtVerification", new Args().S(recipe).I(count).Is(codes, count).Ss(lines, count).Ss(texts, count)); }
        /// <summary>레시피 파일을 서버로 보낸다</summary>
        public long GEMReqPPSendEx(string recipe, string path) { return Run("GEMReqPPSendEx", new Args().S(recipe).S(path)); }
        /// <summary>서버가 보낸 레시피 파일을 받았는지 답한다</summary>
        public long GEMRspPPSendEx(long msg, string recipe, string path, long result) { return Run("GEMRspPPSendEx", new Args().I(msg).S(recipe).S(path).I(result)); }
        /// <summary>서버에 레시피를 파일로 달라고 한다</summary>
        public long GEMReqPPEx(string recipe, string path) { return Run("GEMReqPPEx", new Args().S(recipe).S(path)); }
        /// <summary>서버가 달라고 한 레시피를 파일로 준다</summary>
        public long GEMRspPPEx(long msg, string recipe, string path) { return Run("GEMRspPPEx", new Args().I(msg).S(recipe).S(path)); }
        // ---- 메시지 직접 만들기 ----
        /// <summary>빈 목록을 만든다</summary>
        public long MakeObject(ref long obj) { List<object> r; long code = Run("MakeObject", new Args(), out r); if (code == 0) { obj = I(r, 0); } return code; }
        /// <summary>목록을 넣는다. 이어서 넣는 count개가 그 안에 들어간다</summary>
        public long SetListItem(long obj, long count) { return Run("SetListItem", new Args().I(obj).I(count)); }
        /// <summary>목록을 읽는다. 이어서 읽는 count개가 그 안에 든 것이다</summary>
        public long GetListItem(long obj, ref long count) { List<object> r; long code = Run("GetListItem", new Args().I(obj), out r); if (code == 0) { count = I(r, 0); } return code; }
        /// <summary>다음에 읽을 항목의 형식 코드와 개수</summary>
        public long GetCurrentItemInfo(long obj, ref long type, ref long count) { List<object> r; long code = Run("GetCurrentItemInfo", new Args().I(obj), out r); if (code == 0) { type = I(r, 0); count = I(r, 1); } return code; }
        /// <summary>전체를 글자 하나로 읽는다</summary>
        public long GetAllStringItem(long obj, ref string text) { List<object> r; long code = Run("GetAllStringItem", new Args().I(obj), out r); if (code == 0) { text = S(r, 0); } return code; }
        /// <summary>글자 하나로 전체를 넣는다</summary>
        public long SetAllStringItem(long obj, string text) { return Run("SetAllStringItem", new Args().I(obj).S(text)); }
        /// <summary>만든 메시지를 보낸다</summary>
        public long SendSECSMessage(long obj, long stream, long function, long sys) { return Run("SendSECSMessage", new Args().I(obj).I(stream).I(function).I(sys)); }
        /// <summary>캐리어, 잡, 기판의 속성을 읽을 수 있게 연다</summary>
        public long OpenGEMObject(ref long query, string type, string name) { List<object> r; long code = Run("OpenGEMObject", new Args().S(type).S(name), out r); if (code == 0) { query = I(r, 0); } return code; }
        /// <summary>연 것에서 속성 하나를 읽는다</summary>
        public long GetAttrData(ref long obj, long query, string name) { List<object> r; long code = Run("GetAttrData", new Args().I(query).S(name), out r); if (code == 0) { obj = I(r, 0); } return code; }
        /// <summary>연 것을 닫는다</summary>
        public long CloseGEMObject(long query) { return Run("CloseGEMObject", new Args().I(query)); }
        // ---- 가동 상태(E116) ----
        /// <summary>단위 하나의 가동 상태를 알린다</summary>
        public long EPTSetModuleState(string module, long state, string task, long reason, string text) { return Run("EPTSetModuleState", new Args().S(module).I(state).S(task).I(reason).S(text)); }
        /// <summary>장비 전체의 가동 상태를 알린다</summary>
        public long EPTSetEquipmentState(long state, long reason, string text) { return Run("EPTSetEquipmentState", new Args().I(state).I(reason).S(text)); }
        // ---- 로드포트와 캐리어(E87) ----
        /// <summary>로드포트의 상태를 한 번에 정한다. 처음 켰을 때</summary>
        public long CMSSetLPInfo(string loc, long transfer, long access, long reserved, long associated, string carrier) { return Run("CMSSetLPInfo", new Args().S(loc).I(transfer).I(access).I(reserved).I(associated).S(carrier)); }
        /// <summary>캐리어 자리에 무엇이 있는지 정한다. 처음 켰을 때</summary>
        public long CMSSetCarrierLocationInfo(string loc, string carrier) { return Run("CMSSetCarrierLocationInfo", new Args().S(loc).S(carrier)); }
        /// <summary>캐리어 하나의 정보를 되살린다</summary>
        public long CMSSetCarrierInfo(string carrier, string loc, long idState, long mapState, long access, string map, long count, string[] lots, string[] substrates, string usage) { return Run("CMSSetCarrierInfo", new Args().S(carrier).S(loc).I(idState).I(mapState).I(access).S(map).I(count).Ss(lots, count).Ss(substrates, count).S(usage)); }
        /// <summary>캐리어 하나의 정보를 지운다</summary>
        public long CMSDelCarrierInfo(string carrier) { return Run("CMSDelCarrierInfo", new Args().S(carrier)); }
        /// <summary>캐리어 정보를 모두 지운다</summary>
        public long CMSDelAllCarrierInfo() { return Run("CMSDelAllCarrierInfo", new Args()); }
        /// <summary>캐리어 전체를 읽을 수 있게 연다</summary>
        public long CMSGetAllCarrierInfo(ref long obj, ref long count) { List<object> r; long code = Run("CMSGetAllCarrierInfo", new Args(), out r); if (code == 0) { obj = I(r, 0); count = I(r, 1); } return code; }
        /// <summary>캐리어 감지 센서가 켜짐(1)·꺼짐(0)</summary>
        public long CMSSetPresenceSensor(string loc, long state) { return Run("CMSSetPresenceSensor", new Args().S(loc).I(state)); }
        /// <summary>캐리어가 놓임(1)·치워짐(0)</summary>
        public long CMSSetCarrierOnOff(string loc, long state) { return Run("CMSSetCarrierOnOff", new Args().S(loc).I(state)); }
        /// <summary>자동 반송 신호가 바뀜</summary>
        public long CMSSetPIOSignalState(string loc, long signal, long state) { return Run("CMSSetPIOSignalState", new Args().S(loc).I(signal).I(state)); }
        /// <summary>캐리어를 놓을 수 있음</summary>
        public long CMSSetReadyToLoad(string loc) { return Run("CMSSetReadyToLoad", new Args().S(loc)); }
        /// <summary>캐리어를 가져갈 수 있음</summary>
        public long CMSSetReadyToUnload(string loc) { return Run("CMSSetReadyToUnload", new Args().S(loc)); }
        /// <summary>캐리어를 이 자리로 옮겼음</summary>
        public long CMSSetCarrierMovement(string loc, string carrier) { return Run("CMSSetCarrierMovement", new Args().S(loc).S(carrier)); }
        /// <summary>캐리어를 쓰기 시작함(1), 다 씀(2), 도중에 멈춤(3)</summary>
        public long CMSSetCarrierAccessing(string loc, long state, string carrier) { return Run("CMSSetCarrierAccessing", new Args().S(loc).I(state).S(carrier)); }
        /// <summary>캐리어 번호를 읽은 결과</summary>
        public long CMSSetCarrierID(string loc, string carrier, long result) { return Run("CMSSetCarrierID", new Args().S(loc).S(carrier).I(result)); }
        /// <summary>슬롯을 읽은 결과</summary>
        public long CMSSetSlotMap(string loc, string map, string carrier, long result) { return Run("CMSSetSlotMap", new Args().S(loc).S(map).S(carrier).I(result)); }
        /// <summary>번호 확인 상태를 직접 정한다</summary>
        public long CMSSetCarrierIDStatus(string carrier, long state) { return Run("CMSSetCarrierIDStatus", new Args().S(carrier).I(state)); }
        /// <summary>슬롯 확인 상태를 직접 정한다</summary>
        public long CMSSetSlotMapStatus(string carrier, long state) { return Run("CMSSetSlotMapStatus", new Args().S(carrier).I(state)); }
        /// <summary>캐리어 안의 기판 수</summary>
        public long CMSSetSubstrateCount(string carrier, long count) { return Run("CMSSetSubstrateCount", new Args().S(carrier).I(count)); }
        /// <summary>캐리어의 쓰임새</summary>
        public long CMSSetUsage(string carrier, string usage) { return Run("CMSSetUsage", new Args().S(carrier).S(usage)); }
        /// <summary>보관 칸에서 로드포트로 내보내기 시작함</summary>
        public long CMSSetCarrierOutStart(string loc, string carrier) { return Run("CMSSetCarrierOutStart", new Args().S(loc).S(carrier)); }
        /// <summary>보관 칸의 남은 수. 드라이버가 스스로 세므로 값은 쓰지 않는다</summary>
        public long CMSSetBufferCapacityChanged(string part, string type, long capacity, long free, long unprocessed) { return Run("CMSSetBufferCapacityChanged", new Args().S(part).S(type).I(capacity).I(free).I(unprocessed)); }
        /// <summary>자재가 도착했음</summary>
        public long CMSSetMaterialArrived(string material) { return Run("CMSSetMaterialArrived", new Args().S(material)); }
        /// <summary>로드포트에 올 캐리어를 정해 둔다</summary>
        public long CMSReqBind(string loc, string carrier, string map) { return Run("CMSReqBind", new Args().S(loc).S(carrier).S(map)); }
        /// <summary>위에서 정한 것을 없앤다</summary>
        public long CMSReqCancelBind(string loc, string carrier) { return Run("CMSReqCancelBind", new Args().S(loc).S(carrier)); }
        /// <summary>작업자가 캐리어를 확인했음</summary>
        public long CMSReqProceedCarrier(string loc, string carrier, string map, long count, string[] lots, string[] substrates, string usage) { return Run("CMSReqProceedCarrier", new Args().S(loc).S(carrier).S(map).I(count).Ss(lots, count).Ss(substrates, count).S(usage)); }
        /// <summary>작업자가 캐리어를 돌려보냄</summary>
        public long CMSReqCancelCarrier(string loc, string carrier) { return Run("CMSReqCancelCarrier", new Args().S(loc).S(carrier)); }
        /// <summary>작업자가 캐리어를 보관 칸에 넣으라고 함</summary>
        public long CMSReqCarrierIn(string loc, string carrier) { return Run("CMSReqCarrierIn", new Args().S(loc).S(carrier)); }
        /// <summary>같은 캐리어를 새로 온 것처럼 다시 처리한다</summary>
        public long CMSReqCarrierReCreate(string loc, string carrier) { return Run("CMSReqCarrierReCreate", new Args().S(loc).S(carrier)); }
        /// <summary>작업자가 로드포트를 쓰거나 쓰지 않기로 함</summary>
        public long CMSReqChangeServiceStatus(string loc, long state) { return Run("CMSReqChangeServiceStatus", new Args().S(loc).I(state)); }
        /// <summary>작업자가 반송 방식을 바꿈. 0 수동, 1 자동</summary>
        public long CMSReqChangeAccess(long mode, string loc) { return Run("CMSReqChangeAccess", new Args().I(mode).S(loc)); }
        /// <summary>OnCMSReqCancelCarrier에 답한다</summary>
        public long CMSRspCancelCarrier(long msg, string loc, string carrier, long result, long errors, long[] codes, string[] texts) { return Run("CMSRspCancelCarrier", new Args().I(msg).S(loc).S(carrier).I(result).I(errors).Is(codes, errors).Ss(texts, errors)); }
        /// <summary>OnCMSReqCancelCarrierAtPort에 답한다</summary>
        public long CMSRspCancelCarrierAtPort(long msg, string loc, long result, long errors, long[] codes, string[] texts) { return Run("CMSRspCancelCarrierAtPort", new Args().I(msg).S(loc).I(result).I(errors).Is(codes, errors).Ss(texts, errors)); }
        /// <summary>OnCMSReqCancelCarrierOut에 답한다</summary>
        public long CMSRspCancelCarrierOut(long msg, string carrier, long result, long errors, long[] codes, string[] texts) { return Run("CMSRspCancelCarrierOut", new Args().I(msg).S(carrier).I(result).I(errors).Is(codes, errors).Ss(texts, errors)); }
        /// <summary>OnCMSReqCarrierIn에 답한다</summary>
        public long CMSRspCarrierIn(long msg, string loc, string carrier, long result, long errors, long[] codes, string[] texts) { return Run("CMSRspCarrierIn", new Args().I(msg).S(loc).S(carrier).I(result).I(errors).Is(codes, errors).Ss(texts, errors)); }
        /// <summary>OnCMSReqCarrierOut에 답한다</summary>
        public long CMSRspCarrierOut(long msg, string loc, string carrier, long result, long errors, long[] codes, string[] texts) { return Run("CMSRspCarrierOut", new Args().I(msg).S(loc).S(carrier).I(result).I(errors).Is(codes, errors).Ss(texts, errors)); }
        /// <summary>OnCMSReqCarrierRelease에 답한다</summary>
        public long CMSRspCarrierRelease(long msg, string loc, string carrier, long result, long errors, long[] codes, string[] texts) { return Run("CMSRspCarrierRelease", new Args().I(msg).S(loc).S(carrier).I(result).I(errors).Is(codes, errors).Ss(texts, errors)); }
        /// <summary>OnCMSReqChangeAccess에 답한다</summary>
        public long CMSRspChangeAccess(long msg, long mode, long result, long errors, string[] locs, long[] codes, string[] texts) { return Run("CMSRspChangeAccess", new Args().I(msg).I(mode).I(result).I(errors).Ss(locs, errors).Is(codes, errors).Ss(texts, errors)); }
        /// <summary>OnCMSReqChangeServiceStatus에 답한다</summary>
        public long CMSRspChangeServiceStatus(long msg, string loc, long state, long result, long errors, long[] codes, string[] texts) { return Run("CMSRspChangeServiceStatus", new Args().I(msg).S(loc).I(state).I(result).I(errors).Is(codes, errors).Ss(texts, errors)); }
        /// <summary>OnCMSReqCarrierTagReadData에 답한다</summary>
        public long CMSRspCarrierTagReadData(long msg, string loc, string carrier, string data, long result, long errors, long[] codes, string[] texts) { return Run("CMSRspCarrierTagReadData", new Args().I(msg).S(loc).S(carrier).S(data).I(result).I(errors).Is(codes, errors).Ss(texts, errors)); }
        /// <summary>OnCMSReqCarrierTagWriteData에 답한다</summary>
        public long CMSRspCarrierTagWriteData(long msg, string loc, string carrier, long result, long errors, long[] codes, string[] texts) { return Run("CMSRspCarrierTagWriteData", new Args().I(msg).S(loc).S(carrier).I(result).I(errors).Is(codes, errors).Ss(texts, errors)); }
        /// <summary>index번째 캐리어의 번호</summary>
        public long GetCarrierID(long obj, long index, ref string carrier) { List<object> r; long code = Run("GetCarrierID", new Args().I(obj).I(index), out r); if (code == 0) { carrier = S(r, 0); } return code; }
        /// <summary>index번째 캐리어의 번호</summary>
        public long GetCarrierID(long obj, long index, ref string[] carrier) { List<object> r; long code = Run("GetCarrierID", new Args().I(obj).I(index), out r); if (code == 0) { carrier = new string[] { S(r, 0) }; } return code; }
        /// <summary>있는 자리</summary>
        public long GetCarrierLocID(long obj, long index, ref string loc) { List<object> r; long code = Run("GetCarrierLocID", new Args().I(obj).I(index), out r); if (code == 0) { loc = S(r, 0); } return code; }
        /// <summary>번호 확인 상태</summary>
        public long GetCarrierIDStatus(long obj, long index, ref long state) { List<object> r; long code = Run("GetCarrierIDStatus", new Args().I(obj).I(index), out r); if (code == 0) { state = I(r, 0); } return code; }
        /// <summary>번호 확인 상태</summary>
        public long GetCarrierIDStatus(long obj, long index, ref long[] state) { List<object> r; long code = Run("GetCarrierIDStatus", new Args().I(obj).I(index), out r); if (code == 0) { state = new long[] { I(r, 0) }; } return code; }
        /// <summary>슬롯 확인 상태</summary>
        public long GetCarrierSlotMapStatus(long obj, long index, ref long state) { List<object> r; long code = Run("GetCarrierSlotMapStatus", new Args().I(obj).I(index), out r); if (code == 0) { state = I(r, 0); } return code; }
        /// <summary>사용 상태</summary>
        public long GetCarrierAccessingStatus(long obj, long index, ref long state) { List<object> r; long code = Run("GetCarrierAccessingStatus", new Args().I(obj).I(index), out r); if (code == 0) { state = I(r, 0); } return code; }
        /// <summary>로트·기판 번호의 개수</summary>
        public long GetCarrierContentsMapCount(long obj, long index, ref long count) { List<object> r; long code = Run("GetCarrierContentsMapCount", new Args().I(obj).I(index), out r); if (code == 0) { count = I(r, 0); } return code; }
        /// <summary>로트·기판 번호</summary>
        public long GetCarrierContentsMap(long obj, long index, long count, ref string[] lots, ref string[] substrates) { List<object> r; long code = Run("GetCarrierContentsMap", new Args().I(obj).I(index).I(count), out r); if (code == 0) { lots = Ss(r, 0); substrates = Ss(r, 1); } return code; }
        /// <summary>슬롯</summary>
        public long GetCarrierSlotMap(long obj, long index, ref string map) { List<object> r; long code = Run("GetCarrierSlotMap", new Args().I(obj).I(index), out r); if (code == 0) { map = S(r, 0); } return code; }
        /// <summary>쓰임새</summary>
        public long GetCarrierUsage(long obj, long index, ref string usage) { List<object> r; long code = Run("GetCarrierUsage", new Args().I(obj).I(index), out r); if (code == 0) { usage = S(r, 0); } return code; }
        /// <summary>연 것을 닫는다</summary>
        public long GetCarrierClose(long obj) { return Run("GetCarrierClose", new Args().I(obj)); }
        // ---- 프로세스 잡(E40) ----
        /// <summary>장비에서 잡을 만든다</summary>
        public long PJReqCreate(string job, long format, long autoStart, long order, long count, string[] materials, string[] slots, long method, string recipe, long paramCount, string[] names, string[] values) { return Run("PJReqCreate", new Args().S(job).I(format).I(autoStart).I(order).I(count).Ss(materials, count).Ss(slots, count).I(method).S(recipe).I(paramCount).Ss(names, paramCount).Ss(values, paramCount)); }
        /// <summary>장비에서 잡에 명령한다</summary>
        public long PJReqCommand(long command, string job) { return Run("PJReqCommand", new Args().I(command).S(job)); }
        /// <summary>잡 하나를 달라고 한다. OnPJRspGetJob으로 온다</summary>
        public long PJReqGetJob(string job) { return Run("PJReqGetJob", new Args().S(job)); }
        /// <summary>잡 번호 전체를 달라고 한다. OnPJRspGetAllJobID로 온다</summary>
        public long PJReqGetAllJobID() { return Run("PJReqGetAllJobID", new Args()); }
        /// <summary>준비를 시작했음</summary>
        public long PJSettingUpStart(string job) { return Run("PJSettingUpStart", new Args().S(job)); }
        /// <summary>준비가 끝났음</summary>
        public long PJSettingUpCompt(string job) { return Run("PJSettingUpCompt", new Args().S(job)); }
        /// <summary>잡의 상태를 알린다</summary>
        public long PJSetState(string job, long state) { return Run("PJSetState", new Args().S(job).I(state)); }
        /// <summary>잡 하나를 되살린다</summary>
        public long PJSetJobInfo(string job, long format, long autoStart, long order, long count, string[] materials, string[] slots, long method, string recipe, long paramCount, string[] names, string[] values) { return Run("PJSetJobInfo", new Args().S(job).I(format).I(autoStart).I(order).I(count).Ss(materials, count).Ss(slots, count).I(method).S(recipe).I(paramCount).Ss(names, paramCount).Ss(values, paramCount)); }
        /// <summary>잡 하나를 지운다</summary>
        public long PJDelJobInfo(string job) { return Run("PJDelJobInfo", new Args().S(job)); }
        /// <summary>잡을 모두 지운다</summary>
        public long PJDelAllJobInfo() { return Run("PJDelAllJobInfo", new Args()); }
        /// <summary>잡 전체를 읽을 수 있게 연다</summary>
        public long PJGetAllJobInfo(ref long obj, ref long count) { List<object> r; long code = Run("PJGetAllJobInfo", new Args(), out r); if (code == 0) { obj = I(r, 0); count = I(r, 1); } return code; }
        /// <summary>OnPJReqVerify에 답한다. 0이면 받아들임</summary>
        public long PJRspVerify(long msg, long count, string[] jobs, long result, long errors, long[] codes, string[] texts) { return Run("PJRspVerify", new Args().I(msg).I(count).Ss(jobs, count).I(result).I(errors).Is(codes, errors).Ss(texts, errors)); }
        /// <summary>OnPJReqCommand에 답한다. 1이면 받아들임</summary>
        public long PJRspCommand(long msg, long command, string job, long result, long errors, long[] codes, string[] texts) { return Run("PJRspCommand", new Args().I(msg).I(command).S(job).I(result).I(errors).Is(codes, errors).Ss(texts, errors)); }
        /// <summary>OnPJReqSetRecipeVariable에 답한다. 1이면 받아들임</summary>
        public long PJRspSetRcpVariable(long msg, string job, long result, long errors, long[] codes, string[] texts) { return Run("PJRspSetRcpVariable", new Args().I(msg).S(job).I(result).I(errors).Is(codes, errors).Ss(texts, errors)); }
        /// <summary>OnPJReqSetStartMethod에 답한다. 1이면 받아들임</summary>
        public long PJRspSetStartMethod(long msg, long count, string[] jobs, long result, long errors, long[] codes, string[] texts) { return Run("PJRspSetStartMethod", new Args().I(msg).I(count).Ss(jobs, count).I(result).I(errors).Is(codes, errors).Ss(texts, errors)); }
        /// <summary>OnPJReqSetMtrlOrder에 답한다. 1이면 받아들임</summary>
        public long PJRspSetMtrlOrder(long msg, long result) { return Run("PJRspSetMtrlOrder", new Args().I(msg).I(result)); }
        /// <summary>index번째 잡의 번호</summary>
        public long GetPRJobID(long obj, long index, ref string job) { List<object> r; long code = Run("GetPRJobID", new Args().I(obj).I(index), out r); if (code == 0) { job = S(r, 0); } return code; }
        /// <summary>상태</summary>
        public long GetPRJobState(long obj, long index, ref long state) { List<object> r; long code = Run("GetPRJobState", new Args().I(obj).I(index), out r); if (code == 0) { state = I(r, 0); } return code; }
        /// <summary>자동 시작인지</summary>
        public long GetPRJobAutoStart(long obj, long index, ref long autoStart) { List<object> r; long code = Run("GetPRJobAutoStart", new Args().I(obj).I(index), out r); if (code == 0) { autoStart = I(r, 0); } return code; }
        /// <summary>처리 순서</summary>
        public long GetPRJobMtrlOrder(long obj, long index, ref long order) { List<object> r; long code = Run("GetPRJobMtrlOrder", new Args().I(obj).I(index), out r); if (code == 0) { order = I(r, 0); } return code; }
        /// <summary>자재 형식</summary>
        public long GetPRJobMtrlFormat(long obj, long index, ref long format) { List<object> r; long code = Run("GetPRJobMtrlFormat", new Args().I(obj).I(index), out r); if (code == 0) { format = I(r, 0); } return code; }
        /// <summary>자재 수</summary>
        public long GetPRJobCarrierCount(long obj, long index, ref long count) { List<object> r; long code = Run("GetPRJobCarrierCount", new Args().I(obj).I(index), out r); if (code == 0) { count = I(r, 0); } return code; }
        /// <summary>자재와 슬롯</summary>
        public long GetPRJobCarrier(long obj, long index, long count, ref string[] carriers, ref string[] slots) { List<object> r; long code = Run("GetPRJobCarrier", new Args().I(obj).I(index).I(count), out r); if (code == 0) { carriers = Ss(r, 0); slots = Ss(r, 1); } return code; }
        /// <summary>레시피</summary>
        public long GetPRJobRcpID(long obj, long index, ref string recipe) { List<object> r; long code = Run("GetPRJobRcpID", new Args().I(obj).I(index), out r); if (code == 0) { recipe = S(r, 0); } return code; }
        /// <summary>레시피 변수의 수</summary>
        public long GetPRJobRcpParamCount(long obj, long index, ref long count) { List<object> r; long code = Run("GetPRJobRcpParamCount", new Args().I(obj).I(index), out r); if (code == 0) { count = I(r, 0); } return code; }
        /// <summary>레시피 변수</summary>
        public long GetPRJobRcpParam(long obj, long index, long count, ref string[] names, ref string[] values) { List<object> r; long code = Run("GetPRJobRcpParam", new Args().I(obj).I(index).I(count), out r); if (code == 0) { names = Ss(r, 0); values = Ss(r, 1); } return code; }
        /// <summary>연 것을 닫는다</summary>
        public long GetPRJobClose(long obj) { return Run("GetPRJobClose", new Args().I(obj)); }
        // ---- 컨트롤 잡(E94) ----
        /// <summary>장비에서 잡을 만든다</summary>
        public long CJReqCreate(string job, long autoStart, long count, string[] processJobs) { return Run("CJReqCreate", new Args().S(job).I(autoStart).I(count).Ss(processJobs, count)); }
        /// <summary>장비에서 잡에 명령한다</summary>
        public long CJReqCommand(string job, long command, string name, string value) { return Run("CJReqCommand", new Args().S(job).I(command).S(name).S(value)); }
        /// <summary>이 잡을 진행하기로 고른다</summary>
        public long CJReqSelect(string job) { return Run("CJReqSelect", new Args().S(job)); }
        /// <summary>맨 앞으로 옮긴다</summary>
        public long CJReqHOQJob(string job) { return Run("CJReqHOQJob", new Args().S(job)); }
        /// <summary>맨 앞의 잡을 달라고 한다. OnCJGetHOQJob으로 온다</summary>
        public long CJGetHOQJob() { return Run("CJGetHOQJob", new Args()); }
        /// <summary>잡 하나를 달라고 한다. OnCJRspGetJob으로 온다</summary>
        public long CJReqGetJob(string job) { return Run("CJReqGetJob", new Args().S(job)); }
        /// <summary>잡 번호 전체를 달라고 한다. OnCJRspGetAllJobID로 온다</summary>
        public long CJReqGetAllJobID() { return Run("CJReqGetAllJobID", new Args()); }
        /// <summary>잡 하나를 되살린다</summary>
        public long CJSetJobInfo(string job, long state, long autoStart, long count, string[] processJobs) { return Run("CJSetJobInfo", new Args().S(job).I(state).I(autoStart).I(count).Ss(processJobs, count)); }
        /// <summary>잡 하나를 지운다</summary>
        public long CJDelJobInfo(string job) { return Run("CJDelJobInfo", new Args().S(job)); }
        /// <summary>잡을 모두 지운다</summary>
        public long CJDelAllJobInfo() { return Run("CJDelAllJobInfo", new Args()); }
        /// <summary>잡 전체를 읽을 수 있게 연다</summary>
        public long CJGetAllJobInfo(ref long obj, ref long count) { List<object> r; long code = Run("CJGetAllJobInfo", new Args(), out r); if (code == 0) { obj = I(r, 0); count = I(r, 1); } return code; }
        /// <summary>OnCJReqVerify에 답한다. 0이면 받아들임</summary>
        public long CJRspVerify(long msg, string job, long result, long errors, long[] codes, string[] texts) { return Run("CJRspVerify", new Args().I(msg).S(job).I(result).I(errors).Is(codes, errors).Ss(texts, errors)); }
        /// <summary>OnCJReqCommand에 답한다. 1이면 받아들임</summary>
        public long CJRspCommand(long msg, string job, long result, long errors, long[] codes, string[] texts) { return Run("CJRspCommand", new Args().I(msg).S(job).I(result).I(errors).Is(codes, errors).Ss(texts, errors)); }
        /// <summary>index번째 잡의 번호</summary>
        public long GetCtrlJobID(long obj, long index, ref string job) { List<object> r; long code = Run("GetCtrlJobID", new Args().I(obj).I(index), out r); if (code == 0) { job = S(r, 0); } return code; }
        /// <summary>상태</summary>
        public long GetCtrlJobState(long obj, long index, ref long state) { List<object> r; long code = Run("GetCtrlJobState", new Args().I(obj).I(index), out r); if (code == 0) { state = I(r, 0); } return code; }
        /// <summary>자동 시작인지</summary>
        public long GetCtrlJobStartMethod(long obj, long index, ref long autoStart) { List<object> r; long code = Run("GetCtrlJobStartMethod", new Args().I(obj).I(index), out r); if (code == 0) { autoStart = I(r, 0); } return code; }
        /// <summary>프로세스 잡의 수</summary>
        public long GetCtrlJobPRJobCount(long obj, long index, ref long count) { List<object> r; long code = Run("GetCtrlJobPRJobCount", new Args().I(obj).I(index), out r); if (code == 0) { count = I(r, 0); } return code; }
        /// <summary>프로세스 잡의 번호</summary>
        public long GetCtrlJobPRJobIDs(long obj, long index, long count, ref string[] jobs) { List<object> r; long code = Run("GetCtrlJobPRJobIDs", new Args().I(obj).I(index).I(count), out r); if (code == 0) { jobs = Ss(r, 0); } return code; }
        /// <summary>연 것을 닫는다</summary>
        public long GetCtrlJobClose(long obj) { return Run("GetCtrlJobClose", new Args().I(obj)); }
        // ---- 기판(E90) ----
        /// <summary>기판 자리에 무엇이 있는지 정한다. 처음 켰을 때</summary>
        public long STSSetSubstLocationInfo(string loc, string substrate) { return Run("STSSetSubstLocationInfo", new Args().S(loc).S(substrate)); }
        /// <summary>위와 같다. 여러 장을 한꺼번에 처리하는 자리</summary>
        public long STSSetBatchLocationInfo(string loc, string substrate) { return Run("STSSetBatchLocationInfo", new Args().S(loc).S(substrate)); }
        /// <summary>기판 하나의 정보를 되살린다</summary>
        public long STSSetSubstrateInfo(string loc, string substrate, long transport, long processing, long reading) { return Run("STSSetSubstrateInfo", new Args().S(loc).S(substrate).I(transport).I(processing).I(reading)); }
        /// <summary>기판 하나의 정보를 지운다</summary>
        public long STSDelSubstrateInfo(string substrate) { return Run("STSDelSubstrateInfo", new Args().S(substrate)); }
        /// <summary>기판 정보를 모두 지운다</summary>
        public long STSDelAllSubstrateInfo() { return Run("STSDelAllSubstrateInfo", new Args()); }
        /// <summary>기판 전체를 읽을 수 있게 연다</summary>
        public long STSGetAllSubstrateInfo(ref long obj, ref long count) { List<object> r; long code = Run("STSGetAllSubstrateInfo", new Args(), out r); if (code == 0) { obj = I(r, 0); count = I(r, 1); } return code; }
        /// <summary>기판을 이 자리로 옮겼음</summary>
        public long STSSetTransport(string loc, string substrate, long state) { return Run("STSSetTransport", new Args().S(loc).S(substrate).I(state)); }
        /// <summary>위와 같다. 여러 장</summary>
        public long STSSetBatchTransport(long count, string[] locs, string[] substrates, long state) { return Run("STSSetBatchTransport", new Args().I(count).Ss(locs, count).Ss(substrates, count).I(state)); }
        /// <summary>기판의 처리 상태</summary>
        public long STSSetProcessing(string loc, string substrate, long state) { return Run("STSSetProcessing", new Args().S(loc).S(substrate).I(state)); }
        /// <summary>위와 같다. 여러 장</summary>
        public long STSSetBatchProcessing(long count, string[] locs, string[] substrates, long state) { return Run("STSSetBatchProcessing", new Args().I(count).Ss(locs, count).Ss(substrates, count).I(state)); }
        /// <summary>기판 번호를 읽은 결과</summary>
        public long STSSetSubstrateID(string loc, string substrate, string read, long result) { return Run("STSSetSubstrateID", new Args().S(loc).S(substrate).S(read).I(result)); }
        /// <summary>자재가 도착했음</summary>
        public long STSSetMaterialArrived(string material) { return Run("STSSetMaterialArrived", new Args().S(material)); }
        /// <summary>장비에서 기판을 등록한다</summary>
        public long STSReqCreateSubstrate(string loc, string substrate) { return Run("STSReqCreateSubstrate", new Args().S(loc).S(substrate)); }
        /// <summary>작업자가 기판을 확인했음</summary>
        public long STSReqProceedSubstrate(string loc, string substrate, string read) { return Run("STSReqProceedSubstrate", new Args().S(loc).S(substrate).S(read)); }
        /// <summary>작업자가 기판을 확인하지 않음</summary>
        public long STSReqCancelSubstrate(string loc, string substrate) { return Run("STSReqCancelSubstrate", new Args().S(loc).S(substrate)); }
        /// <summary>장비에서 기판 등록을 지운다</summary>
        public long STSReqDeleteSubstrate(string loc, string substrate) { return Run("STSReqDeleteSubstrate", new Args().S(loc).S(substrate)); }
        /// <summary>OnSTSReqCreateSubstrate에 답한다</summary>
        public long STSRspCreateSubstrate(long msg, string loc, string substrate, long result, long errors, long[] codes, string[] texts) { return Run("STSRspCreateSubstrate", new Args().I(msg).S(loc).S(substrate).I(result).I(errors).Is(codes, errors).Ss(texts, errors)); }
        /// <summary>OnSTSReqCancelSubstrate에 답한다</summary>
        public long STSRspCancelSubstrate(long msg, string loc, string substrate, long result, long errors, long[] codes, string[] texts) { return Run("STSRspCancelSubstrate", new Args().I(msg).S(loc).S(substrate).I(result).I(errors).Is(codes, errors).Ss(texts, errors)); }
        /// <summary>OnSTSReqUpdateSubstrate에 답한다</summary>
        public long STSRspUpdateSubstrate(long msg, string loc, string substrate, long result, long errors, long[] codes, string[] texts) { return Run("STSRspUpdateSubstrate", new Args().I(msg).S(loc).S(substrate).I(result).I(errors).Is(codes, errors).Ss(texts, errors)); }
        /// <summary>OnSTSReqDeleteSubstrate에 답한다</summary>
        public long STSRspDeleteSubstrate(long msg, string loc, string substrate, long result) { return Run("STSRspDeleteSubstrate", new Args().I(msg).S(loc).S(substrate).I(result)); }
        /// <summary>index번째 기판의 번호</summary>
        public long GetSubstrateID(long obj, long index, ref string substrate) { List<object> r; long code = Run("GetSubstrateID", new Args().I(obj).I(index), out r); if (code == 0) { substrate = S(r, 0); } return code; }
        /// <summary>위치, 처리, 번호 확인 상태</summary>
        public long GetSubstrateState(long obj, long index, ref long transport, ref long processing, ref long reading) { List<object> r; long code = Run("GetSubstrateState", new Args().I(obj).I(index), out r); if (code == 0) { transport = I(r, 0); processing = I(r, 1); reading = I(r, 2); } return code; }
        /// <summary>있는 자리</summary>
        public long GetSubstrateLocID(long obj, long index, ref string loc) { List<object> r; long code = Run("GetSubstrateLocID", new Args().I(obj).I(index), out r); if (code == 0) { loc = S(r, 0); } return code; }
        /// <summary>연 것을 닫는다</summary>
        public long GetSubstrateClose(long obj) { return Run("GetSubstrateClose", new Args().I(obj)); }
        // ---- 메시지의 항목 하나하나 ----
        public long SetBinaryItem(long obj, byte value) { return SetItem("B", 1, obj, new byte[] { value }); }
        public long SetBinaryItem(long obj, byte[] values) { return SetItem("B", 1, obj, values); }
        public long GetBinaryItem(long obj, ref byte[] values) { return GetItem("B", 1, obj, ref values); }
        public long SetBoolItem(long obj, bool value) { return SetItem("BL", 1, obj, new bool[] { value }); }
        public long SetBoolItem(long obj, bool[] values) { return SetItem("BL", 1, obj, values); }
        public long GetBoolItem(long obj, ref bool[] values) { return GetItem("BL", 1, obj, ref values); }
        public long SetUint1Item(long obj, byte value) { return SetItem("U1", 1, obj, new byte[] { value }); }
        public long SetUint1Item(long obj, byte[] values) { return SetItem("U1", 1, obj, values); }
        public long GetUint1Item(long obj, ref byte[] values) { return GetItem("U1", 1, obj, ref values); }
        public long SetUint2Item(long obj, ushort value) { return SetItem("U2", 2, obj, new ushort[] { value }); }
        public long SetUint2Item(long obj, ushort[] values) { return SetItem("U2", 2, obj, values); }
        public long GetUint2Item(long obj, ref ushort[] values) { return GetItem("U2", 2, obj, ref values); }
        public long SetUint4Item(long obj, uint value) { return SetItem("U4", 4, obj, new uint[] { value }); }
        public long SetUint4Item(long obj, uint[] values) { return SetItem("U4", 4, obj, values); }
        public long GetUint4Item(long obj, ref uint[] values) { return GetItem("U4", 4, obj, ref values); }
        public long SetUint8Item(long obj, ulong value) { return SetItem("U8", 8, obj, new ulong[] { value }); }
        public long SetUint8Item(long obj, ulong[] values) { return SetItem("U8", 8, obj, values); }
        public long GetUint8Item(long obj, ref ulong[] values) { return GetItem("U8", 8, obj, ref values); }
        public long SetInt1Item(long obj, sbyte value) { return SetItem("I1", 1, obj, new sbyte[] { value }); }
        public long SetInt1Item(long obj, sbyte[] values) { return SetItem("I1", 1, obj, values); }
        public long GetInt1Item(long obj, ref sbyte[] values) { return GetItem("I1", 1, obj, ref values); }
        public long SetInt2Item(long obj, short value) { return SetItem("I2", 2, obj, new short[] { value }); }
        public long SetInt2Item(long obj, short[] values) { return SetItem("I2", 2, obj, values); }
        public long GetInt2Item(long obj, ref short[] values) { return GetItem("I2", 2, obj, ref values); }
        public long SetInt4Item(long obj, int value) { return SetItem("I4", 4, obj, new int[] { value }); }
        public long SetInt4Item(long obj, int[] values) { return SetItem("I4", 4, obj, values); }
        public long GetInt4Item(long obj, ref int[] values) { return GetItem("I4", 4, obj, ref values); }
        public long SetInt8Item(long obj, long value) { return SetItem("I8", 8, obj, new long[] { value }); }
        public long SetInt8Item(long obj, long[] values) { return SetItem("I8", 8, obj, values); }
        public long GetInt8Item(long obj, ref long[] values) { return GetItem("I8", 8, obj, ref values); }
        public long SetFloat4Item(long obj, float value) { return SetItem("F4", 4, obj, new float[] { value }); }
        public long SetFloat4Item(long obj, float[] values) { return SetItem("F4", 4, obj, values); }
        public long GetFloat4Item(long obj, ref float[] values) { return GetItem("F4", 4, obj, ref values); }
        public long SetFloat8Item(long obj, double value) { return SetItem("F8", 8, obj, new double[] { value }); }
        public long SetFloat8Item(long obj, double[] values) { return SetItem("F8", 8, obj, values); }
        public long GetFloat8Item(long obj, ref double[] values) { return GetItem("F8", 8, obj, ref values); }
        // </만들어진 부분: 함수>
        public long SetStringItem(long obj, string value) { return Run("SetText", new Args().I(obj).S(value)); }
        public long GetStringItem(long obj, ref string value) { List<object> r; long code = Run("GetText", new Args().I(obj), out r); if (code == 0) value = S(r, 0); return code; }
        /// <summary>메시지를 버린다. 보낸 메시지는 저절로 지워지므로 부르지 않아도 된다</summary>
        public long CloseObject(long obj) { return Run("CloseObject", new Args().I(obj)); }
        public long CloseObject() { return Run("CloseObject", new Args()); }
        long SetItem<T>(string type, int width, long obj, T[] v) { byte[] b = new byte[v == null ? 0 : v.Length * width]; if (b.Length > 0) Buffer.BlockCopy(v, 0, b, 0, b.Length); return Run("SetItem", new Args().I(obj).S(type).B(b, b.Length)); }
        long GetItem<T>(string type, int width, long obj, ref T[] v) { List<object> r; long code = Run("GetItem", new Args().I(obj).S(type), out r); if (code == 0) { byte[] b = B(r, 0); if (type == "BL") for (int i = 0; i < b.Length; i++) b[i] = (byte)(b[i] != 0 ? 1 : 0); T[] to = new T[b.Length / width]; Buffer.BlockCopy(b, 0, to, 0, b.Length); v = to; } return code; }

        // ================ GemDriver.dll과 주고받기 ================
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)] delegate void Notice(IntPtr x, IntPtr name, IntPtr args, IntPtr user);
        [DllImport("GemDriver.dll", CallingConvention = CallingConvention.Cdecl)] static extern IntPtr xgem_create(Notice cb, IntPtr user);
        [DllImport("GemDriver.dll", CallingConvention = CallingConvention.Cdecl)] static extern IntPtr xgem_call(IntPtr x, byte[] function, byte[] args);
        [DllImport("GemDriver.dll", CallingConvention = CallingConvention.Cdecl)] static extern void xgem_destroy(IntPtr x);
        [DllImport("GemDriver.dll", CallingConvention = CallingConvention.Cdecl)] static extern void gem_free(IntPtr text);
        static readonly Notice hook = Raised; static readonly Dictionary<long, WeakReference> all = new Dictionary<long, WeakReference>(); static long last;   // hook: DLL이 쥐고 있으므로 지워지면 안 된다
        readonly object life = new object(); IntPtr handle; long me; bool ended; volatile string wrong; volatile SynchronizationContext ui;

        bool Open()
        {
            lock (life)
            {
                if (handle != IntPtr.Zero) return true; if (ended) { wrong = "Dispose한 뒤에는 쓸 수 없습니다"; return false; }
                try { lock (all) { me = ++last; all[me] = new WeakReference(this); } handle = xgem_create(hook, new IntPtr(me)); wrong = handle == IntPtr.Zero ? "메모리 부족" : null; }
                catch (DllNotFoundException) { wrong = "GemDriver.dll을 찾을 수 없습니다. 실행 파일 옆에 두세요."; } catch (EntryPointNotFoundException) { wrong = "GemDriver.dll이 다른 파일이거나 오래된 것입니다."; } catch (BadImageFormatException) { wrong = "GemDriver.dll의 비트 수가 이 프로그램과 다릅니다. 이 프로그램은 " + IntPtr.Size * 8 + "비트입니다."; }
                if (handle == IntPtr.Zero) lock (all) all.Remove(me); return handle != IntPtr.Zero;
            }
        }
        /// <summary>프로그램을 끝낼 때 부른다. Stop과 Close도 여기서 한다</summary>
        public void Dispose() { Dispose(true); GC.SuppressFinalize(this); }
        ~XGemNet() { Dispose(false); }
        protected virtual void Dispose(bool disposing) { IntPtr h; lock (life) { h = handle; handle = IntPtr.Zero; ended = true; } if (h == IntPtr.Zero) return; lock (all) all.Remove(me); xgem_destroy(h); }

        long Run(string name, Args a) { List<object> r; return Run(name, a, out r); }
        long Run(string name, Args a, out List<object> r)
        {
            r = null; if (a.Bad) { wrong = name + ": 배열이 개수보다 짧습니다"; return -10007; } if (!Open()) return -10034; if (name == "Initialize" || (name == "Start" && ui == null)) ui = SynchronizationContext.Current; wrong = null; return Ask(name, a.ToString(), out r);
        }
        long Ask(string name, string args, out List<object> r)
        {
            r = null; IntPtr p = xgem_call(handle, Bytes(name), Bytes(args)); GC.KeepAlive(this); if (p == IntPtr.Zero) { wrong = "메모리 부족"; return -10034; } string s; try { s = Read(p); } finally { gem_free(p); }
            Dictionary<string, object> d = new Reader(s).Value() as Dictionary<string, object>; if (d == null) return -10034; r = d["out"] as List<object>; return Number(d["ret"]);
        }
        static void Raised(IntPtr x, IntPtr name, IntPtr args, IntPtr user)
        {
            WeakReference w; lock (all) if (!all.TryGetValue(user.ToInt64(), out w)) return; XGemNet g = w.Target as XGemNet; if (g == null) return; string n = Read(name); List<object> a = new Reader(Read(args)).Value() as List<object>;
            SynchronizationContext c = g.ui; if (c == null) { g.Fire(n, a); return; } try { c.Post(delegate { if (g.handle != IntPtr.Zero) g.Fire(n, a); }, null); } catch (Exception) { } // 화면이 이미 닫혔으면 보낼 곳이 없다
        }
        void Fire(string name, List<object> a)
        {
            switch (name)
            {
                // <만들어진 부분: 이벤트 부르기>
                case "OnXGemStateEvent": { OnXGemStateEvent h = this.OnXGemStateEvent; if (h != null) h(I(a, 0)); return; }
                case "OnGEMCommStateChanged": { OnGEMCommStateChanged h = this.OnGEMCommStateChanged; if (h != null) h(I(a, 0)); return; }
                case "OnGEMErrorEvent": { OnGEMErrorEvent h = this.OnGEMErrorEvent; if (h != null) h(S(a, 0), I(a, 1)); return; }
                case "OnGEMControlStateChanged": { OnGEMControlStateChanged h = this.OnGEMControlStateChanged; if (h != null) h(I(a, 0)); return; }
                case "OnGEMReqOffline": { OnGEMReqOffline h = this.OnGEMReqOffline; if (h != null) h(I(a, 0), I(a, 1), I(a, 2)); return; }
                case "OnGEMReqOnline": { OnGEMReqOnline h = this.OnGEMReqOnline; if (h != null) h(I(a, 0), I(a, 1), I(a, 2)); return; }
                case "OnGEMSpoolStateChanged": { OnGEMSpoolStateChanged h = this.OnGEMSpoolStateChanged; if (h != null) h(I(a, 0), I(a, 1), I(a, 2), S(a, 3), I(a, 4), I(a, 5), I(a, 6), I(a, 7)); return; }
                case "OnGEMNotifyPerformanceWarning": { OnGEMNotifyPerformanceWarning h = this.OnGEMNotifyPerformanceWarning; if (h != null) h(I(a, 0)); return; }
                case "OnGEMReqChangeECV": { OnGEMReqChangeECV h = this.OnGEMReqChangeECV; if (h != null) h(I(a, 0), I(a, 1), Is(a, 2), Ss(a, 3)); return; }
                case "OnGEMECVChanged": { OnGEMECVChanged h = this.OnGEMECVChanged; if (h != null) h(I(a, 0), Is(a, 1), Ss(a, 2)); return; }
                case "OnGEMRspAllECInfo": { OnGEMRspAllECInfo h = this.OnGEMRspAllECInfo; if (h != null) h(I(a, 0), Is(a, 1), Ss(a, 2), Ss(a, 3), Ss(a, 4), Ss(a, 5), Ss(a, 6), Ss(a, 7)); return; }
                case "OnGEMReqRemoteCommand": { OnGEMReqRemoteCommand h = this.OnGEMReqRemoteCommand; if (h != null) h(I(a, 0), S(a, 1), I(a, 2), Ss(a, 3), Ss(a, 4)); return; }
                case "OnGEMTerminalMessage": { OnGEMTerminalMessage h = this.OnGEMTerminalMessage; if (h != null) h(I(a, 0), S(a, 1)); return; }
                case "OnGEMTerminalMultiMessage": { OnGEMTerminalMultiMessage h = this.OnGEMTerminalMultiMessage; if (h != null) h(I(a, 0), I(a, 1), Ss(a, 2)); return; }
                case "OnGEMReqGetDateTime": { OnGEMReqGetDateTime h = this.OnGEMReqGetDateTime; if (h != null) h(I(a, 0)); return; }
                case "OnGEMRspGetDateTime": { OnGEMRspGetDateTime h = this.OnGEMRspGetDateTime; if (h != null) h(S(a, 0)); return; }
                case "OnGEMReqDateTime": { OnGEMReqDateTime h = this.OnGEMReqDateTime; if (h != null) h(I(a, 0), S(a, 1)); return; }
                case "OnGEMRspLoopback": { OnGEMRspLoopback h = this.OnGEMRspLoopback; if (h != null) h(I(a, 0), Is(a, 1)); return; }
                case "OnGEMReqPPLoadInquire": { OnGEMReqPPLoadInquire h = this.OnGEMReqPPLoadInquire; if (h != null) h(I(a, 0), S(a, 1), I(a, 2)); return; }
                case "OnGEMRspPPLoadInquire": { OnGEMRspPPLoadInquire h = this.OnGEMRspPPLoadInquire; if (h != null) h(S(a, 0), I(a, 1)); return; }
                case "OnGEMReqPPSend": { OnGEMReqPPSend h = this.OnGEMReqPPSend; if (h != null) h(I(a, 0), S(a, 1), I(a, 2), B(a, 3)); return; }
                case "OnGEMRspPPSend": { OnGEMRspPPSend h = this.OnGEMRspPPSend; if (h != null) h(S(a, 0), I(a, 1)); return; }
                case "OnGEMReqPP": { OnGEMReqPP h = this.OnGEMReqPP; if (h != null) h(I(a, 0), S(a, 1)); return; }
                case "OnGEMRspPP": { OnGEMRspPP h = this.OnGEMRspPP; if (h != null) h(S(a, 0), I(a, 1), B(a, 2)); return; }
                case "OnGEMReqPPDelete": { OnGEMReqPPDelete h = this.OnGEMReqPPDelete; if (h != null) h(I(a, 0), I(a, 1), Ss(a, 2)); return; }
                case "OnGEMReqPPList": { OnGEMReqPPList h = this.OnGEMReqPPList; if (h != null) h(I(a, 0)); return; }
                case "OnGEMReqPPFmtSend": { OnGEMReqPPFmtSend h = this.OnGEMReqPPFmtSend; if (h != null) h(I(a, 0), S(a, 1), S(a, 2), S(a, 3), I(a, 4), Ss(a, 5), Is(a, 6), Ss(a, 7)); return; }
                case "OnGEMReqPPFmtSend2": { OnGEMReqPPFmtSend2 h = this.OnGEMReqPPFmtSend2; if (h != null) h(I(a, 0), S(a, 1), S(a, 2), S(a, 3), I(a, 4), Ss(a, 5), Is(a, 6), Ss(a, 7), Ss(a, 8)); return; }
                case "OnGEMRspPPFmtSend": { OnGEMRspPPFmtSend h = this.OnGEMRspPPFmtSend; if (h != null) h(S(a, 0), I(a, 1)); return; }
                case "OnGEMReqPPFmt": { OnGEMReqPPFmt h = this.OnGEMReqPPFmt; if (h != null) h(I(a, 0), S(a, 1)); return; }
                case "OnGEMRspPPFmt": { OnGEMRspPPFmt h = this.OnGEMRspPPFmt; if (h != null) h(S(a, 0), S(a, 1), S(a, 2), I(a, 3), Ss(a, 4), Is(a, 5), Ss(a, 6)); return; }
                case "OnGEMRspPPFmt2": { OnGEMRspPPFmt2 h = this.OnGEMRspPPFmt2; if (h != null) h(S(a, 0), S(a, 1), S(a, 2), I(a, 3), Ss(a, 4), Is(a, 5), Ss(a, 6), Ss(a, 7)); return; }
                case "OnGEMRspPPFmtVerification": { OnGEMRspPPFmtVerification h = this.OnGEMRspPPFmtVerification; if (h != null) h(S(a, 0), I(a, 1)); return; }
                case "OnGEMReqPPSendEx": { OnGEMReqPPSendEx h = this.OnGEMReqPPSendEx; if (h != null) h(I(a, 0), S(a, 1), S(a, 2)); return; }
                case "OnGEMRspPPSendEx": { OnGEMRspPPSendEx h = this.OnGEMRspPPSendEx; if (h != null) h(S(a, 0), S(a, 1), I(a, 2)); return; }
                case "OnGEMReqPPEx": { OnGEMReqPPEx h = this.OnGEMReqPPEx; if (h != null) h(I(a, 0), S(a, 1), S(a, 2)); return; }
                case "OnGEMRspPPEx": { OnGEMRspPPEx h = this.OnGEMRspPPEx; if (h != null) h(S(a, 0), S(a, 1)); return; }
                case "OnSECSMessageReceived": { OnSECSMessageReceived h = this.OnSECSMessageReceived; if (h != null) h(I(a, 0), I(a, 1), I(a, 2), I(a, 3)); return; }
                case "OnGEMSecondaryMsgReceived": { OnGEMSecondaryMsgReceived h = this.OnGEMSecondaryMsgReceived; if (h != null) h(I(a, 0), I(a, 1), I(a, 2), S(a, 3), S(a, 4), S(a, 5)); return; }
                case "OnCMSTransferStateChanged": { OnCMSTransferStateChanged h = this.OnCMSTransferStateChanged; if (h != null) h(S(a, 0), I(a, 1)); return; }
                case "OnCMSAccessModeStateChanged": { OnCMSAccessModeStateChanged h = this.OnCMSAccessModeStateChanged; if (h != null) h(S(a, 0), I(a, 1)); return; }
                case "OnCMSReservationStateChanged": { OnCMSReservationStateChanged h = this.OnCMSReservationStateChanged; if (h != null) h(S(a, 0), I(a, 1)); return; }
                case "OnCMSAssociationStateChanged": { OnCMSAssociationStateChanged h = this.OnCMSAssociationStateChanged; if (h != null) h(S(a, 0), I(a, 1)); return; }
                case "OnCMSCarrierIDStatusChanged": { OnCMSCarrierIDStatusChanged h = this.OnCMSCarrierIDStatusChanged; if (h != null) h(S(a, 0), I(a, 1), S(a, 2)); return; }
                case "OnCMSSlotMapStatusChanged": { OnCMSSlotMapStatusChanged h = this.OnCMSSlotMapStatusChanged; if (h != null) h(S(a, 0), I(a, 1), S(a, 2)); return; }
                case "OnCMSCarrierAccessStatusChanged": { OnCMSCarrierAccessStatusChanged h = this.OnCMSCarrierAccessStatusChanged; if (h != null) h(S(a, 0), I(a, 1), S(a, 2)); return; }
                case "OnCMSCarrierVerifySucceeded": { OnCMSCarrierVerifySucceeded h = this.OnCMSCarrierVerifySucceeded; if (h != null) h(I(a, 0), S(a, 1), S(a, 2), S(a, 3), I(a, 4), Ss(a, 5), Ss(a, 6), S(a, 7)); return; }
                case "OnCMSCarrierVerifyFailed": { OnCMSCarrierVerifyFailed h = this.OnCMSCarrierVerifyFailed; if (h != null) h(I(a, 0), S(a, 1), S(a, 2), I(a, 3)); return; }
                case "OnCMSCarrierIDVerifyDisplay": { OnCMSCarrierIDVerifyDisplay h = this.OnCMSCarrierIDVerifyDisplay; if (h != null) h(S(a, 0), S(a, 1), I(a, 2), I(a, 3)); return; }
                case "OnCMSSlotMapVerifyDisplay": { OnCMSSlotMapVerifyDisplay h = this.OnCMSSlotMapVerifyDisplay; if (h != null) h(S(a, 0), S(a, 1), I(a, 2), S(a, 3), S(a, 4), I(a, 5)); return; }
                case "OnCMSCarrierDeleted": { OnCMSCarrierDeleted h = this.OnCMSCarrierDeleted; if (h != null) h(S(a, 0)); return; }
                case "OnCMSCarrierReCreated": { OnCMSCarrierReCreated h = this.OnCMSCarrierReCreated; if (h != null) h(S(a, 0), S(a, 1)); return; }
                case "OnCMSCarrierInStart": { OnCMSCarrierInStart h = this.OnCMSCarrierInStart; if (h != null) h(S(a, 0), S(a, 1)); return; }
                case "OnCMSSubstrateCountChanged": { OnCMSSubstrateCountChanged h = this.OnCMSSubstrateCountChanged; if (h != null) h(S(a, 0), I(a, 1)); return; }
                case "OnCMSUsageChanged": { OnCMSUsageChanged h = this.OnCMSUsageChanged; if (h != null) h(S(a, 0), S(a, 1)); return; }
                case "OnCMSCancelAllCarrierOut": { OnCMSCancelAllCarrierOut h = this.OnCMSCancelAllCarrierOut; if (h != null) h(); return; }
                case "OnCMSServiceReceived": { OnCMSServiceReceived h = this.OnCMSServiceReceived; if (h != null) h(I(a, 0), S(a, 1), S(a, 2), S(a, 3), I(a, 4), Ss(a, 5), Ss(a, 6), S(a, 7)); return; }
                case "OnCMSReqCancelCarrier": { OnCMSReqCancelCarrier h = this.OnCMSReqCancelCarrier; if (h != null) h(I(a, 0), S(a, 1), S(a, 2)); return; }
                case "OnCMSReqCancelCarrierAtPort": { OnCMSReqCancelCarrierAtPort h = this.OnCMSReqCancelCarrierAtPort; if (h != null) h(I(a, 0), S(a, 1)); return; }
                case "OnCMSReqCancelCarrierOut": { OnCMSReqCancelCarrierOut h = this.OnCMSReqCancelCarrierOut; if (h != null) h(I(a, 0), S(a, 1)); return; }
                case "OnCMSReqCarrierIn": { OnCMSReqCarrierIn h = this.OnCMSReqCarrierIn; if (h != null) h(I(a, 0), S(a, 1), S(a, 2)); return; }
                case "OnCMSReqCarrierOut": { OnCMSReqCarrierOut h = this.OnCMSReqCarrierOut; if (h != null) h(I(a, 0), S(a, 1), S(a, 2)); return; }
                case "OnCMSReqCarrierRelease": { OnCMSReqCarrierRelease h = this.OnCMSReqCarrierRelease; if (h != null) h(I(a, 0), S(a, 1), S(a, 2)); return; }
                case "OnCMSReqChangeAccess": { OnCMSReqChangeAccess h = this.OnCMSReqChangeAccess; if (h != null) h(I(a, 0), I(a, 1), I(a, 2), Ss(a, 3)); return; }
                case "OnCMSReqChangeServiceStatus": { OnCMSReqChangeServiceStatus h = this.OnCMSReqChangeServiceStatus; if (h != null) h(I(a, 0), S(a, 1), I(a, 2)); return; }
                case "OnCMSReqCarrierTagReadData": { OnCMSReqCarrierTagReadData h = this.OnCMSReqCarrierTagReadData; if (h != null) h(I(a, 0), S(a, 1), S(a, 2), S(a, 3), I(a, 4)); return; }
                case "OnCMSReqCarrierTagWriteData": { OnCMSReqCarrierTagWriteData h = this.OnCMSReqCarrierTagWriteData; if (h != null) h(I(a, 0), S(a, 1), S(a, 2), S(a, 3), I(a, 4), S(a, 5)); return; }
                case "OnCMSRspBind": { OnCMSRspBind h = this.OnCMSRspBind; if (h != null) h(S(a, 0), S(a, 1), I(a, 2)); return; }
                case "OnCMSRspCancelBind": { OnCMSRspCancelBind h = this.OnCMSRspCancelBind; if (h != null) h(S(a, 0), S(a, 1), I(a, 2)); return; }
                case "OnCMSRspProceedCarrier": { OnCMSRspProceedCarrier h = this.OnCMSRspProceedCarrier; if (h != null) h(S(a, 0), S(a, 1), I(a, 2), Ss(a, 3), Ss(a, 4), S(a, 5), I(a, 6)); return; }
                case "OnCMSRspCancelCarrier": { OnCMSRspCancelCarrier h = this.OnCMSRspCancelCarrier; if (h != null) h(S(a, 0), S(a, 1), I(a, 2)); return; }
                case "OnCMSRspCarrierIn": { OnCMSRspCarrierIn h = this.OnCMSRspCarrierIn; if (h != null) h(S(a, 0), S(a, 1), I(a, 2)); return; }
                case "OnCMSRspCarrierReCreate": { OnCMSRspCarrierReCreate h = this.OnCMSRspCarrierReCreate; if (h != null) h(S(a, 0), S(a, 1), I(a, 2)); return; }
                case "OnCMSRspChangeServiceStatus": { OnCMSRspChangeServiceStatus h = this.OnCMSRspChangeServiceStatus; if (h != null) h(S(a, 0), I(a, 1), I(a, 2)); return; }
                case "OnCMSRspChangeAccess": { OnCMSRspChangeAccess h = this.OnCMSRspChangeAccess; if (h != null) h(I(a, 0), S(a, 1), I(a, 2)); return; }
                case "OnPJReqVerify": { OnPJReqVerify h = this.OnPJReqVerify; if (h != null) h(I(a, 0), I(a, 1), Ss(a, 2), Is(a, 3), Is(a, 4), Is(a, 5), Is(a, 6), Ss(a, 7), Ss(a, 8), Is(a, 9), Ss(a, 10), Is(a, 11), Ss(a, 12), Ss(a, 13)); return; }
                case "OnPJCreated": { OnPJCreated h = this.OnPJCreated; if (h != null) h(S(a, 0), I(a, 1), I(a, 2), I(a, 3), I(a, 4), Ss(a, 5), Ss(a, 6), I(a, 7), S(a, 8), I(a, 9), Ss(a, 10), Ss(a, 11)); return; }
                case "OnPJStateChanged": { OnPJStateChanged h = this.OnPJStateChanged; if (h != null) h(S(a, 0), I(a, 1)); return; }
                case "OnPJSettingUpStart": { OnPJSettingUpStart h = this.OnPJSettingUpStart; if (h != null) h(S(a, 0)); return; }
                case "OnPJManualStartDisplay": { OnPJManualStartDisplay h = this.OnPJManualStartDisplay; if (h != null) h(S(a, 0)); return; }
                case "OnPJDeleted": { OnPJDeleted h = this.OnPJDeleted; if (h != null) h(S(a, 0)); return; }
                case "OnPJReqCommand": { OnPJReqCommand h = this.OnPJReqCommand; if (h != null) h(I(a, 0), S(a, 1), I(a, 2)); return; }
                case "OnPJReqSetRecipeVariable": { OnPJReqSetRecipeVariable h = this.OnPJReqSetRecipeVariable; if (h != null) h(I(a, 0), S(a, 1), I(a, 2), Ss(a, 3), Ss(a, 4)); return; }
                case "OnPJReqSetStartMethod": { OnPJReqSetStartMethod h = this.OnPJReqSetStartMethod; if (h != null) h(I(a, 0), I(a, 1), Ss(a, 2), I(a, 3)); return; }
                case "OnPJReqSetMtrlOrder": { OnPJReqSetMtrlOrder h = this.OnPJReqSetMtrlOrder; if (h != null) h(I(a, 0), I(a, 1)); return; }
                case "OnPJRspCreate": { OnPJRspCreate h = this.OnPJRspCreate; if (h != null) h(S(a, 0), I(a, 1)); return; }
                case "OnPJRspCommand": { OnPJRspCommand h = this.OnPJRspCommand; if (h != null) h(S(a, 0), I(a, 1), I(a, 2)); return; }
                case "OnPJRspGetJob": { OnPJRspGetJob h = this.OnPJRspGetJob; if (h != null) h(S(a, 0), I(a, 1), I(a, 2), I(a, 3), I(a, 4), Ss(a, 5), Ss(a, 6), I(a, 7), S(a, 8), I(a, 9), Ss(a, 10), Ss(a, 11)); return; }
                case "OnPJRspGetAllJobID": { OnPJRspGetAllJobID h = this.OnPJRspGetAllJobID; if (h != null) h(I(a, 0), Ss(a, 1)); return; }
                case "OnCJCreated": { OnCJCreated h = this.OnCJCreated; if (h != null) h(S(a, 0), I(a, 1), I(a, 2), Ss(a, 3)); return; }
                case "OnCJStateChanged": { OnCJStateChanged h = this.OnCJStateChanged; if (h != null) h(S(a, 0), I(a, 1)); return; }
                case "OnCJManualStartDisplay": { OnCJManualStartDisplay h = this.OnCJManualStartDisplay; if (h != null) h(S(a, 0)); return; }
                case "OnCJDeleted": { OnCJDeleted h = this.OnCJDeleted; if (h != null) h(S(a, 0)); return; }
                case "OnCJHOQJobChanged": { OnCJHOQJobChanged h = this.OnCJHOQJobChanged; if (h != null) h(S(a, 0)); return; }
                case "OnCJReqVerify": { OnCJReqVerify h = this.OnCJReqVerify; if (h != null) h(I(a, 0), S(a, 1), I(a, 2), Ss(a, 3), I(a, 4), Ss(a, 5), I(a, 6), I(a, 7)); return; }
                case "OnCJReqCommand": { OnCJReqCommand h = this.OnCJReqCommand; if (h != null) h(I(a, 0), S(a, 1), I(a, 2)); return; }
                case "OnCJRspCreate": { OnCJRspCreate h = this.OnCJRspCreate; if (h != null) h(S(a, 0), I(a, 1)); return; }
                case "OnCJRspCommand": { OnCJRspCommand h = this.OnCJRspCommand; if (h != null) h(S(a, 0), I(a, 1), I(a, 2)); return; }
                case "OnCJRspSelect": { OnCJRspSelect h = this.OnCJRspSelect; if (h != null) h(S(a, 0), I(a, 1)); return; }
                case "OnCJRspHOQJob": { OnCJRspHOQJob h = this.OnCJRspHOQJob; if (h != null) h(S(a, 0), I(a, 1)); return; }
                case "OnCJGetHOQJob": { OnCJGetHOQJob h = this.OnCJGetHOQJob; if (h != null) h(S(a, 0)); return; }
                case "OnCJRspGetJob": { OnCJRspGetJob h = this.OnCJRspGetJob; if (h != null) h(S(a, 0), I(a, 1), I(a, 2), Ss(a, 3), I(a, 4)); return; }
                case "OnCJRspGetAllJobID": { OnCJRspGetAllJobID h = this.OnCJRspGetAllJobID; if (h != null) h(I(a, 0), Ss(a, 1)); return; }
                case "OnSTSSubstLocStateChanged": { OnSTSSubstLocStateChanged h = this.OnSTSSubstLocStateChanged; if (h != null) h(S(a, 0), I(a, 1)); return; }
                case "OnSTSBatchLocStateChanged": { OnSTSBatchLocStateChanged h = this.OnSTSBatchLocStateChanged; if (h != null) h(S(a, 0), I(a, 1)); return; }
                case "OnSTSTransportChanged": { OnSTSTransportChanged h = this.OnSTSTransportChanged; if (h != null) h(S(a, 0), S(a, 1), I(a, 2)); return; }
                case "OnSTSProcessingChanged": { OnSTSProcessingChanged h = this.OnSTSProcessingChanged; if (h != null) h(S(a, 0), S(a, 1), I(a, 2)); return; }
                case "OnSTSReadingChanged": { OnSTSReadingChanged h = this.OnSTSReadingChanged; if (h != null) h(S(a, 0), S(a, 1), I(a, 2)); return; }
                case "OnSTSSubstrateCreated": { OnSTSSubstrateCreated h = this.OnSTSSubstrateCreated; if (h != null) h(S(a, 0), S(a, 1), I(a, 2), I(a, 3), I(a, 4)); return; }
                case "OnSTSSubstrateDeleted": { OnSTSSubstrateDeleted h = this.OnSTSSubstrateDeleted; if (h != null) h(S(a, 0)); return; }
                case "OnSTSConfirmSucceeded": { OnSTSConfirmSucceeded h = this.OnSTSConfirmSucceeded; if (h != null) h(S(a, 0), S(a, 1), S(a, 2)); return; }
                case "OnSTSConfirmFailed": { OnSTSConfirmFailed h = this.OnSTSConfirmFailed; if (h != null) h(S(a, 0), S(a, 1)); return; }
                case "OnSTSConfirmDisplay": { OnSTSConfirmDisplay h = this.OnSTSConfirmDisplay; if (h != null) h(S(a, 0), S(a, 1), S(a, 2)); return; }
                case "OnSTSReqCreateSubstrate": { OnSTSReqCreateSubstrate h = this.OnSTSReqCreateSubstrate; if (h != null) h(I(a, 0), S(a, 1), S(a, 2)); return; }
                case "OnSTSReqCancelSubstrate": { OnSTSReqCancelSubstrate h = this.OnSTSReqCancelSubstrate; if (h != null) h(I(a, 0), S(a, 1), S(a, 2)); return; }
                case "OnSTSReqUpdateSubstrate": { OnSTSReqUpdateSubstrate h = this.OnSTSReqUpdateSubstrate; if (h != null) h(I(a, 0), S(a, 1), S(a, 2), I(a, 3), I(a, 4), I(a, 5)); return; }
                case "OnSTSReqDeleteSubstrate": { OnSTSReqDeleteSubstrate h = this.OnSTSReqDeleteSubstrate; if (h != null) h(I(a, 0), S(a, 1), S(a, 2)); return; }
                case "OnSTSRspCreateSubstrate": { OnSTSRspCreateSubstrate h = this.OnSTSRspCreateSubstrate; if (h != null) h(S(a, 0), S(a, 1), I(a, 2)); return; }
                case "OnSTSRspCancelSubstrate": { OnSTSRspCancelSubstrate h = this.OnSTSRspCancelSubstrate; if (h != null) h(S(a, 0), S(a, 1), I(a, 2)); return; }
                case "OnSTSRspDeleteSubstrate": { OnSTSRspDeleteSubstrate h = this.OnSTSRspDeleteSubstrate; if (h != null) h(S(a, 0), S(a, 1), I(a, 2)); return; }
                // </만들어진 부분: 이벤트 부르기>
            }
        }

        static byte[] Bytes(string s) { return Encoding.UTF8.GetBytes(s + "\0"); }
        static string Read(IntPtr p) { int n = 0; while (Marshal.ReadByte(p, n) != 0) n++; byte[] b = new byte[n]; Marshal.Copy(p, b, 0, n); return Encoding.UTF8.GetString(b); }
        static long Number(object o) { string s = o as string; decimal d; return s != null && decimal.TryParse(s, NumberStyles.Float, CultureInfo.InvariantCulture, out d) ? (long)d : o is bool && (bool)o ? 1 : 0; }
        static long I(List<object> a, int n) { return Number(a[n]); }
        static string S(List<object> a, int n) { return a[n] as string ?? ""; }
        static long[] Is(List<object> a, int n) { List<object> v = a[n] as List<object>; long[] r = new long[v == null ? 0 : v.Count]; for (int i = 0; i < r.Length; i++) r[i] = Number(v[i]); return r; }
        static string[] Ss(List<object> a, int n) { List<object> v = a[n] as List<object>; string[] r = new string[v == null ? 0 : v.Count]; for (int i = 0; i < r.Length; i++) r[i] = v[i] as string ?? ""; return r; }
        static byte[] B(List<object> a, int n) { return Convert.FromBase64String(S(a, n)); }
        static void Fill(List<object> a, int n, string[] to) { string[] v = Ss(a, n); if (to != null) Array.Copy(v, to, Math.Min(v.Length, to.Length)); }
        static long Total(long[] v) { long n = 0; if (v != null) foreach (long x in v) n += x; return n; }

        sealed class Args // 함수에 줄 인자를 JSON 배열로 적는다
        {
            readonly StringBuilder t = new StringBuilder("["); public bool Bad;
            void Next() { if (t.Length > 1) t.Append(','); }
            bool Short(Array v, long n) { if (n >= 0 && n <= (v == null ? 0 : v.Length)) return false; Bad = true; return true; }
            void Text(string s) { t.Append('"'); foreach (char c in s ?? "") if (c == '"' || c == '\\') t.Append('\\').Append(c); else if (c < ' ') t.Append("\\u").Append(((int)c).ToString("x4")); else t.Append(c); t.Append('"'); }
            public Args I(long v) { Next(); t.Append(v.ToString(CultureInfo.InvariantCulture)); return this; }
            public Args S(string v) { Next(); Text(v); return this; }
            public Args Is(long[] v, long n) { if (Short(v, n)) return this; Next(); t.Append('['); for (long i = 0; i < n; i++) { if (i > 0) t.Append(','); t.Append(v[i].ToString(CultureInfo.InvariantCulture)); } t.Append(']'); return this; }
            public Args Ss(string[] v, long n) { if (Short(v, n)) return this; Next(); t.Append('['); for (long i = 0; i < n; i++) { if (i > 0) t.Append(','); Text(v[i]); } t.Append(']'); return this; }
            public Args B(byte[] v, long n) { if (Short(v, n)) return this; Next(); t.Append('"').Append(n == 0 ? "" : Convert.ToBase64String(v, 0, (int)n)).Append('"'); return this; }
            public override string ToString() { return t + "]"; }
        }
        sealed class Reader // JSON 읽기. 숫자는 글자 그대로 둔다
        {
            readonly string s; int i; public Reader(string text) { s = text; }
            char Next() { while (i < s.Length && s[i] <= ' ') i++; return i < s.Length ? s[i] : '\0'; }
            public object Value()
            {
                char c = Next(); if (c == '"') return Text(); if (c == '[') { List<object> a = new List<object>(); i++; while (Next() != ']') { if (i >= s.Length) return a; a.Add(Value()); if (Next() == ',') i++; } i++; return a; }
                if (c == '{') { Dictionary<string, object> d = new Dictionary<string, object>(); i++; while (Next() != '}') { if (i >= s.Length) return d; string k = Text(); if (Next() == ':') i++; d[k] = Value(); if (Next() == ',') i++; } i++; return d; }
                int b = i; while (i < s.Length && ",]} \r\n\t".IndexOf(s[i]) < 0) i++; string w = s.Substring(b, i - b); if (w == "true") return true; if (w == "false") return false; if (w == "null") return null; if (w == "") i++; return w;
            }
            string Text()
            {
                StringBuilder t = new StringBuilder(); i++; while (i < s.Length && s[i] != '"') { char c = s[i++]; if (c != '\\' || i >= s.Length) { t.Append(c); continue; } c = s[i++]; if (c == 'u' && i + 4 <= s.Length) { t.Append((char)int.Parse(s.Substring(i, 4), NumberStyles.HexNumber, CultureInfo.InvariantCulture)); i += 4; } else t.Append(c == 'n' ? '\n' : c == 'r' ? '\r' : c == 't' ? '\t' : c == 'b' ? '\b' : c == 'f' ? '\f' : c); } i++; return t.ToString();
            }
        }
    }
}
