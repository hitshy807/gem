// GEM300: 로드포트·캐리어(E87), 프로세스 잡(E40), 컨트롤 잡(E94), 기판 추적(E90), 가동 추적(E116), 개체 조회(E39)
#pragma once
#include "config.hpp"

namespace gem {

class Equipment;

/// gem300이 켜져 있으면 필요한 변수와 이벤트를 설정에 더한다. 여러 번 불러도 한 번만 더한다.
void registerGem300(Config& c);

class Gem300
{
    struct Impl; std::unique_ptr<Impl> impl;
public:
    Gem300(Equipment& e, const Config& c); ~Gem300();
    bool handle(const Message& m, int sf);                  // 서버가 보낸 메시지. 다루지 않는 메시지면 false
    void onEvent(int64 ceid);                               // 장비가 이벤트를 낼 때마다 불린다
    Item value(const std::string& name);                    // 상태 변수의 현재 값
    static bool knows(const std::string& cmd);
    Json api(const std::string& cmd, const Json& d);        // 장비 프로그램이 부르는 명령
};

} // namespace gem
