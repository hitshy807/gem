// SML 읽기. secs4netcpp(MIT, Copyright (c) Hsin-chang He)의 src/sml.cpp를 고쳐 쓴 것이다. THIRD_PARTY_NOTICES.txt 참고.
// 바꾼 점: 줄 단위가 아니라 글자 단위로 읽어 한 줄에 여러 항목을 써도 되고, 개수 표시를 생략할 수 있으며, 개수가 틀리면 오류로 알린다. 0x 표기와 W 형식도 받는다.
#include "item.hpp"

#include <cctype>

namespace gem {
namespace {

class SmlParser {
public:
    explicit SmlParser(const std::string& text) : text_(text), offset_(0) {}
    Item item() { Item r = parseItem(0); skipSpace(); if (offset_ < text_.size() && text_[offset_] == '.') { offset_++; skipSpace(); } if (offset_ != text_.size()) fail("뒤에 남는 글자"); return r; }
    SmlMessage message()
    {
        skipSpace(); const std::size_t colon = text_.find(':'), first = text_.find('<'); if (colon != std::string::npos && (first == std::string::npos || colon < first)) offset_ = colon + 1; // "이름:" 은 건너뛴다
        SmlMessage r; skipSpace(); const bool quoted = consume('\''); if (!consume('S') && !consume('s')) fail("S로 시작해야 함"); r.stream = number(127); if (!consume('F') && !consume('f')) fail("F가 없음"); r.function = number(255); if (quoted && !consume('\'')) fail("'가 없음");
        skipSpace(); if (consume('W') || consume('w')) r.wait = true; skipSpace(); if (offset_ < text_.size() && text_[offset_] == '<') r.body = item(); else { if (consume('.')) skipSpace(); if (offset_ != text_.size()) fail("뒤에 남는 글자"); } return r;
    }

private:
    void fail(const std::string& what) const { throw FormatError("SML 오류: " + what + " (" + str(offset_) + "번째)"); }
    void skipSpace() { while (offset_ < text_.size() && std::isspace((byte)text_[offset_])) ++offset_; }
    bool consume(char c) { if (offset_ < text_.size() && text_[offset_] == c) { ++offset_; return true; } return false; }
    int number(int max) { int v = 0; bool any = false; while (offset_ < text_.size() && std::isdigit((byte)text_[offset_]) && v <= max) { v = v * 10 + text_[offset_++] - '0'; any = true; } if (!any || v > max) fail("숫자가 없거나 너무 큼"); return v; }

    static Fmt parseFormat(const std::string& token)
    {
        const std::string value = upper(token); Fmt f; if (value == "LIST") return Fmt::L; if (value == "BINARY") return Fmt::B; if (value == "BOOL" || value == "BOOLEAN") return Fmt::BL; if (value == "ASCII") return Fmt::A; if (value == "JIS8") return Fmt::J;
        if (parseFmt(value, f)) return f; throw FormatError("SML 오류: 모르는 형식 " + token);
    }
    std::string parseQuoted()
    {
        const char quote = text_[offset_++]; const std::size_t end = text_.find(quote, offset_); if (end == std::string::npos) fail("따옴표가 닫히지 않음"); std::string r = text_.substr(offset_, end - offset_); offset_ = end + 1; return r;
    }
    Item parseItem(int depth)
    {
        if (depth > 64) fail("너무 깊음"); skipSpace(); if (!consume('<')) fail("'<'가 없음"); skipSpace(); const std::size_t start = offset_; while (offset_ < text_.size() && std::isalnum((byte)text_[offset_])) ++offset_; const Fmt f = parseFormat(text_.substr(start, offset_ - start));
        skipSpace(); int declared = -1; if (consume('[')) { skipSpace(); declared = number(0xFFFFFF); skipSpace(); if (!consume(']')) fail("']'가 없음"); }
        if (f == Fmt::L) { std::vector<Item> r; for (skipSpace(); !consume('>'); skipSpace()) { if (offset_ >= text_.size()) fail("'>'가 없음"); r.push_back(parseItem(depth + 1)); } check(declared, r.size()); return Item::List(r); }
        if (f == Fmt::W) return parseWide(); std::string word; Json values = Json::array();
        for (skipSpace(); !consume('>'); skipSpace())
        {
            if (offset_ >= text_.size()) fail("'>'가 없음"); const char c = text_[offset_];
            if (isText(f)) { if (c == '"' || c == '\'') { word += parseQuoted(); continue; } const std::size_t b = offset_; while (offset_ < text_.size() && text_[offset_] != '>' && !std::isspace((byte)text_[offset_])) ++offset_; const Item code = Item::make(Fmt::B, Json(text_.substr(b, offset_ - b))); word += fromLatin1(code.raw()); continue; } // 따옴표 밖의 0x0D 같은 값은 글자 코드
            const std::size_t b = offset_; while (offset_ < text_.size() && text_[offset_] != '>' && !std::isspace((byte)text_[offset_])) ++offset_; std::string v = text_.substr(b, offset_ - b); if (f == Fmt::BL && same(v, "T")) v = "true"; if (f == Fmt::BL && same(v, "F")) v = "false"; values.add(Json(v));
        }
        const Item r = isText(f) ? Item::make(f, Json(word)) : Item::make(f, values); check(declared, (std::size_t)r.count()); return r;
    }
    Item parseWide() // <W "글자">는 UTF-8, <W 1 "글자">는 앞의 숫자가 문자 코드, <W 0x00 0x02 0x41>은 문자 코드까지 포함한 바이트 그대로
    {
        std::string word, bytes; int code = 0; bool quoted = false;
        for (skipSpace(); !consume('>'); skipSpace())
        {
            if (offset_ >= text_.size()) fail("'>'가 없음"); if (text_[offset_] == '"' || text_[offset_] == '\'') { word += parseQuoted(); quoted = true; continue; } if (quoted) fail("글자 뒤에 남는 값");
            const std::size_t b = offset_; while (offset_ < text_.size() && text_[offset_] != '>' && !std::isspace((byte)text_[offset_])) ++offset_; const std::string v = text_.substr(b, offset_ - b); if (starts(v, "0x") || starts(v, "0X")) { bytes += Item::make(Fmt::B, Json(v)).raw(); continue; } int64 n = 0; if (code || !parseInt(v, n) || n < 1 || n > 65535) fail("문자 코드가 아님 " + v); code = (int)n;
        }
        if (!bytes.empty() && (quoted || code)) fail("바이트와 글자를 섞을 수 없음"); return Item::raw(Fmt::W, bytes.empty() ? encodeW(word, code ? code : 2) : bytes);
    }
    void check(int declared, std::size_t n) const { if (declared >= 0 && (std::size_t)declared != n) fail("적힌 개수 " + str(declared) + "와 실제 " + str(n) + "가 다름"); }

    const std::string& text_;
    std::size_t offset_;
};

} // namespace

Item parseSmlItem(const std::string& text) { return SmlParser(text).item(); }
SmlMessage parseSmlMessage(const std::string& text) { return SmlParser(text).message(); }

std::string writeSml(const Item& i, int indent)
{
    if (!i) return ""; const std::string spaces((std::size_t)indent, ' '); const int n = i.count(); std::string o = spaces + "<" + nameOf(i.type()) + " [" + str(n) + "]";
    if (i.isList()) { o += "\n"; for (const auto& x : i.items()) o += writeSml(x, indent + 2); return o + spaces + ">\n"; }
    if (i.type() == Fmt::W) { std::string s; int code = 0; bool ok = decodeW(i.raw(), s, code) && s.find('"') == std::string::npos; try { ok = ok && encodeW(s, code) == i.raw(); } catch (const FormatError&) { ok = false; } if (ok) return o + (code == 2 ? " \"" : " " + str(code) + " \"") + s + "\">\n"; for (char c : i.raw()) o += " 0x" + hex2((byte)c, true); return o + ">\n"; }
    if (isText(i.type())) { bool open = false; for (char c : i.raw()) { const bool plain = (byte)c >= 32 && (byte)c < 127 && c != '"'; if (plain != open) { o += plain ? " \"" : "\""; open = plain; } if (plain) o.push_back(c); else o += " 0x" + hex2((byte)c, true); } return o + (open ? "\"" : n == 0 ? " \"\"" : "") + ">\n"; } // 따옴표에 넣을 수 없는 글자는 코드로 쓴다
    for (int k = 0; k < n; k++) o += " " + (i.type() == Fmt::B ? "0x" + hex2((byte)i.raw()[k], true) : i.value(k).text()); return o + ">\n";
}

} // namespace gem
