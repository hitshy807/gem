// 장비 프로그램이 부르는 명령과, 장비 프로그램에 알리는 일. GemDriver.exe는 이것을 포트(Gateway)로, GemDriver.dll은 함수로 내놓는다.
#pragma once
#include "gem.hpp"

namespace gem {

/// 장비 프로그램 쪽에서 본 드라이버. 포트(Gateway)는 이것만 안다
struct Door
{
    std::function<void(const Json&)> tell = [](const Json&) {}; std::function<bool()> hasProgram = [] { return false; }; // 알림을 받을 곳과, 명령을 받을 장비 프로그램이 있는지. 시작하기 전에 정한다
    virtual ~Door() {} virtual Json status() = 0;
    /// 요청 한 줄을 처리하고 답을 answer로 준다. 고객사 서버의 답을 기다리는 명령이면 다른 스레드에서 나중에 준다. wanted가 false면 기다리는 곳이 없어진 것이므로, 아직 시작하지 않은 일은 버린다.
    virtual void handle(const std::string& line, const std::function<void(const Json&)>& answer, const std::function<bool()>& wanted) = 0;
};

class Api : public Door
{
    Equipment& gem; FileLog& log; std::mutex m; std::map<int64, HostRequestP> waiting; int64 token = 0; Workers workers; std::unique_ptr<Workers> replier;
    void onHost(const HostRequestP& q); static Json result(const Json& id, const std::function<Json()>& f); Json quick(const std::string& cmd, const Json& d); Json slow(const std::string& cmd, const Json& d);
public:
    Api(Equipment& g, FileLog& l, Threads& t, bool apart = false); // apart: 서버에 답을 보내는 일(reply)을 다른 스레드에 맡긴다. 서버가 받지 않아 보내기가 막혀도, handle을 부른 스레드는 정한 시간만 기다릴 수 있다
    void stop() { workers.close(); if (replier) replier->close(); } Json status() override { return gem.status(); }
    void handle(const std::string& line, const std::function<void(const Json&)>& answer, const std::function<bool()>& wanted) override;
};

} // namespace gem
