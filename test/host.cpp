// 모의 고객사 서버. 장비 프로그램을 고객사 서버에 연결하기 전에 PC에서 손으로 시험해 볼 때 쓴다: GemHost.exe 5000
// 드라이버와 같은 통신 코드를 쓰므로, 통신 자체를 시험하는 GemTest와는 쓰임이 다르다.
#include "../src/link.hpp"

#include <cstdio>
#include <iostream>
using namespace gem;

static const char* const HELP =
    "  online, offline           온라인, 오프라인 요청 (S1F17, S1F15)\n"
    "  on                        모든 이벤트와 알람을 보고하게 함 (S2F37, S5F3)\n"
    "  event 1000 1001 100       이벤트 1000에 변수 1001, 100의 값을 붙여 보고하게 함 (S2F33, S2F35, S2F37)\n"
    "  cmd START LOTID=L1        원격 명령 START. 뒤에 '이름=값'을 여러 개 붙일 수 있음 (S2F41)\n"
    "  get 1001 100              변수 값 읽기. 번호가 없으면 전부 (S1F3)\n"
    "  text HELLO                장비 화면에 띄울 글 (S10F3)\n"
    "  S1F11 W <L>.              그 밖의 메시지는 SML로 적음. 여러 줄로 적어도 됨\n"
    "  help, exit";

static std::mutex screen;
static void out(const std::string& s) { std::lock_guard<std::mutex> l(screen); std::fputs((s + "\n").c_str(), stdout); std::fflush(stdout); }
static std::string now() { return formatTime(localTicks(), "HH:mm:ss "); }
static std::string localBytes(const std::string& utf8) { const std::wstring w = wide(utf8); const int n = WideCharToMultiByte(CP_ACP, 0, w.c_str(), (int)w.size(), 0, 0, 0, 0); std::string s((std::size_t)n, 0); if (n) WideCharToMultiByte(CP_ACP, 0, w.c_str(), (int)w.size(), &s[0], n, 0, 0); return s; } // 화면 글은 보통 그 나라 글자 바이트로 보낸다
static bool readLine(std::string& s)
{
    DWORD mode = 0, n = 0; const HANDLE h = GetStdHandle(STD_INPUT_HANDLE); if (!GetConsoleMode(h, &mode)) { Sleep(300); return (bool)std::getline(std::cin, s); } // 파일로 명령을 줄 때. 앞 명령 때문에 오는 이벤트를 조금 기다린다
    std::wstring w; wchar_t b[1024]; do { if (!ReadConsoleW(h, b, 1024, &n, 0) || n == 0) return false; w.append(b, n); } while (w.back() != L'\n'); s = narrow(w); return w[0] != 26; // 26 = Ctrl+Z
}
static bool whole(const std::string& sml) { int depth = 0; char quote = 0; for (char c : sml) { if (quote) { if (c == quote) quote = 0; } else if (c == '"') quote = c; else depth += c == '<' ? 1 : c == '>' ? -1 : 0; } return depth <= 0 && !quote; } // 괄호가 모두 닫혔는지

class Host
{
    Threads threads; std::shared_ptr<SecsLink> link; Signal ready, bye; std::mutex m; std::condition_variable c; bool fresh = false, closing = false;

    static Item answer(const Message& x) // 장비가 먼저 보낸 메시지의 답
    {
        const std::string n = x.name(); if (n == "S1F1" || n == "S7F5" || n == "S7F25") return Item::L(); if (n == "S1F13") return Item::L(Item::B(0), Item::L()); if (n == "S2F17") return Item::A(formatTime(localTicks(), "yyyyMMddHHmmssff"));
        if (n == "S14F1" || n == "S14F3") return Item::L(Item::L(), Item::L(Item::U1(0), Item::L())); return Item::B(0);
    }
    void greet() // 접속될 때마다 S1F13으로 통신을 연다. 통신 스레드에서는 답을 기다릴 수 없어 따로 한다
    {
        while (true) { { std::unique_lock<std::mutex> l(m); c.wait(l, [this] { return fresh || closing; }); if (closing) return; fresh = false; } try { link->request(1, 13, Item::L()); out(now() + "통신이 열렸습니다. 명령을 적으세요(help는 명령 목록)."); ready.set(); } catch (const std::exception& e) { out(now() + "통신을 열지 못함: " + e.what()); } }
    }
public:
    explicit Host(const HsmsSettings& s)
    {
        link = makeHsms(s, threads); link->onTraffic = [](const char* d, const Message& x) { std::string body; if (x.body) { const std::string sml = trim(x.body.toSml(300)); const bool one = sml.find('\n') == std::string::npos; body = one ? "  " : "\n  "; for (char k : sml) if (k == '\n') body += "\n"; else if (k == '\t') body += "  "; else body += k; } out(now() + (d[0] == 'S' ? "보냄 " : "받음 ") + x.name() + (x.wait ? " W" : "") + body + (x.stream == 9 && x.function == 1 ? "\n  → 장비 번호(deviceId)가 다릅니다. GemHost.exe 뒤에 붙인 번호를 확인하세요" : "")); };
        link->onState = [this](LinkState x, const std::string&) { if (x == LinkState::Selected) { { std::lock_guard<std::mutex> l(m); fresh = true; } c.notify_all(); } else if (x == LinkState::NotConnected && !bye.isSet()) out(now() + "끊겼습니다. 다시 접속되기를 기다립니다."); };
        link->onPrimary = [this](const Message& x) { if (x.wait) link->reply(x, x.function + 1, answer(x)); };
        threads.run([this] { greet(); }); link->start(); threads.run([this] { if (!ready.wait(4000) && !bye.isSet()) out(now() + "아직 접속되지 않았습니다. 장비 프로그램이 켜져 있는지, 주소와 포트가 맞는지 보세요. 계속 시도합니다."); });
    }
    ~Host() { { std::lock_guard<std::mutex> l(m); closing = true; } c.notify_all(); bye.set(); ready.set(); link->stop(); threads.join(5000); }
    bool wait(int64 ms) { return ready.wait(ms); }
    int64 ask(int s, int f, const Item& body, bool again = false) // 답에 든 결과 번호. 없으면 -1. again: 이미 있다고 하면 다시 하려는 것
    {
        const Message r = link->request(s, f, body); const Item& b = r.body; const Item* x = !b ? 0 : b.isList() ? b.count() ? &b.items()[0] : 0 : &b; if (!x || x->type() != Fmt::B || x->count() != 1) return -1; const int64 code = x->integer();
        out(code == 0 ? "  → 받아들임" : again && code == 3 ? "  → 이미 정한 것이 있어 지우고 다시 정합니다" : s == 1 && f == 17 && code == 2 ? "  → 이미 온라인" : s == 2 && f == 41 && code == 4 ? "  → 받아들임. 끝나면 이벤트로 알림" : "  → 거절됨(번호 " + str(code) + ")"); return code;
    }
    void report(const std::vector<Item>& ids) // 이벤트 번호, 변수 번호들. 보고 번호는 이벤트 번호와 같게 한다
    {
        const Item& e = ids[0]; if (ids.size() > 1)
        {
            const Item define = Item::L(Item::U4(0), Item::L(Item::L(e, Item::List(std::vector<Item>(ids.begin() + 1, ids.end()))))), nothing = Item::L(Item::U4(0), Item::L(Item::L(e, Item::L()))), tie = Item::L(Item::U4(0), Item::L(Item::L(e, Item::L(e))));
            int64 r = ask(2, 33, define, true); if (r == 3) { ask(2, 35, nothing); ask(2, 33, nothing); r = ask(2, 33, define); } if (r != 0) return; r = ask(2, 35, tie, true); if (r == 3) { ask(2, 35, nothing); r = ask(2, 35, tie); } if (r != 0) return; // 3 = 이미 있음
        }
        ask(2, 37, Item::L(Item::Bool(true), Item::L(e)));
    }
    bool run(const std::string& line) // exit면 false
    {
        std::vector<std::string> w; for (const auto& x : split(line, ' ')) if (!trim(x).empty()) w.push_back(trim(x)); const std::string k = w[0]; const auto ids = [&w] { std::vector<Item> v; for (std::size_t i = 1; i < w.size(); i++) { int64 n = 0; if (!parseInt(w[i], n) || n < 0 || n > 0xFFFFFFFFLL) throw Error("번호가 아님: " + w[i]); v.push_back(Item::U4(n)); } return v; };
        if (k == "exit" || k == "quit") return false; if (k == "help") out(HELP); else if (k == "online") ask(1, 17, Item()); else if (k == "offline") ask(1, 15, Item()); else if (k == "on") { ask(2, 37, Item::L(Item::Bool(true), Item::L())); ask(5, 3, Item::L(Item::B(0x80), Item::raw(Fmt::U4, ""))); }
        else if (k == "event" && w.size() > 1) report(ids()); else if (k == "get") link->request(1, 3, Item::List(ids())); else if (k == "text" && w.size() > 1) ask(10, 3, Item::L(Item::B(0), Item::raw(Fmt::A, localBytes(trim(line.substr(line.find(k) + 4))))));
        else if (k == "cmd" && w.size() > 1) { std::vector<Item> v; for (std::size_t i = 2; i < w.size(); i++) { const std::size_t e = w[i].find('='); if (e == std::string::npos) throw Error("'이름=값'으로 적으세요: " + w[i]); v.push_back(Item::L(Item::A(w[i].substr(0, e)), Item::A(w[i].substr(e + 1)))); } ask(2, 41, Item::L(Item::A(w[1]), Item::List(v))); }
        else if ((k[0] == 'S' || k[0] == 's') && k.size() > 1 && std::isdigit((byte)k[1])) { const SmlMessage x = parseSmlMessage(line); if (x.wait) link->request(x.stream, x.function, x.body); else link->send(x.stream, x.function, x.body); }
        else out("모르는 명령입니다: " + line + "\n" + HELP); return true;
    }
};

int wmain(int argc, wchar_t** argv)
{
    SetConsoleOutputCP(CP_UTF8); std::string line, where = argc > 1 ? narrow(argv[1]) : ""; HsmsSettings s; s.active = true; s.ip = "127.0.0.1"; s.t5 = 1000; s.checkDeviceId = false; int64 port = 5000, device = 1;
    out("모의 고객사 서버: GemHost.exe [포트 | 주소:포트 | listen:포트] [장비 번호]   listen은 장비가 접속해 올 때(mode가 active)"); if (argc < 2) { out("장비 프로그램의 포트나 주소:포트를 적으세요. 그냥 Enter를 치면 이 PC의 5000입니다."); if (!readLine(where)) return 2; where = trim(where); }
    const std::size_t colon = where.rfind(':'); if (colon != std::string::npos) { s.active = !same(where.substr(0, colon), "listen"); s.ip = s.active ? where.substr(0, colon) : "0.0.0.0"; } if ((!where.empty() && !parseInt(where.substr(colon == std::string::npos ? 0 : colon + 1), port)) || port < 1 || port > 65535 || (argc > 2 && !parseInt(narrow(argv[2]), device)) || device < 0 || device > 32767) { out("주소, 포트, 장비 번호가 잘못되었습니다."); return 2; }
    s.port = (int)port; s.deviceId = (int)device; out(s.active ? s.ip + ":" + str(port) + "에 접속합니다. 장비 번호 " + str(device) : "포트 " + str(port) + "에서 장비의 접속을 기다립니다. 장비 번호 " + str(device));
    try
    {
        Host h(s); std::string text; while (readLine(line))
        {
            text += (text.empty() ? "" : "\n") + trim(line); if (trim(text).empty() || !whole(text)) { if (trim(text).empty()) text.clear(); continue; } if (!h.wait(10000)) { out("아직 접속되지 않았습니다."); text.clear(); continue; }
            try { if (!h.run(text)) return 0; } catch (const std::exception& e) { out(std::string("  → 실패: ") + e.what()); } text.clear();
        }
        Sleep(1500); return h.wait(0) ? 0 : 1; // 파일로 명령을 준 경우. 뒤따라오는 이벤트까지 보고 끝낸다
    }
    catch (const std::exception& e) { out(e.what()); return 1; }
}
