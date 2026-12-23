// 장비 제어 프로그램이 붙는 곳. 같은 PC에서만 접속 가능하며, 한 줄에 JSON 하나(UTF-8)를 주고받는다.
#pragma once
#include "gem.hpp"

namespace gem {

class Gateway
{
    struct Client; typedef std::shared_ptr<Client> ClientP;
    Equipment& gem; FileLog& log; SOCKET listener = INVALID_SOCKET; int bound = 0; std::mutex m; std::vector<ClientP> clients; std::map<int64, HostRequestP> waiting; int64 token = 0; std::atomic<bool> stopping{ false }; Workers workers{ 16, 1000 };
    std::vector<ClientP> all(); void acceptLoop(); void readLoop(const ClientP& c); void writeLoop(const ClientP& c); void post(const ClientP& c, const std::string& s); void put(const ClientP& c, const std::string& s); void broadcast(const Json& j); void drop(const ClientP& c);
    void onHost(const HostRequestP& q); void handle(const ClientP& c, const std::string& text); void finish(const ClientP& c, const Json& id, const std::function<Json()>& f); Json quick(const std::string& cmd, const Json& d); Json slow(const std::string& cmd, const Json& d);
public:
    Gateway(Equipment& g, int port, FileLog& l); void start(); void stop(); int port() const { return bound; }
};

} // namespace gem
