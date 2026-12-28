// 뼈대는 secs4netcpp(MIT, Copyright (c) Hsin-chang He)의 src/item.cpp를 고쳐 쓴 것이다. THIRD_PARTY_NOTICES.txt 참고.
// 바꾼 점: 값을 원본 바이트로 보관, 깊이·길이·남는 바이트를 엄격히 검사, W(여러 나라 글자) 형식 추가, 우리 JSON 모양 사용.
#include "item.hpp"

#include <cstring>

namespace gem {

static const struct { Fmt f; const char* name; int width; } FORMATS[] = {
    { Fmt::L, "L", 1 }, { Fmt::B, "B", 1 }, { Fmt::BL, "BL", 1 }, { Fmt::A, "A", 1 }, { Fmt::J, "J", 1 }, { Fmt::W, "W", 1 }, { Fmt::I8, "I8", 8 }, { Fmt::I1, "I1", 1 }, { Fmt::I2, "I2", 2 }, { Fmt::I4, "I4", 4 },
    { Fmt::F8, "F8", 8 }, { Fmt::F4, "F4", 4 }, { Fmt::U8, "U8", 8 }, { Fmt::U1, "U1", 1 }, { Fmt::U2, "U2", 2 }, { Fmt::U4, "U4", 4 } };
static int widthOf(Fmt f) { for (const auto& x : FORMATS) if (x.f == f) return x.width; return 0; } // 0 = 없는 형식
const char* nameOf(Fmt f) { for (const auto& x : FORMATS) if (x.f == f) return x.name; return "?"; }
bool parseFmt(const std::string& n, Fmt& f) { for (const auto& x : FORMATS) if (n == x.name) { f = x.f; return true; } return false; }

// ---------------- W 항목 ----------------
static int codePage(int code)
{
    switch (code) { case 2: return CP_UTF8; case 3: return 20127; case 4: return 28591; case 5: case 6: return 874; case 8: return 932; case 9: return 20932; case 10: return 949; case 11: case 12: return 936; case 13: return 950; default: return 0; }
}
std::string encodeW(const std::string& utf8, int code)
{
    if (utf8.empty()) return ""; std::string r; r.push_back((char)(code >> 8)); r.push_back((char)code); std::wstring w = wide(utf8);
    if (code == 1) { for (wchar_t c : w) { r.push_back((char)(c >> 8)); r.push_back((char)c); } return r; } if (code == 2) return r + utf8;
    int cp = codePage(code); if (!cp) throw FormatError("W 항목에서 지원하지 않는 문자 코드 " + str(code)); BOOL lost = FALSE;
    int n = WideCharToMultiByte(cp, WC_NO_BEST_FIT_CHARS, w.data(), (int)w.size(), 0, 0, 0, &lost); if (n <= 0 || lost) throw FormatError("문자 코드 " + str(code) + "에 없는 글자: " + utf8);
    std::string b(n, 0); WideCharToMultiByte(cp, WC_NO_BEST_FIT_CHARS, w.data(), (int)w.size(), &b[0], n, 0, 0); return r + b;
}
bool decodeW(const std::string& raw, std::string& utf8, int& code)
{
    utf8.clear(); code = 2; if (raw.empty()) return true; if (raw.size() < 2) return false; code = (byte)raw[0] << 8 | (byte)raw[1]; std::string b = raw.substr(2); std::wstring w;
    if (code == 1) { if (b.size() % 2) return false; for (std::size_t i = 0; i < b.size(); i += 2) w.push_back((wchar_t)((byte)b[i] << 8 | (byte)b[i + 1])); }
    else { int cp = codePage(code); if (!cp) return false; if (!b.empty()) { int n = MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, b.data(), (int)b.size(), 0, 0); if (n <= 0) return false; w.resize(n); MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, b.data(), (int)b.size(), &w[0], n); } }
    utf8 = narrow(w); return true;
}

// ---------------- 만들기 ----------------
template<class U> static void appendBe(std::string& out, U v) { for (int shift = (int)(sizeof(U) - 1) * 8; shift >= 0; shift -= 8) out.push_back((char)((v >> shift) & 0xFF)); }
template<class U> static U readBe(const std::string& b, std::size_t p) { U v = 0; for (std::size_t i = 0; i < sizeof(U); i++) v = (U)(v << 8 | (byte)b[p + i]); return v; }

Item Item::A(const std::string& utf8) { return Item(Fmt::A, {}, toLatin1(utf8, false)); }
Item Item::U2(int64 v) { std::string s; appendBe(s, (std::uint16_t)v); return Item(Fmt::U2, {}, s); }
Item Item::U4(int64 v) { std::string s; appendBe(s, (std::uint32_t)v); return Item(Fmt::U4, {}, s); }

static int64 ranged(const Json& v, int64 lo, int64 hi) { int64 n = v.integer(); if (n < lo || n > hi) throw Error("범위를 벗어남"); return n; }
static void appendValue(std::string& out, Fmt t, Json v)
{
    if (v.isString()) { std::string s = v.text(); if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { if (s.size() > 18 || s.find_first_not_of("0123456789abcdefABCDEF", 2) != std::string::npos) throw Error("16진수가 아님"); v = Json((unsigned long long)std::strtoull(s.c_str() + 2, 0, 16)); } }
    switch (t)
    {
        case Fmt::B: case Fmt::U1: out.push_back((char)ranged(v, 0, 255)); break; case Fmt::BL: out.push_back((char)(v.truth() ? 1 : 0)); break; case Fmt::I1: out.push_back((char)ranged(v, -128, 127)); break;
        case Fmt::I2: appendBe(out, (std::uint16_t)ranged(v, -32768, 32767)); break; case Fmt::I4: appendBe(out, (std::uint32_t)ranged(v, INT32_MIN, INT32_MAX)); break; case Fmt::I8: appendBe(out, (std::uint64_t)v.integer()); break;
        case Fmt::U2: appendBe(out, (std::uint16_t)ranged(v, 0, 65535)); break; case Fmt::U4: appendBe(out, (std::uint32_t)ranged(v, 0, 4294967295LL)); break; case Fmt::U8: appendBe(out, v.unsignedInteger()); break;
        case Fmt::F4: { float f = (float)v.real(); std::uint32_t u; std::memcpy(&u, &f, 4); appendBe(out, u); break; } case Fmt::F8: { double f = v.real(); std::uint64_t u; std::memcpy(&u, &f, 8); appendBe(out, u); break; }
        default: throw Error("모르는 형식");
    }
}
Item Item::make(Fmt t, const Json& v)
{
    if (t == Fmt::L) { std::vector<Item> r; if (v.isNull()) return List(r); if (!v.isArray()) throw FormatError("L 형식에는 배열이 필요합니다"); for (const auto& x : v.items()) { Item i = fromJson(x); if (!i) throw FormatError("리스트 안에 빈 값이 있음"); r.push_back(i); } return List(r); }
    try
    {
        if (t == Fmt::A || t == Fmt::J) return Item(t, {}, toLatin1(v.text(), true)); if (t == Fmt::W) return Item(t, {}, encodeW(v.text(), 2));
        std::string raw; if (v.isNull()) return Item(t, {}, raw); if (v.isArray()) for (const auto& x : v.items()) appendValue(raw, t, x); else appendValue(raw, t, v); return Item(t, {}, raw);
    }
    catch (const FormatError&) { throw; }
    catch (const Error& e) { throw FormatError(std::string(nameOf(t)) + " 값 오류 " + v.dump().substr(0, 100) + ": " + e.what()); }
}

// ---------------- 읽기 ----------------
int Item::count() const { const Data& x = data(); if (x.type == Fmt::L) return (int)x.items.size(); if (x.type == Fmt::W) return x.raw.size() < 2 ? 0 : (int)x.raw.size() - 2; return (int)x.raw.size() / widthOf(x.type); }
std::string Item::text() const
{
    const Data& x = data(); if (x.type == Fmt::A || x.type == Fmt::J) return fromLatin1(x.raw); if (x.type == Fmt::L) throw FormatError("문자열이 아님");
    if (x.type == Fmt::W) { std::string s; int code; if (!decodeW(x.raw, s, code)) throw FormatError("W 항목의 문자 코드를 풀 수 없음"); return s; } return count() == 0 ? "" : value(0).text();
}
Json Item::value(int i) const
{
    const Data& x = data(); int w = widthOf(x.type); if (x.type == Fmt::L || x.type == Fmt::W || i < 0 || ((std::size_t)i + 1) * w > x.raw.size()) throw FormatError("값 " + str(i) + " 없음"); std::size_t p = (std::size_t)i * w;
    switch (x.type)
    {
        case Fmt::BL: return Json(x.raw[p] != 0); case Fmt::I1: return Json((int)(signed char)x.raw[p]); case Fmt::I2: return Json((int)(std::int16_t)readBe<std::uint16_t>(x.raw, p)); case Fmt::I4: return Json((int)(std::int32_t)readBe<std::uint32_t>(x.raw, p)); case Fmt::I8: return Json((long long)readBe<std::uint64_t>(x.raw, p));
        case Fmt::U2: return Json((unsigned)readBe<std::uint16_t>(x.raw, p)); case Fmt::U4: return Json((unsigned)readBe<std::uint32_t>(x.raw, p)); case Fmt::U8: return Json((unsigned long long)readBe<std::uint64_t>(x.raw, p));
        case Fmt::F4: { std::uint32_t u = readBe<std::uint32_t>(x.raw, p); float f; std::memcpy(&f, &u, 4); return Json(f); } case Fmt::F8: { std::uint64_t u = readBe<std::uint64_t>(x.raw, p); double f; std::memcpy(&f, &u, 8); return Json(f); }
        default: return Json((int)(byte)x.raw[p]);
    }
}
int64 Item::integer(int i) const
{
    const Data& x = data(); if (x.type == Fmt::A || x.type == Fmt::W) { int64 r; std::string s = text(); if (i == 0 && parseInt(s, r)) return r; throw FormatError("숫자가 아님: " + s); }
    if (x.type == Fmt::F4 || x.type == Fmt::F8) throw FormatError("정수가 아님"); Json v = value(i); try { return v.integer(); } catch (const Error&) { throw FormatError("값이 너무 큼"); }
}

// ---------------- 바이트 변환 ----------------
void Item::write(std::string& out) const
{
    const Data& x = data(); std::size_t n = x.type == Fmt::L ? x.items.size() : x.raw.size(); if (n > 0xFFFFFF) throw FormatError("항목이 너무 큼"); int k = n < 256 ? 1 : n < 65536 ? 2 : 3;
    out.push_back((char)((byte)x.type << 2 | k)); for (int shift = (k - 1) * 8; shift >= 0; shift -= 8) out.push_back((char)(n >> shift)); if (x.type == Fmt::L) for (const auto& i : x.items) i.write(out); else out += x.raw;
}
Item Item::decode(const std::string& b) { if (b.empty()) return Item(); std::size_t p = 0; Item i = read(b, p, 0); if (p != b.size()) throw FormatError("본문 뒤에 남는 바이트"); return i; }
Item Item::read(const std::string& b, std::size_t& p, int depth)
{
    if (depth > 64) throw FormatError("리스트가 너무 깊음"); if (p >= b.size()) throw FormatError("본문이 중간에 끊김"); int h = (byte)b[p++], k = h & 3; Fmt t = (Fmt)(h >> 2); int w = widthOf(t);
    if (k == 0 || w == 0) throw FormatError("모르는 형식 바이트 0x" + hex2((unsigned)h, true)); if (p + k > b.size()) throw FormatError("길이가 끊김"); std::size_t n = 0; while (k-- > 0) n = n << 8 | (byte)b[p++];
    if (t == Fmt::L) { if (n > (b.size() - p) / 2) throw FormatError("리스트 개수가 본문보다 큼"); std::vector<Item> a; a.reserve(n); for (std::size_t i = 0; i < n; i++) a.push_back(read(b, p, depth + 1)); return List(std::move(a)); } // 항목은 최소 2바이트
    if (n > b.size() - p) throw FormatError("값이 중간에 끊김"); if (n % w != 0) throw FormatError("값 길이가 형식과 맞지 않음"); if (t == Fmt::W && n == 1) throw FormatError("W 항목에 문자 코드 2바이트가 없음"); p += n; return Item(t, {}, b.substr(p - n, n));
}

// ---------------- JSON ----------------
static std::string toHex(const std::string& b) { std::string r; for (char c : b) r += hex2((byte)c, false); return r; }
Json Item::toJson() const
{
    const Data& x = data(); Json j = Json::object({ { "t", nameOf(x.type) } });
    if (x.type == Fmt::L) { Json a = Json::array(); for (const auto& i : x.items) a.add(i.toJson()); return j.set("v", a); } if (x.type == Fmt::A || x.type == Fmt::J) return j.set("v", text());
    if (x.type == Fmt::W) // 되돌렸을 때 바이트가 똑같지 않으면 원본을 16진수로 준다
    {
        std::string s; int code; bool ok = decodeW(x.raw, s, code); try { ok = ok && encodeW(s, code) == x.raw; } catch (const FormatError&) { ok = false; } if (ok) j.set("v", s).set("code", code); else j.set("hex", toHex(x.raw)); return j;
    }
    Json a = Json::array(); for (int i = 0, n = count(); i < n; i++) a.add(value(i)); return j.set("v", a);
}
Item Item::fromJson(const Json& j)
{
    if (j.isNull()) return Item(); if (j.isString()) return make(Fmt::A, j); Fmt f = Fmt::A; const Json* t = j.isObject() ? j.find("t") : 0; if (j.isObject() && j.find("sml")) return parseSmlItem(j.find("sml")->text());
    if (!t || !parseFmt(t->text(), f)) throw FormatError("항목은 {\"t\":형식,\"v\":값} 이어야 합니다"); const Json* v = j.find("v");
    if (const Json* h = j.find("hex")) { std::string s = h->text(), b; if (s.size() % 2 || s.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) throw FormatError("hex는 16진수 두 글자씩이어야 합니다"); for (std::size_t i = 0; i < s.size(); i += 2) b.push_back((char)std::strtoul(s.substr(i, 2).c_str(), 0, 16)); if (f == Fmt::L || b.size() % widthOf(f)) throw FormatError("hex 길이가 형식과 맞지 않음"); return raw(f, b); }
    if (f == Fmt::W && j.find("code")) return raw(f, encodeW(v ? v->text() : "", (int)j.find("code")->integer())); return make(f, v ? *v : Json());
}

// ---------------- SML 쓰기 ----------------
std::string Item::toSml(int max) const { std::string s; int lines = 0; sml(s, 1, max, lines); if (lines > max) s += "\t... (" + str(lines - max) + "줄 생략)\r\n"; return s; }
void Item::sml(std::string& o, int depth, int max, int& lines) const
{
    const Data& x = data(); bool show = ++lines <= max; std::string tab(depth, '\t'); int n = count();
    if (x.type == Fmt::L) { if (show) o += tab + "<L[" + str(n) + (n == 0 ? "]>\r\n" : "]\r\n"); if (n == 0) return; for (const auto& i : x.items) i.sml(o, depth + 1, max, lines); if (++lines <= max) o += tab + ">\r\n"; return; }
    if (!show) return; o += tab + "<" + nameOf(x.type) + "[" + str(n) + "]";
    if (isText(x.type)) { std::string s; int code; if (x.type != Fmt::W) s = text(); else if (!decodeW(x.raw, s, code)) s = "문자 코드를 풀 수 없음 " + toHex(x.raw.substr(0, 32)); for (char& c : s) if ((byte)c < 32) c = '.'; std::string more; if (max != 0x7FFFFFFF && s.size() > 20000) { std::size_t k = 20000; while (k > 0 && ((byte)s[k] & 0xC0) == 0x80) k--; s.resize(k); more = " ... (모두 " + str(n) + "글자)"; } o += " \"" + s + "\"" + more; }
    else { for (int i = 0; i < n && i < 16; i++) o += " " + (x.type == Fmt::B ? "0x" + hex2((byte)x.raw[i], false) : value(i).text()); if (n > 16) o += " ..."; }
    o += ">\r\n";
}

} // namespace gem
