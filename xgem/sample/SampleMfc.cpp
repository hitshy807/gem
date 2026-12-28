// XGEM을 쓰던 VC++(MFC) 대화상자 모양으로 만든 예제: xgem_sample_mfc.exe [설정 파일]   안 주면 실행 파일 옆의 Eq.cfg
// XGEM과 다른 것은 아래 '다른 곳'이라고 적은 세 군데뿐이다. 클래스, 함수, 이벤트의 이름과 인자는 XGEM 그대로다.
#include <afxwin.h>
#include <map>
#include <vector>
#include "../XGem.h"          // 다른 곳 1. 프로젝트에 있던 XGem.h를 이 파일로 바꾸고 #include "xgemlib.h"는 지운다

class CEqSampleDlg : public CDialog
{
public:
    CXGem m_XGem;             // 다른 곳 2. 대화상자의 XGEM 컨트롤을 지우고, DoDataExchange의 DDX_Control(pDX, IDC_EXGEMCTRL1, m_XGem); 줄도 지운다
    CString m_strCfg; CListBox m_list; std::map<CString, std::vector<BYTE> > m_recipes; // 예제라서 메모리에만 둔다
    CEqSampleDlg(const CString& cfg) : m_strCfg(cfg)
    {
        ZeroMemory(&m_tpl, sizeof(m_tpl)); m_tpl.t.style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE | DS_MODALFRAME | DS_CENTER; m_tpl.t.cx = 320; m_tpl.t.cy = 180; InitModalIndirect(&m_tpl.t); // 리소스 파일 없이 만드는 빈 대화상자
    }

protected:
    struct { DLGTEMPLATE t; WORD menu, cls, title; } m_tpl;
    void AddLog(const CString& s) { m_list.SetCurSel(m_list.AddString(s)); }
    BOOL Check(LPCTSTR name, long nReturn)
    {
        CString s; if (nReturn == 0) s.Format(_T("%s 성공"), name); else s.Format(_T("%s 실패 %ld %s"), name, nReturn, (LPCTSTR)CString(m_XGem.LastError().c_str())); // LastError는 XGEM에 없는 것. 실패한 까닭을 글로 알려 준다
        AddLog(s); return nReturn == 0;
    }

    // ---- 켜고 끄기 ----
    virtual BOOL OnInitDialog()
    {
        CDialog::OnInitDialog(); SetWindowText(_T("XGEM 이름으로 쓰는 예제 (MFC)")); CRect r; GetClientRect(&r); m_list.Create(WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOINTEGRALHEIGHT, r, this, 1000); m_list.SetFont(GetFont());
        // 다른 곳 3. ON_EVENT(CEqSampleDlg, IDC_EXGEMCTRL1, 번호, OnXGemStateEventExgemctrl1, VTS_I4) 같은 줄을 아래처럼 바꾼다. Initialize보다 먼저 부른다
        m_XGem.OnXGemStateEvent(this, &CEqSampleDlg::OnXGemStateEventExgemctrl1);
        m_XGem.OnGEMControlStateChanged(this, &CEqSampleDlg::OnGEMControlStateChangedExgemctrl1);
        m_XGem.OnGEMReqRemoteCommand(this, &CEqSampleDlg::OnGEMReqRemoteCommandExgemctrl1);
        m_XGem.OnGEMTerminalMessage(this, &CEqSampleDlg::OnGEMTerminalMessageExgemctrl1);
        m_XGem.OnGEMReqChangeECV(this, &CEqSampleDlg::OnGEMReqChangeECVExgemctrl1);
        m_XGem.OnGEMReqDateTime(this, &CEqSampleDlg::OnGEMReqDateTimeExgemctrl1);
        m_XGem.OnGEMReqPPLoadInquire(this, &CEqSampleDlg::OnGEMReqPPLoadInquireExgemctrl1);
        m_XGem.OnGEMReqPPSend(this, &CEqSampleDlg::OnGEMReqPPSendExgemctrl1);
        m_XGem.OnGEMReqPP(this, &CEqSampleDlg::OnGEMReqPPExgemctrl1);
        m_XGem.OnGEMReqPPDelete(this, &CEqSampleDlg::OnGEMReqPPDeleteExgemctrl1);
        m_XGem.OnGEMReqPPList(this, &CEqSampleDlg::OnGEMReqPPListExgemctrl1);
        if (Check(_T("Initialize"), m_XGem.Initialize(m_strCfg))) Check(_T("Start"), m_XGem.Start()); return TRUE;
    }
    virtual void OnOK() {}   // Enter로 창이 닫히지 않게
    afx_msg void OnDestroy() { m_XGem.Stop(); m_XGem.Close(); CDialog::OnDestroy(); }
    void OnXGemStateEventExgemctrl1(long nState) { CString s; s.Format(_T("드라이버 상태 %ld"), nState); AddLog(s); if (nState == 4) Check(_T("GEMSetEstablish"), m_XGem.GEMSetEstablish(1)); } // 4가 되면 서버와 통신을 켠다
    void OnGEMControlStateChangedExgemctrl1(long nState) { CString s; s.Format(_T("제어 상태 %ld"), nState); AddLog(s); }

    // ---- 서버의 요청에 답하기 ----
    void OnGEMReqRemoteCommandExgemctrl1(long nMsgId, LPCTSTR sRcmd, long nCount, BSTR FAR* psNames, BSTR FAR* psVals)
    {
        AddLog(CString(_T("원격 명령 ")) + sRcmd); std::vector<long> nResult(nCount + 1); m_XGem.GEMRspRemoteCommand(nMsgId, sRcmd, 0, nCount, psNames, &nResult[0]); // 0 = 받아들임
        if (CString(sRcmd) != _T("START") || nCount == 0) return; long nVid = 1001; CString sLot(psVals[0]); Check(_T("GEMSetVariable"), m_XGem.GEMSetVariable(1, &nVid, &sLot)); Check(_T("GEMSetEvent"), m_XGem.GEMSetEvent(1000)); // 1001 = LotId, 1000 = LotStart
    }
    void OnGEMTerminalMessageExgemctrl1(long nTid, LPCTSTR sMsg) { UNREFERENCED_PARAMETER(nTid); AddLog(CString(_T("서버 메시지: ")) + sMsg); }
    void OnGEMReqChangeECVExgemctrl1(long nMsgId, long nCount, long FAR* pnEcids, BSTR FAR* psVals) { for (long i = 0; i < nCount; i++) { CString s; s.Format(_T("설정값 %ld = "), pnEcids[i]); AddLog(s + CString(psVals[i])); } m_XGem.GEMRspChangeECV(nMsgId, 0); }
    void OnGEMReqDateTimeExgemctrl1(long nMsgId, LPCTSTR sSystemTime) { AddLog(CString(_T("시각 맞추기 ")) + sSystemTime); m_XGem.GEMRspDateTime(nMsgId, 0); }

    // ---- 레시피 ----
    void OnGEMReqPPLoadInquireExgemctrl1(long nMsgId, LPCTSTR sPpid, long nLength) { UNREFERENCED_PARAMETER(nLength); m_XGem.GEMRspPPLoadInquire(nMsgId, sPpid, 0); }
    void OnGEMReqPPSendExgemctrl1(long nMsgId, LPCTSTR sPpid, long nLength, BYTE* pbBody) { CString s; s.Format(_T("레시피 받음 %s, %ld바이트"), sPpid, nLength); AddLog(s); m_recipes[sPpid] = std::vector<BYTE>(pbBody, pbBody + nLength); m_XGem.GEMRspPPSend(nMsgId, sPpid, 0); }
    void OnGEMReqPPExgemctrl1(long nMsgId, LPCTSTR sPpid) { std::vector<BYTE> b; if (m_recipes.count(sPpid)) b = m_recipes[sPpid]; m_XGem.GEMRspPP(nMsgId, sPpid, (long)b.size(), b.empty() ? NULL : &b[0]); }
    void OnGEMReqPPDeleteExgemctrl1(long nMsgId, long nCount, BSTR FAR* psPpid) { if (nCount == 0) m_recipes.clear(); for (long i = 0; i < nCount; i++) m_recipes.erase(CString(psPpid[i])); m_XGem.GEMRspPPDelete(nMsgId, nCount, psPpid, 0); } // 이름이 없으면 모두 지우라는 뜻
    void OnGEMReqPPListExgemctrl1(long nMsgId) { std::vector<CString> v; for (std::map<CString, std::vector<BYTE> >::iterator i = m_recipes.begin(); i != m_recipes.end(); ++i) v.push_back(i->first); m_XGem.GEMRspPPList(nMsgId, (long)v.size(), v.empty() ? NULL : &v[0]); }
    DECLARE_MESSAGE_MAP()
};
BEGIN_MESSAGE_MAP(CEqSampleDlg, CDialog)
    ON_WM_DESTROY()
END_MESSAGE_MAP()

class CEqSampleApp : public CWinApp
{
    virtual BOOL InitInstance() { CWinApp::InitInstance(); CString cfg = __argc > 1 ? CString(__targv[1]) : CString(_T("Eq.cfg")); CEqSampleDlg dlg(cfg); m_pMainWnd = &dlg; dlg.DoModal(); return FALSE; }
} theApp;
