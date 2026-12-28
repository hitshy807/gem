// XGEM을 쓰던 C# 프로그램 모양으로 만든 예제: xgem_sample_cs.exe [설정 파일]   안 주면 실행 파일 옆의 Eq.cfg
// XGEM과 다른 것은 아래 '다른 곳'이라고 적은 두 줄뿐이다. 클래스, 함수, 이벤트의 이름과 인자는 XGEM 그대로다.
using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Windows.Forms;
using GEM_XGem;                          // 다른 곳 1. XGEM에서는 using GEM_XGem300Pro;
using XGem300ProNet = GEM_XGem.XGemNet;  // 다른 곳 2. XGem300ProNet이라는 이름을 그대로 쓰기 위한 줄

class MainForm : Form
{
    readonly XGem300ProNet m_XGem = new XGem300ProNet(); readonly string m_cfg;
    readonly ListBox m_list = new ListBox { Dock = DockStyle.Fill, IntegralHeight = false }; readonly FlowLayoutPanel m_bar = new FlowLayoutPanel { Dock = DockStyle.Top, AutoSize = true };
    readonly SortedDictionary<string, byte[]> m_recipes = new SortedDictionary<string, byte[]>(); // 예제라서 메모리에만 둔다

    MainForm(string cfg)
    {
        m_cfg = cfg; Text = "XGEM 이름으로 쓰는 예제 (C#)"; ClientSize = new Size(600, 320); Controls.Add(m_list); Controls.Add(m_bar);
        AddButton("Offline", delegate { Check("GEMReqOffline", m_XGem.GEMReqOffline()); });
        AddButton("Local", delegate { Check("GEMReqLocal", m_XGem.GEMReqLocal()); });
        AddButton("Remote", delegate { Check("GEMReqRemote", m_XGem.GEMReqRemote()); });
        AddButton("알람 켜기", delegate { Check("GEMSetAlarm", m_XGem.GEMSetAlarm(10101, 1)); });
        AddButton("알람 끄기", delegate { Check("GEMSetAlarm", m_XGem.GEMSetAlarm(10101, 0)); });
        AddButton("메시지 보내기", delegate { Check("GEMSetTerminalMessage", m_XGem.GEMSetTerminalMessage(0, "HELLO")); });
        Load += MainForm_Load; FormClosing += MainForm_FormClosing;
    }
    void AddButton(string text, EventHandler click) { Button b = new Button { Text = text, AutoSize = true }; b.Click += click; m_bar.Controls.Add(b); }
    void AddLog(string s) { m_list.Items.Add(s); m_list.TopIndex = m_list.Items.Count - 1; }
    bool Check(string name, long nReturn) { AddLog(nReturn == 0 ? name + " 성공" : name + " 실패 " + nReturn + " " + m_XGem.LastError); return nReturn == 0; } // LastError는 XGEM에 없는 것. 실패한 까닭을 글로 알려 준다

    // ---- 켜고 끄기 ----
    void MainForm_Load(object sender, EventArgs e)
    {
        m_XGem.OnXGemStateEvent += new OnXGemStateEvent(m_XGem_OnXGemStateEvent);
        m_XGem.OnGEMCommStateChanged += new OnGEMCommStateChanged(m_XGem_OnGEMCommStateChanged);
        m_XGem.OnGEMControlStateChanged += new OnGEMControlStateChanged(m_XGem_OnGEMControlStateChanged);
        m_XGem.OnGEMReqRemoteCommand += new OnGEMReqRemoteCommand(m_XGem_OnGEMReqRemoteCommand);
        m_XGem.OnGEMTerminalMessage += new OnGEMTerminalMessage(m_XGem_OnGEMTerminalMessage);
        m_XGem.OnGEMReqChangeECV += new OnGEMReqChangeECV(m_XGem_OnGEMReqChangeECV);
        m_XGem.OnGEMReqDateTime += new OnGEMReqDateTime(m_XGem_OnGEMReqDateTime);
        m_XGem.OnGEMReqPPLoadInquire += new OnGEMReqPPLoadInquire(m_XGem_OnGEMReqPPLoadInquire);
        m_XGem.OnGEMReqPPSend += new OnGEMReqPPSend(m_XGem_OnGEMReqPPSend);
        m_XGem.OnGEMReqPP += new OnGEMReqPP(m_XGem_OnGEMReqPP);
        m_XGem.OnGEMReqPPDelete += new OnGEMReqPPDelete(m_XGem_OnGEMReqPPDelete);
        m_XGem.OnGEMReqPPList += new OnGEMReqPPList(m_XGem_OnGEMReqPPList);
        if (Check("Initialize", m_XGem.Initialize(m_cfg))) Check("Start", m_XGem.Start());
    }
    void MainForm_FormClosing(object sender, FormClosingEventArgs e) { m_XGem.Stop(); m_XGem.Close(); }
    void m_XGem_OnXGemStateEvent(long nState) { AddLog("드라이버 상태 " + nState); if (nState == 4) Check("GEMSetEstablish", m_XGem.GEMSetEstablish(1)); } // 4가 되면 서버와 통신을 켠다
    void m_XGem_OnGEMCommStateChanged(long nState) { AddLog("통신 상태 " + nState + (nState == 5 ? " (통신 중)" : "")); }
    void m_XGem_OnGEMControlStateChanged(long nState) { AddLog("제어 상태 " + nState + (nState == 4 ? " (온라인 Local)" : nState == 5 ? " (온라인 Remote)" : "")); }

    // ---- 서버의 요청에 답하기 ----
    void m_XGem_OnGEMReqRemoteCommand(long nMsgId, string sRcmd, long nCount, string[] psNames, string[] psVals)
    {
        AddLog("원격 명령 " + sRcmd); long[] nResult = new long[nCount]; m_XGem.GEMRspRemoteCommand(nMsgId, sRcmd, 0, nCount, psNames, nResult); // 0 = 받아들임
        if (sRcmd != "START") return; string sLot = nCount > 0 ? psVals[0] : ""; Check("GEMSetVariable", m_XGem.GEMSetVariable(1, new long[] { 1001 }, new string[] { sLot })); Check("GEMSetEvent", m_XGem.GEMSetEvent(1000)); // 1001 = LotId, 1000 = LotStart
    }
    void m_XGem_OnGEMTerminalMessage(long nTid, string sMsg) { AddLog("서버 메시지: " + sMsg); }
    void m_XGem_OnGEMReqChangeECV(long nMsgId, long nCount, long[] pnEcids, string[] psVals) { for (long i = 0; i < nCount; i++) AddLog("설정값 " + pnEcids[i] + " = " + psVals[i]); m_XGem.GEMRspChangeECV(nMsgId, 0); }
    void m_XGem_OnGEMReqDateTime(long nMsgId, string sSystemTime) { AddLog("시각 맞추기 " + sSystemTime); m_XGem.GEMRspDateTime(nMsgId, 1); }   // 이 예제는 시계를 바꾸지 않는다. 장비에서는 시계를 맞춘 뒤 0(맞췄음)으로 답한다

    // ---- 레시피 ----
    void m_XGem_OnGEMReqPPLoadInquire(long nMsgId, string sPpid, long nLength) { m_XGem.GEMRspPPLoadInquire(nMsgId, sPpid, 0); }
    void m_XGem_OnGEMReqPPSend(long nMsgId, string sPpid, long nLength, byte[] pbBody) { AddLog("레시피 받음 " + sPpid + ", " + nLength + "바이트"); m_recipes[sPpid] = pbBody; m_XGem.GEMRspPPSend(nMsgId, sPpid, 0); }
    void m_XGem_OnGEMReqPP(long nMsgId, string sPpid) { byte[] b; if (!m_recipes.TryGetValue(sPpid, out b)) b = new byte[0]; m_XGem.GEMRspPP(nMsgId, sPpid, b.Length, b); }
    void m_XGem_OnGEMReqPPDelete(long nMsgId, long nCount, string[] psPpid) { if (nCount == 0) m_recipes.Clear(); foreach (string s in psPpid) m_recipes.Remove(s); m_XGem.GEMRspPPDelete(nMsgId, nCount, psPpid, 0); } // 이름이 없으면 모두 지우라는 뜻
    void m_XGem_OnGEMReqPPList(long nMsgId) { string[] s = new string[m_recipes.Count]; m_recipes.Keys.CopyTo(s, 0); m_XGem.GEMRspPPList(nMsgId, s.Length, s); }

    [STAThread]
    static void Main(string[] a) { Application.EnableVisualStyles(); Application.SetCompatibleTextRenderingDefault(false); Application.Run(new MainForm(a.Length > 0 ? a[0] : Path.Combine(Application.StartupPath, "Eq.cfg"))); }
}
