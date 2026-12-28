// GemDriver.dll 안의 두 가지 함수(dll.cpp의 gem_..., xgem.cpp의 xgem_...)가 같이 쓰는 것: 드라이버 한 벌을 만들고 끝낸다
#pragma once
#include "../src/api.hpp"

namespace gem {

struct Driver // 드라이버 한 벌. 아래에서 위 순서로 지워진다
{
    std::shared_ptr<Config> cfg; HANDLE name = 0; std::unique_ptr<FileLog> log; Threads threads, caller; std::unique_ptr<Equipment> eq; std::unique_ptr<Api> api; std::function<void()> closing; std::function<bool()> inside = [] { return false; }; std::mutex m; std::string error; // caller: 장비 프로그램의 콜백을 부르는 스레드. closing: 끝내기 시작할 때 부른다. inside: 지금 그 콜백 안인지
    ~Driver() { if (name) CloseHandle(name); }
};
typedef std::shared_ptr<Driver> DriverP;

std::string locate(const char* given);                       // 설정 파일의 위치. 작업 폴더에서 찾고, 없으면 실행 파일 옆에서 찾는다
std::shared_ptr<Config> loadConfig(const std::string& path);
DriverP boot(const std::shared_ptr<Config>& cfg);             // 통신을 시작하지 않은 드라이버. api->tell을 이은 뒤 eq->start()를 부른다. 같은 설정으로 이미 켜져 있으면 Error
bool shut(const DriverP& d);                                 // 다 끝나면 true. 끝나지 않은 스레드가 있으면, 그 스레드가 쓰는 것을 지우지 않고 남겨 둔다
void started(const DriverP& d, const std::string& path);     // 시작했다고 로그에 적는다
DWORD waitServing(HANDLE h, DWORD ms);                       // 스레드가 끝나기를 기다리면서, 그 스레드가 이 스레드의 화면으로 보낸 SendMessage를 처리해 준다
void stay();                                                 // 끝나지 않은 스레드가 있을 때, DLL이 메모리에서 내려가지 않게 한다

} // namespace gem
