// 장비 제어 프로그램이 붙는 곳. 같은 PC에서만 접속 가능하며, 한 줄에 JSON 하나(UTF-8)를 주고받는다.
#pragma once
#include "api.hpp"

namespace gem {

class Gateway
{
    struct Client; typedef std::shared_ptr<Client> ClientP;
    Door& door; FileLog& log; Threads& threads; SOCKET listener = INVALID_SOCKET; int bound = 0; std::mutex m; std::vector<ClientP> clients; std::atomic<bool> stopping{ false };
    std::vector<ClientP> all(); void acceptLoop(); void readLoop(const ClientP& c); void writeLoop(const ClientP& c); void post(const ClientP& c, const std::string& s); void put(const ClientP& c, const std::string& s); void broadcast(const Json& j); void drop(const ClientP& c);
public:
    Gateway(Door& d, int port, FileLog& l, Threads& t); void start(); void stop(); int port() const { return bound; }
};

} // namespace gem
