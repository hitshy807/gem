// XGEM을 쓰던 VC++ 프로그램을 위한 연결 코드. 이 파일 하나만 넣으면 된다. 파일과 클래스, 함수의 이름과 인자 순서가 XGEM과 같다. 통신은 실행 파일 옆의 GemDriver.dll이 한다(비트 수는 프로그램과 같아야 한다).
// 바꿀 곳은 세 군데다.
//   1. 프로젝트의 XGem.h를 이 파일로 바꾸고 #include "xgemlib.h"를 지운다. CXGem m_XGem; 은 그대로 둔다.
//   2. 대화상자에서 XGEM 컨트롤을 지우고, DDX_Control(pDX, IDC_EXGEMCTRL1, m_XGem); 줄을 지운다.
//   3. ON_EVENT(...)로 이은 이벤트를 Initialize보다 앞에서 아래처럼 잇는다. 이벤트를 받는 함수는 그대로 둔다.
//        m_XGem.OnGEMReqRemoteCommand(this, &CMyDlg::OnGEMReqRemoteCommandExgemctrl1);
// 이벤트는 화면을 가진 스레드에서 Initialize를 부르면 그 스레드로 오고(XGEM과 같다), 아니면 드라이버의 스레드 하나에서 차례로 온다.
// 글자는 CString이나 _T("...")로 주고, 글자 배열과 돌려받는 글자는 CString*로 준다. 이벤트의 글자도 CString, CString*로 받는다. LPCTSTR, std::string, BSTR(배열은 std::string*, BSTR*)도 되므로 XGEM에서 옮긴 함수는 고치지 않아도 된다. BSTR*로 돌려받은 글자는 SysFreeString으로 지운다.
// '만들어진 부분'은 generate.py가 api.txt로 만든다. 직접 고치지 않는다. Visual Studio 2010 이상.
#pragma once
#ifndef _WINDOWS_
#include <windows.h>
#endif
#include <oleauto.h>
#include <cstdlib>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "user32.lib")

namespace xgem {

// ---------------- 글자 ----------------
inline std::wstring wide(const char* s, int n, UINT code) { const int k = n > 0 ? MultiByteToWideChar(code, 0, s, n, 0, 0) : 0; std::wstring w(k, L'\0'); if (k > 0) MultiByteToWideChar(code, 0, s, n, &w[0], k); return w; }
inline std::string narrow(const wchar_t* s, int n, UINT code) { const int k = n > 0 ? WideCharToMultiByte(code, 0, s, n, 0, 0, 0, 0) : 0; std::string b(k, '\0'); if (k > 0) WideCharToMultiByte(code, 0, s, n, &b[0], k, 0, 0); return b; }
inline std::wstring wide(const std::string& utf8) { return wide(utf8.data(), (int)utf8.size(), CP_UTF8); }
inline std::string local(const std::string& utf8) { const std::wstring w = wide(utf8); return narrow(w.data(), (int)w.size(), CP_ACP); } // 이 PC의 문자 코드로
inline std::string utf8(const wchar_t* s) { return s ? narrow(s, lstrlenW(s), CP_UTF8) : std::string(); }
inline std::string utf8(const char* s) { if (!s) return std::string(); const std::wstring w = wide(s, lstrlenA(s), CP_ACP); return narrow(w.data(), (int)w.size(), CP_UTF8); }

class Text // 글자 하나를 주는 인자
{
    std::string v;
public:
    Text(const char* s) : v(utf8(s)) {} Text(const wchar_t* s) : v(utf8(s)) {} Text(const std::string& s) : v(utf8(s.c_str())) {} Text(const std::wstring& s) : v(utf8(s.c_str())) {}
#ifdef __CSTRINGT_H__
    template<class C, class R> Text(const ATL::CStringT<C, R>& s) : v(utf8((const C*)s)) {}
#endif
    const std::string& get() const { return v; }
};
class Texts // 글자 배열을 주는 인자. 개수가 0이면 NULL도 된다
{
    const void* p; std::string (*f)(const void*, long); template<class S> static std::string one(const void* p, long i) { return Text(static_cast<const S*>(p)[i]).get(); }
public:
    Texts(int) : p(0), f(0) {} Texts(std::nullptr_t) : p(0), f(0) {} template<class S> Texts(S* s) : p(s), f(&one<S>) {}
    bool empty() const { return p == 0; } std::string at(long i) const { return f(p, i); }
};
inline void assign(std::string& to, const std::string& v) { to = local(v); }
inline void assign(std::wstring& to, const std::string& v) { to = wide(v); }
inline void assign(BSTR& to, const std::string& v) { const std::wstring w = wide(v); to = SysAllocStringLen(w.data(), (UINT)w.size()); }
#ifdef __CSTRINGT_H__
template<class R> void assign(ATL::CStringT<char, R>& to, const std::string& v) { to = local(v).c_str(); }
template<class R> void assign(ATL::CStringT<wchar_t, R>& to, const std::string& v) { to = wide(v).c_str(); }
#endif
class Out // 글자를 돌려받는 인자
{
    void* p; void (*f)(void*, long, const std::string&); template<class S> static void one(void* p, long i, const std::string& v) { assign(static_cast<S*>(p)[i], v); }
public:
    Out(int) : p(0), f(0) {} Out(std::nullptr_t) : p(0), f(0) {} template<class S> Out(S* s) : p(s), f(&one<S>) {}
    void set(long i, const std::string& v) const { if (p) f(p, i, v); }
};

// ---------------- 주고받는 값 ----------------
struct Value { std::string one; std::vector<std::string> many; };
class Reader // JSON 배열 읽기. 글자든 숫자든 글자로 읽는다
{
    const char* s;
    char next() { while (*s && (unsigned char)*s <= ' ') s++; return *s; }
    std::string word() { std::string r; while (*s && *s != ',' && *s != ']' && *s != '}' && (unsigned char)*s > ' ') r += *s++; if (r.empty() && *s) s++; return r == "true" ? "1" : r == "false" ? "0" : r == "null" ? "" : r; }
    static void add(std::string& r, unsigned c) { if (c < 0x80) r += (char)c; else if (c < 0x800) { r += (char)(0xC0 | c >> 6); r += (char)(0x80 | (c & 63)); } else if (c < 0x10000) { r += (char)(0xE0 | c >> 12); r += (char)(0x80 | (c >> 6 & 63)); r += (char)(0x80 | (c & 63)); } else { r += (char)(0xF0 | c >> 18); r += (char)(0x80 | (c >> 12 & 63)); r += (char)(0x80 | (c >> 6 & 63)); r += (char)(0x80 | (c & 63)); } }
    unsigned hex() { unsigned c = 0; for (int i = 0; i < 4 && *s; i++, s++) c = c * 16 + (*s <= '9' ? *s - '0' : (*s | 32) - 'a' + 10); return c; }
    std::string text()
    {
        std::string r; for (s++; *s && *s != '"';) { char c = *s++; if (c != '\\' || !*s) { r += c; continue; } c = *s++; if (c == 'u') { unsigned u = hex(); if (u >= 0xD800 && u < 0xDC00 && s[0] == '\\' && s[1] == 'u') { s += 2; u = 0x10000 + ((u - 0xD800) << 10) + (hex() - 0xDC00); } add(r, u); } else r += c == 'n' ? '\n' : c == 'r' ? '\r' : c == 't' ? '\t' : c == 'b' ? '\b' : c == 'f' ? '\f' : c; } if (*s) s++; return r;
    }
    std::string one() { return next() == '"' ? text() : word(); }
public:
    explicit Reader(const char* t) : s(t) {}
    std::vector<Value> list() { std::vector<Value> r; if (next() != '[') return r; s++; while (next() && *s != ']') { Value v; if (*s == '[') { s++; while (next() && *s != ']') { v.many.push_back(one()); if (next() == ',') s++; } if (*s) s++; } else v.one = one(); r.push_back(v); if (next() == ',') s++; } if (*s) s++; return r; }
    long answer(std::vector<Value>& out) { long code = -10034; if (next() != '{') return code; s++; while (next() && *s != '}') { const std::string k = text(); if (next() == ':') s++; if (k == "out") { next(); out = list(); } else if (k == "ret") code = std::atol(one().c_str()); else one(); if (next() == ',') s++; } return code; }
};
inline std::string base64(const BYTE* b, std::size_t n) { static const char t[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; std::string r; for (std::size_t i = 0; i < n; i += 3) { const unsigned x = b[i] << 16 | (i + 1 < n ? b[i + 1] << 8 : 0) | (i + 2 < n ? b[i + 2] : 0); r += t[x >> 18]; r += t[x >> 12 & 63]; r += i + 1 < n ? t[x >> 6 & 63] : '='; r += i + 2 < n ? t[x & 63] : '='; } return r; }
inline std::vector<BYTE> unbase64(const std::string& s) { std::vector<BYTE> r; unsigned x = 0; int n = 0; for (std::size_t i = 0; i < s.size(); i++) { const char c = s[i]; const int v = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1; if (v < 0) continue; x = x << 6 | v; if (++n == 4) { r.push_back((BYTE)(x >> 16)); r.push_back((BYTE)(x >> 8)); r.push_back((BYTE)x); x = 0; n = 0; } } if (n == 3) { r.push_back((BYTE)(x >> 10)); r.push_back((BYTE)(x >> 2)); } else if (n == 2) r.push_back((BYTE)(x >> 4)); return r; }
inline long total(const long* v, long n) { long t = 0; for (long i = 0; v && i < n; i++) t += v[i]; return t; }

class Call // 함수에 줄 인자를 JSON 배열로 적고, 돌려받은 값을 옮긴다
{
    std::string j; void next() { j += j.empty() ? '[' : ','; } void number(long v) { char b[24]; _ltoa_s(v, b, 10); j += b; }
    void text(const std::string& s) { j += '"'; for (std::size_t i = 0; i < s.size(); i++) { const char c = s[i]; if (c == '"' || c == '\\') { j += '\\'; j += c; } else if ((unsigned char)c < ' ') { static const char h[] = "0123456789abcdef"; j += "\\u00"; j += h[c >> 4]; j += h[c & 15]; } else j += c; } j += '"'; }
    bool ok(const void* p, long n) { if (n == 0 || (n > 0 && p)) return true; bad = true; return false; } Call(const Call&); Call& operator=(const Call&);
public:
    bool bad; std::vector<Value> out; Call() : bad(false) {}
    Call& i(long v) { next(); number(v); return *this; } Call& s(const Text& v) { next(); text(v.get()); return *this; }
    Call& is(const long* v, long n) { if (!ok(v, n)) return *this; next(); j += '['; for (long k = 0; k < n; k++) { if (k) j += ','; number(v[k]); } j += ']'; return *this; }
    Call& ss(const Texts& v, long n) { if (!ok(v.empty() ? 0 : &v, n)) return *this; next(); j += '['; for (long k = 0; k < n; k++) { if (k) j += ','; text(v.at(k)); } j += ']'; return *this; }
    Call& b(const BYTE* v, long n) { if (!ok(v, n)) return *this; next(); j += '"'; j += base64(v, n); j += '"'; return *this; }
    std::string json() const { return j.empty() ? "[]" : j + "]"; }
    void give(std::size_t k, long* to) const { if (to && k < out.size()) *to = std::atol(out[k].one.c_str()); } void give(std::size_t k, const Out& to) const { if (k < out.size()) to.set(0, out[k].one); }
    void give(std::size_t k, long* to, long n) const { if (to && k < out.size()) for (long i = 0; i < n && i < (long)out[k].many.size(); i++) to[i] = std::atol(out[k].many[i].c_str()); }
    void give(std::size_t k, const Out& to, long n) const { if (k < out.size()) for (long i = 0; i < n && i < (long)out[k].many.size(); i++) to.set(i, out[k].many[i]); }
};

// ---------------- 이벤트를 받는 함수에 주는 값 ----------------
class Str // 글자 하나
{
    std::string a; std::wstring w; BSTR b; Str(const Str&); Str& operator=(const Str&);
public:
    explicit Str(const std::string& v) : a(local(v)), w(wide(v)), b(0) {} ~Str() { SysFreeString(b); }
    operator const char*() { return a.c_str(); } operator const wchar_t*() { return w.c_str(); } operator BSTR() { if (!b) b = SysAllocString(w.c_str()); return b; } operator std::string() { return a; } operator std::wstring() { return w; }
#if defined(__AFXSTR_H__) || defined(__ATLSTR_H__)
    operator CStringA() { return CStringA(a.c_str()); } operator CStringW() { return CStringW(w.c_str()); }
#endif
};
class Strs // 글자 배열. 받는 함수가 끝나면 지워진다
{
    std::vector<std::string> a; std::vector<std::wstring> w; std::vector<BSTR> b; Strs(const Strs&); Strs& operator=(const Strs&);
#if defined(__AFXSTR_H__) || defined(__ATLSTR_H__)
    std::vector<CStringA> ca; std::vector<CStringW> cw;
public:
    operator CStringA*() { ca.clear(); for (std::size_t i = 0; i < a.size(); i++) ca.push_back(CStringA(a[i].c_str())); ca.resize(a.size() + 1); return &ca[0]; } operator CStringW*() { cw.clear(); for (std::size_t i = 0; i < w.size(); i++) cw.push_back(CStringW(w[i].c_str())); cw.resize(w.size() + 1); return &cw[0]; }
#endif
public:
    explicit Strs(const std::vector<std::string>& v) { for (std::size_t i = 0; i < v.size(); i++) { a.push_back(local(v[i])); w.push_back(wide(v[i])); } a.resize(v.size() + 1); w.resize(v.size() + 1); } ~Strs() { for (std::size_t i = 0; i < b.size(); i++) SysFreeString(b[i]); } // 비어 있어도 가리킬 곳이 있도록 하나씩 더 둔다
    operator BSTR*() { if (b.empty()) for (std::size_t i = 0; i < w.size(); i++) b.push_back(SysAllocString(w[i].c_str())); return &b[0]; } operator std::string*() { return &a[0]; } operator std::wstring*() { return &w[0]; }
};
class Args // 이벤트의 인자들
{
    std::vector<Value> v; std::vector<std::shared_ptr<Str> > s1; std::vector<std::shared_ptr<Strs> > s2; std::deque<std::vector<long> > n; std::deque<std::vector<BYTE> > x; Args(const Args&); Args& operator=(const Args&);
    const Value& at(std::size_t k) { if (k >= v.size()) v.resize(k + 1); return v[k]; }
public:
    explicit Args(const std::vector<Value>& a) : v(a) {}
    long i(std::size_t k) { return std::atol(at(k).one.c_str()); } Str& s(std::size_t k) { s1.push_back(std::shared_ptr<Str>(new Str(at(k).one))); return *s1.back(); } Strs& ss(std::size_t k) { s2.push_back(std::shared_ptr<Strs>(new Strs(at(k).many))); return *s2.back(); }
    long* is(std::size_t k) { const std::vector<std::string>& m = at(k).many; n.push_back(std::vector<long>(m.size() + 1)); for (std::size_t j = 0; j < m.size(); j++) n.back()[j] = std::atol(m[j].c_str()); return &n.back()[0]; } BYTE* b(std::size_t k) { x.push_back(unbase64(at(k).one)); x.back().push_back(0); return &x.back()[0]; }
};
struct Handler { virtual ~Handler() {} virtual void run(Args& a) = 0; };

} // namespace xgem

/// XGEM과 같은 순서로 쓴다: Initialize → Start → OnXGemStateEvent(4) → GEMSetEstablish(1) → ... → Stop → Close. 모든 함수는 성공하면 0, 실패하면 음수를 돌려준다.
class CXGem
{
public:
    // <만들어진 부분: 함수>
    // ---- 시작과 끝 ----
    long Initialize(const xgem::Text& strConfig) { xgem::Call c; c.s(strConfig); return run("Initialize", c); } // 설정 파일을 읽는다
    long Start() { xgem::Call c; return run("Start", c); } // 드라이버를 켠다. 켜지면 OnXGemStateEvent로 4가 온다
    long Stop() { xgem::Call c; return run("Stop", c); } // 통신을 끊고 드라이버를 끈다. 다시 Start 할 수 있다
    long Close() { xgem::Call c; return run("Close", c); } // 설정까지 내려놓는다
    long GEMSetEstablish(long nEnable) { xgem::Call c; c.i(nEnable); return run("GEMSetEstablish", c); } // 서버와의 통신을 켜거나(1) 끈다(0)
    long GEMSetParam(const xgem::Text& strName, const xgem::Text& strValue) { xgem::Call c; c.s(strName).s(strValue); return run("GEMSetParam", c); } // 주소와 시간 설정을 바꾼다. 통신을 켜기 전에 부른다
    long GEMGetParam(const xgem::Text& strName, const xgem::Out& pstrValue) { xgem::Call c; c.s(strName); const long r = run("GEMGetParam", c); if (r == 0) { c.give(0, pstrValue); } return r; } // 주소와 시간 설정을 읽는다
    // ---- 제어 상태 ----
    long GEMReqOffline() { xgem::Call c; return run("GEMReqOffline", c); } // 장비 오프라인으로 바꾼다
    long GEMReqLocal() { xgem::Call c; return run("GEMReqLocal", c); } // 온라인 Local로 바꾼다
    long GEMReqRemote() { xgem::Call c; return run("GEMReqRemote", c); } // 온라인 Remote로 바꾼다
    long GEMReqHostOffline() { xgem::Call c; return run("GEMReqHostOffline", c); } // 서버 오프라인으로 바꾼다
    long GEMRspOffline(long nMsgId, long nAck) { xgem::Call c; c.i(nMsgId).i(nAck); return run("GEMRspOffline", c); } // 서버의 오프라인 요청에 답한다. 0이면 받아들임
    long GEMRspOnline(long nMsgId, long nAck) { xgem::Call c; c.i(nMsgId).i(nAck); return run("GEMRspOnline", c); } // 서버의 온라인 요청에 답한다. 0이면 받아들임
    // ---- 변수, 이벤트, 알람 ----
    long GEMSetVariable(long nCount, const long* pnIds, const xgem::Texts& pstrValues) { xgem::Call c; c.i(nCount).is(pnIds, nCount).ss(pstrValues, nCount); return run("GEMSetVariable", c); } // 변수 값을 넣는다
    long GEMGetVariable(long nCount, const long* pnIds, const xgem::Out& pstrValues) { xgem::Call c; c.i(nCount).is(pnIds, nCount); const long r = run("GEMGetVariable", c); if (r == 0) { c.give(0, pstrValues, nCount); } return r; } // 변수 값을 읽는다
    long GEMSetVarName(long nCount, const xgem::Texts& pstrNames, const xgem::Texts& pstrValues) { xgem::Call c; c.i(nCount).ss(pstrNames, nCount).ss(pstrValues, nCount); return run("GEMSetVarName", c); } // 변수를 이름으로 찾아 값을 넣는다
    long GEMGetVarName(long nCount, const xgem::Texts& pstrNames, const xgem::Out& pstrValues) { xgem::Call c; c.i(nCount).ss(pstrNames, nCount); const long r = run("GEMGetVarName", c); if (r == 0) { c.give(0, pstrValues, nCount); } return r; } // 변수를 이름으로 찾아 값을 읽는다
    long GEMSetVariables(long nObjectId, long nId) { xgem::Call c; c.i(nObjectId).i(nId); return run("GEMSetVariables", c); } // 만들어 둔 목록을 변수에 넣는다
    long GEMSetVariableEx(long nObjectId, long nId) { xgem::Call c; c.i(nObjectId).i(nId); return run("GEMSetVariableEx", c); } // GEMSetVariables와 같다
    long GEMGetVariables(long* pnObjectId, long nId) { xgem::Call c; c.i(nId); const long r = run("GEMGetVariables", c); if (r == 0) { c.give(0, pnObjectId); } return r; } // 변수의 목록을 읽을 수 있게 연다
    long GEMSetEvent(long nId) { xgem::Call c; c.i(nId); return run("GEMSetEvent", c); } // 이벤트를 보고한다
    long GEMSetAlarm(long nId, long nState) { xgem::Call c; c.i(nId).i(nState); return run("GEMSetAlarm", c); } // 알람을 켜거나(1) 끈다(0)
    long GEMSetEventEnable(long nCount, const long* pnIds, long nEnable) { xgem::Call c; c.i(nCount).is(pnIds, nCount).i(nEnable); return run("GEMSetEventEnable", c); } // 이벤트를 보고할지 정한다
    long GEMGetEventEnable(long nCount, const long* pnIds, long* pnEnable) { xgem::Call c; c.i(nCount).is(pnIds, nCount); const long r = run("GEMGetEventEnable", c); if (r == 0) { c.give(0, pnEnable, nCount); } return r; } // 이벤트를 보고하는지 읽는다
    long GEMSetAlarmEnable(long nCount, const long* pnIds, long nEnable) { xgem::Call c; c.i(nCount).is(pnIds, nCount).i(nEnable); return run("GEMSetAlarmEnable", c); } // 알람을 보고할지 정한다
    long GEMGetAlarmEnable(long nCount, const long* pnIds, long* pnEnable) { xgem::Call c; c.i(nCount).is(pnIds, nCount); const long r = run("GEMGetAlarmEnable", c); if (r == 0) { c.give(0, pnEnable, nCount); } return r; } // 알람을 보고하는지 읽는다
    long GEMGetAlarmInfo(long nCount, const long* pnIds, long* pnCodes, const xgem::Out& pstrTexts) { xgem::Call c; c.i(nCount).is(pnIds, nCount); const long r = run("GEMGetAlarmInfo", c); if (r == 0) { c.give(0, pnCodes, nCount); c.give(1, pstrTexts, nCount); } return r; } // 알람의 종류와 설명을 읽는다
    long GEMGetSVInfo(long nCount, const long* pnIds, const xgem::Out& pstrMins, const xgem::Out& pstrMaxs) { xgem::Call c; c.i(nCount).is(pnIds, nCount); const long r = run("GEMGetSVInfo", c); if (r == 0) { c.give(0, pstrMins, nCount); c.give(1, pstrMaxs, nCount); } return r; } // 변수의 최솟값과 최댓값을 읽는다
    long GEMSetSpecificMessage(long nObjectId, const xgem::Text& strName) { xgem::Call c; c.i(nObjectId).s(strName); return run("GEMSetSpecificMessage", c); } // 형식이 공개되어 있지 않다
    long GEMGetSpecificMessage(long nObjectId, const xgem::Text& strName) { xgem::Call c; c.i(nObjectId).s(strName); return run("GEMGetSpecificMessage", c); } // 형식이 공개되어 있지 않다
    long GEMReqStartPolling(const xgem::Text& strName, long nInterval) { xgem::Call c; c.s(strName).i(nInterval); return run("GEMReqStartPolling", c); } // 공유 메모리에서 값을 읽어 가는 기능은 없다
    long GEMReqStopPolling(const xgem::Text& strName) { xgem::Call c; c.s(strName); return run("GEMReqStopPolling", c); } // 공유 메모리에서 값을 읽어 가는 기능은 없다
    // ---- 설정값(EC) ----
    long GEMRspChangeECV(long nMsgId, long nResult) { xgem::Call c; c.i(nMsgId).i(nResult); return run("GEMRspChangeECV", c); } // 서버가 설정값을 바꾸려는 요청에 답한다. 0이면 받아들임
    long GEMSetECVChanged(long nCount, const long* pnIds, const xgem::Texts& pstrValues) { xgem::Call c; c.i(nCount).is(pnIds, nCount).ss(pstrValues, nCount); return run("GEMSetECVChanged", c); } // 장비 화면에서 설정값을 바꿨다고 알린다
    long GEMGetECVInfo(long nCount, const long* pnIds, const xgem::Out& pstrNames, const xgem::Out& pstrDefaults, const xgem::Out& pstrMins, const xgem::Out& pstrMaxs, const xgem::Out& pstrUnits) { xgem::Call c; c.i(nCount).is(pnIds, nCount); const long r = run("GEMGetECVInfo", c); if (r == 0) { c.give(0, pstrNames, nCount); c.give(1, pstrDefaults, nCount); c.give(2, pstrMins, nCount); c.give(3, pstrMaxs, nCount); c.give(4, pstrUnits, nCount); } return r; } // 설정값의 이름, 기본값, 범위, 단위를 읽는다
    long GEMReqAllECInfo() { xgem::Call c; return run("GEMReqAllECInfo", c); } // 설정값 전체를 달라고 한다. OnGEMRspAllECInfo로 온다
    // ---- 원격 명령, 화면 메시지, 시각 ----
    long GEMRspRemoteCommand(long nMsgId, const xgem::Text& strCommand, long nCode, long nCount, const xgem::Texts& pstrNames, const long* pnCodes) { xgem::Call c; c.i(nMsgId).s(strCommand).i(nCode).i(nCount).ss(pstrNames, nCount).is(pnCodes, nCount); return run("GEMRspRemoteCommand", c); } // 원격 명령에 답한다
    long GEMSetTerminalMessage(long nTerminal, const xgem::Text& strText) { xgem::Call c; c.i(nTerminal).s(strText); return run("GEMSetTerminalMessage", c); } // 서버에 화면 메시지를 보낸다
    long GEMReqGetDateTime() { xgem::Call c; return run("GEMReqGetDateTime", c); } // 서버에 시각을 물어본다. OnGEMRspGetDateTime으로 온다
    long GEMRspGetDateTime(long nMsgId, const xgem::Text& strTime) { xgem::Call c; c.i(nMsgId).s(strTime); return run("GEMRspGetDateTime", c); } // 서버가 물어본 시각에 답한다
    long GEMRspDateTime(long nMsgId, long nResult) { xgem::Call c; c.i(nMsgId).i(nResult); return run("GEMRspDateTime", c); } // 서버가 시각을 맞추라는 요청에 답한다. 0이면 받아들임
    long GEMReqLoopback(long nCount, const long* pnValues) { xgem::Call c; c.i(nCount).is(pnValues, nCount); return run("GEMReqLoopback", c); } // 연결 확인용 메시지를 보낸다
    // ---- 레시피 ----
    long GEMSetPPChanged(long nMode, const xgem::Text& strRecipe, long nLength, const BYTE* pBody) { xgem::Call c; c.i(nMode).s(strRecipe).i(nLength).b(pBody, nLength); return run("GEMSetPPChanged", c); } // 장비에서 레시피를 만들거나(1) 고치거나(2) 지웠다고(3) 알린다
    long GEMSetPPFmtChanged(long nMode, const xgem::Text& strRecipe, const xgem::Text& strModel, const xgem::Text& strRevision, long nCount, const xgem::Texts& pstrCodes, const long* pnParamCounts, const xgem::Texts& pstrParameters) { xgem::Call c; c.i(nMode).s(strRecipe).s(strModel).s(strRevision).i(nCount).ss(pstrCodes, nCount).is(pnParamCounts, nCount).ss(pstrParameters, xgem::total(pnParamCounts, nCount)); return run("GEMSetPPFmtChanged", c); } // 위와 같다. 항목형 레시피
    long GEMReqPPLoadInquire(const xgem::Text& strRecipe, long nLength) { xgem::Call c; c.s(strRecipe).i(nLength); return run("GEMReqPPLoadInquire", c); } // 레시피를 올려도 되는지 서버에 물어본다
    long GEMRspPPLoadInquire(long nMsgId, const xgem::Text& strRecipe, long nResult) { xgem::Call c; c.i(nMsgId).s(strRecipe).i(nResult); return run("GEMRspPPLoadInquire", c); } // 서버가 레시피를 내려도 되는지 물어본 것에 답한다
    long GEMReqPPSend(const xgem::Text& strRecipe, long nLength, const BYTE* pBody) { xgem::Call c; c.s(strRecipe).i(nLength).b(pBody, nLength); return run("GEMReqPPSend", c); } // 레시피를 서버로 보낸다
    long GEMRspPPSend(long nMsgId, const xgem::Text& strRecipe, long nResult) { xgem::Call c; c.i(nMsgId).s(strRecipe).i(nResult); return run("GEMRspPPSend", c); } // 서버가 보낸 레시피를 받았는지 답한다
    long GEMReqPP(const xgem::Text& strRecipe) { xgem::Call c; c.s(strRecipe); return run("GEMReqPP", c); } // 서버에 레시피를 달라고 한다
    long GEMRspPP(long nMsgId, const xgem::Text& strRecipe, long nLength, const BYTE* pBody) { xgem::Call c; c.i(nMsgId).s(strRecipe).i(nLength).b(pBody, nLength); return run("GEMRspPP", c); } // 서버가 달라고 한 레시피를 준다
    long GEMRspPPDelete(long nMsgId, long nCount, const xgem::Texts& pstrRecipes, long nResult) { xgem::Call c; c.i(nMsgId).i(nCount).ss(pstrRecipes, nCount).i(nResult); return run("GEMRspPPDelete", c); } // 서버의 레시피 삭제 요청에 답한다
    long GEMRspPPList(long nMsgId, long nCount, const xgem::Texts& pstrRecipes) { xgem::Call c; c.i(nMsgId).i(nCount).ss(pstrRecipes, nCount); return run("GEMRspPPList", c); } // 서버가 물어본 레시피 목록을 준다
    long GEMReqPPFmtSend(const xgem::Text& strRecipe, const xgem::Text& strModel, const xgem::Text& strRevision, long nCount, const xgem::Texts& pstrCodes, const long* pnParamCounts, const xgem::Texts& pstrParameters) { xgem::Call c; c.s(strRecipe).s(strModel).s(strRevision).i(nCount).ss(pstrCodes, nCount).is(pnParamCounts, nCount).ss(pstrParameters, xgem::total(pnParamCounts, nCount)); return run("GEMReqPPFmtSend", c); } // 항목형 레시피를 서버로 보낸다
    long GEMReqPPFmtSend2(const xgem::Text& strRecipe, const xgem::Text& strModel, const xgem::Text& strRevision, long nCount, const xgem::Texts& pstrCodes, const long* pnParamCounts, const xgem::Texts& pstrNames, const xgem::Texts& pstrValues) { xgem::Call c; c.s(strRecipe).s(strModel).s(strRevision).i(nCount).ss(pstrCodes, nCount).is(pnParamCounts, nCount).ss(pstrNames, xgem::total(pnParamCounts, nCount)).ss(pstrValues, xgem::total(pnParamCounts, nCount)); return run("GEMReqPPFmtSend2", c); } // 항목마다 이름과 값이 있는 레시피를 서버로 보낸다
    long GEMRspPPFmtSend(long nMsgId, const xgem::Text& strRecipe, long nResult) { xgem::Call c; c.i(nMsgId).s(strRecipe).i(nResult); return run("GEMRspPPFmtSend", c); } // 서버가 보낸 항목형 레시피를 받았는지 답한다
    long GEMReqPPFmt(const xgem::Text& strRecipe) { xgem::Call c; c.s(strRecipe); return run("GEMReqPPFmt", c); } // 서버에 항목형 레시피를 달라고 한다
    long GEMRspPPFmt(long nMsgId, const xgem::Text& strRecipe, const xgem::Text& strModel, const xgem::Text& strRevision, long nCount, const xgem::Texts& pstrCodes, const long* pnParamCounts, const xgem::Texts& pstrParameters) { xgem::Call c; c.i(nMsgId).s(strRecipe).s(strModel).s(strRevision).i(nCount).ss(pstrCodes, nCount).is(pnParamCounts, nCount).ss(pstrParameters, xgem::total(pnParamCounts, nCount)); return run("GEMRspPPFmt", c); } // 서버가 달라고 한 항목형 레시피를 준다
    long GEMRspPPFmt2(long nMsgId, const xgem::Text& strRecipe, const xgem::Text& strModel, const xgem::Text& strRevision, long nCount, const xgem::Texts& pstrCodes, const long* pnParamCounts, const xgem::Texts& pstrNames, const xgem::Texts& pstrValues) { xgem::Call c; c.i(nMsgId).s(strRecipe).s(strModel).s(strRevision).i(nCount).ss(pstrCodes, nCount).is(pnParamCounts, nCount).ss(pstrNames, xgem::total(pnParamCounts, nCount)).ss(pstrValues, xgem::total(pnParamCounts, nCount)); return run("GEMRspPPFmt2", c); } // 위와 같다. 항목마다 이름과 값이 있는 레시피
    long GEMReqPPFmtVerification(const xgem::Text& strRecipe, long nCount, const long* pnCodes, const xgem::Texts& pstrLines, const xgem::Texts& pstrTexts) { xgem::Call c; c.s(strRecipe).i(nCount).is(pnCodes, nCount).ss(pstrLines, nCount).ss(pstrTexts, nCount); return run("GEMReqPPFmtVerification", c); } // 받은 레시피를 검사한 결과를 서버에 알린다
    long GEMReqPPSendEx(const xgem::Text& strRecipe, const xgem::Text& strPath) { xgem::Call c; c.s(strRecipe).s(strPath); return run("GEMReqPPSendEx", c); } // 레시피 파일을 서버로 보낸다
    long GEMRspPPSendEx(long nMsgId, const xgem::Text& strRecipe, const xgem::Text& strPath, long nResult) { xgem::Call c; c.i(nMsgId).s(strRecipe).s(strPath).i(nResult); return run("GEMRspPPSendEx", c); } // 서버가 보낸 레시피 파일을 받았는지 답한다
    long GEMReqPPEx(const xgem::Text& strRecipe, const xgem::Text& strPath) { xgem::Call c; c.s(strRecipe).s(strPath); return run("GEMReqPPEx", c); } // 서버에 레시피를 파일로 달라고 한다
    long GEMRspPPEx(long nMsgId, const xgem::Text& strRecipe, const xgem::Text& strPath) { xgem::Call c; c.i(nMsgId).s(strRecipe).s(strPath); return run("GEMRspPPEx", c); } // 서버가 달라고 한 레시피를 파일로 준다
    // ---- 메시지 직접 만들기 ----
    long MakeObject(long* pnObjectId) { xgem::Call c; const long r = run("MakeObject", c); if (r == 0) { c.give(0, pnObjectId); } return r; } // 빈 목록을 만든다
    long SetListItem(long nObjectId, long nCount) { xgem::Call c; c.i(nObjectId).i(nCount); return run("SetListItem", c); } // 목록을 넣는다. 이어서 넣는 count개가 그 안에 들어간다
    long GetListItem(long nObjectId, long* pnCount) { xgem::Call c; c.i(nObjectId); const long r = run("GetListItem", c); if (r == 0) { c.give(0, pnCount); } return r; } // 목록을 읽는다. 이어서 읽는 count개가 그 안에 든 것이다
    long GetCurrentItemInfo(long nObjectId, long* pnType, long* pnCount) { xgem::Call c; c.i(nObjectId); const long r = run("GetCurrentItemInfo", c); if (r == 0) { c.give(0, pnType); c.give(1, pnCount); } return r; } // 다음에 읽을 항목의 형식 코드와 개수
    long GetAllStringItem(long nObjectId, const xgem::Out& pstrText) { xgem::Call c; c.i(nObjectId); const long r = run("GetAllStringItem", c); if (r == 0) { c.give(0, pstrText); } return r; } // 전체를 글자 하나로 읽는다
    long SetAllStringItem(long nObjectId, const xgem::Text& strText) { xgem::Call c; c.i(nObjectId).s(strText); return run("SetAllStringItem", c); } // 글자 하나로 전체를 넣는다
    long SendSECSMessage(long nObjectId, long nStream, long nFunction, long nSysbyte) { xgem::Call c; c.i(nObjectId).i(nStream).i(nFunction).i(nSysbyte); return run("SendSECSMessage", c); } // 만든 메시지를 보낸다
    long OpenGEMObject(long* pnQuery, const xgem::Text& strType, const xgem::Text& strName) { xgem::Call c; c.s(strType).s(strName); const long r = run("OpenGEMObject", c); if (r == 0) { c.give(0, pnQuery); } return r; } // 캐리어, 잡, 기판의 속성을 읽을 수 있게 연다
    long GetAttrData(long* pnObjectId, long nQuery, const xgem::Text& strName) { xgem::Call c; c.i(nQuery).s(strName); const long r = run("GetAttrData", c); if (r == 0) { c.give(0, pnObjectId); } return r; } // 연 것에서 속성 하나를 읽는다
    long CloseGEMObject(long nQuery) { xgem::Call c; c.i(nQuery); return run("CloseGEMObject", c); } // 연 것을 닫는다
    // ---- 가동 상태(E116) ----
    long EPTSetModuleState(const xgem::Text& strModule, long nState, const xgem::Text& strTask, long nReason, const xgem::Text& strText) { xgem::Call c; c.s(strModule).i(nState).s(strTask).i(nReason).s(strText); return run("EPTSetModuleState", c); } // 단위 하나의 가동 상태를 알린다
    long EPTSetEquipmentState(long nState, long nReason, const xgem::Text& strText) { xgem::Call c; c.i(nState).i(nReason).s(strText); return run("EPTSetEquipmentState", c); } // 장비 전체의 가동 상태를 알린다
    // ---- 로드포트와 캐리어(E87) ----
    long CMSSetLPInfo(const xgem::Text& strLoc, long nTransfer, long nAccess, long nReserved, long nAssociated, const xgem::Text& strCarrier) { xgem::Call c; c.s(strLoc).i(nTransfer).i(nAccess).i(nReserved).i(nAssociated).s(strCarrier); return run("CMSSetLPInfo", c); } // 로드포트의 상태를 한 번에 정한다. 처음 켰을 때
    long CMSSetCarrierLocationInfo(const xgem::Text& strLoc, const xgem::Text& strCarrier) { xgem::Call c; c.s(strLoc).s(strCarrier); return run("CMSSetCarrierLocationInfo", c); } // 캐리어 자리에 무엇이 있는지 정한다. 처음 켰을 때
    long CMSSetCarrierInfo(const xgem::Text& strCarrier, const xgem::Text& strLoc, long nIdState, long nMapState, long nAccess, const xgem::Text& strMap, long nCount, const xgem::Texts& pstrLots, const xgem::Texts& pstrSubstrates, const xgem::Text& strUsage) { xgem::Call c; c.s(strCarrier).s(strLoc).i(nIdState).i(nMapState).i(nAccess).s(strMap).i(nCount).ss(pstrLots, nCount).ss(pstrSubstrates, nCount).s(strUsage); return run("CMSSetCarrierInfo", c); } // 캐리어 하나의 정보를 되살린다
    long CMSDelCarrierInfo(const xgem::Text& strCarrier) { xgem::Call c; c.s(strCarrier); return run("CMSDelCarrierInfo", c); } // 캐리어 하나의 정보를 지운다
    long CMSDelAllCarrierInfo() { xgem::Call c; return run("CMSDelAllCarrierInfo", c); } // 캐리어 정보를 모두 지운다
    long CMSGetAllCarrierInfo(long* pnObjectId, long* pnCount) { xgem::Call c; const long r = run("CMSGetAllCarrierInfo", c); if (r == 0) { c.give(0, pnObjectId); c.give(1, pnCount); } return r; } // 캐리어 전체를 읽을 수 있게 연다
    long CMSSetPresenceSensor(const xgem::Text& strLoc, long nState) { xgem::Call c; c.s(strLoc).i(nState); return run("CMSSetPresenceSensor", c); } // 캐리어 감지 센서가 켜짐(1)·꺼짐(0)
    long CMSSetCarrierOnOff(const xgem::Text& strLoc, long nState) { xgem::Call c; c.s(strLoc).i(nState); return run("CMSSetCarrierOnOff", c); } // 캐리어가 놓임(1)·치워짐(0)
    long CMSSetPIOSignalState(const xgem::Text& strLoc, long nSignal, long nState) { xgem::Call c; c.s(strLoc).i(nSignal).i(nState); return run("CMSSetPIOSignalState", c); } // 자동 반송 신호가 바뀜
    long CMSSetReadyToLoad(const xgem::Text& strLoc) { xgem::Call c; c.s(strLoc); return run("CMSSetReadyToLoad", c); } // 캐리어를 놓을 수 있음
    long CMSSetReadyToUnload(const xgem::Text& strLoc) { xgem::Call c; c.s(strLoc); return run("CMSSetReadyToUnload", c); } // 캐리어를 가져갈 수 있음
    long CMSSetCarrierMovement(const xgem::Text& strLoc, const xgem::Text& strCarrier) { xgem::Call c; c.s(strLoc).s(strCarrier); return run("CMSSetCarrierMovement", c); } // 캐리어를 이 자리로 옮겼음
    long CMSSetCarrierAccessing(const xgem::Text& strLoc, long nState, const xgem::Text& strCarrier) { xgem::Call c; c.s(strLoc).i(nState).s(strCarrier); return run("CMSSetCarrierAccessing", c); } // 캐리어를 쓰기 시작함(1), 다 씀(2), 도중에 멈춤(3)
    long CMSSetCarrierID(const xgem::Text& strLoc, const xgem::Text& strCarrier, long nResult) { xgem::Call c; c.s(strLoc).s(strCarrier).i(nResult); return run("CMSSetCarrierID", c); } // 캐리어 번호를 읽은 결과
    long CMSSetSlotMap(const xgem::Text& strLoc, const xgem::Text& strMap, const xgem::Text& strCarrier, long nResult) { xgem::Call c; c.s(strLoc).s(strMap).s(strCarrier).i(nResult); return run("CMSSetSlotMap", c); } // 슬롯을 읽은 결과
    long CMSSetCarrierIDStatus(const xgem::Text& strCarrier, long nState) { xgem::Call c; c.s(strCarrier).i(nState); return run("CMSSetCarrierIDStatus", c); } // 번호 확인 상태를 직접 정한다
    long CMSSetSlotMapStatus(const xgem::Text& strCarrier, long nState) { xgem::Call c; c.s(strCarrier).i(nState); return run("CMSSetSlotMapStatus", c); } // 슬롯 확인 상태를 직접 정한다
    long CMSSetSubstrateCount(const xgem::Text& strCarrier, long nCount) { xgem::Call c; c.s(strCarrier).i(nCount); return run("CMSSetSubstrateCount", c); } // 캐리어 안의 기판 수
    long CMSSetUsage(const xgem::Text& strCarrier, const xgem::Text& strUsage) { xgem::Call c; c.s(strCarrier).s(strUsage); return run("CMSSetUsage", c); } // 캐리어의 쓰임새
    long CMSSetCarrierOutStart(const xgem::Text& strLoc, const xgem::Text& strCarrier) { xgem::Call c; c.s(strLoc).s(strCarrier); return run("CMSSetCarrierOutStart", c); } // 보관 칸에서 로드포트로 내보내기 시작함
    long CMSSetBufferCapacityChanged(const xgem::Text& strPart, const xgem::Text& strType, long nCapacity, long nFree, long nUnprocessed) { xgem::Call c; c.s(strPart).s(strType).i(nCapacity).i(nFree).i(nUnprocessed); return run("CMSSetBufferCapacityChanged", c); } // 보관 칸의 남은 수. 드라이버가 스스로 세므로 값은 쓰지 않는다
    long CMSSetMaterialArrived(const xgem::Text& strMaterial) { xgem::Call c; c.s(strMaterial); return run("CMSSetMaterialArrived", c); } // 자재가 도착했음
    long CMSReqBind(const xgem::Text& strLoc, const xgem::Text& strCarrier, const xgem::Text& strMap) { xgem::Call c; c.s(strLoc).s(strCarrier).s(strMap); return run("CMSReqBind", c); } // 로드포트에 올 캐리어를 정해 둔다
    long CMSReqCancelBind(const xgem::Text& strLoc, const xgem::Text& strCarrier) { xgem::Call c; c.s(strLoc).s(strCarrier); return run("CMSReqCancelBind", c); } // 위에서 정한 것을 없앤다
    long CMSReqProceedCarrier(const xgem::Text& strLoc, const xgem::Text& strCarrier, const xgem::Text& strMap, long nCount, const xgem::Texts& pstrLots, const xgem::Texts& pstrSubstrates, const xgem::Text& strUsage) { xgem::Call c; c.s(strLoc).s(strCarrier).s(strMap).i(nCount).ss(pstrLots, nCount).ss(pstrSubstrates, nCount).s(strUsage); return run("CMSReqProceedCarrier", c); } // 작업자가 캐리어를 확인했음
    long CMSReqCancelCarrier(const xgem::Text& strLoc, const xgem::Text& strCarrier) { xgem::Call c; c.s(strLoc).s(strCarrier); return run("CMSReqCancelCarrier", c); } // 작업자가 캐리어를 돌려보냄
    long CMSReqCarrierIn(const xgem::Text& strLoc, const xgem::Text& strCarrier) { xgem::Call c; c.s(strLoc).s(strCarrier); return run("CMSReqCarrierIn", c); } // 작업자가 캐리어를 보관 칸에 넣으라고 함
    long CMSReqCarrierReCreate(const xgem::Text& strLoc, const xgem::Text& strCarrier) { xgem::Call c; c.s(strLoc).s(strCarrier); return run("CMSReqCarrierReCreate", c); } // 같은 캐리어를 새로 온 것처럼 다시 처리한다
    long CMSReqChangeServiceStatus(const xgem::Text& strLoc, long nState) { xgem::Call c; c.s(strLoc).i(nState); return run("CMSReqChangeServiceStatus", c); } // 작업자가 로드포트를 쓰거나 쓰지 않기로 함
    long CMSReqChangeAccess(long nMode, const xgem::Text& strLoc) { xgem::Call c; c.i(nMode).s(strLoc); return run("CMSReqChangeAccess", c); } // 작업자가 반송 방식을 바꿈. 0 수동, 1 자동
    long CMSRspCancelCarrier(long nMsgId, const xgem::Text& strLoc, const xgem::Text& strCarrier, long nResult, long nErrors, const long* pnCodes, const xgem::Texts& pstrTexts) { xgem::Call c; c.i(nMsgId).s(strLoc).s(strCarrier).i(nResult).i(nErrors).is(pnCodes, nErrors).ss(pstrTexts, nErrors); return run("CMSRspCancelCarrier", c); } // OnCMSReqCancelCarrier에 답한다
    long CMSRspCancelCarrierAtPort(long nMsgId, const xgem::Text& strLoc, long nResult, long nErrors, const long* pnCodes, const xgem::Texts& pstrTexts) { xgem::Call c; c.i(nMsgId).s(strLoc).i(nResult).i(nErrors).is(pnCodes, nErrors).ss(pstrTexts, nErrors); return run("CMSRspCancelCarrierAtPort", c); } // OnCMSReqCancelCarrierAtPort에 답한다
    long CMSRspCancelCarrierOut(long nMsgId, const xgem::Text& strCarrier, long nResult, long nErrors, const long* pnCodes, const xgem::Texts& pstrTexts) { xgem::Call c; c.i(nMsgId).s(strCarrier).i(nResult).i(nErrors).is(pnCodes, nErrors).ss(pstrTexts, nErrors); return run("CMSRspCancelCarrierOut", c); } // OnCMSReqCancelCarrierOut에 답한다
    long CMSRspCarrierIn(long nMsgId, const xgem::Text& strLoc, const xgem::Text& strCarrier, long nResult, long nErrors, const long* pnCodes, const xgem::Texts& pstrTexts) { xgem::Call c; c.i(nMsgId).s(strLoc).s(strCarrier).i(nResult).i(nErrors).is(pnCodes, nErrors).ss(pstrTexts, nErrors); return run("CMSRspCarrierIn", c); } // OnCMSReqCarrierIn에 답한다
    long CMSRspCarrierOut(long nMsgId, const xgem::Text& strLoc, const xgem::Text& strCarrier, long nResult, long nErrors, const long* pnCodes, const xgem::Texts& pstrTexts) { xgem::Call c; c.i(nMsgId).s(strLoc).s(strCarrier).i(nResult).i(nErrors).is(pnCodes, nErrors).ss(pstrTexts, nErrors); return run("CMSRspCarrierOut", c); } // OnCMSReqCarrierOut에 답한다
    long CMSRspCarrierRelease(long nMsgId, const xgem::Text& strLoc, const xgem::Text& strCarrier, long nResult, long nErrors, const long* pnCodes, const xgem::Texts& pstrTexts) { xgem::Call c; c.i(nMsgId).s(strLoc).s(strCarrier).i(nResult).i(nErrors).is(pnCodes, nErrors).ss(pstrTexts, nErrors); return run("CMSRspCarrierRelease", c); } // OnCMSReqCarrierRelease에 답한다
    long CMSRspChangeAccess(long nMsgId, long nMode, long nResult, long nErrors, const xgem::Texts& pstrLocs, const long* pnCodes, const xgem::Texts& pstrTexts) { xgem::Call c; c.i(nMsgId).i(nMode).i(nResult).i(nErrors).ss(pstrLocs, nErrors).is(pnCodes, nErrors).ss(pstrTexts, nErrors); return run("CMSRspChangeAccess", c); } // OnCMSReqChangeAccess에 답한다
    long CMSRspChangeServiceStatus(long nMsgId, const xgem::Text& strLoc, long nState, long nResult, long nErrors, const long* pnCodes, const xgem::Texts& pstrTexts) { xgem::Call c; c.i(nMsgId).s(strLoc).i(nState).i(nResult).i(nErrors).is(pnCodes, nErrors).ss(pstrTexts, nErrors); return run("CMSRspChangeServiceStatus", c); } // OnCMSReqChangeServiceStatus에 답한다
    long CMSRspCarrierTagReadData(long nMsgId, const xgem::Text& strLoc, const xgem::Text& strCarrier, const xgem::Text& strData, long nResult, long nErrors, const long* pnCodes, const xgem::Texts& pstrTexts) { xgem::Call c; c.i(nMsgId).s(strLoc).s(strCarrier).s(strData).i(nResult).i(nErrors).is(pnCodes, nErrors).ss(pstrTexts, nErrors); return run("CMSRspCarrierTagReadData", c); } // OnCMSReqCarrierTagReadData에 답한다
    long CMSRspCarrierTagWriteData(long nMsgId, const xgem::Text& strLoc, const xgem::Text& strCarrier, long nResult, long nErrors, const long* pnCodes, const xgem::Texts& pstrTexts) { xgem::Call c; c.i(nMsgId).s(strLoc).s(strCarrier).i(nResult).i(nErrors).is(pnCodes, nErrors).ss(pstrTexts, nErrors); return run("CMSRspCarrierTagWriteData", c); } // OnCMSReqCarrierTagWriteData에 답한다
    long GetCarrierID(long nObjectId, long nIndex, const xgem::Out& pstrCarrier) { xgem::Call c; c.i(nObjectId).i(nIndex); const long r = run("GetCarrierID", c); if (r == 0) { c.give(0, pstrCarrier); } return r; } // index번째 캐리어의 번호
    long GetCarrierLocID(long nObjectId, long nIndex, const xgem::Out& pstrLoc) { xgem::Call c; c.i(nObjectId).i(nIndex); const long r = run("GetCarrierLocID", c); if (r == 0) { c.give(0, pstrLoc); } return r; } // 있는 자리
    long GetCarrierIDStatus(long nObjectId, long nIndex, long* pnState) { xgem::Call c; c.i(nObjectId).i(nIndex); const long r = run("GetCarrierIDStatus", c); if (r == 0) { c.give(0, pnState); } return r; } // 번호 확인 상태
    long GetCarrierSlotMapStatus(long nObjectId, long nIndex, long* pnState) { xgem::Call c; c.i(nObjectId).i(nIndex); const long r = run("GetCarrierSlotMapStatus", c); if (r == 0) { c.give(0, pnState); } return r; } // 슬롯 확인 상태
    long GetCarrierAccessingStatus(long nObjectId, long nIndex, long* pnState) { xgem::Call c; c.i(nObjectId).i(nIndex); const long r = run("GetCarrierAccessingStatus", c); if (r == 0) { c.give(0, pnState); } return r; } // 사용 상태
    long GetCarrierContentsMapCount(long nObjectId, long nIndex, long* pnCount) { xgem::Call c; c.i(nObjectId).i(nIndex); const long r = run("GetCarrierContentsMapCount", c); if (r == 0) { c.give(0, pnCount); } return r; } // 로트·기판 번호의 개수
    long GetCarrierContentsMap(long nObjectId, long nIndex, long nCount, const xgem::Out& pstrLots, const xgem::Out& pstrSubstrates) { xgem::Call c; c.i(nObjectId).i(nIndex).i(nCount); const long r = run("GetCarrierContentsMap", c); if (r == 0) { c.give(0, pstrLots, nCount); c.give(1, pstrSubstrates, nCount); } return r; } // 로트·기판 번호
    long GetCarrierSlotMap(long nObjectId, long nIndex, const xgem::Out& pstrMap) { xgem::Call c; c.i(nObjectId).i(nIndex); const long r = run("GetCarrierSlotMap", c); if (r == 0) { c.give(0, pstrMap); } return r; } // 슬롯
    long GetCarrierUsage(long nObjectId, long nIndex, const xgem::Out& pstrUsage) { xgem::Call c; c.i(nObjectId).i(nIndex); const long r = run("GetCarrierUsage", c); if (r == 0) { c.give(0, pstrUsage); } return r; } // 쓰임새
    long GetCarrierClose(long nObjectId) { xgem::Call c; c.i(nObjectId); return run("GetCarrierClose", c); } // 연 것을 닫는다
    // ---- 프로세스 잡(E40) ----
    long PJReqCreate(const xgem::Text& strJob, long nFormat, long nAutoStart, long nOrder, long nCount, const xgem::Texts& pstrMaterials, const xgem::Texts& pstrSlots, long nMethod, const xgem::Text& strRecipe, long nParamCount, const xgem::Texts& pstrNames, const xgem::Texts& pstrValues) { xgem::Call c; c.s(strJob).i(nFormat).i(nAutoStart).i(nOrder).i(nCount).ss(pstrMaterials, nCount).ss(pstrSlots, nCount).i(nMethod).s(strRecipe).i(nParamCount).ss(pstrNames, nParamCount).ss(pstrValues, nParamCount); return run("PJReqCreate", c); } // 장비에서 잡을 만든다
    long PJReqCommand(long nCommand, const xgem::Text& strJob) { xgem::Call c; c.i(nCommand).s(strJob); return run("PJReqCommand", c); } // 장비에서 잡에 명령한다
    long PJReqGetJob(const xgem::Text& strJob) { xgem::Call c; c.s(strJob); return run("PJReqGetJob", c); } // 잡 하나를 달라고 한다. OnPJRspGetJob으로 온다
    long PJReqGetAllJobID() { xgem::Call c; return run("PJReqGetAllJobID", c); } // 잡 번호 전체를 달라고 한다. OnPJRspGetAllJobID로 온다
    long PJSettingUpStart(const xgem::Text& strJob) { xgem::Call c; c.s(strJob); return run("PJSettingUpStart", c); } // 준비를 시작했음
    long PJSettingUpCompt(const xgem::Text& strJob) { xgem::Call c; c.s(strJob); return run("PJSettingUpCompt", c); } // 준비가 끝났음
    long PJSetState(const xgem::Text& strJob, long nState) { xgem::Call c; c.s(strJob).i(nState); return run("PJSetState", c); } // 잡의 상태를 알린다
    long PJSetJobInfo(const xgem::Text& strJob, long nFormat, long nAutoStart, long nOrder, long nCount, const xgem::Texts& pstrMaterials, const xgem::Texts& pstrSlots, long nMethod, const xgem::Text& strRecipe, long nParamCount, const xgem::Texts& pstrNames, const xgem::Texts& pstrValues) { xgem::Call c; c.s(strJob).i(nFormat).i(nAutoStart).i(nOrder).i(nCount).ss(pstrMaterials, nCount).ss(pstrSlots, nCount).i(nMethod).s(strRecipe).i(nParamCount).ss(pstrNames, nParamCount).ss(pstrValues, nParamCount); return run("PJSetJobInfo", c); } // 잡 하나를 되살린다
    long PJDelJobInfo(const xgem::Text& strJob) { xgem::Call c; c.s(strJob); return run("PJDelJobInfo", c); } // 잡 하나를 지운다
    long PJDelAllJobInfo() { xgem::Call c; return run("PJDelAllJobInfo", c); } // 잡을 모두 지운다
    long PJGetAllJobInfo(long* pnObjectId, long* pnCount) { xgem::Call c; const long r = run("PJGetAllJobInfo", c); if (r == 0) { c.give(0, pnObjectId); c.give(1, pnCount); } return r; } // 잡 전체를 읽을 수 있게 연다
    long PJRspVerify(long nMsgId, long nCount, const xgem::Texts& pstrJobs, long nResult, long nErrors, const long* pnCodes, const xgem::Texts& pstrTexts) { xgem::Call c; c.i(nMsgId).i(nCount).ss(pstrJobs, nCount).i(nResult).i(nErrors).is(pnCodes, nErrors).ss(pstrTexts, nErrors); return run("PJRspVerify", c); } // OnPJReqVerify에 답한다. 0이면 받아들임
    long PJRspCommand(long nMsgId, long nCommand, const xgem::Text& strJob, long nResult, long nErrors, const long* pnCodes, const xgem::Texts& pstrTexts) { xgem::Call c; c.i(nMsgId).i(nCommand).s(strJob).i(nResult).i(nErrors).is(pnCodes, nErrors).ss(pstrTexts, nErrors); return run("PJRspCommand", c); } // OnPJReqCommand에 답한다. 1이면 받아들임
    long PJRspSetRcpVariable(long nMsgId, const xgem::Text& strJob, long nResult, long nErrors, const long* pnCodes, const xgem::Texts& pstrTexts) { xgem::Call c; c.i(nMsgId).s(strJob).i(nResult).i(nErrors).is(pnCodes, nErrors).ss(pstrTexts, nErrors); return run("PJRspSetRcpVariable", c); } // OnPJReqSetRecipeVariable에 답한다. 1이면 받아들임
    long PJRspSetStartMethod(long nMsgId, long nCount, const xgem::Texts& pstrJobs, long nResult, long nErrors, const long* pnCodes, const xgem::Texts& pstrTexts) { xgem::Call c; c.i(nMsgId).i(nCount).ss(pstrJobs, nCount).i(nResult).i(nErrors).is(pnCodes, nErrors).ss(pstrTexts, nErrors); return run("PJRspSetStartMethod", c); } // OnPJReqSetStartMethod에 답한다. 1이면 받아들임
    long PJRspSetMtrlOrder(long nMsgId, long nResult) { xgem::Call c; c.i(nMsgId).i(nResult); return run("PJRspSetMtrlOrder", c); } // OnPJReqSetMtrlOrder에 답한다. 1이면 받아들임
    long GetPRJobID(long nObjectId, long nIndex, const xgem::Out& pstrJob) { xgem::Call c; c.i(nObjectId).i(nIndex); const long r = run("GetPRJobID", c); if (r == 0) { c.give(0, pstrJob); } return r; } // index번째 잡의 번호
    long GetPRJobState(long nObjectId, long nIndex, long* pnState) { xgem::Call c; c.i(nObjectId).i(nIndex); const long r = run("GetPRJobState", c); if (r == 0) { c.give(0, pnState); } return r; } // 상태
    long GetPRJobAutoStart(long nObjectId, long nIndex, long* pnAutoStart) { xgem::Call c; c.i(nObjectId).i(nIndex); const long r = run("GetPRJobAutoStart", c); if (r == 0) { c.give(0, pnAutoStart); } return r; } // 자동 시작인지
    long GetPRJobMtrlOrder(long nObjectId, long nIndex, long* pnOrder) { xgem::Call c; c.i(nObjectId).i(nIndex); const long r = run("GetPRJobMtrlOrder", c); if (r == 0) { c.give(0, pnOrder); } return r; } // 처리 순서
    long GetPRJobMtrlFormat(long nObjectId, long nIndex, long* pnFormat) { xgem::Call c; c.i(nObjectId).i(nIndex); const long r = run("GetPRJobMtrlFormat", c); if (r == 0) { c.give(0, pnFormat); } return r; } // 자재 형식
    long GetPRJobCarrierCount(long nObjectId, long nIndex, long* pnCount) { xgem::Call c; c.i(nObjectId).i(nIndex); const long r = run("GetPRJobCarrierCount", c); if (r == 0) { c.give(0, pnCount); } return r; } // 자재 수
    long GetPRJobCarrier(long nObjectId, long nIndex, long nCount, const xgem::Out& pstrCarriers, const xgem::Out& pstrSlots) { xgem::Call c; c.i(nObjectId).i(nIndex).i(nCount); const long r = run("GetPRJobCarrier", c); if (r == 0) { c.give(0, pstrCarriers, nCount); c.give(1, pstrSlots, nCount); } return r; } // 자재와 슬롯
    long GetPRJobRcpID(long nObjectId, long nIndex, const xgem::Out& pstrRecipe) { xgem::Call c; c.i(nObjectId).i(nIndex); const long r = run("GetPRJobRcpID", c); if (r == 0) { c.give(0, pstrRecipe); } return r; } // 레시피
    long GetPRJobRcpParamCount(long nObjectId, long nIndex, long* pnCount) { xgem::Call c; c.i(nObjectId).i(nIndex); const long r = run("GetPRJobRcpParamCount", c); if (r == 0) { c.give(0, pnCount); } return r; } // 레시피 변수의 수
    long GetPRJobRcpParam(long nObjectId, long nIndex, long nCount, const xgem::Out& pstrNames, const xgem::Out& pstrValues) { xgem::Call c; c.i(nObjectId).i(nIndex).i(nCount); const long r = run("GetPRJobRcpParam", c); if (r == 0) { c.give(0, pstrNames, nCount); c.give(1, pstrValues, nCount); } return r; } // 레시피 변수
    long GetPRJobClose(long nObjectId) { xgem::Call c; c.i(nObjectId); return run("GetPRJobClose", c); } // 연 것을 닫는다
    // ---- 컨트롤 잡(E94) ----
    long CJReqCreate(const xgem::Text& strJob, long nAutoStart, long nCount, const xgem::Texts& pstrProcessJobs) { xgem::Call c; c.s(strJob).i(nAutoStart).i(nCount).ss(pstrProcessJobs, nCount); return run("CJReqCreate", c); } // 장비에서 잡을 만든다
    long CJReqCommand(const xgem::Text& strJob, long nCommand, const xgem::Text& strName, const xgem::Text& strValue) { xgem::Call c; c.s(strJob).i(nCommand).s(strName).s(strValue); return run("CJReqCommand", c); } // 장비에서 잡에 명령한다
    long CJReqSelect(const xgem::Text& strJob) { xgem::Call c; c.s(strJob); return run("CJReqSelect", c); } // 이 잡을 진행하기로 고른다
    long CJReqHOQJob(const xgem::Text& strJob) { xgem::Call c; c.s(strJob); return run("CJReqHOQJob", c); } // 맨 앞으로 옮긴다
    long CJGetHOQJob() { xgem::Call c; return run("CJGetHOQJob", c); } // 맨 앞의 잡을 달라고 한다. OnCJGetHOQJob으로 온다
    long CJReqGetJob(const xgem::Text& strJob) { xgem::Call c; c.s(strJob); return run("CJReqGetJob", c); } // 잡 하나를 달라고 한다. OnCJRspGetJob으로 온다
    long CJReqGetAllJobID() { xgem::Call c; return run("CJReqGetAllJobID", c); } // 잡 번호 전체를 달라고 한다. OnCJRspGetAllJobID로 온다
    long CJSetJobInfo(const xgem::Text& strJob, long nState, long nAutoStart, long nCount, const xgem::Texts& pstrProcessJobs) { xgem::Call c; c.s(strJob).i(nState).i(nAutoStart).i(nCount).ss(pstrProcessJobs, nCount); return run("CJSetJobInfo", c); } // 잡 하나를 되살린다
    long CJDelJobInfo(const xgem::Text& strJob) { xgem::Call c; c.s(strJob); return run("CJDelJobInfo", c); } // 잡 하나를 지운다
    long CJDelAllJobInfo() { xgem::Call c; return run("CJDelAllJobInfo", c); } // 잡을 모두 지운다
    long CJGetAllJobInfo(long* pnObjectId, long* pnCount) { xgem::Call c; const long r = run("CJGetAllJobInfo", c); if (r == 0) { c.give(0, pnObjectId); c.give(1, pnCount); } return r; } // 잡 전체를 읽을 수 있게 연다
    long CJRspVerify(long nMsgId, const xgem::Text& strJob, long nResult, long nErrors, const long* pnCodes, const xgem::Texts& pstrTexts) { xgem::Call c; c.i(nMsgId).s(strJob).i(nResult).i(nErrors).is(pnCodes, nErrors).ss(pstrTexts, nErrors); return run("CJRspVerify", c); } // OnCJReqVerify에 답한다. 0이면 받아들임
    long CJRspCommand(long nMsgId, const xgem::Text& strJob, long nResult, long nErrors, const long* pnCodes, const xgem::Texts& pstrTexts) { xgem::Call c; c.i(nMsgId).s(strJob).i(nResult).i(nErrors).is(pnCodes, nErrors).ss(pstrTexts, nErrors); return run("CJRspCommand", c); } // OnCJReqCommand에 답한다. 1이면 받아들임
    long GetCtrlJobID(long nObjectId, long nIndex, const xgem::Out& pstrJob) { xgem::Call c; c.i(nObjectId).i(nIndex); const long r = run("GetCtrlJobID", c); if (r == 0) { c.give(0, pstrJob); } return r; } // index번째 잡의 번호
    long GetCtrlJobState(long nObjectId, long nIndex, long* pnState) { xgem::Call c; c.i(nObjectId).i(nIndex); const long r = run("GetCtrlJobState", c); if (r == 0) { c.give(0, pnState); } return r; } // 상태
    long GetCtrlJobStartMethod(long nObjectId, long nIndex, long* pnAutoStart) { xgem::Call c; c.i(nObjectId).i(nIndex); const long r = run("GetCtrlJobStartMethod", c); if (r == 0) { c.give(0, pnAutoStart); } return r; } // 자동 시작인지
    long GetCtrlJobPRJobCount(long nObjectId, long nIndex, long* pnCount) { xgem::Call c; c.i(nObjectId).i(nIndex); const long r = run("GetCtrlJobPRJobCount", c); if (r == 0) { c.give(0, pnCount); } return r; } // 프로세스 잡의 수
    long GetCtrlJobPRJobIDs(long nObjectId, long nIndex, long nCount, const xgem::Out& pstrJobs) { xgem::Call c; c.i(nObjectId).i(nIndex).i(nCount); const long r = run("GetCtrlJobPRJobIDs", c); if (r == 0) { c.give(0, pstrJobs, nCount); } return r; } // 프로세스 잡의 번호
    long GetCtrlJobClose(long nObjectId) { xgem::Call c; c.i(nObjectId); return run("GetCtrlJobClose", c); } // 연 것을 닫는다
    // ---- 기판(E90) ----
    long STSSetSubstLocationInfo(const xgem::Text& strLoc, const xgem::Text& strSubstrate) { xgem::Call c; c.s(strLoc).s(strSubstrate); return run("STSSetSubstLocationInfo", c); } // 기판 자리에 무엇이 있는지 정한다. 처음 켰을 때
    long STSSetBatchLocationInfo(const xgem::Text& strLoc, const xgem::Text& strSubstrate) { xgem::Call c; c.s(strLoc).s(strSubstrate); return run("STSSetBatchLocationInfo", c); } // 위와 같다. 여러 장을 한꺼번에 처리하는 자리
    long STSSetSubstrateInfo(const xgem::Text& strLoc, const xgem::Text& strSubstrate, long nTransport, long nProcessing, long nReading) { xgem::Call c; c.s(strLoc).s(strSubstrate).i(nTransport).i(nProcessing).i(nReading); return run("STSSetSubstrateInfo", c); } // 기판 하나의 정보를 되살린다
    long STSDelSubstrateInfo(const xgem::Text& strSubstrate) { xgem::Call c; c.s(strSubstrate); return run("STSDelSubstrateInfo", c); } // 기판 하나의 정보를 지운다
    long STSDelAllSubstrateInfo() { xgem::Call c; return run("STSDelAllSubstrateInfo", c); } // 기판 정보를 모두 지운다
    long STSGetAllSubstrateInfo(long* pnObjectId, long* pnCount) { xgem::Call c; const long r = run("STSGetAllSubstrateInfo", c); if (r == 0) { c.give(0, pnObjectId); c.give(1, pnCount); } return r; } // 기판 전체를 읽을 수 있게 연다
    long STSSetTransport(const xgem::Text& strLoc, const xgem::Text& strSubstrate, long nState) { xgem::Call c; c.s(strLoc).s(strSubstrate).i(nState); return run("STSSetTransport", c); } // 기판을 이 자리로 옮겼음
    long STSSetBatchTransport(long nCount, const xgem::Texts& pstrLocs, const xgem::Texts& pstrSubstrates, long nState) { xgem::Call c; c.i(nCount).ss(pstrLocs, nCount).ss(pstrSubstrates, nCount).i(nState); return run("STSSetBatchTransport", c); } // 위와 같다. 여러 장
    long STSSetProcessing(const xgem::Text& strLoc, const xgem::Text& strSubstrate, long nState) { xgem::Call c; c.s(strLoc).s(strSubstrate).i(nState); return run("STSSetProcessing", c); } // 기판의 처리 상태
    long STSSetBatchProcessing(long nCount, const xgem::Texts& pstrLocs, const xgem::Texts& pstrSubstrates, long nState) { xgem::Call c; c.i(nCount).ss(pstrLocs, nCount).ss(pstrSubstrates, nCount).i(nState); return run("STSSetBatchProcessing", c); } // 위와 같다. 여러 장
    long STSSetSubstrateID(const xgem::Text& strLoc, const xgem::Text& strSubstrate, const xgem::Text& strRead, long nResult) { xgem::Call c; c.s(strLoc).s(strSubstrate).s(strRead).i(nResult); return run("STSSetSubstrateID", c); } // 기판 번호를 읽은 결과
    long STSSetMaterialArrived(const xgem::Text& strMaterial) { xgem::Call c; c.s(strMaterial); return run("STSSetMaterialArrived", c); } // 자재가 도착했음
    long STSReqCreateSubstrate(const xgem::Text& strLoc, const xgem::Text& strSubstrate) { xgem::Call c; c.s(strLoc).s(strSubstrate); return run("STSReqCreateSubstrate", c); } // 장비에서 기판을 등록한다
    long STSReqProceedSubstrate(const xgem::Text& strLoc, const xgem::Text& strSubstrate, const xgem::Text& strRead) { xgem::Call c; c.s(strLoc).s(strSubstrate).s(strRead); return run("STSReqProceedSubstrate", c); } // 작업자가 기판을 확인했음
    long STSReqCancelSubstrate(const xgem::Text& strLoc, const xgem::Text& strSubstrate) { xgem::Call c; c.s(strLoc).s(strSubstrate); return run("STSReqCancelSubstrate", c); } // 작업자가 기판을 확인하지 않음
    long STSReqDeleteSubstrate(const xgem::Text& strLoc, const xgem::Text& strSubstrate) { xgem::Call c; c.s(strLoc).s(strSubstrate); return run("STSReqDeleteSubstrate", c); } // 장비에서 기판 등록을 지운다
    long STSRspCreateSubstrate(long nMsgId, const xgem::Text& strLoc, const xgem::Text& strSubstrate, long nResult, long nErrors, const long* pnCodes, const xgem::Texts& pstrTexts) { xgem::Call c; c.i(nMsgId).s(strLoc).s(strSubstrate).i(nResult).i(nErrors).is(pnCodes, nErrors).ss(pstrTexts, nErrors); return run("STSRspCreateSubstrate", c); } // OnSTSReqCreateSubstrate에 답한다
    long STSRspCancelSubstrate(long nMsgId, const xgem::Text& strLoc, const xgem::Text& strSubstrate, long nResult, long nErrors, const long* pnCodes, const xgem::Texts& pstrTexts) { xgem::Call c; c.i(nMsgId).s(strLoc).s(strSubstrate).i(nResult).i(nErrors).is(pnCodes, nErrors).ss(pstrTexts, nErrors); return run("STSRspCancelSubstrate", c); } // OnSTSReqCancelSubstrate에 답한다
    long STSRspUpdateSubstrate(long nMsgId, const xgem::Text& strLoc, const xgem::Text& strSubstrate, long nResult, long nErrors, const long* pnCodes, const xgem::Texts& pstrTexts) { xgem::Call c; c.i(nMsgId).s(strLoc).s(strSubstrate).i(nResult).i(nErrors).is(pnCodes, nErrors).ss(pstrTexts, nErrors); return run("STSRspUpdateSubstrate", c); } // OnSTSReqUpdateSubstrate에 답한다
    long STSRspDeleteSubstrate(long nMsgId, const xgem::Text& strLoc, const xgem::Text& strSubstrate, long nResult) { xgem::Call c; c.i(nMsgId).s(strLoc).s(strSubstrate).i(nResult); return run("STSRspDeleteSubstrate", c); } // OnSTSReqDeleteSubstrate에 답한다
    long GetSubstrateID(long nObjectId, long nIndex, const xgem::Out& pstrSubstrate) { xgem::Call c; c.i(nObjectId).i(nIndex); const long r = run("GetSubstrateID", c); if (r == 0) { c.give(0, pstrSubstrate); } return r; } // index번째 기판의 번호
    long GetSubstrateState(long nObjectId, long nIndex, long* pnTransport, long* pnProcessing, long* pnReading) { xgem::Call c; c.i(nObjectId).i(nIndex); const long r = run("GetSubstrateState", c); if (r == 0) { c.give(0, pnTransport); c.give(1, pnProcessing); c.give(2, pnReading); } return r; } // 위치, 처리, 번호 확인 상태
    long GetSubstrateLocID(long nObjectId, long nIndex, const xgem::Out& pstrLoc) { xgem::Call c; c.i(nObjectId).i(nIndex); const long r = run("GetSubstrateLocID", c); if (r == 0) { c.give(0, pstrLoc); } return r; } // 있는 자리
    long GetSubstrateClose(long nObjectId) { xgem::Call c; c.i(nObjectId); return run("GetSubstrateClose", c); } // 연 것을 닫는다
    // ---- 메시지의 항목 하나하나 ----
    long SetBinaryItem(long nObjectId, const BYTE* pValues, long nCount) { return setItem(nObjectId, "B", pValues, nCount, 1); }
    long GetBinaryItem(long nObjectId, BYTE* pValues, long* pnCount, long nSize) { return getItem(nObjectId, "B", pValues, pnCount, nSize, 1); }
    long SetBoolItem(long nObjectId, const BYTE* pValues, long nCount) { return setItem(nObjectId, "BL", pValues, nCount, 1); }
    long GetBoolItem(long nObjectId, BYTE* pValues, long* pnCount, long nSize) { return getItem(nObjectId, "BL", pValues, pnCount, nSize, 1); }
    long SetUint1Item(long nObjectId, const BYTE* pValues, long nCount) { return setItem(nObjectId, "U1", pValues, nCount, 1); }
    long GetUint1Item(long nObjectId, BYTE* pValues, long* pnCount, long nSize) { return getItem(nObjectId, "U1", pValues, pnCount, nSize, 1); }
    long SetUint2Item(long nObjectId, const USHORT* pValues, long nCount) { return setItem(nObjectId, "U2", pValues, nCount, 2); }
    long GetUint2Item(long nObjectId, USHORT* pValues, long* pnCount, long nSize) { return getItem(nObjectId, "U2", pValues, pnCount, nSize, 2); }
    long SetUint4Item(long nObjectId, const ULONG* pValues, long nCount) { return setItem(nObjectId, "U4", pValues, nCount, 4); }
    long GetUint4Item(long nObjectId, ULONG* pValues, long* pnCount, long nSize) { return getItem(nObjectId, "U4", pValues, pnCount, nSize, 4); }
    long SetUint8Item(long nObjectId, const ULONGLONG* pValues, long nCount) { return setItem(nObjectId, "U8", pValues, nCount, 8); }
    long GetUint8Item(long nObjectId, ULONGLONG* pValues, long* pnCount, long nSize) { return getItem(nObjectId, "U8", pValues, pnCount, nSize, 8); }
    long SetInt1Item(long nObjectId, const char* pValues, long nCount) { return setItem(nObjectId, "I1", pValues, nCount, 1); }
    long GetInt1Item(long nObjectId, char* pValues, long* pnCount, long nSize) { return getItem(nObjectId, "I1", pValues, pnCount, nSize, 1); }
    long SetInt2Item(long nObjectId, const short* pValues, long nCount) { return setItem(nObjectId, "I2", pValues, nCount, 2); }
    long GetInt2Item(long nObjectId, short* pValues, long* pnCount, long nSize) { return getItem(nObjectId, "I2", pValues, pnCount, nSize, 2); }
    long SetInt4Item(long nObjectId, const long* pValues, long nCount) { return setItem(nObjectId, "I4", pValues, nCount, 4); }
    long GetInt4Item(long nObjectId, long* pValues, long* pnCount, long nSize) { return getItem(nObjectId, "I4", pValues, pnCount, nSize, 4); }
    long SetInt8Item(long nObjectId, const LONGLONG* pValues, long nCount) { return setItem(nObjectId, "I8", pValues, nCount, 8); }
    long GetInt8Item(long nObjectId, LONGLONG* pValues, long* pnCount, long nSize) { return getItem(nObjectId, "I8", pValues, pnCount, nSize, 8); }
    long SetFloat4Item(long nObjectId, const float* pValues, long nCount) { return setItem(nObjectId, "F4", pValues, nCount, 4); }
    long GetFloat4Item(long nObjectId, float* pValues, long* pnCount, long nSize) { return getItem(nObjectId, "F4", pValues, pnCount, nSize, 4); }
    long SetFloat8Item(long nObjectId, const double* pValues, long nCount) { return setItem(nObjectId, "F8", pValues, nCount, 8); }
    long GetFloat8Item(long nObjectId, double* pValues, long* pnCount, long nSize) { return getItem(nObjectId, "F8", pValues, pnCount, nSize, 8); }
    // </만들어진 부분: 함수>
    long SetStringItem(long nObjectId, const xgem::Text& strText, long = 0) { xgem::Call c; c.i(nObjectId).s(strText); return run("SetText", c); }
    long GetStringItem(long nObjectId, const xgem::Out& pstrText, long* pnLength = 0) { xgem::Call c; c.i(nObjectId); const long r = run("GetText", c); if (r == 0) { c.give(0, pstrText); if (pnLength) *pnLength = (long)xgem::wide(c.out[0].one).size(); } return r; }
    long SetAsciiItem(long nObjectId, const char* pText, long nLength) { if (nLength < 0 || (nLength > 0 && !pText)) return no("SetAsciiItem", -10007, L"길이가 틀림"); xgem::Call c; c.i(nObjectId).s(std::string(pText ? pText : "", nLength)); return run("SetText", c); }
    long GetAsciiItem(long nObjectId, char* pText, long* pnLength, long nSize) { xgem::Call c; c.i(nObjectId); const long r = run("GetText", c); if (r) return r; const std::string v = xgem::local(c.out[0].one); const long n = (long)v.size() < nSize ? (long)v.size() : nSize; if (pnLength) *pnLength = n; for (long i = 0; pText && i < n; i++) pText[i] = v[i]; if (pText && n < nSize) pText[n] = 0; return 0; }
    long CloseObject(long nObjectId) { xgem::Call c; c.i(nObjectId); return run("CloseObject", c); } long CloseObject() { return 0; } // 메시지를 버린다. 보낸 메시지는 저절로 지워진다

    // 이벤트를 받는 함수 정하기. (받는 객체, &클래스::함수) 또는 함수나 람다 하나. 괄호 안은 받는 함수의 인자
    // <만들어진 부분: 이벤트>
    // (long nState) 드라이버 상태가 바뀜
    template<class O, class T, class A0> void OnXGemStateEvent(O* o, void (T::*f)(A0)) { struct H : xgem::Handler { O* o; void (T::*f)(A0); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0)); } }; H* h = new H; h->o = o; h->f = f; listen("OnXGemStateEvent", h); }
    template<class F> void OnXGemStateEvent(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0)); } }; listen("OnXGemStateEvent", new H(f)); }
    // (long nState) 통신 상태가 바뀜
    template<class O, class T, class A0> void OnGEMCommStateChanged(O* o, void (T::*f)(A0)) { struct H : xgem::Handler { O* o; void (T::*f)(A0); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMCommStateChanged", h); }
    template<class F> void OnGEMCommStateChanged(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0)); } }; listen("OnGEMCommStateChanged", new H(f)); }
    // (CString strFunction, long nCode) 함수가 0을 돌려준 뒤에 생긴 오류
    template<class O, class T, class A0, class A1> void OnGEMErrorEvent(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMErrorEvent", h); }
    template<class F> void OnGEMErrorEvent(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1)); } }; listen("OnGEMErrorEvent", new H(f)); }
    // (long nState) 제어 상태가 바뀜
    template<class O, class T, class A0> void OnGEMControlStateChanged(O* o, void (T::*f)(A0)) { struct H : xgem::Handler { O* o; void (T::*f)(A0); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMControlStateChanged", h); }
    template<class F> void OnGEMControlStateChanged(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0)); } }; listen("OnGEMControlStateChanged", new H(f)); }
    // (long nMsgId, long nFrom, long nTo) 서버가 오프라인을 요청함. 설정에서 물어보기를 켰을 때만
    template<class O, class T, class A0, class A1, class A2> void OnGEMReqOffline(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.i(1), a.i(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMReqOffline", h); }
    template<class F> void OnGEMReqOffline(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.i(1), a.i(2)); } }; listen("OnGEMReqOffline", new H(f)); }
    // (long nMsgId, long nFrom, long nTo) 서버가 온라인을 요청함. 설정에서 물어보기를 켰을 때만
    template<class O, class T, class A0, class A1, class A2> void OnGEMReqOnline(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.i(1), a.i(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMReqOnline", h); }
    template<class F> void OnGEMReqOnline(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.i(1), a.i(2)); } }; listen("OnGEMReqOnline", new H(f)); }
    // (long nState, long nLoad, long nUnload, CString strFullTime, long nMaxTransmit, long nCount, long nTotal, long nFailed) 통신이 끊긴 동안 쌓아 둔 보고의 상태가 바뀜
    template<class O, class T, class A0, class A1, class A2, class A3, class A4, class A5, class A6, class A7> void OnGEMSpoolStateChanged(O* o, void (T::*f)(A0, A1, A2, A3, A4, A5, A6, A7)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3, A4, A5, A6, A7); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.i(1), a.i(2), a.s(3), a.i(4), a.i(5), a.i(6), a.i(7)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMSpoolStateChanged", h); }
    template<class F> void OnGEMSpoolStateChanged(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.i(1), a.i(2), a.s(3), a.i(4), a.i(5), a.i(6), a.i(7)); } }; listen("OnGEMSpoolStateChanged", new H(f)); }
    // (long nLevel) 이 이벤트는 오지 않는다
    template<class O, class T, class A0> void OnGEMNotifyPerformanceWarning(O* o, void (T::*f)(A0)) { struct H : xgem::Handler { O* o; void (T::*f)(A0); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMNotifyPerformanceWarning", h); }
    template<class F> void OnGEMNotifyPerformanceWarning(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0)); } }; listen("OnGEMNotifyPerformanceWarning", new H(f)); }
    // (long nMsgId, long nCount, long* pnIds, CString* pstrValues) 서버가 설정값을 바꾸려 함
    template<class O, class T, class A0, class A1, class A2, class A3> void OnGEMReqChangeECV(O* o, void (T::*f)(A0, A1, A2, A3)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.i(1), a.is(2), a.ss(3)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMReqChangeECV", h); }
    template<class F> void OnGEMReqChangeECV(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.i(1), a.is(2), a.ss(3)); } }; listen("OnGEMReqChangeECV", new H(f)); }
    // (long nCount, long* pnIds, CString* pstrValues) 설정값이 바뀜
    template<class O, class T, class A0, class A1, class A2> void OnGEMECVChanged(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.is(1), a.ss(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMECVChanged", h); }
    template<class F> void OnGEMECVChanged(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.is(1), a.ss(2)); } }; listen("OnGEMECVChanged", new H(f)); }
    // (long nCount, long* pnIds, CString* pstrNames, CString* pstrValues, CString* pstrDefaults, CString* pstrMins, CString* pstrMaxs, CString* pstrUnits) 설정값 전체
    template<class O, class T, class A0, class A1, class A2, class A3, class A4, class A5, class A6, class A7> void OnGEMRspAllECInfo(O* o, void (T::*f)(A0, A1, A2, A3, A4, A5, A6, A7)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3, A4, A5, A6, A7); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.is(1), a.ss(2), a.ss(3), a.ss(4), a.ss(5), a.ss(6), a.ss(7)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMRspAllECInfo", h); }
    template<class F> void OnGEMRspAllECInfo(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.is(1), a.ss(2), a.ss(3), a.ss(4), a.ss(5), a.ss(6), a.ss(7)); } }; listen("OnGEMRspAllECInfo", new H(f)); }
    // (long nMsgId, CString strCommand, long nCount, CString* pstrNames, CString* pstrValues) 서버의 원격 명령
    template<class O, class T, class A0, class A1, class A2, class A3, class A4> void OnGEMReqRemoteCommand(O* o, void (T::*f)(A0, A1, A2, A3, A4)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3, A4); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.i(2), a.ss(3), a.ss(4)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMReqRemoteCommand", h); }
    template<class F> void OnGEMReqRemoteCommand(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.i(2), a.ss(3), a.ss(4)); } }; listen("OnGEMReqRemoteCommand", new H(f)); }
    // (long nTerminal, CString strText) 서버가 보낸 화면 메시지
    template<class O, class T, class A0, class A1> void OnGEMTerminalMessage(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMTerminalMessage", h); }
    template<class F> void OnGEMTerminalMessage(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1)); } }; listen("OnGEMTerminalMessage", new H(f)); }
    // (long nTerminal, long nCount, CString* pstrTexts) 서버가 보낸 여러 줄의 화면 메시지
    template<class O, class T, class A0, class A1, class A2> void OnGEMTerminalMultiMessage(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.i(1), a.ss(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMTerminalMultiMessage", h); }
    template<class F> void OnGEMTerminalMultiMessage(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.i(1), a.ss(2)); } }; listen("OnGEMTerminalMultiMessage", new H(f)); }
    // (long nMsgId) 서버가 장비 시각을 물어봄
    template<class O, class T, class A0> void OnGEMReqGetDateTime(O* o, void (T::*f)(A0)) { struct H : xgem::Handler { O* o; void (T::*f)(A0); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMReqGetDateTime", h); }
    template<class F> void OnGEMReqGetDateTime(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0)); } }; listen("OnGEMReqGetDateTime", new H(f)); }
    // (CString strTime) 서버가 알려 준 시각
    template<class O, class T, class A0> void OnGEMRspGetDateTime(O* o, void (T::*f)(A0)) { struct H : xgem::Handler { O* o; void (T::*f)(A0); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMRspGetDateTime", h); }
    template<class F> void OnGEMRspGetDateTime(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0)); } }; listen("OnGEMRspGetDateTime", new H(f)); }
    // (long nMsgId, CString strTime) 서버가 시각을 맞추라고 함
    template<class O, class T, class A0, class A1> void OnGEMReqDateTime(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMReqDateTime", h); }
    template<class F> void OnGEMReqDateTime(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1)); } }; listen("OnGEMReqDateTime", new H(f)); }
    // (long nCount, long* pnValues) 연결 확인용 메시지의 답
    template<class O, class T, class A0, class A1> void OnGEMRspLoopback(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.is(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMRspLoopback", h); }
    template<class F> void OnGEMRspLoopback(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.is(1)); } }; listen("OnGEMRspLoopback", new H(f)); }
    // (long nMsgId, CString strRecipe, long nLength) 서버가 레시피를 내려도 되는지 물어봄
    template<class O, class T, class A0, class A1, class A2> void OnGEMReqPPLoadInquire(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.i(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMReqPPLoadInquire", h); }
    template<class F> void OnGEMReqPPLoadInquire(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.i(2)); } }; listen("OnGEMReqPPLoadInquire", new H(f)); }
    // (CString strRecipe, long nResult) GEMReqPPLoadInquire의 답
    template<class O, class T, class A0, class A1> void OnGEMRspPPLoadInquire(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMRspPPLoadInquire", h); }
    template<class F> void OnGEMRspPPLoadInquire(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1)); } }; listen("OnGEMRspPPLoadInquire", new H(f)); }
    // (long nMsgId, CString strRecipe, long nLength, BYTE* pBody) 서버가 레시피를 보냄
    template<class O, class T, class A0, class A1, class A2, class A3> void OnGEMReqPPSend(O* o, void (T::*f)(A0, A1, A2, A3)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.i(2), a.b(3)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMReqPPSend", h); }
    template<class F> void OnGEMReqPPSend(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.i(2), a.b(3)); } }; listen("OnGEMReqPPSend", new H(f)); }
    // (CString strRecipe, long nResult) GEMReqPPSend의 답
    template<class O, class T, class A0, class A1> void OnGEMRspPPSend(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMRspPPSend", h); }
    template<class F> void OnGEMRspPPSend(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1)); } }; listen("OnGEMRspPPSend", new H(f)); }
    // (long nMsgId, CString strRecipe) 서버가 레시피를 달라고 함
    template<class O, class T, class A0, class A1> void OnGEMReqPP(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMReqPP", h); }
    template<class F> void OnGEMReqPP(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1)); } }; listen("OnGEMReqPP", new H(f)); }
    // (CString strRecipe, long nLength, BYTE* pBody) GEMReqPP의 답
    template<class O, class T, class A0, class A1, class A2> void OnGEMRspPP(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1), a.b(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMRspPP", h); }
    template<class F> void OnGEMRspPP(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1), a.b(2)); } }; listen("OnGEMRspPP", new H(f)); }
    // (long nMsgId, long nCount, CString* pstrRecipes) 서버가 레시피를 지우라고 함
    template<class O, class T, class A0, class A1, class A2> void OnGEMReqPPDelete(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.i(1), a.ss(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMReqPPDelete", h); }
    template<class F> void OnGEMReqPPDelete(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.i(1), a.ss(2)); } }; listen("OnGEMReqPPDelete", new H(f)); }
    // (long nMsgId) 서버가 레시피 목록을 달라고 함
    template<class O, class T, class A0> void OnGEMReqPPList(O* o, void (T::*f)(A0)) { struct H : xgem::Handler { O* o; void (T::*f)(A0); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMReqPPList", h); }
    template<class F> void OnGEMReqPPList(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0)); } }; listen("OnGEMReqPPList", new H(f)); }
    // (long nMsgId, CString strRecipe, CString strModel, CString strRevision, long nCount, CString* pstrCodes, long* pnParamCounts, CString* pstrParameters) 서버가 항목형 레시피를 보냄
    template<class O, class T, class A0, class A1, class A2, class A3, class A4, class A5, class A6, class A7> void OnGEMReqPPFmtSend(O* o, void (T::*f)(A0, A1, A2, A3, A4, A5, A6, A7)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3, A4, A5, A6, A7); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.s(2), a.s(3), a.i(4), a.ss(5), a.is(6), a.ss(7)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMReqPPFmtSend", h); }
    template<class F> void OnGEMReqPPFmtSend(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.s(2), a.s(3), a.i(4), a.ss(5), a.is(6), a.ss(7)); } }; listen("OnGEMReqPPFmtSend", new H(f)); }
    // (long nMsgId, CString strRecipe, CString strModel, CString strRevision, long nCount, CString* pstrCodes, long* pnParamCounts, CString* pstrNames, CString* pstrValues) 위와 같다. 항목마다 이름과 값이 있는 레시피
    template<class O, class T, class A0, class A1, class A2, class A3, class A4, class A5, class A6, class A7, class A8> void OnGEMReqPPFmtSend2(O* o, void (T::*f)(A0, A1, A2, A3, A4, A5, A6, A7, A8)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3, A4, A5, A6, A7, A8); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.s(2), a.s(3), a.i(4), a.ss(5), a.is(6), a.ss(7), a.ss(8)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMReqPPFmtSend2", h); }
    template<class F> void OnGEMReqPPFmtSend2(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.s(2), a.s(3), a.i(4), a.ss(5), a.is(6), a.ss(7), a.ss(8)); } }; listen("OnGEMReqPPFmtSend2", new H(f)); }
    // (CString strRecipe, long nResult) GEMReqPPFmtSend의 답
    template<class O, class T, class A0, class A1> void OnGEMRspPPFmtSend(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMRspPPFmtSend", h); }
    template<class F> void OnGEMRspPPFmtSend(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1)); } }; listen("OnGEMRspPPFmtSend", new H(f)); }
    // (long nMsgId, CString strRecipe) 서버가 항목형 레시피를 달라고 함
    template<class O, class T, class A0, class A1> void OnGEMReqPPFmt(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMReqPPFmt", h); }
    template<class F> void OnGEMReqPPFmt(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1)); } }; listen("OnGEMReqPPFmt", new H(f)); }
    // (CString strRecipe, CString strModel, CString strRevision, long nCount, CString* pstrCodes, long* pnParamCounts, CString* pstrParameters) GEMReqPPFmt의 답
    template<class O, class T, class A0, class A1, class A2, class A3, class A4, class A5, class A6> void OnGEMRspPPFmt(O* o, void (T::*f)(A0, A1, A2, A3, A4, A5, A6)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3, A4, A5, A6); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1), a.s(2), a.i(3), a.ss(4), a.is(5), a.ss(6)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMRspPPFmt", h); }
    template<class F> void OnGEMRspPPFmt(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1), a.s(2), a.i(3), a.ss(4), a.is(5), a.ss(6)); } }; listen("OnGEMRspPPFmt", new H(f)); }
    // (CString strRecipe, CString strModel, CString strRevision, long nCount, CString* pstrCodes, long* pnParamCounts, CString* pstrNames, CString* pstrValues) 위와 같다. 항목마다 이름과 값이 있는 레시피
    template<class O, class T, class A0, class A1, class A2, class A3, class A4, class A5, class A6, class A7> void OnGEMRspPPFmt2(O* o, void (T::*f)(A0, A1, A2, A3, A4, A5, A6, A7)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3, A4, A5, A6, A7); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1), a.s(2), a.i(3), a.ss(4), a.is(5), a.ss(6), a.ss(7)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMRspPPFmt2", h); }
    template<class F> void OnGEMRspPPFmt2(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1), a.s(2), a.i(3), a.ss(4), a.is(5), a.ss(6), a.ss(7)); } }; listen("OnGEMRspPPFmt2", new H(f)); }
    // (CString strRecipe, long nResult) GEMReqPPFmtVerification의 답
    template<class O, class T, class A0, class A1> void OnGEMRspPPFmtVerification(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMRspPPFmtVerification", h); }
    template<class F> void OnGEMRspPPFmtVerification(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1)); } }; listen("OnGEMRspPPFmtVerification", new H(f)); }
    // (long nMsgId, CString strRecipe, CString strPath) 서버가 레시피를 보냄. 내용은 파일로 온다
    template<class O, class T, class A0, class A1, class A2> void OnGEMReqPPSendEx(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.s(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMReqPPSendEx", h); }
    template<class F> void OnGEMReqPPSendEx(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.s(2)); } }; listen("OnGEMReqPPSendEx", new H(f)); }
    // (CString strRecipe, CString strPath, long nResult) GEMReqPPSendEx의 답
    template<class O, class T, class A0, class A1, class A2> void OnGEMRspPPSendEx(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1), a.i(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMRspPPSendEx", h); }
    template<class F> void OnGEMRspPPSendEx(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1), a.i(2)); } }; listen("OnGEMRspPPSendEx", new H(f)); }
    // (long nMsgId, CString strRecipe, CString strPath) 서버가 레시피를 달라고 함. 내용은 파일로 준다
    template<class O, class T, class A0, class A1, class A2> void OnGEMReqPPEx(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.s(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMReqPPEx", h); }
    template<class F> void OnGEMReqPPEx(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.s(2)); } }; listen("OnGEMReqPPEx", new H(f)); }
    // (CString strRecipe, CString strPath) GEMReqPPEx의 답. 내용은 파일로 온다
    template<class O, class T, class A0, class A1> void OnGEMRspPPEx(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMRspPPEx", h); }
    template<class F> void OnGEMRspPPEx(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1)); } }; listen("OnGEMRspPPEx", new H(f)); }
    // (long nObjectId, long nStream, long nFunction, long nSysbyte) 직접 처리하기로 한 메시지가 옴
    template<class O, class T, class A0, class A1, class A2, class A3> void OnSECSMessageReceived(O* o, void (T::*f)(A0, A1, A2, A3)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.i(1), a.i(2), a.i(3)); } }; H* h = new H; h->o = o; h->f = f; listen("OnSECSMessageReceived", h); }
    template<class F> void OnSECSMessageReceived(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.i(1), a.i(2), a.i(3)); } }; listen("OnSECSMessageReceived", new H(f)); }
    // (long nStream, long nFunction, long nSysbyte, CString strFirst, CString strSecond, CString strThird) 이 이벤트는 오지 않는다
    template<class O, class T, class A0, class A1, class A2, class A3, class A4, class A5> void OnGEMSecondaryMsgReceived(O* o, void (T::*f)(A0, A1, A2, A3, A4, A5)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3, A4, A5); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.i(1), a.i(2), a.s(3), a.s(4), a.s(5)); } }; H* h = new H; h->o = o; h->f = f; listen("OnGEMSecondaryMsgReceived", h); }
    template<class F> void OnGEMSecondaryMsgReceived(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.i(1), a.i(2), a.s(3), a.s(4), a.s(5)); } }; listen("OnGEMSecondaryMsgReceived", new H(f)); }
    // (CString strLoc, long nState) 로드포트의 반송 상태가 바뀜
    template<class O, class T, class A0, class A1> void OnCMSTransferStateChanged(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSTransferStateChanged", h); }
    template<class F> void OnCMSTransferStateChanged(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1)); } }; listen("OnCMSTransferStateChanged", new H(f)); }
    // (CString strLoc, long nState) 반송 방식이 바뀜
    template<class O, class T, class A0, class A1> void OnCMSAccessModeStateChanged(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSAccessModeStateChanged", h); }
    template<class F> void OnCMSAccessModeStateChanged(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1)); } }; listen("OnCMSAccessModeStateChanged", new H(f)); }
    // (CString strLoc, long nState) 예약 상태가 바뀜
    template<class O, class T, class A0, class A1> void OnCMSReservationStateChanged(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSReservationStateChanged", h); }
    template<class F> void OnCMSReservationStateChanged(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1)); } }; listen("OnCMSReservationStateChanged", new H(f)); }
    // (CString strLoc, long nState) 로드포트와 캐리어의 짝이 바뀜
    template<class O, class T, class A0, class A1> void OnCMSAssociationStateChanged(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSAssociationStateChanged", h); }
    template<class F> void OnCMSAssociationStateChanged(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1)); } }; listen("OnCMSAssociationStateChanged", new H(f)); }
    // (CString strLoc, long nState, CString strCarrier) 번호 확인 상태가 바뀜
    template<class O, class T, class A0, class A1, class A2> void OnCMSCarrierIDStatusChanged(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1), a.s(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSCarrierIDStatusChanged", h); }
    template<class F> void OnCMSCarrierIDStatusChanged(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1), a.s(2)); } }; listen("OnCMSCarrierIDStatusChanged", new H(f)); }
    // (CString strLoc, long nState, CString strCarrier) 슬롯 확인 상태가 바뀜
    template<class O, class T, class A0, class A1, class A2> void OnCMSSlotMapStatusChanged(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1), a.s(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSSlotMapStatusChanged", h); }
    template<class F> void OnCMSSlotMapStatusChanged(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1), a.s(2)); } }; listen("OnCMSSlotMapStatusChanged", new H(f)); }
    // (CString strLoc, long nState, CString strCarrier) 사용 상태가 바뀜
    template<class O, class T, class A0, class A1, class A2> void OnCMSCarrierAccessStatusChanged(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1), a.s(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSCarrierAccessStatusChanged", h); }
    template<class F> void OnCMSCarrierAccessStatusChanged(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1), a.s(2)); } }; listen("OnCMSCarrierAccessStatusChanged", new H(f)); }
    // (long nType, CString strLoc, CString strCarrier, CString strMap, long nCount, CString* pstrLots, CString* pstrSubstrates, CString strUsage) 서버가 확인함. type 0 번호, 1 슬롯
    template<class O, class T, class A0, class A1, class A2, class A3, class A4, class A5, class A6, class A7> void OnCMSCarrierVerifySucceeded(O* o, void (T::*f)(A0, A1, A2, A3, A4, A5, A6, A7)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3, A4, A5, A6, A7); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.s(2), a.s(3), a.i(4), a.ss(5), a.ss(6), a.s(7)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSCarrierVerifySucceeded", h); }
    template<class F> void OnCMSCarrierVerifySucceeded(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.s(2), a.s(3), a.i(4), a.ss(5), a.ss(6), a.s(7)); } }; listen("OnCMSCarrierVerifySucceeded", new H(f)); }
    // (long nType, CString strLoc, CString strCarrier, long nReason) 확인되지 않음
    template<class O, class T, class A0, class A1, class A2, class A3> void OnCMSCarrierVerifyFailed(O* o, void (T::*f)(A0, A1, A2, A3)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.s(2), a.i(3)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSCarrierVerifyFailed", h); }
    template<class F> void OnCMSCarrierVerifyFailed(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.s(2), a.i(3)); } }; listen("OnCMSCarrierVerifyFailed", new H(f)); }
    // (CString strLoc, CString strCarrier, long nType, long nResult) 온라인 Remote가 아닐 때 작업자가 번호를 확인해야 함
    template<class O, class T, class A0, class A1, class A2, class A3> void OnCMSCarrierIDVerifyDisplay(O* o, void (T::*f)(A0, A1, A2, A3)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1), a.i(2), a.i(3)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSCarrierIDVerifyDisplay", h); }
    template<class F> void OnCMSCarrierIDVerifyDisplay(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1), a.i(2), a.i(3)); } }; listen("OnCMSCarrierIDVerifyDisplay", new H(f)); }
    // (CString strLoc, CString strCarrier, long nType, CString strMap, CString strReadMap, long nResult) 온라인 Remote가 아닐 때 작업자가 슬롯을 확인해야 함
    template<class O, class T, class A0, class A1, class A2, class A3, class A4, class A5> void OnCMSSlotMapVerifyDisplay(O* o, void (T::*f)(A0, A1, A2, A3, A4, A5)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3, A4, A5); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1), a.i(2), a.s(3), a.s(4), a.i(5)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSSlotMapVerifyDisplay", h); }
    template<class F> void OnCMSSlotMapVerifyDisplay(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1), a.i(2), a.s(3), a.s(4), a.i(5)); } }; listen("OnCMSSlotMapVerifyDisplay", new H(f)); }
    // (CString strCarrier) 캐리어 정보가 지워짐
    template<class O, class T, class A0> void OnCMSCarrierDeleted(O* o, void (T::*f)(A0)) { struct H : xgem::Handler { O* o; void (T::*f)(A0); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSCarrierDeleted", h); }
    template<class F> void OnCMSCarrierDeleted(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0)); } }; listen("OnCMSCarrierDeleted", new H(f)); }
    // (CString strLoc, CString strCarrier) 캐리어를 다시 처리하게 됨
    template<class O, class T, class A0, class A1> void OnCMSCarrierReCreated(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSCarrierReCreated", h); }
    template<class F> void OnCMSCarrierReCreated(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1)); } }; listen("OnCMSCarrierReCreated", new H(f)); }
    // (CString strLoc, CString strCarrier) 보관 칸으로 옮기기 시작할 때
    template<class O, class T, class A0, class A1> void OnCMSCarrierInStart(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSCarrierInStart", h); }
    template<class F> void OnCMSCarrierInStart(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1)); } }; listen("OnCMSCarrierInStart", new H(f)); }
    // (CString strCarrier, long nCount) 기판 수가 바뀜
    template<class O, class T, class A0, class A1> void OnCMSSubstrateCountChanged(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSSubstrateCountChanged", h); }
    template<class F> void OnCMSSubstrateCountChanged(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1)); } }; listen("OnCMSSubstrateCountChanged", new H(f)); }
    // (CString strCarrier, CString strUsage) 쓰임새가 바뀜
    template<class O, class T, class A0, class A1> void OnCMSUsageChanged(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSUsageChanged", h); }
    template<class F> void OnCMSUsageChanged(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1)); } }; listen("OnCMSUsageChanged", new H(f)); }
    // () 서버가 내보내기를 모두 취소함
    template<class O, class T> void OnCMSCancelAllCarrierOut(O* o, void (T::*f)()) { struct H : xgem::Handler { O* o; void (T::*f)(); void run(xgem::Args& a) { (void)a; (o->*f)(); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSCancelAllCarrierOut", h); }
    template<class F> void OnCMSCancelAllCarrierOut(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(); } }; listen("OnCMSCancelAllCarrierOut", new H(f)); }
    // (long nService, CString strLoc, CString strCarrier, CString strMap, long nCount, CString* pstrLots, CString* pstrSubstrates, CString strUsage) 서버의 예약(1)·예고(8) 요청을 받아들였음
    template<class O, class T, class A0, class A1, class A2, class A3, class A4, class A5, class A6, class A7> void OnCMSServiceReceived(O* o, void (T::*f)(A0, A1, A2, A3, A4, A5, A6, A7)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3, A4, A5, A6, A7); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.s(2), a.s(3), a.i(4), a.ss(5), a.ss(6), a.s(7)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSServiceReceived", h); }
    template<class F> void OnCMSServiceReceived(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.s(2), a.s(3), a.i(4), a.ss(5), a.ss(6), a.s(7)); } }; listen("OnCMSServiceReceived", new H(f)); }
    // (long nMsgId, CString strLoc, CString strCarrier) 서버가 캐리어를 돌려보내라고 함
    template<class O, class T, class A0, class A1, class A2> void OnCMSReqCancelCarrier(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.s(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSReqCancelCarrier", h); }
    template<class F> void OnCMSReqCancelCarrier(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.s(2)); } }; listen("OnCMSReqCancelCarrier", new H(f)); }
    // (long nMsgId, CString strLoc) 서버가 로드포트의 캐리어를 돌려보내라고 함
    template<class O, class T, class A0, class A1> void OnCMSReqCancelCarrierAtPort(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSReqCancelCarrierAtPort", h); }
    template<class F> void OnCMSReqCancelCarrierAtPort(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1)); } }; listen("OnCMSReqCancelCarrierAtPort", new H(f)); }
    // (long nMsgId, CString strCarrier) 서버가 내보내기를 취소함
    template<class O, class T, class A0, class A1> void OnCMSReqCancelCarrierOut(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSReqCancelCarrierOut", h); }
    template<class F> void OnCMSReqCancelCarrierOut(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1)); } }; listen("OnCMSReqCancelCarrierOut", new H(f)); }
    // (long nMsgId, CString strLoc, CString strCarrier) 서버가 보관 칸에 넣으라고 함
    template<class O, class T, class A0, class A1, class A2> void OnCMSReqCarrierIn(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.s(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSReqCarrierIn", h); }
    template<class F> void OnCMSReqCarrierIn(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.s(2)); } }; listen("OnCMSReqCarrierIn", new H(f)); }
    // (long nMsgId, CString strLoc, CString strCarrier) 서버가 보관 칸에서 내보내라고 함
    template<class O, class T, class A0, class A1, class A2> void OnCMSReqCarrierOut(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.s(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSReqCarrierOut", h); }
    template<class F> void OnCMSReqCarrierOut(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.s(2)); } }; listen("OnCMSReqCarrierOut", new H(f)); }
    // (long nMsgId, CString strLoc, CString strCarrier) 서버가 고정을 풀라고 함
    template<class O, class T, class A0, class A1, class A2> void OnCMSReqCarrierRelease(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.s(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSReqCarrierRelease", h); }
    template<class F> void OnCMSReqCarrierRelease(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.s(2)); } }; listen("OnCMSReqCarrierRelease", new H(f)); }
    // (long nMsgId, long nMode, long nCount, CString* pstrLocs) 서버가 반송 방식을 바꾸라고 함
    template<class O, class T, class A0, class A1, class A2, class A3> void OnCMSReqChangeAccess(O* o, void (T::*f)(A0, A1, A2, A3)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.i(1), a.i(2), a.ss(3)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSReqChangeAccess", h); }
    template<class F> void OnCMSReqChangeAccess(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.i(1), a.i(2), a.ss(3)); } }; listen("OnCMSReqChangeAccess", new H(f)); }
    // (long nMsgId, CString strLoc, long nState) 서버가 로드포트를 쓰거나 쓰지 말라고 함
    template<class O, class T, class A0, class A1, class A2> void OnCMSReqChangeServiceStatus(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.i(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSReqChangeServiceStatus", h); }
    template<class F> void OnCMSReqChangeServiceStatus(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.i(2)); } }; listen("OnCMSReqChangeServiceStatus", new H(f)); }
    // (long nMsgId, CString strLoc, CString strCarrier, CString strSegment, long nLength) 서버가 캐리어 꼬리표를 읽으라고 함
    template<class O, class T, class A0, class A1, class A2, class A3, class A4> void OnCMSReqCarrierTagReadData(O* o, void (T::*f)(A0, A1, A2, A3, A4)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3, A4); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.s(2), a.s(3), a.i(4)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSReqCarrierTagReadData", h); }
    template<class F> void OnCMSReqCarrierTagReadData(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.s(2), a.s(3), a.i(4)); } }; listen("OnCMSReqCarrierTagReadData", new H(f)); }
    // (long nMsgId, CString strLoc, CString strCarrier, CString strSegment, long nLength, CString strData) 서버가 캐리어 꼬리표에 쓰라고 함
    template<class O, class T, class A0, class A1, class A2, class A3, class A4, class A5> void OnCMSReqCarrierTagWriteData(O* o, void (T::*f)(A0, A1, A2, A3, A4, A5)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3, A4, A5); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.s(2), a.s(3), a.i(4), a.s(5)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSReqCarrierTagWriteData", h); }
    template<class F> void OnCMSReqCarrierTagWriteData(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.s(2), a.s(3), a.i(4), a.s(5)); } }; listen("OnCMSReqCarrierTagWriteData", new H(f)); }
    // (CString strLoc, CString strCarrier, long nResult) CMSReqBind의 결과
    template<class O, class T, class A0, class A1, class A2> void OnCMSRspBind(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1), a.i(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSRspBind", h); }
    template<class F> void OnCMSRspBind(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1), a.i(2)); } }; listen("OnCMSRspBind", new H(f)); }
    // (CString strLoc, CString strCarrier, long nResult) CMSReqCancelBind의 결과
    template<class O, class T, class A0, class A1, class A2> void OnCMSRspCancelBind(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1), a.i(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSRspCancelBind", h); }
    template<class F> void OnCMSRspCancelBind(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1), a.i(2)); } }; listen("OnCMSRspCancelBind", new H(f)); }
    // (CString strLoc, CString strCarrier, long nCount, CString* pstrLots, CString* pstrSubstrates, CString strUsage, long nResult) CMSReqProceedCarrier의 결과
    template<class O, class T, class A0, class A1, class A2, class A3, class A4, class A5, class A6> void OnCMSRspProceedCarrier(O* o, void (T::*f)(A0, A1, A2, A3, A4, A5, A6)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3, A4, A5, A6); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1), a.i(2), a.ss(3), a.ss(4), a.s(5), a.i(6)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSRspProceedCarrier", h); }
    template<class F> void OnCMSRspProceedCarrier(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1), a.i(2), a.ss(3), a.ss(4), a.s(5), a.i(6)); } }; listen("OnCMSRspProceedCarrier", new H(f)); }
    // (CString strLoc, CString strCarrier, long nResult) CMSReqCancelCarrier의 결과
    template<class O, class T, class A0, class A1, class A2> void OnCMSRspCancelCarrier(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1), a.i(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSRspCancelCarrier", h); }
    template<class F> void OnCMSRspCancelCarrier(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1), a.i(2)); } }; listen("OnCMSRspCancelCarrier", new H(f)); }
    // (CString strLoc, CString strCarrier, long nResult) CMSReqCarrierIn의 결과
    template<class O, class T, class A0, class A1, class A2> void OnCMSRspCarrierIn(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1), a.i(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSRspCarrierIn", h); }
    template<class F> void OnCMSRspCarrierIn(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1), a.i(2)); } }; listen("OnCMSRspCarrierIn", new H(f)); }
    // (CString strLoc, CString strCarrier, long nResult) CMSReqCarrierReCreate의 결과
    template<class O, class T, class A0, class A1, class A2> void OnCMSRspCarrierReCreate(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1), a.i(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSRspCarrierReCreate", h); }
    template<class F> void OnCMSRspCarrierReCreate(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1), a.i(2)); } }; listen("OnCMSRspCarrierReCreate", new H(f)); }
    // (CString strLoc, long nState, long nResult) CMSReqChangeServiceStatus의 결과
    template<class O, class T, class A0, class A1, class A2> void OnCMSRspChangeServiceStatus(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1), a.i(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSRspChangeServiceStatus", h); }
    template<class F> void OnCMSRspChangeServiceStatus(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1), a.i(2)); } }; listen("OnCMSRspChangeServiceStatus", new H(f)); }
    // (long nMode, CString strLoc, long nResult) CMSReqChangeAccess의 결과
    template<class O, class T, class A0, class A1, class A2> void OnCMSRspChangeAccess(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.i(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCMSRspChangeAccess", h); }
    template<class F> void OnCMSRspChangeAccess(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.i(2)); } }; listen("OnCMSRspChangeAccess", new H(f)); }
    // (long nMsgId, long nCount, CString* pstrJobs, long* pnFormats, long* pnAutos, long* pnOrders, long* pnMaterialCounts, CString* pstrMaterials, CString* pstrSlots, long* pnMethods, CString* pstrRecipes, long* pnParamCounts, CString* pstrNames, CString* pstrValues) 서버가 잡을 만들려고 함
    template<class O, class T, class A0, class A1, class A2, class A3, class A4, class A5, class A6, class A7, class A8, class A9, class A10, class A11, class A12, class A13> void OnPJReqVerify(O* o, void (T::*f)(A0, A1, A2, A3, A4, A5, A6, A7, A8, A9, A10, A11, A12, A13)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3, A4, A5, A6, A7, A8, A9, A10, A11, A12, A13); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.i(1), a.ss(2), a.is(3), a.is(4), a.is(5), a.is(6), a.ss(7), a.ss(8), a.is(9), a.ss(10), a.is(11), a.ss(12), a.ss(13)); } }; H* h = new H; h->o = o; h->f = f; listen("OnPJReqVerify", h); }
    template<class F> void OnPJReqVerify(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.i(1), a.ss(2), a.is(3), a.is(4), a.is(5), a.is(6), a.ss(7), a.ss(8), a.is(9), a.ss(10), a.is(11), a.ss(12), a.ss(13)); } }; listen("OnPJReqVerify", new H(f)); }
    // (CString strJob, long nFormat, long nAutoStart, long nOrder, long nCount, CString* pstrMaterials, CString* pstrSlots, long nMethod, CString strRecipe, long nParamCount, CString* pstrNames, CString* pstrValues) 잡이 만들어짐
    template<class O, class T, class A0, class A1, class A2, class A3, class A4, class A5, class A6, class A7, class A8, class A9, class A10, class A11> void OnPJCreated(O* o, void (T::*f)(A0, A1, A2, A3, A4, A5, A6, A7, A8, A9, A10, A11)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3, A4, A5, A6, A7, A8, A9, A10, A11); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1), a.i(2), a.i(3), a.i(4), a.ss(5), a.ss(6), a.i(7), a.s(8), a.i(9), a.ss(10), a.ss(11)); } }; H* h = new H; h->o = o; h->f = f; listen("OnPJCreated", h); }
    template<class F> void OnPJCreated(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1), a.i(2), a.i(3), a.i(4), a.ss(5), a.ss(6), a.i(7), a.s(8), a.i(9), a.ss(10), a.ss(11)); } }; listen("OnPJCreated", new H(f)); }
    // (CString strJob, long nState) 잡의 상태가 바뀜
    template<class O, class T, class A0, class A1> void OnPJStateChanged(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnPJStateChanged", h); }
    template<class F> void OnPJStateChanged(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1)); } }; listen("OnPJStateChanged", new H(f)); }
    // (CString strJob) 준비를 시작할 차례가 됨
    template<class O, class T, class A0> void OnPJSettingUpStart(O* o, void (T::*f)(A0)) { struct H : xgem::Handler { O* o; void (T::*f)(A0); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0)); } }; H* h = new H; h->o = o; h->f = f; listen("OnPJSettingUpStart", h); }
    template<class F> void OnPJSettingUpStart(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0)); } }; listen("OnPJSettingUpStart", new H(f)); }
    // (CString strJob) 온라인 Remote가 아닐 때 작업자가 시작해야 함
    template<class O, class T, class A0> void OnPJManualStartDisplay(O* o, void (T::*f)(A0)) { struct H : xgem::Handler { O* o; void (T::*f)(A0); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0)); } }; H* h = new H; h->o = o; h->f = f; listen("OnPJManualStartDisplay", h); }
    template<class F> void OnPJManualStartDisplay(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0)); } }; listen("OnPJManualStartDisplay", new H(f)); }
    // (CString strJob) 잡이 지워짐
    template<class O, class T, class A0> void OnPJDeleted(O* o, void (T::*f)(A0)) { struct H : xgem::Handler { O* o; void (T::*f)(A0); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0)); } }; H* h = new H; h->o = o; h->f = f; listen("OnPJDeleted", h); }
    template<class F> void OnPJDeleted(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0)); } }; listen("OnPJDeleted", new H(f)); }
    // (long nMsgId, CString strJob, long nCommand) 서버의 명령, 또는 시작할 차례가 됨
    template<class O, class T, class A0, class A1, class A2> void OnPJReqCommand(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.i(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnPJReqCommand", h); }
    template<class F> void OnPJReqCommand(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.i(2)); } }; listen("OnPJReqCommand", new H(f)); }
    // (long nMsgId, CString strJob, long nParamCount, CString* pstrNames, CString* pstrValues) 서버가 레시피 변수를 바꾸려고 함
    template<class O, class T, class A0, class A1, class A2, class A3, class A4> void OnPJReqSetRecipeVariable(O* o, void (T::*f)(A0, A1, A2, A3, A4)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3, A4); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.i(2), a.ss(3), a.ss(4)); } }; H* h = new H; h->o = o; h->f = f; listen("OnPJReqSetRecipeVariable", h); }
    template<class F> void OnPJReqSetRecipeVariable(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.i(2), a.ss(3), a.ss(4)); } }; listen("OnPJReqSetRecipeVariable", new H(f)); }
    // (long nMsgId, long nCount, CString* pstrJobs, long nAutoStart) 서버가 자동 시작인지를 바꾸려고 함
    template<class O, class T, class A0, class A1, class A2, class A3> void OnPJReqSetStartMethod(O* o, void (T::*f)(A0, A1, A2, A3)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.i(1), a.ss(2), a.i(3)); } }; H* h = new H; h->o = o; h->f = f; listen("OnPJReqSetStartMethod", h); }
    template<class F> void OnPJReqSetStartMethod(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.i(1), a.ss(2), a.i(3)); } }; listen("OnPJReqSetStartMethod", new H(f)); }
    // (long nMsgId, long nOrder) 서버가 처리 순서를 바꾸려고 함
    template<class O, class T, class A0, class A1> void OnPJReqSetMtrlOrder(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.i(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnPJReqSetMtrlOrder", h); }
    template<class F> void OnPJReqSetMtrlOrder(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.i(1)); } }; listen("OnPJReqSetMtrlOrder", new H(f)); }
    // (CString strJob, long nResult) PJReqCreate의 결과
    template<class O, class T, class A0, class A1> void OnPJRspCreate(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnPJRspCreate", h); }
    template<class F> void OnPJRspCreate(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1)); } }; listen("OnPJRspCreate", new H(f)); }
    // (CString strJob, long nCommand, long nResult) PJReqCommand의 결과
    template<class O, class T, class A0, class A1, class A2> void OnPJRspCommand(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1), a.i(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnPJRspCommand", h); }
    template<class F> void OnPJRspCommand(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1), a.i(2)); } }; listen("OnPJRspCommand", new H(f)); }
    // (CString strJob, long nFormat, long nAutoStart, long nOrder, long nCount, CString* pstrMaterials, CString* pstrSlots, long nMethod, CString strRecipe, long nParamCount, CString* pstrNames, CString* pstrValues) PJReqGetJob의 답
    template<class O, class T, class A0, class A1, class A2, class A3, class A4, class A5, class A6, class A7, class A8, class A9, class A10, class A11> void OnPJRspGetJob(O* o, void (T::*f)(A0, A1, A2, A3, A4, A5, A6, A7, A8, A9, A10, A11)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3, A4, A5, A6, A7, A8, A9, A10, A11); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1), a.i(2), a.i(3), a.i(4), a.ss(5), a.ss(6), a.i(7), a.s(8), a.i(9), a.ss(10), a.ss(11)); } }; H* h = new H; h->o = o; h->f = f; listen("OnPJRspGetJob", h); }
    template<class F> void OnPJRspGetJob(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1), a.i(2), a.i(3), a.i(4), a.ss(5), a.ss(6), a.i(7), a.s(8), a.i(9), a.ss(10), a.ss(11)); } }; listen("OnPJRspGetJob", new H(f)); }
    // (long nCount, CString* pstrJobs) PJReqGetAllJobID의 답
    template<class O, class T, class A0, class A1> void OnPJRspGetAllJobID(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.ss(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnPJRspGetAllJobID", h); }
    template<class F> void OnPJRspGetAllJobID(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.ss(1)); } }; listen("OnPJRspGetAllJobID", new H(f)); }
    // (CString strJob, long nAutoStart, long nCount, CString* pstrProcessJobs) 잡이 만들어짐
    template<class O, class T, class A0, class A1, class A2, class A3> void OnCJCreated(O* o, void (T::*f)(A0, A1, A2, A3)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1), a.i(2), a.ss(3)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCJCreated", h); }
    template<class F> void OnCJCreated(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1), a.i(2), a.ss(3)); } }; listen("OnCJCreated", new H(f)); }
    // (CString strJob, long nState) 잡의 상태가 바뀜
    template<class O, class T, class A0, class A1> void OnCJStateChanged(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCJStateChanged", h); }
    template<class F> void OnCJStateChanged(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1)); } }; listen("OnCJStateChanged", new H(f)); }
    // (CString strJob) 온라인 Remote가 아닐 때 작업자가 시작해야 함
    template<class O, class T, class A0> void OnCJManualStartDisplay(O* o, void (T::*f)(A0)) { struct H : xgem::Handler { O* o; void (T::*f)(A0); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCJManualStartDisplay", h); }
    template<class F> void OnCJManualStartDisplay(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0)); } }; listen("OnCJManualStartDisplay", new H(f)); }
    // (CString strJob) 잡이 지워짐
    template<class O, class T, class A0> void OnCJDeleted(O* o, void (T::*f)(A0)) { struct H : xgem::Handler { O* o; void (T::*f)(A0); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCJDeleted", h); }
    template<class F> void OnCJDeleted(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0)); } }; listen("OnCJDeleted", new H(f)); }
    // (CString strJob) 맨 앞의 잡이 바뀜
    template<class O, class T, class A0> void OnCJHOQJobChanged(O* o, void (T::*f)(A0)) { struct H : xgem::Handler { O* o; void (T::*f)(A0); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCJHOQJobChanged", h); }
    template<class F> void OnCJHOQJobChanged(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0)); } }; listen("OnCJHOQJobChanged", new H(f)); }
    // (long nMsgId, CString strJob, long nCarriers, CString* pstrCarrierIds, long nCount, CString* pstrProcessJobs, long nOrder, long nAutoStart) 서버가 잡을 만들려고 함. 설정에서 물어보기를 켰을 때만
    template<class O, class T, class A0, class A1, class A2, class A3, class A4, class A5, class A6, class A7> void OnCJReqVerify(O* o, void (T::*f)(A0, A1, A2, A3, A4, A5, A6, A7)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3, A4, A5, A6, A7); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.i(2), a.ss(3), a.i(4), a.ss(5), a.i(6), a.i(7)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCJReqVerify", h); }
    template<class F> void OnCJReqVerify(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.i(2), a.ss(3), a.i(4), a.ss(5), a.i(6), a.i(7)); } }; listen("OnCJReqVerify", new H(f)); }
    // (long nMsgId, CString strJob, long nCommand) 서버의 명령. 설정에서 물어보기를 켰을 때만
    template<class O, class T, class A0, class A1, class A2> void OnCJReqCommand(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.i(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCJReqCommand", h); }
    template<class F> void OnCJReqCommand(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.i(2)); } }; listen("OnCJReqCommand", new H(f)); }
    // (CString strJob, long nResult) CJReqCreate의 결과
    template<class O, class T, class A0, class A1> void OnCJRspCreate(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCJRspCreate", h); }
    template<class F> void OnCJRspCreate(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1)); } }; listen("OnCJRspCreate", new H(f)); }
    // (CString strJob, long nCommand, long nResult) CJReqCommand의 결과
    template<class O, class T, class A0, class A1, class A2> void OnCJRspCommand(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1), a.i(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCJRspCommand", h); }
    template<class F> void OnCJRspCommand(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1), a.i(2)); } }; listen("OnCJRspCommand", new H(f)); }
    // (CString strJob, long nResult) CJReqSelect의 결과
    template<class O, class T, class A0, class A1> void OnCJRspSelect(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCJRspSelect", h); }
    template<class F> void OnCJRspSelect(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1)); } }; listen("OnCJRspSelect", new H(f)); }
    // (CString strJob, long nResult) CJReqHOQJob의 결과
    template<class O, class T, class A0, class A1> void OnCJRspHOQJob(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCJRspHOQJob", h); }
    template<class F> void OnCJRspHOQJob(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1)); } }; listen("OnCJRspHOQJob", new H(f)); }
    // (CString strJob) CJGetHOQJob의 답
    template<class O, class T, class A0> void OnCJGetHOQJob(O* o, void (T::*f)(A0)) { struct H : xgem::Handler { O* o; void (T::*f)(A0); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCJGetHOQJob", h); }
    template<class F> void OnCJGetHOQJob(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0)); } }; listen("OnCJGetHOQJob", new H(f)); }
    // (CString strJob, long nAutoStart, long nCount, CString* pstrProcessJobs, long nResult) CJReqGetJob의 답
    template<class O, class T, class A0, class A1, class A2, class A3, class A4> void OnCJRspGetJob(O* o, void (T::*f)(A0, A1, A2, A3, A4)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3, A4); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1), a.i(2), a.ss(3), a.i(4)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCJRspGetJob", h); }
    template<class F> void OnCJRspGetJob(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1), a.i(2), a.ss(3), a.i(4)); } }; listen("OnCJRspGetJob", new H(f)); }
    // (long nCount, CString* pstrJobs) CJReqGetAllJobID의 답
    template<class O, class T, class A0, class A1> void OnCJRspGetAllJobID(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.ss(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnCJRspGetAllJobID", h); }
    template<class F> void OnCJRspGetAllJobID(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.ss(1)); } }; listen("OnCJRspGetAllJobID", new H(f)); }
    // (CString strLoc, long nState) 기판 자리가 비거나(0) 참(1)
    template<class O, class T, class A0, class A1> void OnSTSSubstLocStateChanged(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnSTSSubstLocStateChanged", h); }
    template<class F> void OnSTSSubstLocStateChanged(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1)); } }; listen("OnSTSSubstLocStateChanged", new H(f)); }
    // (CString strLoc, long nState) 위와 같다. 여러 장을 한꺼번에 처리하는 자리
    template<class O, class T, class A0, class A1> void OnSTSBatchLocStateChanged(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.i(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnSTSBatchLocStateChanged", h); }
    template<class F> void OnSTSBatchLocStateChanged(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.i(1)); } }; listen("OnSTSBatchLocStateChanged", new H(f)); }
    // (CString strLoc, CString strSubstrate, long nState) 기판의 위치 상태가 바뀜
    template<class O, class T, class A0, class A1, class A2> void OnSTSTransportChanged(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1), a.i(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnSTSTransportChanged", h); }
    template<class F> void OnSTSTransportChanged(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1), a.i(2)); } }; listen("OnSTSTransportChanged", new H(f)); }
    // (CString strLoc, CString strSubstrate, long nState) 기판의 처리 상태가 바뀜
    template<class O, class T, class A0, class A1, class A2> void OnSTSProcessingChanged(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1), a.i(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnSTSProcessingChanged", h); }
    template<class F> void OnSTSProcessingChanged(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1), a.i(2)); } }; listen("OnSTSProcessingChanged", new H(f)); }
    // (CString strLoc, CString strSubstrate, long nState) 기판 번호의 확인 상태가 바뀜
    template<class O, class T, class A0, class A1, class A2> void OnSTSReadingChanged(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1), a.i(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnSTSReadingChanged", h); }
    template<class F> void OnSTSReadingChanged(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1), a.i(2)); } }; listen("OnSTSReadingChanged", new H(f)); }
    // (CString strLoc, CString strSubstrate, long nType, long nTransport, long nProcessing) 기판이 등록됨
    template<class O, class T, class A0, class A1, class A2, class A3, class A4> void OnSTSSubstrateCreated(O* o, void (T::*f)(A0, A1, A2, A3, A4)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3, A4); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1), a.i(2), a.i(3), a.i(4)); } }; H* h = new H; h->o = o; h->f = f; listen("OnSTSSubstrateCreated", h); }
    template<class F> void OnSTSSubstrateCreated(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1), a.i(2), a.i(3), a.i(4)); } }; listen("OnSTSSubstrateCreated", new H(f)); }
    // (CString strSubstrate) 기판 등록이 지워짐
    template<class O, class T, class A0> void OnSTSSubstrateDeleted(O* o, void (T::*f)(A0)) { struct H : xgem::Handler { O* o; void (T::*f)(A0); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0)); } }; H* h = new H; h->o = o; h->f = f; listen("OnSTSSubstrateDeleted", h); }
    template<class F> void OnSTSSubstrateDeleted(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0)); } }; listen("OnSTSSubstrateDeleted", new H(f)); }
    // (CString strLoc, CString strSubstrate, CString strRead) 기판 번호가 확인됨
    template<class O, class T, class A0, class A1, class A2> void OnSTSConfirmSucceeded(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1), a.s(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnSTSConfirmSucceeded", h); }
    template<class F> void OnSTSConfirmSucceeded(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1), a.s(2)); } }; listen("OnSTSConfirmSucceeded", new H(f)); }
    // (CString strLoc, CString strSubstrate) 기판 번호가 확인되지 않음
    template<class O, class T, class A0, class A1> void OnSTSConfirmFailed(O* o, void (T::*f)(A0, A1)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1)); } }; H* h = new H; h->o = o; h->f = f; listen("OnSTSConfirmFailed", h); }
    template<class F> void OnSTSConfirmFailed(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1)); } }; listen("OnSTSConfirmFailed", new H(f)); }
    // (CString strLoc, CString strSubstrate, CString strRead) 온라인 Remote가 아닐 때 작업자가 기판 번호를 확인해야 함
    template<class O, class T, class A0, class A1, class A2> void OnSTSConfirmDisplay(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1), a.s(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnSTSConfirmDisplay", h); }
    template<class F> void OnSTSConfirmDisplay(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1), a.s(2)); } }; listen("OnSTSConfirmDisplay", new H(f)); }
    // (long nMsgId, CString strLoc, CString strSubstrate) 서버가 기판을 등록하려고 함
    template<class O, class T, class A0, class A1, class A2> void OnSTSReqCreateSubstrate(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.s(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnSTSReqCreateSubstrate", h); }
    template<class F> void OnSTSReqCreateSubstrate(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.s(2)); } }; listen("OnSTSReqCreateSubstrate", new H(f)); }
    // (long nMsgId, CString strLoc, CString strSubstrate) 서버가 기판을 확인하지 않음
    template<class O, class T, class A0, class A1, class A2> void OnSTSReqCancelSubstrate(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.s(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnSTSReqCancelSubstrate", h); }
    template<class F> void OnSTSReqCancelSubstrate(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.s(2)); } }; listen("OnSTSReqCancelSubstrate", new H(f)); }
    // (long nMsgId, CString strLoc, CString strSubstrate, long nType, long nTransport, long nProcessing) 서버가 기판 정보를 바꾸려고 함
    template<class O, class T, class A0, class A1, class A2, class A3, class A4, class A5> void OnSTSReqUpdateSubstrate(O* o, void (T::*f)(A0, A1, A2, A3, A4, A5)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2, A3, A4, A5); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.s(2), a.i(3), a.i(4), a.i(5)); } }; H* h = new H; h->o = o; h->f = f; listen("OnSTSReqUpdateSubstrate", h); }
    template<class F> void OnSTSReqUpdateSubstrate(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.s(2), a.i(3), a.i(4), a.i(5)); } }; listen("OnSTSReqUpdateSubstrate", new H(f)); }
    // (long nMsgId, CString strLoc, CString strSubstrate) 서버가 기판 등록을 지우려고 함
    template<class O, class T, class A0, class A1, class A2> void OnSTSReqDeleteSubstrate(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.i(0), a.s(1), a.s(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnSTSReqDeleteSubstrate", h); }
    template<class F> void OnSTSReqDeleteSubstrate(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.i(0), a.s(1), a.s(2)); } }; listen("OnSTSReqDeleteSubstrate", new H(f)); }
    // (CString strLoc, CString strSubstrate, long nResult) STSReqCreateSubstrate의 결과
    template<class O, class T, class A0, class A1, class A2> void OnSTSRspCreateSubstrate(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1), a.i(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnSTSRspCreateSubstrate", h); }
    template<class F> void OnSTSRspCreateSubstrate(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1), a.i(2)); } }; listen("OnSTSRspCreateSubstrate", new H(f)); }
    // (CString strLoc, CString strSubstrate, long nResult) STSReqCancelSubstrate의 결과
    template<class O, class T, class A0, class A1, class A2> void OnSTSRspCancelSubstrate(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1), a.i(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnSTSRspCancelSubstrate", h); }
    template<class F> void OnSTSRspCancelSubstrate(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1), a.i(2)); } }; listen("OnSTSRspCancelSubstrate", new H(f)); }
    // (CString strLoc, CString strSubstrate, long nResult) STSReqDeleteSubstrate의 결과
    template<class O, class T, class A0, class A1, class A2> void OnSTSRspDeleteSubstrate(O* o, void (T::*f)(A0, A1, A2)) { struct H : xgem::Handler { O* o; void (T::*f)(A0, A1, A2); void run(xgem::Args& a) { (void)a; (o->*f)(a.s(0), a.s(1), a.i(2)); } }; H* h = new H; h->o = o; h->f = f; listen("OnSTSRspDeleteSubstrate", h); }
    template<class F> void OnSTSRspDeleteSubstrate(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(a.s(0), a.s(1), a.i(2)); } }; listen("OnSTSRspDeleteSubstrate", new H(f)); }
    // </만들어진 부분: 이벤트>

    /// 마지막으로 실패한 까닭. XGEM에는 없다
    std::wstring LastError() { { Lock l(lock); if (!why.empty()) return xgem::wide(why); } if (!x) return L""; xgem::Call c; return ask("LastError", c) == 0 && !c.out.empty() ? xgem::wide(c.out[0].one) : std::wstring(); }

    CXGem() : dll(0), x(0), create(0), call(0), destroy(0), release(0), window(0), owner(0), posted(false) { InitializeCriticalSection(&lock); }
    ~CXGem() { if (x) destroy(x); if (window) { SetWindowLongPtrW(window, GWLP_USERDATA, 0); if (GetCurrentThreadId() == owner) DestroyWindow(window); } DeleteCriticalSection(&lock); } // GemDriver.dll은 내리지 않는다. 프로그램이 끝날 때 내려간다

private:
    typedef void(__cdecl* Hook)(void*, const char*, const char*, void*); typedef std::pair<std::string, std::vector<xgem::Value> > Event; enum { Wake = WM_APP + 1 };
    HMODULE dll; void* x; void*(__cdecl* create)(Hook, void*); char*(__cdecl* call)(void*, const char*, const char*); void(__cdecl* destroy)(void*); void(__cdecl* release)(char*); std::string why;
    CRITICAL_SECTION lock; std::map<std::string, std::shared_ptr<xgem::Handler> > handlers; std::deque<Event> events; HWND window; DWORD owner; bool posted; CXGem(const CXGem&); CXGem& operator=(const CXGem&);
    struct Lock { CRITICAL_SECTION& c; Lock(CRITICAL_SECTION& s) : c(s) { EnterCriticalSection(&c); } ~Lock() { LeaveCriticalSection(&c); } private: Lock(const Lock&); Lock& operator=(const Lock&); };

    long no(const char* name, long code, const wchar_t* text) { Lock l(lock); why = std::string(name) + ": " + xgem::utf8(text); return code; }
    long run(const char* name, xgem::Call& c) { const long r = ready(name, c); return r ? r : ask(name, c); } // 부르는 동안에는 잠그지 않는다
    long ready(const char* name, const xgem::Call& c)
    {
        if (c.bad) return no(name, -10007, L"개수가 틀렸거나 배열이 NULL입니다"); Lock l(lock); why.clear();
        if (!x)
        {
            if (!dll) dll = LoadLibraryW(L"GemDriver.dll"); if (!dll) return no(name, -10034, GetLastError() == ERROR_BAD_EXE_FORMAT ? L"GemDriver.dll의 비트 수가 이 프로그램과 다릅니다" : L"GemDriver.dll을 찾을 수 없습니다. 실행 파일 옆에 두세요");
            find(create, "xgem_create"); find(call, "xgem_call"); find(destroy, "xgem_destroy"); find(release, "gem_free"); if (!create || !call || !destroy || !release) return no(name, -10034, L"GemDriver.dll이 다른 파일이거나 오래된 것입니다"); x = create(&CXGem::raised, this); if (!x) return no(name, -10034, L"메모리 부족");
        }
        if (!window && std::string(name) == "Initialize" && hasWindow()) listenHere(); return 0;
    }
    long ask(const char* name, xgem::Call& c) { char* p = call(x, name, c.json().c_str()); if (!p) return no(name, -10034, L"메모리 부족"); const long r = xgem::Reader(p).answer(c.out); release(p); return r; }
    template<class F> void find(F& f, const char* name) { f = (F)(void*)GetProcAddress(dll, name); }
    long setItem(long obj, const char* type, const void* v, long n, int width) { if (n < 0 || (n > 0 && !v)) return no("SetItem", -10007, L"개수가 틀렸거나 배열이 NULL입니다"); xgem::Call c; c.i(obj).s(type).b((const BYTE*)v, n * width); return run("SetItem", c); }
    long getItem(long obj, const char* type, void* v, long* n, long size, int width) { xgem::Call c; c.i(obj).s(type).i(v ? size : 0); const long r = run("GetItem", c); if (r) return r; const std::vector<BYTE> b = xgem::unbase64(c.out[0].one); for (std::size_t i = 0; i < b.size(); i++) ((BYTE*)v)[i] = b[i]; if (n) *n = (long)b.size() / width; return 0; }

    static BOOL CALLBACK found(HWND, LPARAM yes) { *(bool*)yes = true; return FALSE; }
    static bool hasWindow() // 이 스레드가 화면을 가지고 있는지. MFC의 주 스레드는 화면을 만들기 전이라도 그렇다고 본다
    {
        bool yes = false; EnumThreadWindows(GetCurrentThreadId(), &CXGem::found, (LPARAM)&yes);
#ifdef __AFXWIN_H__
        if (!yes) { const CWinApp* a = AfxGetApp(); yes = a && a->m_nThreadID == GetCurrentThreadId(); }
#endif
        return yes;
    }

    // 이벤트: 화면 스레드에서 Initialize했으면 보이지 않는 창에 알려서 그 스레드가 처리하게 한다
    void listen(const char* name, xgem::Handler* h) { std::shared_ptr<xgem::Handler> p(h); Lock l(lock); handlers[name] = p; }
    void listenHere()
    {
        HMODULE self = 0; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&CXGem::proc, &self); WNDCLASSW c = {}; c.lpfnWndProc = &CXGem::proc; c.hInstance = self; c.lpszClassName = L"GemDriver.XGem"; RegisterClassW(&c);
        window = CreateWindowExW(0, c.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, 0, self, 0); if (window) { owner = GetCurrentThreadId(); SetWindowLongPtrW(window, GWLP_USERDATA, (LONG_PTR)this); }
    }
    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
    {
        if (m != Wake) return DefWindowProcW(h, m, w, l); CXGem* g = (CXGem*)GetWindowLongPtrW(h, GWLP_USERDATA); if (!g) return 0;
#ifdef __AFXWIN_H__
        try { g->next(); } catch (CException* e) { MSG k = { h, m, w, l }; AfxProcessWndProcException(e, &k); e->Delete(); } // 이벤트를 받는 함수에서 난 MFC 예외. MFC의 창처럼 오류 창을 띄우고 프로그램은 계속 돈다
#else
        g->next();
#endif
        return 0;
    }
    static void __cdecl raised(void*, const char* name, const char* args, void* user)
    {
        CXGem* g = (CXGem*)user; const Event e(name, xgem::Reader(args).list()); if (!g->window) { g->fire(e); return; } Lock l(g->lock); g->events.push_back(e); if (!g->posted) g->posted = PostMessageW(g->window, Wake, 0, 0) != 0;
    }
    void next() { Event e; { Lock l(lock); if (events.empty()) { posted = false; return; } e = events.front(); events.pop_front(); posted = !events.empty() && PostMessageW(window, Wake, 0, 0) != 0; } fire(e); } // 받는 함수가 대화상자를 띄워 기다려도 다음 이벤트는 온다
    void fire(const Event& e) { std::shared_ptr<xgem::Handler> h; { Lock l(lock); const std::map<std::string, std::shared_ptr<xgem::Handler> >::iterator i = handlers.find(e.first); if (i != handlers.end()) h = i->second; } if (h) { xgem::Args a(e.second); h->run(a); } }
};
typedef CXGem CEXGem;
