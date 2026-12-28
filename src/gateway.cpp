#include "gateway.hpp"

namespace gem {

struct Gateway::Client
{
    SOCKET sock; Queue<std::string> out{ 5000 }; std::mutex m; std::vector<std::string> early; bool greeted = false; std::atomic<bool> closed{ false }; // early: 인사(hello)를 보내기 전에 생긴 알림
    explicit Client(SOCKET s) : sock(s) { BOOL yes = TRUE; setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (char*)&yes, sizeof yes); DWORD t = 5000; setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (char*)&t, sizeof t); } ~Client() { closesocket(sock); } Client(const Client&) = delete; Client& operator=(const Client&) = delete;
};

Gateway::Gateway(Door& d, int port, FileLog& l, Threads& t) : door(d), log(l), threads(t)
{
    listener = listenOn("127.0.0.1", port, bound); door.tell = [this](const Json& j) { broadcast(j); }; door.hasProgram = [this] { std::lock_guard<std::mutex> l2(m); return !clients.empty(); };
}
void Gateway::start() { threads.run([this] { acceptLoop(); }); }
void Gateway::stop() { stopping = true; for (const auto& c : all()) drop(c); }
std::vector<Gateway::ClientP> Gateway::all() { std::lock_guard<std::mutex> l(m); return clients; }
void Gateway::acceptLoop()
{
    while (!stopping)
    {
        if (!waitReadable(listener, 200)) continue; SOCKET s = acceptFrom(listener); if (s == INVALID_SOCKET) { Sleep(200); continue; } if (all().size() >= 64) { log.write("장비 프로그램 접속이 너무 많아 거절"); closesocket(s); continue; } ClientP c;
        try
        {
            c = std::make_shared<Client>(s); std::size_t n; { std::lock_guard<std::mutex> l(m); clients.push_back(c); n = clients.size(); } log.write("장비 프로그램 접속 (" + str(n) + ")");
            Json hello = door.status(); const std::string first = hello.set("evt", "hello").dump(); { std::lock_guard<std::mutex> l(c->m); put(c, first); for (const auto& x : c->early) put(c, x); c->early.clear(); c->greeted = true; } // 인사가 항상 첫 줄
            threads.run([this, c] { readLoop(c); }); threads.run([this, c] { writeLoop(c); });
        }
        catch (const std::exception& e) { log.write(std::string("장비 프로그램의 접속을 받지 못함: ") + e.what()); if (c) drop(c); else closesocket(s); Sleep(200); }
    }
    closesocket(listener);
}
void Gateway::post(const ClientP& c, const std::string& s) { std::lock_guard<std::mutex> l(c->m); if (!c->greeted) c->early.push_back(s); else put(c, s); }
void Gateway::put(const ClientP& c, const std::string& s) { if (!c->closed && !c->out.put(s) && !c->closed) { log.write("장비 프로그램이 읽지 않아 접속을 끊음"); drop(c); } }
void Gateway::broadcast(const Json& j) { const auto v = all(); if (v.empty()) return; const std::string s = j.dump(); for (const auto& c : v) post(c, s); }
void Gateway::drop(const ClientP& c)
{
    std::size_t n; { std::lock_guard<std::mutex> l(m); auto i = std::find(clients.begin(), clients.end(), c); if (i == clients.end()) return; clients.erase(i); n = clients.size(); } c->closed = true; c->out.close(); shutdown(c->sock, SD_BOTH); log.write("장비 프로그램 접속 종료 (" + str(n) + ")");
}
void Gateway::writeLoop(const ClientP& c)
{
    std::string s; while (c->out.take(s)) { s.push_back('\n'); for (std::size_t p = 0; p < s.size();) { const int k = c->closed ? 0 : ::send(c->sock, s.data() + p, (int)std::min(s.size() - p, (std::size_t)1 << 20), 0); if (k <= 0) { drop(c); return; } p += k; } } drop(c);
}
void Gateway::readLoop(const ClientP& c) // 보내고 바로 끊은 프로그램의 요청도 처리하되, 오래 밀린 것은 버린다
{
    std::string line, buf(65536, 0);
    while (!c->closed)
    {
        if (!waitReadable(c->sock, 200)) continue; const int n = recv(c->sock, &buf[0], (int)buf.size(), 0); if (n <= 0) break; std::size_t st = 0;
        for (std::size_t e; (e = buf.find('\n', st)) < (std::size_t)n; st = e + 1) { line.append(buf, st, e - st); const std::string t = trim(line); line.clear(); if (t.empty()) continue; const int64 at = monotonicMs(); door.handle(t, [this, c](const Json& a) { post(c, a.dump()); }, [c, at] { return !c->closed || monotonicMs() - at < 2000; }); } line.append(buf, st, n - st); if (line.size() > 32 * 1024 * 1024) { log.write("API 읽기 오류: 한 줄이 너무 김"); break; }
    }
    drop(c);
}

} // namespace gem
