// 스트립 정보·맵 주고받기(S14F1/F3). 이름과 항목은 고객사마다 다를 수 있다.
#pragma once
#include "item.hpp"

namespace gem { namespace strip {

Item lotInfoRequest(const std::string& strip);
Item mapRequest(const std::string& strip);
Item mapUpload(const std::string& strip, const std::string& operation, int origin, int64 rows, int64 cols, int64 block, const std::vector<std::string>& codes); // codes: 1행 1열부터 가로 방향으로 rows*cols개
Json parse(const Item& r); // S14F2/F4 응답을 이름-값으로 푼다. ack 0 = 정상

} }
