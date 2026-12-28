#!/usr/bin/env python3
"""스트립 정보(S14F1)와 맵(S14F1, S14F3)을 C, C++, C# 연결 코드로 주고받는 시험. DLL 방식과 exe 방식을 모두 본다.
python test/strip_bindings.py [x64|x86]     먼저 build.cmd 와 build_samples.cmd 를 실행한다. 40초쯤 걸리고, 모두 통과하면 0을 돌려준다.
이 파일이 서버 노릇을 하고, 어떻게 답할지는 스트립 ID로 고른다(answer). 장비 쪽 검사는 strip_c_test.c, client/strip_cpp_test.cpp, client/strip_cs_test.cs 에 있다."""
import os, subprocess, sys, threading, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from netkit import *
import netkit

BIG = [1 if i % 3 == 0 else 0 for i in range(5200)]; late = []


def reply(sid, attrs, ack=0, errors=()): return L(L(L(A(sid), Ls([L(A(k), v) for k, v in attrs]))) if attrs is not None else L(), L(U1(ack), Ls([L(U4(1), A(e)) for e in errors])))


def answer(h, driver, fn, v):
    sid = v[2][0]; h.strips.append((fn, sid, v))
    if sid == 'QUIET': return None
    if sid == 'ABORT': return 'abort'
    if sid == 'EMPTY': return b''
    if sid == 'SHAPE': return L(A('?'), A('?'))
    if sid == 'CUT': h.cut(); return None
    if sid == 'LAST': # exe 방식이면 드라이버를 죽이고, DLL 방식이면 답하지 않는다
        if driver: driver.p.kill()
        return None
    if sid == 'NO': return reply(sid, None, 1, ['unknown strip'])
    if fn == 3: return reply(sid, [('Operation_Code', A('1000')), ('Rows', U4(40)), ('Columns', U4(130)), ('MapData', Ls([L(U2(c[0]), U2(c[1]), A(''), A(c[3])) for c in v[3][5][1]]))] if sid == 'ECHO' else [])
    if v[1] == 'LotOperation': return reply(sid, [('Lot_No', A('LOT-' + sid)), ('Dcc', A('D1')), ('Operation_Code', A('1000'))])
    if sid == 'BIG': return reply(sid, [('OriginLocation', U1(2)), ('Rows', U4(40)), ('Columns', U4(130)), ('Block', U4(1)), ('CellGrade', U1(*BIG))])
    return reply(sid, [('OriginLocation', U1(2)), ('Rows', U4(2)), ('Columns', U4(3)), ('Block', U4(1)), ('CellGrade', U1(1, 0, 1, 2, 1, 0))])


class StripHost(Host): # P0~P7은 8개가 다 모인 뒤 거꾸로 답한다
    def serve(s):
        held = []; s.strips = []
        while True:
            m = s.primary.get()
            if m is None: return
            t, st, fn, w, sy, b, c = m; v = body(b)
            if st == 14 and v[2][0][0] == 'P':
                held.append((c, sy, fn, v[2][0]))
                if len(held) == 8:
                    for c, sy, fn, sid in reversed(held): s.raw(c, s.device, 14, fn + 1, 0, sy, reply(sid, [('Lot_No', A('LOT-' + sid))]))
                    held = []
                continue
            r = answer(s, s.driver, fn, v) if st == 14 else {(1, 1): L(), (1, 13): L(Bi(0), L())}.get((st, fn), Bi(0))
            if r is None or not w: continue
            try: s.raw(c, s.device, st, 0 if r == 'abort' else fn + 1, 0, sy, b'' if r == 'abort' else r)
            except OSError: pass


def run(name, exe, dll):
    path = '%s/%s/%s' % (BIN, ARCH, exe)
    if not os.path.exists(path): return check(name, False, path + ' 가 없음')
    f = work('strip'); kw = dict(t3=3, linktest=0); d = None
    if dll: cfg, conf = config(f, **kw); arg = conf
    else: d = Exe(f, **kw); cfg = d.cfg; arg = str(cfg['apiPort'])
    h = StripHost.__new__(StripHost); h.driver = d; h.strips = []; Host.__init__(h, cfg['port'], t5=0.3); t = now()
    try: r = subprocess.run([path, arg], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=40, creationflags=0x08000000); code, text = r.returncode, r.stdout.decode('utf-8', 'replace').strip()
    except subprocess.TimeoutExpired as e: code, text = -1, '40초 안에 끝나지 않음 ' + (e.stdout or b'').decode('utf-8', 'replace')
    check(name, code == 0, '%s (%.1f초)' % (text.replace('\n', '\n          '), now() - t))
    # 서버가 받은 S14F3이 E39 모양 그대로인지, 보내면 안 되는 것이 오지 않았는지
    up = [v for fn, sid, v in h.strips if fn == 3 and sid == 'OK1']; want = ['', 'StripMap', ['OK1'], [['Operation_Code', '1000'], ['OriginLocation', 2], ['Rows', 2], ['Columns', 3], ['BlockSize', 1], ['MapData', [[i % 3 + 1, i // 3 + 1, '', x] for i, x in enumerate('1A0101')]]]]
    check(name + ': 서버가 받은 맵', up == [want], '' if up == [want] else up); check(name + ': 보내면 안 되는 요청', not [x for x in h.strips if x[1] in ('OFF', 'BADSEND', '??')], '' if not [x for x in h.strips if x[1] in ('OFF', 'BADSEND', '??')] else [x[:2] for x in h.strips])
    h.close(); d and d.close()


ARCH = sys.argv[1] if len(sys.argv) > 1 else 'x64'
for name, exe, dll in (('C, DLL', 'strip_c_test_dll.exe', True), ('C, exe', 'strip_c_test.exe', False), ('C++, DLL', 'strip_cpp_test.exe', True), ('C++, exe', 'strip_cpp_test.exe', False), ('C#, DLL', 'strip_cs_test.exe', True), ('C#, exe', 'strip_cs_test.exe', False)): run(name, exe, dll)
finish('스트립 정보와 맵, ' + ARCH)
