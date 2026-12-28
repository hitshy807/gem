// MFC 대화상자에서 쓰는 예제: xgem_sample_mfc.exe [설정 파일]   안 주면 실행 파일 옆의 Eq.cfg
// 클래스, 함수, 이벤트의 이름과 인자 순서는 XGEM과 같다. XGEM을 쓰던 프로그램은 '다른 곳'이라고 적은 세 군데만 바꾸면 된다.
#include <afxwin.h>
#include <map>
#include <vector>
#include "../XGem.h"        // 다른 곳 1. 프로젝트에 있던 XGem.h를 이 파일로 바꾸고 #include "xgemlib.h"는 지운다

class CEqSampleDlg : public CDialog
{
public:
    CEqSampleDlg(const CString& strCfg);

protected:
    CXGem m_XGem;           // 다른 곳 2. 대화상자의 XGEM 컨트롤을 지우고, DoDataExchange의 DDX_Control(pDX, IDC_EXGEMCTRL1, m_XGem); 줄도 지운다
    CString m_strCfg;
    CListBox m_wndLog;
    std::map<CString, std::vector<BYTE> > m_Recipes;    // 예제라서 메모리에만 둔다
    struct { DLGTEMPLATE tpl; WORD wMenu, wClass, wTitle; } m_Template;

    void AddLog(const CString& strLog);
    BOOL Check(LPCTSTR lpszName, long nRet);

    virtual BOOL OnInitDialog();
    virtual void OnOK() {}  // Enter로 창이 닫히지 않게
    afx_msg void OnDestroy();
    DECLARE_MESSAGE_MAP()

    // 이벤트를 받는 함수. XGEM에서 옮긴 함수라면 LPCTSTR나 BSTR FAR*로 되어 있어도 고치지 않아도 된다
    void OnXGemStateEvent(long nState);
    void OnGEMControlStateChanged(long nState);
    void OnGEMReqRemoteCommand(long nMsgId, CString strCommand, long nCount, CString* pstrNames, CString* pstrValues);
    void OnGEMTerminalMessage(long nTerminal, CString strText);
    void OnGEMReqChangeECV(long nMsgId, long nCount, long* pnIds, CString* pstrValues);
    void OnGEMReqDateTime(long nMsgId, CString strTime);
    void OnGEMReqPPLoadInquire(long nMsgId, CString strRecipe, long nLength);
    void OnGEMReqPPSend(long nMsgId, CString strRecipe, long nLength, BYTE* pBody);
    void OnGEMReqPP(long nMsgId, CString strRecipe);
    void OnGEMReqPPDelete(long nMsgId, long nCount, CString* pstrRecipes);
    void OnGEMReqPPList(long nMsgId);
};

BEGIN_MESSAGE_MAP(CEqSampleDlg, CDialog)
    ON_WM_DESTROY()
END_MESSAGE_MAP()

CEqSampleDlg::CEqSampleDlg(const CString& strCfg)
    : m_strCfg(strCfg)
{
    // 리소스 파일 없이 빈 대화상자를 만든다. 보통은 리소스의 대화상자를 쓴다
    ZeroMemory(&m_Template, sizeof(m_Template));
    m_Template.tpl.style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE | DS_MODALFRAME | DS_CENTER;
    m_Template.tpl.cx = 320;
    m_Template.tpl.cy = 180;
    InitModalIndirect(&m_Template.tpl);
}

void CEqSampleDlg::AddLog(const CString& strLog)
{
    m_wndLog.SetCurSel(m_wndLog.AddString(strLog));
}

BOOL CEqSampleDlg::Check(LPCTSTR lpszName, long nRet)
{
    CString strLog;
    if (nRet == 0)
        strLog.Format(_T("%s 성공"), lpszName);
    else
        strLog.Format(_T("%s 실패 %ld %s"), lpszName, nRet, (LPCTSTR)CString(m_XGem.LastError().c_str()));   // LastError는 XGEM에 없는 것. 실패한 까닭을 글로 알려 준다
    AddLog(strLog);
    return nRet == 0;
}

// ---------------- 켜고 끄기 ----------------
BOOL CEqSampleDlg::OnInitDialog()
{
    CDialog::OnInitDialog();

    CRect rcClient;
    GetClientRect(&rcClient);
    SetWindowText(_T("XGEM 이름으로 쓰는 예제 (MFC)"));
    m_wndLog.Create(WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOINTEGRALHEIGHT, rcClient, this, 1000);
    m_wndLog.SetFont(GetFont());

    // 다른 곳 3. ON_EVENT(CEqSampleDlg, IDC_EXGEMCTRL1, 번호, OnXGemStateEvent, VTS_I4) 같은 줄을 아래처럼 바꾼다. Initialize보다 먼저 부른다
    m_XGem.OnXGemStateEvent(this, &CEqSampleDlg::OnXGemStateEvent);
    m_XGem.OnGEMControlStateChanged(this, &CEqSampleDlg::OnGEMControlStateChanged);
    m_XGem.OnGEMReqRemoteCommand(this, &CEqSampleDlg::OnGEMReqRemoteCommand);
    m_XGem.OnGEMTerminalMessage(this, &CEqSampleDlg::OnGEMTerminalMessage);
    m_XGem.OnGEMReqChangeECV(this, &CEqSampleDlg::OnGEMReqChangeECV);
    m_XGem.OnGEMReqDateTime(this, &CEqSampleDlg::OnGEMReqDateTime);
    m_XGem.OnGEMReqPPLoadInquire(this, &CEqSampleDlg::OnGEMReqPPLoadInquire);
    m_XGem.OnGEMReqPPSend(this, &CEqSampleDlg::OnGEMReqPPSend);
    m_XGem.OnGEMReqPP(this, &CEqSampleDlg::OnGEMReqPP);
    m_XGem.OnGEMReqPPDelete(this, &CEqSampleDlg::OnGEMReqPPDelete);
    m_XGem.OnGEMReqPPList(this, &CEqSampleDlg::OnGEMReqPPList);

    if (Check(_T("Initialize"), m_XGem.Initialize(m_strCfg)))
        Check(_T("Start"), m_XGem.Start());
    return TRUE;
}

void CEqSampleDlg::OnDestroy()
{
    m_XGem.Stop();
    m_XGem.Close();
    CDialog::OnDestroy();
}

void CEqSampleDlg::OnXGemStateEvent(long nState)
{
    CString strLog;
    strLog.Format(_T("드라이버 상태 %ld"), nState);
    AddLog(strLog);

    if (nState == 4)        // 켜졌으면 서버와 통신을 시작한다
        Check(_T("GEMSetEstablish"), m_XGem.GEMSetEstablish(1));
}

void CEqSampleDlg::OnGEMControlStateChanged(long nState)
{
    CString strLog;
    strLog.Format(_T("제어 상태 %ld"), nState);
    AddLog(strLog);
}

// ---------------- 서버의 요청에 답하기 ----------------
void CEqSampleDlg::OnGEMReqRemoteCommand(long nMsgId, CString strCommand, long nCount, CString* pstrNames, CString* pstrValues)
{
    AddLog(_T("원격 명령 ") + strCommand);
    std::vector<long> nCodes(nCount + 1);       // 인자마다의 결과. 0 = 맞음
    m_XGem.GEMRspRemoteCommand(nMsgId, strCommand, 0, nCount, pstrNames, &nCodes[0]);   // 0 = 받아들임

    if (strCommand != _T("START") || nCount == 0)
        return;
    long nId = 1001;                            // LotId
    Check(_T("GEMSetVariable"), m_XGem.GEMSetVariable(1, &nId, &pstrValues[0]));
    Check(_T("GEMSetEvent"), m_XGem.GEMSetEvent(1000));                                 // LotStart
}

void CEqSampleDlg::OnGEMTerminalMessage(long /*nTerminal*/, CString strText)
{
    AddLog(_T("서버 메시지: ") + strText);
}

void CEqSampleDlg::OnGEMReqChangeECV(long nMsgId, long nCount, long* pnIds, CString* pstrValues)
{
    for (int i = 0; i < nCount; i++)
    {
        CString strLog;
        strLog.Format(_T("설정값 %ld = %s"), pnIds[i], (LPCTSTR)pstrValues[i]);
        AddLog(strLog);
    }
    m_XGem.GEMRspChangeECV(nMsgId, 0);
}

void CEqSampleDlg::OnGEMReqDateTime(long nMsgId, CString strTime)
{
    AddLog(_T("시각 맞추기 ") + strTime);
    m_XGem.GEMRspDateTime(nMsgId, 1);   // 이 예제는 시계를 바꾸지 않는다. 장비에서는 SetLocalTime으로 맞춘 뒤 0(맞췄음)으로 답한다
}

// ---------------- 레시피 ----------------
void CEqSampleDlg::OnGEMReqPPLoadInquire(long nMsgId, CString strRecipe, long /*nLength*/)
{
    m_XGem.GEMRspPPLoadInquire(nMsgId, strRecipe, 0);
}

void CEqSampleDlg::OnGEMReqPPSend(long nMsgId, CString strRecipe, long nLength, BYTE* pBody)
{
    CString strLog;
    strLog.Format(_T("레시피 받음 %s, %ld바이트"), (LPCTSTR)strRecipe, nLength);
    AddLog(strLog);

    m_Recipes[strRecipe] = std::vector<BYTE>(pBody, pBody + nLength);
    m_XGem.GEMRspPPSend(nMsgId, strRecipe, 0);
}

void CEqSampleDlg::OnGEMReqPP(long nMsgId, CString strRecipe)
{
    std::vector<BYTE> body;
    if (m_Recipes.count(strRecipe))
        body = m_Recipes[strRecipe];
    m_XGem.GEMRspPP(nMsgId, strRecipe, (long)body.size(), body.empty() ? NULL : &body[0]);
}

void CEqSampleDlg::OnGEMReqPPDelete(long nMsgId, long nCount, CString* pstrRecipes)
{
    if (nCount == 0)        // 이름이 없으면 모두 지우라는 뜻
        m_Recipes.clear();
    for (int i = 0; i < nCount; i++)
        m_Recipes.erase(pstrRecipes[i]);
    m_XGem.GEMRspPPDelete(nMsgId, nCount, pstrRecipes, 0);
}

void CEqSampleDlg::OnGEMReqPPList(long nMsgId)
{
    CStringArray strRecipes;
    for (std::map<CString, std::vector<BYTE> >::iterator it = m_Recipes.begin(); it != m_Recipes.end(); ++it)
        strRecipes.Add(it->first);
    m_XGem.GEMRspPPList(nMsgId, (long)strRecipes.GetCount(), strRecipes.GetData());
}

class CEqSampleApp : public CWinApp
{
    virtual BOOL InitInstance()
    {
        CWinApp::InitInstance();
        CEqSampleDlg dlg(__argc > 1 ? CString(__targv[1]) : CString(_T("Eq.cfg")));
        m_pMainWnd = &dlg;
        dlg.DoModal();
        return FALSE;
    }
} theApp;
