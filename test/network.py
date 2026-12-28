#!/usr/bin/env python3
"""느리거나 끊기는 네트워크 시험. 서버와 드라이버 사이에 프록시를 두고 지연, 쪼개짐, 낮은 속도, 조용한 끊김(케이블 뽑힘), RST, 긴 단절을 만든다.
python test/network.py [이름 일부]     먼저 build.cmd 를 실행한다. 40초쯤 걸리고, 모두 통과하면 0을 돌려준다. 표준 라이브러리만 쓰고 127.0.0.1 에서만 돈다.
제한 시간을 짧게 줄여서 본다: linktest 3, T6 2, T5 1, T3 5, commDelay 2. 여러 경우를 한 프로세스에서 나란히 돌리고(DLL), 메모리와 핸들은 GemDriver.exe 로 본다."""
import base64, os, random, sys, threading, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from netkit import *

LT, T6, T5, T3 = 3, 2, 1, 5; CASES = []


def case(f): CASES.append(f); return f


def rig(mode, name, cls=Dll, buf=None, **kw): # (드라이버, 프록시, 서버)
    if mode == 'passive': d = cls(work('net'), mode='passive', **kw); p = Proxy(d.cfg['port'], buf=buf); h = Host(p.port)
    else: port = free(); h = Host(port, active=False); p = Proxy(port, client='equipment', buf=buf); d = cls(work('net'), mode='active', port=p.port, **kw)
    t = now(); ok = d.ready(15) and h.comm.wait(5); s = h.setup(); check('%s, %s: 온라인과 보고 설정' % (name, mode), ok and s == [b'\0'] * 4, '%.1f초' % (now() - t) if ok else s); return d, p, h


def end(d, p, h): d.close(); h.close(); p.close()


class Reporter: # 끊긴 동안에도 쉬지 않고 이벤트를 만든다. 값은 N0, N1, …
    def __init__(s, d, gap=0.05):
        s.d, s.sent, s.slow, s.run = d, [], 0, True
        def go():
            while s.run: t = now(); d.call('event', ceid=1000, values={'1001': 'N%d' % len(s.sent)}); s.slow = max(s.slow, now() - t); s.sent.append('N%d' % len(s.sent)); time.sleep(gap)
        s.t = threading.Thread(target=go); s.t.start()

    def stop(s): s.run = False; s.t.join()


def judge(name, d, h, r, spool, cuts=1): # 빠짐, 중복, 순서. 문서: 저장 기능이 없으면 끊긴 동안의 보고를 버리고 세며, 있으면 응답 직전에 끊긴 것이 두 번 갈 수 있다
    r.stop(); d.until(lambda: d.status()['queued'] == 0, 8)
    if spool: h.ask(6, 23, U1(0)); d.until(lambda: d.status()['spooled'] == 0, 10)
    time.sleep(0.5); got = h.values(); once = list(dict.fromkeys(got)); lost = len(set(r.sent) - set(got)); dup = len(got) - len(once); dropped = d.status()['dropped']
    check(name + ': 이벤트', once == [x for x in r.sent if x in set(once)] and dup <= cuts and (lost == 0 if spool else 0 < lost <= dropped <= lost + cuts), '%d건 중 %d건 도착, 버렸다고 센 것 %d, 중복 %d, 끊은 횟수 %d' % (len(r.sent), len(once), dropped, dup, cuts)); check(name + ': 이벤트 함수는 기다리지 않음', r.slow < 0.5, '최대 %.0f ms' % (r.slow * 1000))


@case
def delay():
    for mode in ('passive', 'active'):
        d, p, h = rig(mode, '300 ms 지연'); p.delay = 0.3; time.sleep(0.7); t = now()
        for i in range(10): d.call('event', ceid=1000, values={'1001': 'N%d' % i})
        ok = h.until(lambda: len(h.values()) >= 10, 15); t = now() - t; check('300 ms 지연, %s: 이벤트 10건' % mode, ok and h.values() == ['N%d' % i for i in range(10)] and t < 9, '한 건에 %.2f초(답을 받은 뒤 다음 것을 보냄)' % (t / 10)); time.sleep(1); check('300 ms 지연, %s: 끊지 않음' % mode, not d.seen('link', state='NotConnected')); end(d, p, h)


@case
def pieces():
    rnd = random.Random(7)
    for mode, name, chunk in (('passive', '1바이트씩', 1), ('active', '1바이트씩', 1), ('passive', '홀수 크기로', lambda: rnd.choice([1, 3, 5, 7, 9, 11, 13, 4, 14, 1447])), ('active', '홀수 크기로', lambda: rnd.choice([1, 3, 5, 7, 9, 11, 13, 4, 14, 1447]))):
        d, p, h = rig(mode, name); p.chunk = chunk; b = bytes(rnd.randrange(256) for _ in range(20001)); r = h.ask(7, 3, L(A('RCP'), Bi(b)), 20); q = h.ask(7, 5, A('RCP'), 20)
        for i in range(30): d.call('event', ceid=1000, values={'1001': 'N%d' % i})
        h.until(lambda: len(h.values()) >= 30, 10); check('%s 쪼갬, %s: 레시피와 이벤트' % (name, mode), r and r[2] == b'\0' and q and q[2][1] == b and h.values() == ['N%d' % i for i in range(30)] and not d.seen('link', state='NotConnected')); end(d, p, h)


@case
def slow(): # 받는 데 linktest + T6 보다 오래 걸리는 레시피. 바이트가 계속 오고 있으면 끊지 않아야 한다
    d, p, h = rig('passive', '2 KB/s', buf=2048); p.rate = 2048; b = bytes(i % 251 for i in range(20000)); t = now(); r = h.ask(7, 3, L(A('RCP'), Bi(b)), 25); why = [x['reason'] for _, x in d.seen('link', state='NotConnected')]
    check('2 KB/s: 20 KB 레시피를 받는 동안 끊지 않음', r and r[2] == b'\0' and not why, '%.1f초 %s' % (now() - t, why or '')); end(d, p, h)


@case
def silent(ways=('h2e', 'e2h'), modes=('passive', 'active')):
    for mode in modes:
        for spool in (False, True):
            name = '%s %s, 저장 %s' % ('조용한 끊김' if len(ways) == 2 else '서버→장비만 끊김' if ways[0] == 'h2e' else '장비→서버만 끊김', mode, '켬' if spool else '끔'); d, p, h = rig(mode, name, spoolEnabled=spool); r = Reporter(d); time.sleep(0.5); t = now(); p.freeze(True, *ways)
            d.until(lambda: d.seen('link', t, state='NotConnected'), 9); v = d.seen('link', t, state='NotConnected'); took = v and v[0][0] - t; check(name + ': 알아챔', v and took < LT + T6 + 0.7, v and '%.1f초(linktest+T6 = %d초) %s' % (took, LT + T6, v[0][1]['reason'])); time.sleep(max(0, 8 - (now() - t))); t = now(); p.freeze(False)
            ok = d.until(lambda: d.seen('communicating', t), 9) and d.ready(3) and h.comm.wait(5); v = d.seen('communicating', t); check(name + ': 혼자 온라인으로 돌아옴', ok and v[0][0] - t < 2 * T5 + T6 + 0.7, v and '줄이 돌아온 뒤 %.1f초' % (v[0][0] - t)); time.sleep(0.5); judge(name, d, h, r, spool); end(d, p, h)


@case
def oneway(): silent(('h2e',), ('passive',)); silent(('e2h',), ('passive',))


@case
def gone(): # 접속이 끊기고 새 접속도 되지 않는 20초
    def one(mode, spool):
        name = '20초 단절 %s, 저장 %s' % (mode, '켬' if spool else '끔'); d, p, h = rig(mode, name, spoolEnabled=spool); r = Reporter(d, 0.02); time.sleep(0.5); p.down(); time.sleep(20); s = d.status(); t = now(); p.up(); ok = d.until(lambda: d.seen('communicating', t), 9) and d.ready(3) and h.comm.wait(5); v = d.seen('communicating', t)
        check(name + ': 혼자 온라인으로 돌아옴', ok and v[0][0] - t < 2 * T5 + T6 + 0.7, v and '%.1f초. 끊긴 동안 저장 %d, 버림 %d' % (v[0][0] - t, s['spooled'], s['dropped'])); time.sleep(0.5); judge(name, d, h, r, spool); end(d, p, h)
    w = [threading.Thread(target=one, args=(m, s)) for m in ('passive', 'active') for s in (False, True)]; [x.start() for x in w]; [x.join() for x in w]


@case
def reset(): # 메시지 중간의 RST
    for mode in ('passive', 'active'):
        d, p, h = rig(mode, '중간에 RST', spoolEnabled=True); b = bytes(i % 251 for i in range(100000)); back = []; p.chunk = 997
        for k in range(3): p.cutat = ('h2e', p.bytes['h2e'] + 50000); t = now(); r = h.ask(7, 3, L(A('CUT%d' % k), Bi(b)), 5); ok = d.until(lambda: d.seen('communicating', t), 8) and d.ready(5) and h.comm.wait(5); back.append(now() - t if ok and not r else 99)
        check('RST, %s: 받다 만 레시피는 저장하지 않고 혼자 돌아옴' % mode, max(back) < 2 * T5 + 1 and not d.call('recipes')['result'], '최대 %.1f초' % max(back)); r = Reporter(d, 0.01); time.sleep(0.3)
        for k in range(3): t = now(); p.cutat = ('e2h', p.bytes['e2h'] + 25); ok = d.until(lambda: d.seen('communicating', t), 8) and d.ready(5) and h.comm.wait(5); h.ask(6, 23, U1(0)); d.until(lambda: d.status()['spooled'] == 0, 8) # 다시 붙으면 저장분부터 받는다. 받지 않으면 새 보고도 그 뒤에 쌓인다
        judge('RST, ' + mode, d, h, r, True, 3)
        os.makedirs(d.dir + '/recipe', exist_ok=True); open(d.dir + '/recipe/UP.rcp', 'wb').write(b); p.cutat = ('e2h', p.bytes['e2h'] + 50000); t = now(); q = d.call('recipeUpload', ppid='UP'); a = now() - t; ok = d.until(lambda: d.seen('communicating', t), 8) and d.ready(5) and h.comm.wait(5); again = d.call('recipeUpload', ppid='UP')
        check('RST, %s: 올리던 레시피는 바로 오류, 다시 하면 됨' % mode, not q['ok'] and a < 1 and ok and again['ok'] and [g[3][1] for g in h.got if g[1:3] == (7, 3)][-1:] == [b], q.get('error')); end(d, p, h)


@case
def glitch(): # 저장 기능을 켠 채, 끊김으로 보지 않을 만큼 짧게(T3보다는 길게) 조용했던 줄. 서버는 S1F13이 오갈 때만 S6F23을 보낸다
    d, p, h = rig('passive', 'T3보다 긴 침묵', spoolEnabled=True, linktest=20, t3=2)
    for i in range(3): d.call('event', ceid=1000, values={'1001': 'N%d' % i})
    h.until(lambda: len(h.values()) >= 3, 3); p.freeze(True); d.call('event', ceid=1000, values={'1001': 'N3'}); time.sleep(2.7); p.freeze(False); time.sleep(0.5)
    for i in range(4, 14): d.call('event', ceid=1000, values={'1001': 'N%d' % i}); time.sleep(0.1)
    time.sleep(1); s = d.status(); got = list(dict.fromkeys(h.values())); check('T3보다 긴 침묵 뒤, 연결이 그대로면 보고가 다시 나감', got == ['N%d' % i for i in range(14)] and not d.seen('link', state='NotConnected'), '14건 중 %d건 도착, 저장된 채 남은 것 %d, 통신 %s' % (len(got), s['spooled'], s['communicating'])); end(d, p, h)


@case
def outage(): # 연결은 멀쩡하고 S1F1에도 답하지만 보고에는 답하지 못하는 서버. 그동안 저장분을 버리면 안 된다
    d, p, h = rig('passive', '보고를 못 받는 서버', spoolEnabled=True, linktest=20, t3=1, commDelay=1); h.ask(2, 37, L(BL(1), L(U4(1001)))); h.mute.add((6, 11))
    for i in range(10): d.call('event', ceid=1000 + (i == 5), values={'1001': 'N%d' % i})
    time.sleep(14); s = d.status(); asked = len(h.values()); h.mute.clear(); ok = d.until(lambda: d.status()['spooled'] == 0, 6); got = [e[1] for e in h.events][-10:]; check('보고를 못 받는 서버: 14초 동안 하나도 버리지 않고, 서버가 돌아오면 차례대로 보냄', s['spooled'] == 10 and s['dropped'] == 0 and ok and got == [1000] * 5 + [1001] + [1000] * 4 and h.values()[-9:] == ['N%d' % i for i in range(10) if i != 5], '저장 %d, 버림 %d, 그동안 다시 보낸 것 %d' % (s['spooled'], s['dropped'], asked)); end(d, p, h)


@case
def stuck(): # 다른 보고에는 답하면서 한 종류에만 답하지 않는 서버. 그것 때문에 나머지가 막히면 안 된다
    d, p, h = rig('passive', '한 보고에만 답하지 않는 서버', spoolEnabled=True, linktest=20, t3=1, commDelay=1); h.ask(2, 37, L(BL(1), L(U4(1001)))); h.on[(6, 11)] = lambda v: None if v[1] == 1001 else Bi(0); d.call('event', ceid=1001); t = now()
    for i in range(8): d.call('event', ceid=1000, values={'1001': 'N%d' % i})
    ok = d.until(lambda: d.status()['spooled'] == 0 and len(h.values()) >= 8, 12); s = d.status(); check('한 보고에만 답하지 않는 서버: 세 번 해 보고 그것만 버림', ok and s['dropped'] == 1 and list(dict.fromkeys(h.values())) == ['N%d' % i for i in range(8)], '%.1f초, 버림 %d, 저장 %d' % (now() - t, s['dropped'], s['spooled'])); end(d, p, h)


@case
def nocheck(): # S1F1에 답하지 않아 onlineCheck를 끈 서버가 보고 하나에 늦게 답함
    d, p, h = rig('passive', 'S1F1에 답하지 않는 서버', spoolEnabled=True, onlineCheck=False, linktest=20, t3=1, commDelay=1); h.mute.update({(1, 1), (6, 11)}); d.call('event', ceid=1000, values={'1001': 'N0'}); time.sleep(1.3); h.mute.discard((6, 11))
    for i in range(1, 8): d.call('event', ceid=1000, values={'1001': 'N%d' % i})
    ok = d.until(lambda: d.status()['spooled'] == 0 and len(set(h.values())) == 8, 6); check('S1F1에 답하지 않는 서버: 보고 하나를 놓쳐도 스스로 다시 보냄', ok and list(dict.fromkeys(h.values())) == ['N%d' % i for i in range(8)], '저장된 채 남은 것 %d' % d.status()['spooled']); end(d, p, h)


@case
def limited(): # 한 번에 보낼 수를 정했으면 스스로 다시 보낼 때도 지킨다
    d, p, h = rig('passive', '한 번에 5건', spoolEnabled=True, spoolMaxTransmit=5, linktest=20, t3=1, commDelay=1); h.mute.add((6, 11))
    for i in range(23): d.call('event', ceid=1000, values={'1001': 'N%d' % i})
    time.sleep(1.5); h.mute.clear(); ok = d.until(lambda: d.status()['spooled'] == 0, 12); time.sleep(0.2); t = [e[0] for e in h.events][-23:]; gap = min(b - a for a, b in zip(t, t[5:])) if len(t) > 5 else 0; check('한 번에 5건(spoolMaxTransmit)씩 나누어 끝까지 보냄', ok and h.values()[-23:] == ['N%d' % i for i in range(23)] and gap > 0.7, '6번째마다 %.1f초 넘게 쉼' % gap); end(d, p, h)


@case
def upload(): # 큰 레시피를 올리는 동안 연결 확인 차례가 와도 끊지 않는다
    d, p, h = rig('passive', '큰 레시피 올리기', linktest=1, t6=1, t3=30); p.delay = 0.3; b = bytes(range(256)) * 40000; os.makedirs(d.dir + '/recipe', exist_ok=True); open(d.dir + '/recipe/BIG.rcp', 'wb').write(b); t = now(); q = [d.call('recipeUpload', ppid='BIG')['ok'] for _ in range(2)]
    check('10 MB 레시피를 올리는 동안 끊지 않음', all(q) and not d.seen('link', state='NotConnected') and [g[3][1] for g in h.got if g[1:3] == (7, 3)] == [b, b], '%.1f초에 두 번' % (now() - t)); end(d, p, h)


@case
def blocked(): # 줄이 조용한 동안 XGEM 이름의 함수가 장비 프로그램을 붙잡는 시간. 제한 시간은 기본값(linktest 60, T6 5)이라 드라이버는 아직 끊김을 모른다
    x = XGem(work('blocked'), dll=BIN + '/x64/GemDriver.dll', linktest=60, t6=5, t3=45); p = Proxy(x.cfg['port'], buf=4096); h = Host(p.port); x.start(); t = now()
    while x.state('OnGEMControlStateChanged') != 5 and now() - t < 10: time.sleep(0.02)
    h.setup(); threading.Thread(target=lambda: h.ask(2, 41, L(A('START'), L(L(A('LOTID'), A('L1')))), 50), daemon=True).start(); threading.Thread(target=lambda: h.ask(7, 5, A('RCP'), 50), daemon=True).start(); time.sleep(0.3); cmd, pp = [[a[0] for _, n, a in x.events if n == k] for k in ('OnGEMReqRemoteCommand', 'OnGEMReqPP')]; p.freeze(True); x.cost.clear()
    r = [x.call('GEMSetVariable', 1, [1001], ['LOT']), x.call('GEMSetEvent', 1000), x.call('GEMSetAlarm', 10101, 1), x.call('GEMSetTerminalMessage', 0, 'HELLO'), x.call('GEMReqLocal'), x.call('GEMReqRemote')]; w = max(x.worst().values()); check('줄이 조용할 때: 보고 함수는 바로 돌아옴', r == [0] * 6 and w < 200, '최대 %.0f ms' % w)
    x.call('GEMRspPP', pp[0], 'RCP', 300000, base64.b64encode(b'y' * 300000).decode()); x.call('GEMRspRemoteCommand', cmd[0], 'START', 0, 0, [], []); x.call('Stop'); w = x.worst(); check('줄이 막혔을 때: 답하는 함수와 Stop은 4초 안에 돌아옴', max(w.values()) < 4000, '레시피 300 KB를 답한 GEMRspPP %.0f ms, 그 뒤의 GEMRspRemoteCommand %.0f ms, Stop %.0f ms' % (w['GEMRspPP'], w['GEMRspRemoteCommand'], w['Stop'])); x.call('Close'); h.close(); p.close()


@case
def leaks(): # RST와 조용한 끊김을 되풀이한 뒤 메모리, 핸들, 스레드. 다른 시험과 섞이지 않게 따로 켠 GemDriver.exe 를 본다
    d, p, h = rig('passive', '되풀이', cls=Exe, linktest=1, t6=1); r = Reporter(d, 0.01); time.sleep(1); n = 0
    def turn():
        nonlocal n; n += 1
        if n % 4 == 0: p.freeze(True); time.sleep(2.4); p.freeze(False)
        else: p.reset(rst=n % 2 == 0)
        time.sleep(0.05); d.until(lambda: h.comm.is_set() and d.status()['communicating'], 6); time.sleep(0.2)
    for _ in range(5): turn()
    a = d.usage(); e = now() + 20
    while now() < e: turn()
    judge('되풀이', d, h, r, False, n); b = d.usage(); check('되풀이: 메모리, 핸들, 스레드', b[0] - a[0] < 1500 and b[1] - a[1] < 10 and b[2] - a[2] < 4, '%d번 끊음. %d→%d KB, 핸들 %d→%d, 스레드 %d→%d' % (n, a[0], b[0], a[1], b[1], a[2], b[2])); end(d, p, h)


def guarded(f):
    try: f()
    except Exception as e: check(f.__name__, False, '시험이 멈춤: %r' % (e,))


w = [threading.Thread(target=guarded, args=(f,)) for f in CASES if len(sys.argv) < 2 or sys.argv[1] in f.__name__]
for x in w: x.start(); time.sleep(0.1)
for x in w: x.join()
finish('느리거나 끊기는 네트워크')
