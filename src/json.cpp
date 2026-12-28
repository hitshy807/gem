// secs4netcpp(MIT, Copyright (c) Hsin-chang He)의 src/json.cpp, src/text_util.hpp를 고쳐 쓴 것이다. THIRD_PARTY_NOTICES.txt 참고.
// 바꾼 점: 항목 변환과 분리, 깊이 제한, 숫자를 형식에 맞춰 반올림·범위 검사, 한글을 \u로 바꾸지 않고 UTF-8 그대로 씀.
#include "json.hpp"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>

namespace gem {

void appendUtf8(std::string& output, std::uint32_t codepoint)
{
    if (codepoint <= 0x7F) output.push_back((char)codepoint);
    else if (codepoint <= 0x7FF) { output.push_back((char)(0xC0 | (codepoint >> 6))); output.push_back((char)(0x80 | (codepoint & 0x3F))); }
    else if (codepoint <= 0xFFFF) { output.push_back((char)(0xE0 | (codepoint >> 12))); output.push_back((char)(0x80 | ((codepoint >> 6) & 0x3F))); output.push_back((char)(0x80 | (codepoint & 0x3F))); }
    else { output.push_back((char)(0xF0 | (codepoint >> 18))); output.push_back((char)(0x80 | ((codepoint >> 12) & 0x3F))); output.push_back((char)(0x80 | ((codepoint >> 6) & 0x3F))); output.push_back((char)(0x80 | (codepoint & 0x3F))); }
}

namespace {

class JsonParser {
public:
    explicit JsonParser(const std::string& text) : text_(text), offset_(0) { if (starts(text, "\xEF\xBB\xBF")) offset_ = 3; }
    Json parse() { Json result = parseValue(0); skipSpace(); if (offset_ != text_.size()) fail("JSON 뒤에 남는 글자"); return result; }

private:
    void fail(const char* what) const // 편집기에서 찾기 쉽게 줄과 글자로 알린다
    {
        std::size_t line = 1, column = 1; for (std::size_t i = starts(text_, "\xEF\xBB\xBF") ? 3 : 0; i < offset_ && i < text_.size(); ++i) if (text_[i] == '\n') { ++line; column = 1; } else if (((byte)text_[i] & 0xC0) != 0x80) ++column;
        throw Error(std::string("JSON 오류: ") + what + " (" + str(line) + "번째 줄, " + str(column) + "번째 글자)");
    }
    void expected(const char* what) const { fail(offset_ < text_.size() && text_[offset_] == '/' ? "// 설명글은 쓸 수 없음" : what); }
    void skipSpace() { while (offset_ < text_.size() && std::strchr(" \t\r\n", text_[offset_]) && text_[offset_]) ++offset_; }
    char take() { if (offset_ >= text_.size()) fail("중간에 끝남"); return text_[offset_++]; }
    bool consume(char value) { skipSpace(); if (offset_ < text_.size() && text_[offset_] == value) { ++offset_; return true; } return false; }
    bool digit() const { return offset_ < text_.size() && std::isdigit((byte)text_[offset_]); }
    void expectLiteral(const char* literal) { for (const char* value = literal; *value; ++value) if (take() != *value) fail("모르는 낱말"); }

    Json parseValue(int depth)
    {
        if (depth > 200) fail("너무 깊음"); skipSpace(); if (offset_ >= text_.size()) fail("값이 없음"); const char current = text_[offset_];
        if (current == '{') return parseObject(depth);
        if (current == '[') { Json result = Json::array(); consume('['); if (consume(']')) return result; do result.add(parseValue(depth + 1)); while (consume(',')); if (!consume(']')) expected("쉼표(,)나 ']'가 와야 함"); return result; }
        if (current == '"') return Json(parseString());
        if (current == 't') { expectLiteral("true"); return Json(true); }
        if (current == 'f') { expectLiteral("false"); return Json(false); }
        if (current == 'n') { expectLiteral("null"); return Json(); }
        return parseNumber();
    }
    Json parseObject(int depth)
    {
        Json result = Json::object(); consume('{'); if (consume('}')) return result;
        do { skipSpace(); if (offset_ < text_.size() && text_[offset_] != '"') expected(text_[offset_] == '}' ? "이름이 와야 함. 마지막 쉼표(,)를 지우세요" : "따옴표로 시작하는 이름이 와야 함"); const std::string name = parseString(); if (!consume(':')) fail("':'가 없음"); result.set(name, parseValue(depth + 1)); } while (consume(','));
        if (!consume('}')) expected("쉼표(,)나 '}'가 와야 함"); return result;
    }
    std::uint32_t parseHex4()
    {
        std::uint32_t result = 0;
        for (int i = 0; i < 4; ++i) { const char value = take(); if (!std::isxdigit((byte)value)) fail("\\u 뒤가 16진수가 아님"); result = (result << 4) | (std::uint32_t)(value <= '9' ? value - '0' : (value & 0x5F) - 'A' + 10); }
        return result;
    }
    std::string parseString()
    {
        if (take() != '"') fail("'\"'가 없음"); std::string result;
        for (;;)
        {
            const char value = take(); if (value == '"') return result; if ((byte)value < 0x20) { --offset_; fail(value == '\n' || value == '\r' ? "닫는 따옴표가 없음" : "문자열에 제어 문자가 있음"); } if (value != '\\') { result.push_back(value); continue; }
            switch (take())
            {
                case '"': result.push_back('"'); break; case '\\': result.push_back('\\'); break; case '/': result.push_back('/'); break; case '\'': result.push_back('\''); break;
                case 'b': result.push_back('\b'); break; case 'f': result.push_back('\f'); break; case 'n': result.push_back('\n'); break; case 'r': result.push_back('\r'); break; case 't': result.push_back('\t'); break;
                case 'u':
                {
                    std::uint32_t codepoint = parseHex4();
                    if (codepoint >= 0xD800 && codepoint <= 0xDBFF) { if (take() != '\\' || take() != 'u') fail("\\u 짝이 없음"); const std::uint32_t low = parseHex4(); if (low < 0xDC00 || low > 0xDFFF) fail("\\u 짝이 틀림"); codepoint = 0x10000 + ((codepoint - 0xD800) << 10) + (low - 0xDC00); }
                    else if (codepoint >= 0xDC00 && codepoint <= 0xDFFF) fail("\\u 짝이 틀림");
                    appendUtf8(result, codepoint); break;
                }
                default: --offset_; fail("모르는 \\ 표기. 경로의 \\는 \\\\나 /로 적으세요");
            }
        }
    }
    Json parseNumber() // 받은 글자 그대로 둔다. 큰 정수나 소수의 끝자리가 달라지지 않는다
    {
        const std::size_t start = offset_; if (text_[offset_] == '-') ++offset_; if (!digit()) expected(offset_ < text_.size() && (text_[offset_] == ']' || text_[offset_] == '}') ? "값이 와야 함. 마지막 쉼표(,)를 지우세요" : "모르는 글자");
        if (text_[offset_] == '0') ++offset_; else while (digit()) ++offset_;
        if (offset_ < text_.size() && text_[offset_] == '.') { ++offset_; if (!digit()) fail("소수점 뒤에 숫자가 없음"); while (digit()) ++offset_; }
        if (offset_ < text_.size() && (text_[offset_] == 'e' || text_[offset_] == 'E')) { ++offset_; if (offset_ < text_.size() && (text_[offset_] == '+' || text_[offset_] == '-')) ++offset_; if (!digit()) fail("지수가 없음"); while (digit()) ++offset_; }
        return Json::number(text_.substr(start, offset_ - start));
    }

    const std::string& text_;
    std::size_t offset_;
};

void quote(std::string& output, const std::string& value)
{
    output.push_back('"');
    for (char c : value)
        switch (c)
        {
            case '"': output += "\\\""; break; case '\\': output += "\\\\"; break; case '\b': output += "\\b"; break; case '\f': output += "\\f"; break; case '\n': output += "\\n"; break; case '\r': output += "\\r"; break; case '\t': output += "\\t"; break;
            default: if ((byte)c < 0x20 || c == 0x7F) output += "\\u00" + hex2((byte)c, false); else output.push_back(c);
        }
    output.push_back('"');
}

template<class T> std::string shortestOf(T value, int digits)
{
    if (std::isnan(value)) return "NaN"; if (std::isinf(value)) return value < 0 ? "-Infinity" : "Infinity"; char b[40];
    for (int precision = digits; ; ++precision) { std::snprintf(b, sizeof b, "%.*g", precision, (double)value); if (precision >= std::numeric_limits<T>::max_digits10 || (T)std::strtod(b, 0) == value) return b; }
}

} // namespace

std::string shortest(double v) { return shortestOf(v, 15); }
std::string shortest(float v) { return shortestOf(v, 6); }
Json::Json(double v) : kind_(std::isfinite(v) ? Number : String), text_(shortest(v)) {}
Json::Json(float v) : kind_(std::isfinite(v) ? Number : String), text_(shortest(v)) {}
Json Json::number(const std::string& t) { Json j; j.kind_ = Number; j.text_ = t; return j; }
Json Json::parse(const std::string& text) { return JsonParser(text).parse(); }

void Json::write(std::string& o) const
{
    switch (kind_)
    {
        case Null: o += "null"; break; case Bool: o += bool_ ? "true" : "false"; break; case Number: o += text_; break; case String: quote(o, text_); break;
        case Array: { o.push_back('['); bool first = true; for (const auto& x : items_) { if (!first) o.push_back(','); first = false; x.write(o); } o.push_back(']'); break; }
        case Object: { o.push_back('{'); bool first = true; for (const auto& x : members_) { if (!first) o.push_back(','); first = false; quote(o, x.first); o.push_back(':'); x.second.write(o); } o.push_back('}'); break; }
    }
}
const std::vector<Json>& Json::items() const { if (kind_ != Array) throw Error("배열이어야 합니다"); return items_; }
const Json::Members& Json::members() const { if (kind_ != Object) throw Error("{이름: 값} 모양이어야 합니다"); return members_; }
const Json* Json::find(const std::string& k) const { for (const auto& x : members_) if (x.first == k) return x.second.isNull() ? 0 : &x.second; return 0; }
const Json* Json::findAnyCase(const std::string& k) const { const Json* j = find(k); if (j) return j; for (const auto& x : members_) if (same(x.first, k)) return x.second.isNull() ? 0 : &x.second; return 0; }
bool Json::has(const std::string& k) const { for (const auto& x : members_) if (x.first == k) return true; return false; }
Json& Json::set(const std::string& k, const Json& v) { if (kind_ == Null) kind_ = Object; for (auto& x : members_) if (x.first == k) { x.second = v; return *this; } members_.push_back(std::make_pair(k, v)); return *this; }

std::string Json::text() const
{
    switch (kind_) { case Null: return ""; case Bool: return bool_ ? "True" : "False"; case Number: case String: return text_; default: throw Error("값 하나가 필요한데 목록이 옴"); }
}
static Error notNumber(const std::string& t) { return Error("숫자가 아님: " + t); }
int64 Json::integer() const
{
    int64 v; double d; if (kind_ == Bool) return bool_ ? 1 : 0; if (kind_ != Number && kind_ != String) throw notNumber(kind_ == Null ? "(없음)" : "(목록)"); if (parseInt(text_, v)) return v;
    if (kind_ == String || !parseReal(text_, d)) throw notNumber(text_); d = std::nearbyint(d); if (!(d >= -9223372036854775808.0 && d < 9223372036854775808.0)) throw Error("값이 너무 큼: " + text_); return (int64)d;
}
std::uint64_t Json::unsignedInteger() const
{
    int64 v; if ((kind_ == Number || kind_ == String) && !text_.empty() && !parseInt(text_, v) && text_.find_first_not_of("0123456789") == std::string::npos) { errno = 0; std::uint64_t u = std::strtoull(text_.c_str(), 0, 10); if (errno) throw Error("값이 너무 큼: " + text_); return u; }
    if (kind_ == Number && !parseInt(text_, v)) { double d; if (parseReal(text_, d)) { d = std::nearbyint(d); if (d >= 0 && d < 18446744073709551616.0) return (std::uint64_t)d; } throw Error("범위를 벗어남: " + text_); }
    v = integer(); if (v < 0) throw Error("음수는 넣을 수 없음: " + text_); return (std::uint64_t)v;
}
double Json::real() const { double d; if (kind_ == Bool) return bool_ ? 1 : 0; if ((kind_ != Number && kind_ != String) || !parseReal(text_, d)) throw notNumber(kind_ == Number || kind_ == String ? text_ : "(없음)"); return d; }
bool Json::truth() const
{
    if (kind_ == Bool) return bool_; if (kind_ == Number) return real() != 0; if (kind_ == String) { if (same(text_, "true") || text_ == "1") return true; if (same(text_, "false") || text_ == "0") return false; } throw Error("참·거짓 값이 아님: " + (kind_ == String ? text_ : std::string("(없음)")));
}

} // namespace gem
