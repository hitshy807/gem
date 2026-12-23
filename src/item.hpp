// SECS-II 메시지 본문(항목)과 SML 글자 표시.
// 바이트 변환의 뼈대와 SML 읽기는 secs4netcpp(MIT, Copyright (c) Hsin-chang He)의 src/item.cpp, src/sml.cpp를 고쳐 쓴 것이다. THIRD_PARTY_NOTICES.txt 참고.
#pragma once
#include "json.hpp"

namespace gem {

/// 항목 형식. 값은 SECS-II 형식 코드(6비트)
enum class Fmt : byte { L = 0x00, B = 0x08, BL = 0x09, A = 0x10, J = 0x11, W = 0x12, I8 = 0x18, I1 = 0x19, I2 = 0x1A, I4 = 0x1C, F8 = 0x20, F4 = 0x24, U8 = 0x28, U1 = 0x29, U2 = 0x2A, U4 = 0x2C };
const char* nameOf(Fmt f);
bool parseFmt(const std::string& name, Fmt& f);             // "U4". 대소문자를 가린다
inline bool isText(Fmt f) { return f == Fmt::A || f == Fmt::J || f == Fmt::W; }

/// 항목 하나. 리스트가 아니면 받은 바이트를 그대로 들고 있어 변환 손실이 없다. 만든 뒤에는 바뀌지 않으므로 여러 스레드가 함께 읽어도 된다.
class Item {
    struct Data { Fmt type; std::vector<Item> items; std::string raw; };
    std::shared_ptr<const Data> d;
    Item(Fmt t, std::vector<Item> items, std::string raw) : d(std::make_shared<const Data>(Data{ t, std::move(items), std::move(raw) })) {}
    const Data& data() const { if (!d) throw FormatError("본문이 비어 있음"); return *d; }
    void write(std::string& out) const;
    void sml(std::string& out, int depth, int max, int& lines) const;
    static Item read(const std::string& b, std::size_t& p, int depth);
public:
    Item() {}                                               // 본문 없음
    explicit operator bool() const { return (bool)d; }

    // ---- 만들기 ----
    static Item List(std::vector<Item> v) { return Item(Fmt::L, std::move(v), ""); }
    template<class... T> static Item L(const T&... a) { return List(std::vector<Item>{ a... }); }
    static Item A(const std::string& utf8);                 // 넣을 수 없는 글자는 '?'
    static Item B(const std::string& bytes) { return Item(Fmt::B, {}, bytes); }
    static Item B(int v) { return Item(Fmt::B, {}, std::string(1, (char)v)); }
    static Item Bool(bool v) { return Item(Fmt::BL, {}, std::string(1, (char)(v ? 1 : 0))); }
    static Item U1(int64 v) { return Item(Fmt::U1, {}, std::string(1, (char)v)); }
    static Item U2(int64 v);
    static Item U4(int64 v);
    static Item make(Fmt t, const Json& v);                 // 값은 숫자·문자열·참거짓 또는 그 목록. 범위를 넘으면 FormatError
    static Item raw(Fmt t, const std::string& bytes) { return Item(t, {}, bytes); }

    // ---- 읽기. 본문이 없거나 모양이 다르면 FormatError ----
    Fmt type() const { return data().type; }
    bool isList() const { return data().type == Fmt::L; }
    const std::vector<Item>& items() const { return data().items; }
    const std::string& raw() const { return data().raw; }
    int count() const;                                      // 리스트는 항목 수, 문자열은 글자(바이트) 수, 나머지는 값의 수
    const Item& operator[](std::size_t i) const { const Data& x = data(); if (x.type != Fmt::L || i >= x.items.size()) throw FormatError("리스트 항목 " + str(i) + " 없음"); return x.items[i]; }
    std::string text() const;
    Json value(int i) const;
    int64 integer(int i = 0) const;                         // 번호 등 정수. 어떤 정수 형식이나 숫자 문자열로 와도 받는다
    double real() const { return value(0).real(); }
    const Item& needList(int n = -1) const { const Data& x = data(); if (x.type != Fmt::L || (n >= 0 && (int)x.items.size() != n)) throw FormatError("L[" + str(n) + "] 필요"); return *this; }

    // ---- 바이트 변환 ----
    static std::string encode(const Item& i) { std::string s; if (i) i.write(s); return s; }
    static Item decode(const std::string& bytes);           // 빈 본문이면 빈 Item
    // ---- JSON : {"t":"U4","v":[1]}. 문자열만 쓰면 A. {"sml":"<L ...>"}도 받는다 ----
    Json toJson() const;
    static Item fromJson(const Json& j);
    // ---- 로그용 글자 표시 ----
    std::string toSml(int maxLines = 0x7FFFFFFF) const;
};

struct SmlMessage { int stream = 0, function = 0; bool wait = false; Item body; };
Item parseSmlItem(const std::string& text);                 // <L [2] <A "abc"> <U4 1>>  개수 표시는 없어도 된다
SmlMessage parseSmlMessage(const std::string& text);        // S2F41 W <L ...>.
std::string writeSml(const Item& i, int indent = 0);        // 다시 읽으면 같은 값이 되는 표기. toSml은 로그용이라 긴 목록을 줄인다

/// W 항목(여러 나라 글자). 앞 2바이트가 문자 코드, 그 뒤가 글자다. 코드: 1 UCS-2, 2 UTF-8, 3 ASCII, 4 Latin-1, 8 Shift-JIS, 9 EUC-JP, 10 EUC-KR, 11 GB, 12 EUC-CN, 13 Big5
std::string encodeW(const std::string& utf8, int code);     // 넣을 수 없는 글자면 FormatError
bool decodeW(const std::string& raw, std::string& utf8, int& code); // 풀 수 없는 문자 코드면 false

} // namespace gem
