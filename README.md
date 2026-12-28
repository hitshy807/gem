# GemDriver — 장비용 SECS/GEM · GEM300 드라이버

장비 프로그램을 고객사 서버(MES)에 연결하는 드라이버입니다. 상용 드라이버를 사지 않고 C++로 직접 만들었습니다. 함수와 이벤트의 이름이 XGEM과 같아서, XGEM을 쓰던 프로그램은 조금만 고치면 됩니다.

> **실제 장비와 고객사 서버에는 아직 연결해 보지 않았습니다.** SEMI 표준 원문도 보지 못하고 만들었습니다. 고객사 서버에 연결하기 전에 표준 원문, 고객사 사양서와 대조하고, 장비 1대로 72시간 이상 모의운전(자체 시험)을 마쳐야 합니다.

## 문서

이 브랜치에는 코드만 있습니다. 문서는 [`docs` 브랜치](https://github.com/hitshy807/gem/tree/docs)에 있습니다.

| 문서 | 내용 |
|---|---|
| [개요](https://github.com/hitshy807/gem/blob/docs/개요.md) | 현재 상태, 왜 만들었는지, 기능, 라이브러리 |
| [사용설명서](https://github.com/hitshy807/gem/blob/docs/사용설명서.md) | 돌려 보기, 내 프로그램에 넣기, 설정 파일, 고객사 서버에 연결하기, 잘 안 될 때 |
| [API 문서](https://github.com/hitshy807/gem/blob/docs/API문서.md) | 함수 195개와 이벤트 120개의 요청, 응답, 예시. 번호의 뜻, 설정 항목 |
| [시험 결과](https://github.com/hitshy807/gem/blob/docs/시험결과.md) | 무엇을 어떻게 시험했는지, 아직 확인하지 못한 것 |

## 빌드

Visual Studio 2019 이상(C++를 사용한 데스크톱 개발)이 필요합니다. 따로 받을 라이브러리는 없고, 만든 파일은 다른 PC에 복사만 하면 됩니다.

```
.\build.cmd all              드라이버와 시험 프로그램
.\build_samples.cmd x64      예제 (32비트는 x86)
```

| 만들어지는 파일 | 쓰는 곳 |
|---|---|
| `bin\x64\GemDriver.dll`, `bin\x86\GemDriver.dll` | 장비 프로그램 옆에 두는 드라이버 |
| `bin\x64\XGemNet.dll`, `bin\x86\XGemNet.dll` | C#, VB.NET 프로젝트에서 참조할 파일. VC++은 `xgem\XGem.h` |
| `bin\GemDriver.exe` | 설정 파일 검사(`--check`). 드라이버를 따로 켜 두고 쓸 때도 씀 |
| `bin\GemHost.exe` | 고객사 서버 흉내를 내는 프로그램. 장비 프로그램을 시험할 때 씀 |
| `bin\x64\xgem_sample_cs.exe` 등 | 예제 |

## 폴더

| 폴더 | 내용 |
|---|---|
| `src` | 본체. 통신(HSMS, SECS-I), 메시지 변환, GEM, GEM300 |
| `dll` | DLL로 내보내는 함수. XGEM과 이름이 같은 함수는 `xgem.cpp` |
| `xgem` | XGEM 이름으로 쓰는 C#·VB.NET용 `XGemNet.cs`, VC++용 `XGem.h`, 예제. 함수 이름표 `api.txt`를 고친 뒤 `python xgem\generate.py`를 실행하면 두 파일이 다시 만들어짐 |
| `client_c`, `client_cpp`, `client_cs` | XGEM 이름을 쓰지 않는 함수와 예제 |
| `config` | 설정 파일. 기본 GEM과 GEM300 |
| `test` | 시험 프로그램과 결과 |

## 시험

`test\run_all.cmd`가 이 폴더만으로 되는 시험을 exe, 64비트 DLL, 32비트 DLL 순서로 모두 돌립니다(약 18분). 결과 원본은 `test\results_20261228`에 있습니다. 시간을 재는 시험이 있으므로 PC가 한가할 때 돌리세요.

| 시험 | 내용 | 항목 |
|---|---|---|
| `bin\GemUnit.exe` | 메시지·JSON·SML 변환, 설정 파일, 저장 파일, 로그 | 64 |
| `bin\GemTest.exe codec` | 메시지를 드라이버에 보냈다가 돌려받아 비교 | 11 |
| `… hsms`, `gem`, `spool` | 이더넷 통신, 기본 기능, 끊긴 동안의 보고 | 18, 70, 16 |
| `… more` | 한계값 감시, 항목형 레시피, 실행 파일 명령 등 | 85 |
| `… serial`, `serialnoise` | 직렬 통신, 잡음이 섞인 선로 | 31, 2 |
| `… gem300`, `gem300rand` | GEM300 절차, 무작위 요청 | 186, 4 |
| `… fuzz` | 엉터리 메시지와 명령에도 죽지 않는지 | 5 |
| `… soak 40` | 연속 운전 40초. `test\run_soak.cmd 72`는 72시간 | 6 |
| `bin\x64\GemDllTest.exe` | DLL 켜고 끄기, 막힌 통신, 잘못 쓴 경우 | 74 |
| `bin\x64\GemXgemTest.exe` | XGEM과 이름이 같은 함수와 이벤트(C++), 예제와 대화 | 350 |
| `bin\x64\xgem_net_test.exe` | 위와 같음(C#) | 28 |
| `python test\network.py` | 느리거나 끊기는 네트워크, 답하지 않는 서버. Python 3이 필요함 | 100 |
| `python test\strip_bindings.py x64` | 스트립 정보와 맵(C, C++, C#). Python 3이 필요함 | 18 |

- `GemTest.exe`는 보통 exe를 시험합니다. `set GEMTEST_DRIVER=x64\GemDllHost.exe`를 먼저 치면 같은 시험을 DLL로 합니다.
- 서버 역할의 통신 코드(`test\peer`)는 C#으로 따로 만들었습니다. 드라이버와 시험이 같은 코드를 쓰면 같은 실수를 놓치기 때문입니다.
- 실제 통신 로그로 하는 시험(`codeclog`, `replay`)은 로그가 고객사 정보라 저장소에 없습니다.

공개 라이브러리 secsgem(`pip install secsgem==0.3.0`)을 서버로 두고 예제까지 이어서 하는 시험입니다. `sample_c` 대신 `sample_cpp`, `sample_cs`도 됩니다. GEM300 시험은 뒤에 `secs1`을 붙이면 직렬로 합니다. 둘 다 끝에 `dll`을 붙이면 DLL로 하고, 이때 C는 `sample_c_dll.exe`처럼 `_dll`이 붙은 것을 씁니다.

```
python test\interop_secsgem.py bin\x64\sample_c.exe bin\x64\client_c_test.exe
python test\interop_gem300.py  bin\x64\sample_gem300_c.exe
```

## 가져다 쓴 오픈소스

JSON 읽기, 메시지 본문 변환의 뼈대, SML 읽기는 [secs4netcpp](https://github.com/735754647/secs4netcpp)(C++, MIT)의 코드를 고쳐 넣었습니다. 통신, GEM, GEM300 부분은 직접 만들었습니다. 고쳐 쓴 파일과 라이선스 전문은 `THIRD_PARTY_NOTICES.txt`에 있고, `GemDriver.exe`나 `GemDriver.dll`을 남에게 줄 때 함께 주어야 합니다.
