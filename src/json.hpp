// JSON 값. 읽기와 글자 처리는 secs4netcpp(MIT, Copyright (c) Hsin-chang He)의 src/json.cpp를 고쳐 쓴 것이다. THIRD_PARTY_NOTICES.txt 참고.
#pragma once
#include "util.hpp"

namespace gem {

class Json {
public:
    enum Kind { Null, Bool, Number, String, Array, Object };
    typedef std::vector<std::pair<std::string, Json> > Members;

    Json() {}
    Json(bool v) : kind_(Bool), bool_(v) {}
    Json(int v) : kind_(Number), text_(std::to_string(v)) {}
    Json(unsigned v) : kind_(Number), text_(std::to_string(v)) {}
    Json(long v) : kind_(Number), text_(std::to_string(v)) {}
    Json(unsigned long v) : kind_(Number), text_(std::to_string(v)) {}
    Json(long long v) : kind_(Number), text_(std::to_string(v)) {}
    Json(unsigned long long v) : kind_(Number), text_(std::to_string(v)) {}
    Json(double v);                                       // NaN과 무한대는 JSON 숫자로 쓸 수 없어 문자열로 둔다
    Json(float v);
    Json(const char* v) : kind_(String), text_(v) {}
    Json(const std::string& v) : kind_(String), text_(v) {}
    Json(const std::vector<Json>& v) : kind_(Array), items_(v) {}
    template<class T> Json(const std::vector<T>& v) : kind_(Array) { for (const auto& x : v) items_.push_back(Json(T(x))); }
    static Json object(std::initializer_list<std::pair<const char*, Json> > m = {}) { Json j; j.kind_ = Object; for (const auto& x : m) j.members_.push_back(std::make_pair(std::string(x.first), x.second)); return j; }
    static Json number(const std::string& text);           // 숫자 표기 그대로
    static Json array() { Json j; j.kind_ = Array; return j; }

    static Json parse(const std::string& text);           // 형식이 틀리면 Error
    std::string dump() const { std::string s; write(s); return s; }

    Kind kind() const { return kind_; }
    bool isNull() const { return kind_ == Null; }
    bool isArray() const { return kind_ == Array; }
    bool isObject() const { return kind_ == Object; }
    bool isString() const { return kind_ == String; }
    bool isNumber() const { return kind_ == Number; }
    bool isBool() const { return kind_ == Bool; }
    explicit operator bool() const { return kind_ != Null; }

    const std::vector<Json>& items() const;               // 배열이 아니면 오류
    const Members& members() const;                       // 객체가 아니면 오류
    const Json* find(const std::string& key) const;       // 없거나 null이면 0
    const Json* findAnyCase(const std::string& key) const;
    bool has(const std::string& key) const;               // null이어도 자리가 있으면 true
    Json& set(const std::string& key, const Json& v);
    void add(const Json& v) { items_.push_back(v); }

    std::string text() const;                             // 문자열·숫자·true/false를 글자로
    int64 integer() const;                                // 숫자나 숫자 문자열. 소수는 반올림
    std::uint64_t unsignedInteger() const;
    double real() const;
    bool truth() const;

private:
    void write(std::string& out) const;
    Kind kind_ = Null; bool bool_ = false; std::string text_; std::vector<Json> items_; Members members_;
};

std::string shortest(double v);                           // 다시 읽었을 때 같은 값이 되는 가장 짧은 표기
std::string shortest(float v);
void appendUtf8(std::string& out, std::uint32_t codepoint);

} // namespace gem
