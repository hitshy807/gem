// C++ 본체의 부품을 직접 부르는 시험: 본문·JSON·SML 변환, 저장 파일, 로그 파일. 실행하면 결과를 한 줄씩 보여 준다.
#include "../src/gem.hpp"

#include <cstdio>
#include <iostream>
#include <random>
using namespace gem;

static int passed = 0, failed = 0;
static void ck(const std::string& n, bool ok, const std::string& info = "") { ok ? passed++ : failed++; std::cout << (ok ? "PASS " : "FAIL ") << n << (info.empty() ? "" : "  (" + info + ")") << std::endl; }
static bool refused(const std::function<void()>& f) { try { f(); } catch (const Error&) { return true; } return false; }
static bool equal(const Item& a, const Item& b) { return Item::encode(a) == Item::encode(b); }

struct Maker
{
    std::mt19937 r{ 7 }; int next(int n) { return (int)(r() % (unsigned)n); }
    Item one(int depth)
    {
        static const Fmt T[] = { Fmt::L, Fmt::L, Fmt::B, Fmt::BL, Fmt::A, Fmt::J, Fmt::W, Fmt::I8, Fmt::I1, Fmt::I2, Fmt::I4, Fmt::F8, Fmt::F4, Fmt::U8, Fmt::U1, Fmt::U2, Fmt::U4 }; const Fmt t = T[next(17)];
        if (t == Fmt::L) { std::vector<Item> v; if (depth < 6) for (int n = next(6); n > 0; n--) v.push_back(one(depth + 1)); return Item::List(v); }
        if (t == Fmt::W) { static const char* S[] = { "", "ABC", "온도 이상", "スライス", "检查完成", "\xF0\x9F\x98\x80" }; const int code = 1 + next(2); return Item::raw(t, encodeW(S[next(6)], code)); }
        const int w = t == Fmt::I8 || t == Fmt::F8 || t == Fmt::U8 ? 8 : t == Fmt::I4 || t == Fmt::F4 || t == Fmt::U4 ? 4 : t == Fmt::I2 || t == Fmt::U2 ? 2 : 1; std::string b; const int n = t == Fmt::A || t == Fmt::J ? next(400) : next(5) * w;
        for (int i = 0; i < n; i++) b.push_back((char)next(256)); if (t == Fmt::BL) for (char& c : b) c = (char)(c & 1); // 참은 1로 다시 쓴다
        if (t == Fmt::F4 || t == Fmt::F8) for (int i = 0; i < n; i += w) if (((byte)b[i] & 0x7F) == 0x7F) b[i] = 0x40; // NaN은 비트 모양이 여러 가지라 JSON을 거치면 하나로 모인다. 여기서는 뺀다
        return Item::raw(t, b);
    }
};

static void codec()
{
    Maker m; int bytes = 0, json = 0, sml = 0; std::string ex;
    for (int i = 0; i < 20000; i++) { Item x = m.one(0); if (!equal(Item::decode(Item::encode(x)), x)) bytes++; if (!equal(Item::fromJson(Json::parse(x.toJson().dump())), x)) json++; try { if (!equal(parseSmlItem(writeSml(x)), x)) { sml++; if (ex.empty()) ex = writeSml(x).substr(0, 300); } } catch (const Error& e) { sml++; if (ex.empty()) ex = std::string(e.what()) + " / " + writeSml(x).substr(0, 300); } }
    ck("무작위 항목 2만 개: 바이트로 바꿨다가 되돌려도 일치", bytes == 0, str(bytes)); ck("무작위 항목 2만 개: JSON으로 바꿨다가 되돌려도 일치", json == 0, str(json)); ck("무작위 항목 2만 개: SML로 바꿨다가 되돌려도 일치", sml == 0, str(sml) + ex);
    bool ok = true; for (int n : { 0, 255, 256, 65535, 65536 }) { Item x = Item::B(std::string((std::size_t)n, 'x')); const std::string b = Item::encode(x); ok = ok && Item::decode(b).count() == n && b.size() == (std::size_t)n + (n < 256 ? 2 : n < 65536 ? 3 : 4); } ck("길이 경계(255/256/65535/65536)", ok);
    int rejected = 0, other = 0; for (int i = 0; i < 200000; i++) { std::string b; for (int n = 1 + m.next(39); n > 0; n--) b.push_back((char)m.next(256)); if (m.next(2) == 0) b[0] = (char)(1 | m.next(64) << 2); try { Item x = Item::decode(b); if (!equal(Item::decode(Item::encode(x)), x)) other++; x.toSml(); x.toJson().dump(); } catch (const FormatError&) { rejected++; } catch (const std::exception&) { other++; } }
    ck("깨진 본문 20만 개: 예상한 오류만 발생", other == 0 && rejected > 100000, "거부 " + str(rejected)); std::string deep; for (int i = 0; i < 5000; i++) deep += "\x01\x01"; ck("지나치게 깊은 리스트 거부", refused([&] { Item::decode(deep); }));
    struct { Fmt f; Json v; } bad[] = { { Fmt::U1, 256 }, { Fmt::U4, -1 }, { Fmt::U2, "abc" }, { Fmt::A, "한글" }, { Fmt::I1, -129 }, { Fmt::I2, 32768 }, { Fmt::U8, "18446744073709551616" }, { Fmt::I4, 2147483648LL }, { Fmt::B, "0x1FF" }, { Fmt::L, 1 } }; for (const auto& x : bad) ck(std::string("범위를 넘는 값 거부 ") + nameOf(x.f) + " " + x.v.text(), refused([&] { Item::make(x.f, x.v); }));
    ck("가장 큰 값", Item::make(Fmt::U8, "18446744073709551615").value(0).text() == "18446744073709551615" && Item::make(Fmt::I8, "-9223372036854775808").integer() == INT64_MIN && Item::make(Fmt::B, "0xFF").integer() == 255);
}

static void text()
{
    std::string s; int code = 0; const std::string ko = "온도 이상"; ck("여러 나라 글자: 앞 2바이트가 문자 코드", encodeW("AB", 1) == std::string("\0\1\0A\0B", 6) && encodeW("AB", 2) == std::string("\0\2AB", 4) && encodeW("", 2).empty());
    bool all = true; for (int c : { 1, 2, 10 }) all = all && decodeW(encodeW(ko, c), s, code) && s == ko && code == c; ck("한글: UCS-2, UTF-8, EUC-KR 모두 왕복", all); ck("일본어 Shift-JIS, 중국어 GB·Big5", decodeW(encodeW("スライス", 8), s, code) && s == "スライス" && decodeW(encodeW("检查完成", 11), s, code) && s == "检查完成" && decodeW(encodeW("檢查完成", 13), s, code) && s == "檢查完成");
    ck("그 문자 코드에 없는 글자는 거부", refused([&] { encodeW(ko, 3); }) && refused([&] { encodeW(ko, 8); }) && refused([&] { encodeW("A", 99); })); Item odd = Item::raw(Fmt::W, std::string("\0\x63\xFF", 3)); ck("모르는 문자 코드도 바이트는 그대로 보존", !decodeW(odd.raw(), s, code) && equal(Item::fromJson(odd.toJson()), odd) && equal(parseSmlItem(writeSml(odd)), odd));
    const Json j = Json::parse("{\"a\":[1,-2.5,1e3,\"\\uD83D\\uDE00\\n\",true,null],\"b\":{}}"); ck("JSON 읽기", j.find("a")->items().size() == 6 && j.find("a")->items()[3].text() == "\xF0\x9F\x98\x80\n" && j.find("a")->items()[1].real() == -2.5 && Json::parse(j.dump()).dump() == j.dump());
    int kept = 0; for (const char* x : { "", "{", "[1,]", "{\"a\"}", "01", "1.", "\"\\x\"", "\"\\uD800\"", "nul", "[1] 2", "\"\n\"" }) if (!refused([&] { Json::parse(x); })) { kept++; std::cout << "  받아들임: " << x << std::endl; } ck("틀린 JSON 거부", kept == 0, str(kept)); std::string nest(100000, '['); ck("지나치게 깊은 JSON 거부", refused([&] { Json::parse(nest); }));
}

static void sml()
{
    SmlMessage m = parseSmlMessage("S2F41 W\n<L [2]\n  <A \"START\">\n  <L <L <A 'LOTID'> <A \"LOT-1\">>>\n>."); ck("SML 메시지 읽기", m.stream == 2 && m.function == 41 && m.wait && m.body[0].text() == "START" && m.body[1][0][1].text() == "LOT-1");
    ck("SML 여러 형식", equal(parseSmlItem("<L <U4 1 2> <B 0x0A 0xFF> <BOOLEAN TRUE> <F4 1.5> <I2 -3> <A>>"), Item::L(Item::make(Fmt::U4, Json(std::vector<Json>{ 1, 2 })), Item::B(std::string("\x0A\xFF", 2)), Item::Bool(true), Item::make(Fmt::F4, 1.5), Item::make(Fmt::I2, -3), Item::A(""))));
    ck("SML의 여러 나라 글자", equal(parseSmlItem("<W \"온도\">"), Item::raw(Fmt::W, encodeW("온도", 2))) && equal(parseSmlItem("<W 1 \"온도\">"), Item::raw(Fmt::W, encodeW("온도", 1))) && equal(parseSmlItem("<W 0x00 0x02 0x41>"), Item::raw(Fmt::W, encodeW("A", 2))));
    int kept = 0; for (const char* x : { "<W 0x00 \"A\">", "<W 99 \"A\">", "<L <U4 1>", "<Q 1>", "<U1 256>", "<U4 abc>", "<A \"x>", "S2F41 W <L", "<L [3] <U4 1>>" }) if (!refused([&] { x[0] == 'S' ? (void)parseSmlMessage(x) : (void)parseSmlItem(x); })) { kept++; std::cout << "  받아들임: " << x << std::endl; } ck("틀린 SML 거부", kept == 0, str(kept));
    std::string big = "<L"; for (int i = 0; i < 5000; i++) big += " <U4 " + str(i) + ">"; ck("항목 5천 개짜리 SML", parseSmlItem(big + ">").count() == 5000);
}

static void files(const std::string& dir)
{
    const auto quiet = [](const std::string&) {}; int s = 0, f = 0; std::string b;
    { Spool q(combine(dir, "a.dat"), 3, true, quiet); for (int i = 0; i < 6; i++) q.add(6, i, std::string(1, (char)i)); ck("가득 차면 오래된 것부터 버림", q.count() == 3 && q.peek(s, f, b) && f == 3 && b == "\x03"); } { Spool q(combine(dir, "a.dat"), 3, true, quiet); q.pop(); ck("다시 열어도 이어짐", q.count() == 2 && q.peek(s, f, b) && f == 4); } { Spool q(combine(dir, "a.dat"), 3, true, quiet); ck("  보낸 것은 다시 나오지 않음", q.count() == 2 && q.peek(s, f, b) && f == 4); }
    { Spool q(combine(dir, "n.dat"), 2, false, quiet); ck("덮어쓰기를 끄면 새 것을 받지 않음", q.add(6, 1, "") && q.add(6, 2, "") && !q.add(6, 3, "") && q.peek(s, f, b) && f == 1); }
    { Spool q(combine(dir, "big.dat"), 1000, false, quiet); for (int i = 0; i < 60; i++) q.add(6, i, std::string(1000000, (char)i)); bool good = true; for (int i = 0; i < 59; i++) { good = good && q.peek(s, f, b) && f == i && b == std::string(1000000, (char)i); q.pop(); } ck("큰 저장 파일 정리 뒤에도 내용 정확", good && q.count() == 1); } ck("  파일도 줄어듦", readFile(combine(dir, "big.dat")).size() < 40000000);
    { const std::string p = combine(dir, "cut.dat"); { Spool q(p, 10, false, quiet); for (int i = 0; i < 3; i++) q.add(6, i, "12345"); } std::string all = readFile(p); int good = 0; for (std::size_t n = 0; n <= all.size(); n++) { writeFile(p, all.substr(0, n)); removeFile(p + ".pos"); Spool q(p, 10, false, quiet); const int want = (int)(n / (all.size() / 3)); if (q.count() == want && q.add(6, 9, "x") && q.count() == want + 1) good++; } ck("쓰다가 꺼진 저장 파일: 온전한 것까지만 살리고 계속 씀", good == (int)all.size() + 1, str(good) + "/" + str(all.size() + 1)); }
    { FileLog log(combine(dir, "log"), 30, false); std::vector<std::thread> t; for (int k = 0; k < 4; k++) t.emplace_back([&log, k] { for (int i = 0; i < 2000; i++) log.write("줄 " + str(k) + " " + str(i)); }); for (auto& x : t) x.join(); log.stop(); std::size_t lines = 0; for (const auto& n : listFiles(combine(dir, "log"), "*.log")) for (char c : readFile(combine(combine(dir, "log"), n))) lines += c == '\n'; ck("스레드 4개가 쓴 로그 8천 줄이 모두 남음", lines == 8000, str(lines)); }
    int64 tick = 0; ck("시계 형식", parseClock("20261223154530", tick) && formatTime(tick, "yyyy-MM-dd HH:mm:ss") == "2026-12-23 15:45:30" && parseClock("2026122315453012", tick) && formatTime(tick, "ss.ff") == "30.12" && !parseClock("20261323154530", tick) && !parseClock("20260229000000", tick) && parseClock("20280229000000", tick)); ck("Base64", unbase64(base64(std::string("\0\xFF\x10", 3))) == std::string("\0\xFF\x10", 3) && base64("ab") == "YWI=" && refused([] { unbase64("a*b="); }));
}

static void config(const std::string& dir)
{
    const std::string p = combine(dir, "c.json"); const auto why = [&p](const std::string& j) { writeFile(p, j); try { Config::load(p); } catch (const Error& e) { return std::string(e.what()); } return std::string(); }; const auto tells = [&why](const char* j, const char* text) { return why(j).find(text) != std::string::npos; };
    ck("설정: 이름을 잘못 적은 항목을 찾아 줌", tells("{\"devicedId\":1}", "모르는 항목 'devicedId'") && tells("{\"variables\":[{\"id\":1},{\"id\":2,\"nmae\":\"A\"}]}", "variables: 2번째: 모르는 항목 'nmae'") && tells("{\"gem300\":{\"slot\":25}}", "gem300: 모르는 항목 'slot'") && tells("{\"events\":[5]}", "events: 1번째"), why("{\"events\":[5]}"));
    ck("설정: 대소문자가 달라도 읽고, _나 /로 시작하는 설명글은 넘어감", why("{\"_memo\":\"적어 둔 글\",\"DeviceId\":7,\"events\":[{\"id\":1,\"//\":\"설명\"}]}").empty() && Config::load(p)->deviceId == 7);
    ck("설정: 빠뜨리거나 잘못 적은 번호", tells("{\"variables\":[{\"name\":\"LotId\"}]}", "변수 'LotId'의 id가 없거나 0보다 작음") && tells("{\"events\":[{\"id\":-3,\"name\":\"E\"}]}", "이벤트 'E'의 id가 없거나") && tells("{\"alarms\":[{\"text\":\"A\"}]}", "알람 'A'의 id가 없거나") && tells("{\"idFormat\":\"U2\",\"events\":[{\"id\":70000}]}", "번호 70000을 idFormat U2(으)로 보낼 수 없음") && why("{\"idFormat\":\"U2\",\"events\":[{\"id\":65535}]}").empty(), why("{\"idFormat\":\"U2\",\"events\":[{\"id\":70000}]}"));
    for (const char* x : { "\"port\":70000", "\"apiPort\":-1", "\"onlineMode\":\"rmote\"", "\"initialControl\":\"on\"", "\"clockFormat\":\"yyyy-mm-dd hh:nn\"", "\"mode\":\"Active\"", "\"t3\":0", "\"constants\":[{\"id\":5,\"type\":\"U2\",\"min\":1,\"max\":600,\"value\":900}]", "\"recipeDir\":\"C:\\temp\"", "\"xgem\":{\"askOnlin\":true}", "\"xgem\":{\"codeType\":\"Q\"}", "\"xgem\":{\"recipeSeparator\":\"\"}", "\"xgem\":{\"messages\":[\"S2F22\"]}", "\"passthrough\":[\"2F21\"]", "\"idFormat\":\"BL\"" }) { const std::string e = why("{" + std::string(x) + "}"); ck(std::string("설정: 틀린 값을 알려 줌 ") + x, !e.empty(), e.substr(e.find(" - ") == std::string::npos ? 0 : e.find(" - ") + 3)); }
    { std::string bad; for (const char* x : { "\"alarms\":[{\"id\":0,\"text\":\"A\"}]", "\"clockFormat\":\"yyyy-MM-ddTHH:mm:ssZ\"", "\"logDays\":9999", "\"spoolMax\":0", "\"t1Ms\":1,\"t4\":300" }) { const std::string e = why("{" + std::string(x) + "}"); if (!e.empty()) bad += std::string(x) + ": " + e + " "; } ck("설정: 드물지만 쓸 수 있는 값은 거절하지 않음(번호 0, 시각 끝의 Z, 쓰지 않는 항목)", bad.empty(), bad); }
    ck("설정: 메시지 이름은 소문자로 적어도 됨", why("{\"passthrough\":[\" s2f21 \"]}").empty() && Config::load(p)->passthrough[0] == "S2F21");
    ck("설정: xgem과 번호표 안에도 설명글을 쓸 수 있음", why("{\"xgem\":{\"_memo\":\"글\",\"askOnline\":true},\"gem300\":{\"variableIds\":{\"_memo\":\"글\",\"CarrierID\":5006},\"eventIds\":{\"#\":\"글\"}}}").empty() && Config::load(p)->xgem.askOnline && Config::load(p)->gem300.variableIds.size() == 1);
    ck("설정: 틀린 곳을 줄과 글자로 알려 줌", tells("{\n  \"port\": 5000\n  \"apiPort\": 5100\n}", "쉼표(,)나 '}'가 와야 함 (3번째 줄, 3번째 글자)") && tells("{\n  \"가나\": 1,\n}", "마지막 쉼표(,)를 지우세요 (3번째 줄, 1번째 글자)") && tells("{\"events\":[{\"id\":1},]}", "마지막 쉼표(,)를 지우세요") && tells("{\"events\":[{\"id\":1} {\"id\":2}]}", "쉼표(,)나 ']'가 와야 함") && tells("{ // 설명\n}", "// 설명글은 쓸 수 없음") && tells("{\"port\":5000, // 설명\n\"apiPort\":5100}", "// 설명글은 쓸 수 없음") && tells("{\"recipeDir\":\"C:\\Data\"}", "경로의 \\는 \\\\나 /로 적으세요") && tells("{\"model\":\"A\n}", "닫는 따옴표가 없음 (1번째 줄") && tells("{\"port\": ", "값이 없음"), why("{\n  \"port\": 5000\n  \"apiPort\": 5100\n}"));
    { const std::wstring t = L"{\"model\":\"가나\"}"; std::string ansi(100, 0); ansi.resize((std::size_t)WideCharToMultiByte(CP_ACP, 0, t.data(), (int)t.size(), &ansi[0], (int)ansi.size(), 0, 0)); std::string uni("\xFF\xFE"); uni.append((const char*)t.data(), t.size() * 2); std::string big = uni; for (std::size_t i = 0; i + 1 < big.size(); i += 2) std::swap(big[i], big[i + 1]); const auto model = [&](const std::string& s) { writeFile(p, s); return Config::load(p)->model; }; ck("설정: 메모장의 ANSI, 유니코드, UTF-8로 저장한 것을 모두 읽음", (GetACP() != 949 || model(ansi) == "가나") && model(uni) == "가나" && model(big) == "가나" && model("\xEF\xBB\xBF" + narrow(t)) == "가나"); ck("설정: UTF-8에 깨진 바이트가 하나 있어도 나머지 한글은 그대로", model("{\"model\":\"가나다\",\"_memo\":\"\xB0\"}") == "가나다" && model("\xEF\xBB\xBF{\"model\":\"가\",\"_memo\":\"\xB0\xA1\xB0\xA1\"}") == "가"); }
}

int main()
{
    SetConsoleOutputCP(CP_UTF8); const int64 t = monotonicMs(); const std::string dir = combine(fullPath(narrow([] { wchar_t b[MAX_PATH + 1]; GetTempPathW(MAX_PATH, b); return std::wstring(b); }())), "gemunit_" + str(GetCurrentProcessId())); makeFolders(dir);
    try { codec(); text(); sml(); files(dir); config(dir); } catch (const std::exception& e) { ck(std::string("예상하지 못한 오류 ") + e.what(), false); }
    for (const std::string& d : { combine(dir, "log"), dir }) { for (const auto& n : listFiles(d, "*")) removeFile(combine(d, n)); RemoveDirectoryW(wide(d).c_str()); } char sec[16]; std::snprintf(sec, sizeof sec, "%.1f", (monotonicMs() - t) / 1000.0); std::cout << "== unit: " << passed << " 통과, " << failed << " 실패, " << sec << "초" << std::endl; return failed ? 1 : 0;
}
