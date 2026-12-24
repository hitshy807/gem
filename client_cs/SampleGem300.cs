// 사용 예(C#, GEM300): sample_gem300_cs.exe [포트 또는 설정 파일]    포트를 주면 GemDriver.exe 에 붙고, 설정 파일(config\gem_config_gem300.json)을 주면 GemDriver.dll 로 돌린다.
// 로드포트 2개, 정렬기(ALIGNER), 스테이지(STAGE)가 있는 검사 장비를 흉내 낸다. 실제 장비에서는 Arrive, Unload, OneWafer 안을 센서·로봇 제어로 바꾸면 된다.
// 시험용 입력은 서버의 글자 메시지(S10F3)로 받는다: "LOAD 1 CAR1 33133" = 1번 포트에 CAR1 도착(숫자는 칸별 상태, 3 = 기판 있음), "QUIT" = 끝
using System;
using System.Collections.Generic;
using System.Linq;
using System.Text;
using System.Threading;
using GemClientLib;

sealed class Tool
{
    sealed class Port { public string Id = "", Map = ""; public bool Used; }   // Used: 이 캐리어의 기판을 꺼내기 시작했는지
    const int Ports = 2;
    readonly GemClient g = new GemClient(); readonly Queue<GemEvent> q = new Queue<GemEvent>(); readonly AutoResetEvent wake = new AutoResetEvent(false);
    readonly Port[] port = { null, new Port(), new Port() }; readonly List<KeyValuePair<string, int>> wafers = new List<KeyValuePair<string, int>>(); int next; string job = ""; bool go, bad, quit;
    char want;                                                                 // 서버가 시킨 일. p 멈춤, w 멈춰서 기다리는 중, s 정지, a 중단

    bool Call(string cmd, params object[] a) { GemResult r = g.Call(cmd, 5000, a); if (!r.Ok) Console.WriteLine(cmd + " 거절: " + r.Error); return r.Ok; }

    // ---------- 장비 동작 ----------
    void Arrive(int p) { if (Call("carrierPlaced", "port", p)) { port[p].Used = false; Call("carrierId", "port", p, "carrier", port[p].Id); } }   // 캐리어가 놓임 → 번호 읽기. 칸 읽기는 서버가 번호를 확인해 준 뒤(idOk)
    void Unload(int p, string result)                                          // 다 썼음 → 가져가도 됨 → 반송 장치가 가져감
    {
        if (port[p].Used) Call("carrierAccess", "port", p, "state", result);
        Call("readyToUnload", "port", p); Thread.Sleep(100); Call("carrierRemoved", "port", p); port[p] = new Port();
    }
    void OneWafer(string slot, int p)
    {
        if (!port[p].Used) { port[p].Used = true; Call("carrierAccess", "port", p, "state", "InAccess"); }
        Call("substMove", "at", slot, "location", "ALIGNER"); Thread.Sleep(10); Call("substMove", "at", "ALIGNER", "location", "STAGE");
        Call("substProcess", "at", "STAGE", "state", "InProcess"); Thread.Sleep(40); Call("substProcess", "at", "STAGE", "state", "Processed");
        Call("substMove", "at", "STAGE", "location", slot);
    }
    void Finish(string state) { Call("pjState", "job", job, "state", state); Console.WriteLine("잡 " + job + " " + state); if (state != "complete") bad = true; Forget(); }
    void Forget() { job = ""; go = false; want = '\0'; }
    bool Busy { get { return job != "" && (want != '\0' ? want != 'w' : go); } }
    void Step()                                                                // 기판을 하나 끝낼 때마다 서버가 시킨 일이 있는지 본다
    {
        if (!Busy) return;
        if (want == 'a') Finish("aborted"); else if (want == 's') Finish("stopped");
        else if (want == 'p') { Call("pjState", "job", job, "state", "paused"); want = 'w'; }
        else if (next < wafers.Count) { KeyValuePair<string, int> w = wafers[next++]; OneWafer(w.Key, w.Value); } else Finish("complete");
    }
    void Setup(GemEvent e)                                                     // 잡에 적힌 캐리어와 칸으로 작업 목록을 만든다
    {
        Forget(); job = e.Text("job"); wafers.Clear(); next = 0;
        foreach (Dictionary<string, object> m in e.Array("materials"))
        {
            int p = Array.FindIndex(port, x => x != null && x.Id == (string)m["id"]); if (p < 0) continue; List<int> slots = ((object[])m["slots"]).Select(x => Convert.ToInt32(x)).ToList();
            if (slots.Count == 0) slots = Enumerable.Range(1, port[p].Map.Length).Where(i => port[p].Map[i - 1] == '3').ToList();      // 칸을 안 적었으면 전부
            foreach (int s in slots) wafers.Add(new KeyValuePair<string, int>(port[p].Id + "." + s.ToString("00"), p));
        }
        Console.WriteLine("잡 " + job + ": 기판 " + wafers.Count + "장"); Call("pjState", "job", job, "state", "setupDone");
    }

    // ---------- 알림 처리 ----------
    void Handle(GemEvent e)
    {
        string act = e.Text("action");
        switch (e.Type)
        {
            case "hello":                                                      // GemDriver 와 (다시) 연결됨. 다시 켜진 것이면 잡과 캐리어 목록이 비어 있다
                if (job != "") { GemResult r = g.Call("gem300", 5000); if (r.Ok && !((object[])r.Get("processJobs")).Cast<Dictionary<string, object>>().Any(j => (string)j["job"] == job)) { Console.WriteLine("잡 " + job + " 사라짐"); Forget(); } }
                for (int i = 1; i <= Ports; i++) if (port[i].Id != "") Arrive(i); break;      // 놓여 있는 캐리어를 다시 알린다. 이미 아는 캐리어면 거절되고 끝난다
            case "terminal":
                {
                    string[] w = Convert.ToString(e.Array("text").FirstOrDefault()).Split(' '); int p;
                    if (w[0] == "QUIT") quit = true; else if (w[0] == "LOAD" && w.Length > 2 && int.TryParse(w[1], out p) && p >= 1 && p <= Ports && port[p].Id == "") { port[p].Id = w[2]; port[p].Map = w.Length > 3 ? w[3] : ""; Arrive(p); }
                    break;
                }
            case "carrier":
                {
                    int p = Convert.ToInt32(e.Data["port"]); if (p < 1 || p > Ports) break;
                    if (act == "idOk") Call("slotMap", "port", p, "map", port[p].Map); else if (act == "cancel") Unload(p, "CarrierStopped"); break;
                }
            case "job":
                if (e.Text("kind") == "cj") { if (act == "completed") { for (int i = 1; i <= Ports; i++) if (port[i].Used) Unload(i, bad ? "CarrierStopped" : "CarrierComplete"); bad = false; } }
                else if (act == "setup") Setup(e);
                else if (e.Text("job") == job) { if (act == "start") go = true; else if (act == "pause") want = 'p'; else if (act == "resume") want = '\0'; else if (act == "stop") want = 's'; else if (act == "abort") want = 'a'; }
                break;
            case "processJobCreate":                                           // 받을 수 없으면 0이 아닌 값과 이유
                { bool many = e.Array("jobs").Cast<Dictionary<string, object>>().Any(j => ((object[])j["materials"]).Length > Ports); g.Reply(e, many ? 1 : 0, many ? "TOO MANY CARRIERS" : ""); break; }
            case "carrierTagRead": g.Reply(e, 0, "TAG-" + e.Text("carrier")); break;
            default: if (e.Data.ContainsKey("token")) g.Reply(e, 0); else Console.WriteLine(e.Type); break;      // 그 밖의 물음은 수락
        }
    }
    public int Run(string a)
    {
        g.Received += delegate(GemEvent e) { lock (q) q.Enqueue(e); wake.Set(); };             // 알려 준 일은 쌓아 두기만 하고, 장비 동작은 아래 한 곳에서 차례로 한다
        int p; if (int.TryParse(a, out p)) g.Start(p); else { GemResult s = g.Start(a); if (!s.Ok) { Console.WriteLine("시작 실패: " + s.Error); return 2; } }
        while (!quit) { GemEvent e = null; lock (q) if (q.Count > 0) e = q.Dequeue(); if (e != null) Handle(e); else if (Busy) Step(); else wake.WaitOne(200); }
        g.Dispose(); return 0;
    }
    static int Main(string[] a) { Console.OutputEncoding = Encoding.UTF8; return new Tool().Run(a.Length > 0 ? a[0] : "5100"); }
}
