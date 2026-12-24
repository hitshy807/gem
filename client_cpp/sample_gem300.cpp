// 사용 예(C++, GEM300): sample_gem300_cpp.exe [포트 또는 설정 파일]    포트를 주면 GemDriver.exe 에 붙고, 설정 파일(config\gem_config_gem300.json)을 주면 GemDriver.dll 로 돌린다.
// 로드포트 2개, 정렬기(ALIGNER), 스테이지(STAGE)가 있는 검사 장비를 흉내 낸다. 실제 장비에서는 Arrive, Unload, OneWafer 안을 센서·로봇 제어로 바꾸면 된다.
// 시험용 입력은 서버의 글자 메시지(S10F3)로 받는다: "LOAD 1 CAR1 33133" = 1번 포트에 CAR1 도착(숫자는 칸별 상태, 3 = 기판 있음), "QUIT" = 끝
#include "GemClient.h"
#include <deque>
#include <iostream>
#include <sstream>

class Tool
{
    struct Port { std::string id, map; bool used = false; };                   // used: 이 캐리어의 기판을 꺼내기 시작했는지
    struct Wafer { std::string slot; int port; };
    enum { Ports = 2 };
    gem::Client g_; std::mutex m_; std::condition_variable cv_; std::deque<gem::Json> q_;
    Port port_[Ports + 1]; std::vector<Wafer> wafers_; size_t next_ = 0; std::string job_; bool go_ = false, bad_ = false, quit_ = false;
    char want_ = 0;                                                            // 서버가 시킨 일. p 멈춤, w 멈춰서 기다리는 중, s 정지, a 중단

    bool Call(const std::string& cmd, const std::vector<std::pair<std::string, std::string>>& a) { gem::Result r = g_.Command(cmd, a); if (!r.ok) std::cout << cmd << " 거절: " << r.error << std::endl; return r.ok; }

    // ---------- 장비 동작 ----------
    void Arrive(int p) { std::string n = std::to_string(p); if (Call("carrierPlaced", { { "port", n } })) { port_[p].used = false; Call("carrierId", { { "port", n }, { "carrier", port_[p].id } }); } }   // 캐리어가 놓임 → 번호 읽기. 칸 읽기는 서버가 번호를 확인해 준 뒤(idOk)
    void Unload(int p, const char* result) {                                   // 다 썼음 → 가져가도 됨 → 반송 장치가 가져감
        std::string n = std::to_string(p); if (port_[p].used) Call("carrierAccess", { { "port", n }, { "state", result } });
        Call("readyToUnload", { { "port", n } }); Sleep(100); Call("carrierRemoved", { { "port", n } }); port_[p] = Port();
    }
    void OneWafer(const Wafer& w) {
        Port& p = port_[w.port]; if (!p.used) { p.used = true; Call("carrierAccess", { { "port", std::to_string(w.port) }, { "state", "InAccess" } }); }
        Call("substMove", { { "at", w.slot }, { "location", "ALIGNER" } }); Sleep(10); Call("substMove", { { "at", "ALIGNER" }, { "location", "STAGE" } });
        Call("substProcess", { { "at", "STAGE" }, { "state", "InProcess" } }); Sleep(40); Call("substProcess", { { "at", "STAGE" }, { "state", "Processed" } });
        Call("substMove", { { "at", "STAGE" }, { "location", w.slot } });
    }
    void Finish(const std::string& state) { Call("pjState", { { "job", job_ }, { "state", state } }); std::cout << "잡 " << job_ << " " << state << std::endl; if (state != "complete") bad_ = true; Forget(); }
    void Forget() { job_.clear(); go_ = false; want_ = 0; }
    bool Busy() const { return !job_.empty() && (want_ ? want_ != 'w' : go_); }
    void Step() {                                                              // 기판을 하나 끝낼 때마다 서버가 시킨 일이 있는지 본다
        if (!Busy()) return;
        if (want_ == 'a') Finish("aborted"); else if (want_ == 's') Finish("stopped");
        else if (want_ == 'p') { Call("pjState", { { "job", job_ }, { "state", "paused" } }); want_ = 'w'; }
        else if (next_ < wafers_.size()) OneWafer(wafers_[next_++]); else Finish("complete");
    }
    void Setup(const gem::Json& e) {                                           // 잡에 적힌 캐리어와 칸으로 작업 목록을 만든다
        Forget(); job_ = e["job"].text; wafers_.clear(); next_ = 0; char s[16];
        for (auto& m : e["materials"].items) for (int p = 1; p <= Ports; ++p) {
            if (port_[p].id != m["id"].text) continue; std::vector<int> slots; for (auto& x : m["slots"].items) slots.push_back((int)x.Int());
            if (slots.empty()) for (size_t i = 0; i < port_[p].map.size(); ++i) if (port_[p].map[i] == '3') slots.push_back((int)i + 1);      // 칸을 안 적었으면 전부
            for (int x : slots) { sprintf_s(s, ".%02d", x); wafers_.push_back({ port_[p].id + s, p }); }
        }
        std::cout << "잡 " << job_ << ": 기판 " << wafers_.size() << "장" << std::endl; Call("pjState", { { "job", job_ }, { "state", "setupDone" } });
    }

    // ---------- 알림 처리 ----------
    void Handle(const gem::Json& e) {
        const std::string &type = e["evt"].text, &act = e["action"].text; long long token = e["token"].Int();
        if (type == "hello") {                                                 // GemDriver 와 (다시) 연결됨. 다시 켜진 것이면 잡과 캐리어 목록이 비어 있다
            if (!job_.empty()) { gem::Result r = g_.Command("gem300"); bool known = !r.ok; for (auto& j : r.value["processJobs"].items) if (j["job"].text == job_) known = true; if (!known) { std::cout << "잡 " << job_ << " 사라짐" << std::endl; Forget(); } }
            for (int p = 1; p <= Ports; ++p) if (!port_[p].id.empty()) Arrive(p);  // 놓여 있는 캐리어를 다시 알린다. 이미 아는 캐리어면 거절되고 끝난다
        }
        else if (type == "terminal") {
            std::istringstream s(e["text"].items.empty() ? "" : e["text"].items[0].text); std::string word, id, map; int p = 0; s >> word >> p >> id >> map;
            if (word == "QUIT") quit_ = true; else if (word == "LOAD" && p >= 1 && p <= Ports && !id.empty() && port_[p].id.empty()) { port_[p].id = id; port_[p].map = map; Arrive(p); }
        }
        else if (type == "carrier") {
            int p = (int)e["port"].Int(); if (p < 1 || p > Ports) return;
            if (act == "idOk") Call("slotMap", { { "port", std::to_string(p) }, { "map", port_[p].map } }); else if (act == "cancel") Unload(p, "CarrierStopped");
        }
        else if (type == "job") {
            if (e["kind"].text == "cj") { if (act == "completed") { for (int p = 1; p <= Ports; ++p) if (port_[p].used) Unload(p, bad_ ? "CarrierStopped" : "CarrierComplete"); bad_ = false; } }
            else if (act == "setup") Setup(e);
            else if (e["job"].text != job_) return;
            else if (act == "start") go_ = true; else if (act == "pause") want_ = 'p'; else if (act == "resume") want_ = 0; else if (act == "stop") want_ = 's'; else if (act == "abort") want_ = 'a';
        }
        else if (type == "processJobCreate" && !e["jobs"].items.empty() && e["jobs"].items[0]["materials"].items.size() > Ports) g_.Reply(token, 1, "TOO MANY CARRIERS");   // 받을 수 없으면 0이 아닌 값과 이유
        else if (type == "carrierTagRead") g_.Reply(token, 0, "TAG-" + e["carrier"].text);
        else if (token > 0) g_.Reply(token, 0);                                // 그 밖의 물음은 수락
        else std::cout << type << std::endl;
    }
public:
    int Run(const std::string& a) {
        g_.OnEvent = [this](const gem::Json& e) { { std::lock_guard<std::mutex> l(m_); q_.push_back(e); } cv_.notify_one(); };   // 알려 준 일은 쌓아 두기만 하고, 장비 동작은 아래 한 곳에서 차례로 한다
        if (atoi(a.c_str()) > 0) g_.Start(atoi(a.c_str())); else { gem::Result s = g_.Start(a); if (!s.ok) { std::cout << "시작 실패: " << s.error << std::endl; return 2; } }
        while (!quit_) {
            gem::Json e; bool got = false;
            { std::unique_lock<std::mutex> l(m_); if (q_.empty() && !Busy()) cv_.wait_for(l, std::chrono::milliseconds(200)); if (!q_.empty()) { e = q_.front(); q_.pop_front(); got = true; } }
            if (got) Handle(e); else Step();
        }
        g_.Stop(); return 0;
    }
};

int main(int argc, char** argv) { SetConsoleOutputCP(CP_UTF8); Tool t; return t.Run(argc > 1 ? argv[1] : "5100"); }
