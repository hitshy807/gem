' XGEM을 쓰던 VB.NET 프로그램 모양으로 만든 예제: xgem_sample_vb.exe [설정 파일]   안 주면 실행 파일 옆의 Eq.cfg
' XGEM과 다른 것은 아래 '다른 곳'이라고 적은 두 줄뿐이다. 클래스, 함수, 이벤트의 이름과 인자는 XGEM 그대로다.
Imports System
Imports System.Collections.Generic
Imports System.Drawing
Imports System.IO
Imports System.Windows.Forms
Imports GEM_XGem                          ' 다른 곳 1. XGEM에서는 Imports GEM_XGem300Pro
Imports XGem300ProNet = GEM_XGem.XGemNet  ' 다른 곳 2. XGem300ProNet이라는 이름을 그대로 쓰기 위한 줄

Public Class MainForm
    Inherits Form
    Private WithEvents m_XGem As New XGem300ProNet()
    Private ReadOnly m_cfg As String
    Private ReadOnly m_list As New ListBox() With {.Dock = DockStyle.Fill, .IntegralHeight = False}
    Private ReadOnly m_recipes As New SortedDictionary(Of String, Byte())() ' 예제라서 메모리에만 둔다

    Public Sub New(cfg As String)
        m_cfg = cfg
        Text = "XGEM 이름으로 쓰는 예제 (VB)"
        ClientSize = New Size(600, 320)
        Controls.Add(m_list)
    End Sub
    Private Sub AddLog(s As String)
        m_list.Items.Add(s)
        m_list.TopIndex = m_list.Items.Count - 1
    End Sub
    Private Function Check(name As String, nReturn As Long) As Boolean
        AddLog(If(nReturn = 0, name & " 성공", name & " 실패 " & nReturn & " " & m_XGem.LastError))
        Return nReturn = 0
    End Function

    ' ---- 켜고 끄기 ----
    Private Sub MainForm_Load(sender As Object, e As EventArgs) Handles Me.Load
        If Check("Initialize", m_XGem.Initialize(m_cfg)) Then Check("Start", m_XGem.Start())
    End Sub
    Private Sub MainForm_FormClosing(sender As Object, e As FormClosingEventArgs) Handles Me.FormClosing
        m_XGem.Stop()
        m_XGem.Close()
    End Sub
    Private Sub m_XGem_OnXGemStateEvent(nState As Long) Handles m_XGem.OnXGemStateEvent
        AddLog("드라이버 상태 " & nState)
        If nState = 4 Then Check("GEMSetEstablish", m_XGem.GEMSetEstablish(1)) ' 4가 되면 서버와 통신을 켠다
    End Sub
    Private Sub m_XGem_OnGEMControlStateChanged(nState As Long) Handles m_XGem.OnGEMControlStateChanged
        AddLog("제어 상태 " & nState)
    End Sub

    ' ---- 서버의 요청에 답하기 ----
    Private Sub m_XGem_OnGEMReqRemoteCommand(nMsgId As Long, sRcmd As String, nCount As Long, psNames() As String, psVals() As String) Handles m_XGem.OnGEMReqRemoteCommand
        AddLog("원격 명령 " & sRcmd)
        Dim nResult(CInt(nCount)) As Long
        m_XGem.GEMRspRemoteCommand(nMsgId, sRcmd, 0, nCount, psNames, nResult) ' 0 = 받아들임
        If sRcmd = "START" AndAlso nCount > 0 Then
            Check("GEMSetVariable", m_XGem.GEMSetVariable(1, New Long() {1001}, New String() {psVals(0)}))
            Check("GEMSetEvent", m_XGem.GEMSetEvent(1000))
        End If
    End Sub
    Private Sub m_XGem_OnGEMTerminalMessage(nTid As Long, sMsg As String) Handles m_XGem.OnGEMTerminalMessage
        AddLog("서버 메시지: " & sMsg)
    End Sub
    Private Sub m_XGem_OnGEMReqChangeECV(nMsgId As Long, nCount As Long, pnEcids() As Long, psVals() As String) Handles m_XGem.OnGEMReqChangeECV
        For i As Integer = 0 To CInt(nCount) - 1
            AddLog("설정값 " & pnEcids(i) & " = " & psVals(i))
        Next
        m_XGem.GEMRspChangeECV(nMsgId, 0)
    End Sub
    Private Sub m_XGem_OnGEMReqDateTime(nMsgId As Long, sSystemTime As String) Handles m_XGem.OnGEMReqDateTime
        AddLog("시각 맞추기 " & sSystemTime)
        m_XGem.GEMRspDateTime(nMsgId, 1)   ' 이 예제는 시계를 바꾸지 않는다. 장비에서는 시계를 맞춘 뒤 0(맞췄음)으로 답한다
    End Sub

    ' ---- 레시피 ----
    Private Sub m_XGem_OnGEMReqPPLoadInquire(nMsgId As Long, sPpid As String, nLength As Long) Handles m_XGem.OnGEMReqPPLoadInquire
        m_XGem.GEMRspPPLoadInquire(nMsgId, sPpid, 0)
    End Sub
    Private Sub m_XGem_OnGEMReqPPSend(nMsgId As Long, sPpid As String, nLength As Long, pbBody() As Byte) Handles m_XGem.OnGEMReqPPSend
        AddLog("레시피 받음 " & sPpid & ", " & nLength & "바이트")
        m_recipes(sPpid) = pbBody
        m_XGem.GEMRspPPSend(nMsgId, sPpid, 0)
    End Sub
    Private Sub m_XGem_OnGEMReqPP(nMsgId As Long, sPpid As String) Handles m_XGem.OnGEMReqPP
        Dim b() As Byte = Nothing
        If Not m_recipes.TryGetValue(sPpid, b) Then b = New Byte() {}
        m_XGem.GEMRspPP(nMsgId, sPpid, b.Length, b)
    End Sub
    Private Sub m_XGem_OnGEMReqPPDelete(nMsgId As Long, nCount As Long, psPpid() As String) Handles m_XGem.OnGEMReqPPDelete
        If nCount = 0 Then m_recipes.Clear() ' 이름이 없으면 모두 지우라는 뜻
        For Each s As String In psPpid
            m_recipes.Remove(s)
        Next
        m_XGem.GEMRspPPDelete(nMsgId, nCount, psPpid, 0)
    End Sub
    Private Sub m_XGem_OnGEMReqPPList(nMsgId As Long) Handles m_XGem.OnGEMReqPPList
        Dim s(m_recipes.Count - 1) As String
        m_recipes.Keys.CopyTo(s, 0)
        m_XGem.GEMRspPPList(nMsgId, s.Length, s)
    End Sub

    <STAThread>
    Public Shared Sub Main(a() As String)
        Application.EnableVisualStyles()
        Application.Run(New MainForm(If(a.Length > 0, a(0), Path.Combine(Application.StartupPath, "Eq.cfg"))))
    End Sub
End Class
