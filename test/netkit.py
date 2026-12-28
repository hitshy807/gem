"""network.py 와 strip_bindings.py 가 같이 쓰는 도구. 표준 라이브러리만 쓰고, 모두 127.0.0.1 에서만 돈다.
Host: HSMS 서버 역할.  Proxy: 서버와 장비 사이의 느리거나 끊긴 네트워크.  Exe: GemDriver.exe.  XGem: XGEM 이름의 함수(GemDriver.dll)"""
import ctypes as C, ctypes.wintypes as W, json, os, queue, shutil, socket, struct, subprocess, sys, tempfile, threading, time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace('\\', '/')
BIN = ROOT + '/bin'
WORK = tempfile.mkdtemp(prefix='gemnet_')
now = time.monotonic
T0 = now()


def log(*a):
    print('%7.3f' % (now() - T0), *a, flush=True)


# ---------------------------------------------------------------- SECS-II
FM = {'L': 0, 'B': 8, 'BL': 9, 'A': 16, 'I1': 25, 'I2': 26, 'I4': 28, 'I8': 24, 'F4': 36, 'F8': 32, 'U1': 41, 'U2': 42, 'U4': 44, 'U8': 40}
NM = {v: k for k, v in FM.items()}
PK = {'I1': 'b', 'I2': 'h', 'I4': 'i', 'I8': 'q', 'F4': 'f', 'F8': 'd', 'U1': 'B', 'U2': 'H', 'U4': 'I', 'U8': 'Q'}


def head(f, n):
    k = 1 if n < 256 else 2 if n < 65536 else 3
    return bytes([f << 2 | k]) + n.to_bytes(k, 'big')


def L(*a): return head(0, len(a)) + b''.join(a)
def Ls(a): return head(0, len(a)) + b''.join(a)
def A(s): s = s if isinstance(s, bytes) else s.encode('latin-1'); return head(16, len(s)) + s
def Bi(*v): b = v[0] if v and isinstance(v[0], bytes) else bytes(v); return head(8, len(b)) + b
def BL(v): return head(9, 1) + bytes([1 if v else 0])
def N(t, *v): b = struct.pack('>%d%s' % (len(v), PK[t]), *v); return head(FM[t], len(b)) + b
def U1(*v): return N('U1', *v)
def U2(*v): return N('U2', *v)
def U4(*v): return N('U4', *v)


def dec(b, p=0):
    h = b[p]; k = h & 3; f = NM[h >> 2]; n = int.from_bytes(b[p + 1:p + 1 + k], 'big'); p += 1 + k
    if f == 'L':
        r = []
        for _ in range(n):
            x, p = dec(b, p); r.append(x)
        return r, p
    d = b[p:p + n]; p += n
    if f == 'A': return d.decode('latin-1'), p
    if f == 'B': return d, p
    if f == 'BL': return [x != 0 for x in d] if n != 1 else d[0] != 0, p
    v = struct.unpack('>%d%s' % (n // struct.calcsize('>' + PK[f]), PK[f]), d)
    return (v[0] if len(v) == 1 else list(v)), p


def body(b): return dec(b)[0] if b else None


# ---------------------------------------------------------------- 서버 역할
class Host:
    """HSMS 서버. active면 port로 접속하고, 아니면 port에서 기다린다. 끊기면 t5 뒤에 다시 한다."""
    def __init__(s, port, active=True, t5=1.0, t6=2.0, linktest=0.0, device=1, greet=True, name='host'):
        s.port, s.active, s.t5, s.t6, s.lt, s.device, s.greet, s.name = port, active, t5, t6, linktest, device, greet, name
        s.sock = None; s.selected = threading.Event(); s.comm = threading.Event(); s.stop = False; s.sys = 1000; s.lock = threading.RLock(); s.wait = {}; s.got = []; s.events = []; s.history = []; s.on = {}; s.mute = set(); s.lctl = None; s.verbose = False
        s.cv = threading.Condition(); s.primary = queue.Queue(); s.listener = None
        if not active:
            s.listener = socket.socket(); s.listener.bind(('127.0.0.1', port)); s.listener.listen(5); s.port = s.listener.getsockname()[1]
        threading.Thread(target=s.loop, daemon=True).start(); threading.Thread(target=s.serve, daemon=True).start(); threading.Thread(target=s.watch, daemon=True).start()

    def note(s, what):
        s.history.append((now(), what))
        if s.verbose: log('   [%s] %s' % (s.name, what))

    def loop(s):
        while not s.stop:
            c = None
            try:
                if s.active:
                    c = socket.socket(); c.settimeout(s.t6); c.connect(('127.0.0.1', s.port))
                else:
                    s.listener.settimeout(0.3)
                    try: c, _ = s.listener.accept()
                    except socket.timeout: continue
                c.settimeout(None); c.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
                with s.lock: s.sock = c
                s.note('connected')
                if s.active:
                    s.sys += 1; s.lctl = (s.sys, now() + s.t6); s.raw(c, 0xFFFF, 0, 0, 1, s.sys, b'')
                s.read(c)
            except OSError as e:
                s.note('error %s' % (e,))
            finally:
                with s.lock: s.sock = None
                if s.selected.is_set() or c: s.note('disconnected')
                s.selected.clear(); s.comm.clear(); s.lctl = None
                try: c and c.close()
                except OSError: pass
                with s.lock:
                    for q in s.wait.values(): q.put(None)
                    s.wait.clear()
            t = now() + (s.t5 if s.active else 0)
            while now() < t and not s.stop: time.sleep(0.02)

    def cut(s, why='cut', rst=False):
        with s.lock: c = s.sock
        if c:
            s.note(why)
            try:
                if rst: c.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack('hh', 1, 0)); c.close()
                else: c.shutdown(socket.SHUT_RDWR)
            except OSError: pass

    def close(s):
        s.stop = True; s.cut('close')
        if s.listener: s.listener.close()
        s.primary.put(None)

    def exact(s, c, n):
        r = bytearray()
        while len(r) < n:
            d = c.recv(min(65536, n - len(r)))
            if not d: raise OSError('closed by peer')
            r += d
        return bytes(r)

    def read(s, c):
        while not s.stop:
            n = int.from_bytes(s.exact(c, 4), 'big'); f = s.exact(c, n); h, b = f[:10], f[10:]; typ = h[5]; sy = int.from_bytes(h[6:10], 'big'); ses = h[0] << 8 | h[1]
            if typ == 1: s.raw(c, ses, 0, 0, 2, sy, b''); s.sel()
            elif typ == 2:
                if s.lctl and s.lctl[0] == sy: s.lctl = None
                s.sel()
            elif typ == 5: s.raw(c, 0xFFFF, 0, 0, 6, sy, b''); s.note('linktest.req')
            elif typ == 6:
                if s.lctl and s.lctl[0] == sy: s.lctl = None
            elif typ == 9: s.note('separate'); return
            elif typ == 7: s.note('reject %d' % h[3])
            elif typ == 0:
                st, fn, w = h[2] & 0x7F, h[3], bool(h[2] & 0x80); m = (now(), st, fn, w, sy, b, c)
                if fn % 2 == 0:
                    with s.lock: q = s.wait.pop(sy, None)
                    if q: q.put((st, fn, b))
                    else: s.note('late S%dF%d' % (st, fn))
                else: s.primary.put(m)

    def sel(s):
        s.note('selected'); s.selected.set()
        if s.greet: threading.Thread(target=s.hello, daemon=True).start()

    def hello(s):
        for _ in range(20):
            if not s.selected.is_set(): return
            r = s.ask(1, 13, L(), 5)
            if r and r[1] == 14: s.note('communicating'); s.comm.set(); return

    def serve(s):
        while True:
            m = s.primary.get()
            if m is None: return
            t, st, fn, w, sy, b, c = m; k = (st, fn); v = body(b); s.got.append((t, st, fn, v))
            if st == 9: s.note('S9F%d' % fn)
            if k == (6, 11): s.events.append((t, v[1], v[2]))
            with s.cv: s.cv.notify_all()
            if not w or k in s.mute: continue
            r = s.on[k](v) if k in s.on else {(1, 1): L(), (1, 13): L(Bi(0), L()), (2, 17): A('2026122812000000')}.get(k, Bi(0))
            if r is None: continue
            if r == 'abort': fn = -1; r = b''
            try: s.raw(c, s.device, st, fn + 1, 0, sy, r)
            except OSError: pass

    def watch(s):
        last = now()
        while not s.stop:
            time.sleep(0.05); k = s.lctl
            if k and now() > k[1]: s.lctl = None; s.cut('T6 (host)')
            if s.lt and s.selected.is_set() and not s.lctl and now() - last > s.lt:
                last = now(); s.sys += 1; s.lctl = (s.sys, now() + s.t6)
                with s.lock: c = s.sock
                try: c and s.raw(c, 0xFFFF, 0, 0, 5, s.sys, b'')
                except OSError: pass

    def raw(s, c, session, st, fn, typ, sy, b, w=False):
        d = struct.pack('>IHBBBBI', 10 + len(b), session, st | (0x80 if w else 0), fn, 0, typ, sy & 0xFFFFFFFF) + b
        with s.lock: c.sendall(d)

    def ask(s, st, fn, b=b'', timeout=10):
        with s.lock:
            c = s.sock
            if not c: return None
            s.sys += 1; sy = s.sys; q = queue.Queue(); s.wait[sy] = q
        try: s.raw(c, s.device, st, fn, 0, sy, b, True)
        except OSError: return None
        try: r = q.get(timeout=timeout)
        except queue.Empty:
            s.wait.pop(sy, None); return None
        return r and (r[0], r[1], body(r[2]))

    def until(s, f, t):
        e = now() + t
        with s.cv:
            while not f():
                if now() > e: return False
                s.cv.wait(0.02)
        return True

    def setup(s, ce=1000, vids=(1001,)):
        a = s.ask(2, 33, L(U4(0), L())); b = s.ask(2, 33, L(U4(0), L(L(U4(10), Ls([U4(x) for x in vids]))))); d = s.ask(2, 35, L(U4(0), L(L(U4(ce), L(U4(10)))))); e = s.ask(2, 37, L(BL(1), L(U4(ce))))
        return [x and x[2] for x in (a, b, d, e)]

    def values(s): return [e[2][0][1][0] for e in s.events if e[1] == 1000 and e[2]]


# ---------------------------------------------------------------- 중간 프록시
class Proxy:
    """client 쪽(host 또는 equipment)이 접속해 오면 target 포트로 이어 준다. 방향은 'h2e'(서버→장비)와 'e2h'(장비→서버)."""
    def __init__(s, target, client='host', port=0, buf=None):
        s.target, s.client, s.buf = target, client, buf; s.delay = 0.0; s.chunk = None; s.gap = 0.0; s.rate = None; s.frozen = {'h2e': False, 'e2h': False}; s.refuse = False; s.pairs = []; s.stop = False; s.bytes = {'h2e': 0, 'e2h': 0}; s.lock = threading.Lock(); s.port = port; s.cutat = None
        s.open()

    def open(s):
        l = socket.socket(); s.buf and l.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, s.buf); l.bind(('127.0.0.1', s.port)); l.listen(16); s.port = l.getsockname()[1]; s.l = l; threading.Thread(target=s.accept, args=(l,), daemon=True).start()

    def accept(s, l):
        while True:
            try: c, _ = l.accept()
            except OSError: return
            threading.Thread(target=s.link, args=(c,), daemon=True).start()

    def link(s, c):
        c.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        while s.silent() and not s.stop: # 끊긴 줄 위의 새 접속. 줄이 돌아오기 전에 포기했으면 상대는 모르는 일이다
            time.sleep(0.02); c.setblocking(False)
            try: gone = c.recv(1, socket.MSG_PEEK) == b''
            except BlockingIOError: gone = False
            except OSError: gone = True
            c.setblocking(True)
            if gone: c.close(); return
        d = socket.socket(); s.buf and d.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, s.buf)
        try: d.settimeout(3); d.connect(('127.0.0.1', s.target)); d.settimeout(None)
        except OSError:
            c.close(); return
        d.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1); p = [c, d]
        with s.lock: s.pairs.append(p)
        a, b = ('h2e', 'e2h') if s.client == 'host' else ('e2h', 'h2e'); t = [threading.Thread(target=s.pump, args=(c, d, a, p), daemon=True), threading.Thread(target=s.pump, args=(d, c, b, p), daemon=True)]
        for x in t: x.start()
        for x in t: x.join()
        for x in p:
            try: x.close()
            except OSError: pass
        with s.lock: p in s.pairs and s.pairs.remove(p)

    def silent(s): return s.frozen['h2e'] and s.frozen['e2h']

    def pump(s, a, b, way, p):
        q = queue.Queue(); size = [0]
        def writer():
            sent = 0; start = now()
            while True:
                due, d = q.get()
                while now() < due: time.sleep(min(0.05, max(0.0005, due - now())))
                while s.frozen[way] and not s.stop: time.sleep(0.01)
                try:
                    if d == b'': b.shutdown(socket.SHUT_WR); return
                    if d is None:
                        b.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack('hh', 1, 0)); b.close(); return
                    i = 0
                    while i < len(d):
                        while s.frozen[way] and not s.stop: time.sleep(0.01)
                        n = s.chunk() if callable(s.chunk) else s.chunk or len(d) - i
                        if s.rate: n = max(1, min(n, int(s.rate * 0.05)))
                        x = d[i:i + n]; b.sendall(x); i += len(x); size[0] -= len(x); s.bytes[way] += len(x)
                        if s.cutat and s.cutat[0] == way and s.bytes[way] >= s.cutat[1]: s.cutat = None; s.reset()
                        if s.rate: time.sleep(len(x) / s.rate)
                        elif s.gap: time.sleep(s.gap)
                except OSError: # 받는 쪽이 없어졌다: 보내는 쪽에도 알린다
                    try: a.shutdown(socket.SHUT_RDWR)
                    except OSError: pass
                    return
        w = threading.Thread(target=writer, daemon=True); w.start()
        while True:
            while (s.frozen[way] or size[0] > (4096 if s.rate else 1 << 20)) and not s.stop: time.sleep(0.005)
            try: d = a.recv(2048 if s.rate else 65536)
            except OSError: d = None
            if d: size[0] += len(d)
            q.put((now() + s.delay, d))
            if not d: break
        w.join()

    def freeze(s, on=True, *ways):
        for k in ways or ('h2e', 'e2h'): s.frozen[k] = on

    def reset(s, rst=True):
        with s.lock: v = list(s.pairs)
        for p in v:
            for x in p:
                try:
                    if rst: x.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack('hh', 1, 0))
                    else: x.shutdown(socket.SHUT_RDWR)
                    x.close()
                except OSError: pass

    def down(s): s.l.close(); s.reset()
    def up(s): s.open()
    def close(s): s.stop = True; s.l.close(); s.reset()


# ---------------------------------------------------------------- 드라이버
class Counters(C.Structure): _fields_ = [('cb', W.DWORD), ('PageFaultCount', W.DWORD)] + [(n, C.c_size_t) for n in ('PeakWorkingSetSize', 'WorkingSetSize', 'QuotaPeakPagedPoolUsage', 'QuotaPagedPoolUsage', 'QuotaPeakNonPagedPoolUsage', 'QuotaNonPagedPoolUsage', 'PagefileUsage', 'PeakPagefileUsage', 'PrivateUsage')]
class Thr(C.Structure): _fields_ = [(n, W.DWORD) for n in ('dwSize', 'cntUsage', 'th32ThreadID', 'th32OwnerProcessID')] + [('a', W.LONG), ('b', W.LONG), ('c', W.DWORD)]
k32 = C.WinDLL('kernel32', use_last_error=True); psapi = C.WinDLL('psapi')
k32.CreateToolhelp32Snapshot.restype = W.HANDLE; k32.GetCurrentProcess.restype = W.HANDLE; k32.OpenProcess.restype = W.HANDLE
psapi.GetProcessMemoryInfo.argtypes = [W.HANDLE, C.POINTER(Counters), W.DWORD]; k32.GetProcessHandleCount.argtypes = [W.HANDLE, C.POINTER(W.DWORD)]
for f in ('Thread32First', 'Thread32Next'): getattr(k32, f).argtypes = [W.HANDLE, C.POINTER(Thr)]
k32.CloseHandle.argtypes = [W.HANDLE]


def usage(pid=None):
    """(전용 메모리 KB, 핸들 수, 스레드 수)"""
    pid = pid or os.getpid(); h = k32.OpenProcess(0x0400 | 0x0010, False, pid); c = Counters(); c.cb = C.sizeof(c); psapi.GetProcessMemoryInfo(h, C.byref(c), c.cb); n = W.DWORD(); k32.GetProcessHandleCount(h, C.byref(n)); k32.CloseHandle(h)
    s = k32.CreateToolhelp32Snapshot(4, 0); t = Thr(); t.dwSize = C.sizeof(t); r = 0; ok = k32.Thread32First(s, C.byref(t))
    while ok:
        r += t.th32OwnerProcessID == pid; ok = k32.Thread32Next(s, C.byref(t))
    k32.CloseHandle(s); return c.PrivateUsage // 1024, n.value, r


def free():
    s = socket.socket(); s.bind(('127.0.0.1', 0)); p = s.getsockname()[1]; s.close(); return p


SHORT = dict(linktest=3, t6=2, t5=1, t3=5, t7=5, t8=3, commDelay=2)


def config(folder, **kw):
    c = json.load(open(ROOT + '/config/gem_config.json', encoding='utf-8-sig')); c.update(ip='127.0.0.1', port=free(), apiPort=free()); c.update(SHORT); c.update(kw); os.makedirs(folder, exist_ok=True); p = os.path.join(folder, 'gem_config.json'); json.dump(c, open(p, 'w', encoding='utf-8')); return c, p


class Exe:
    """GemDriver.exe(또는 GemDllHost.exe)를 켜고 장비 프로그램용 포트로 말한다."""
    def __init__(s, folder, exe=None, **kw):
        s.cfg, s.path = config(folder, **kw); s.dir = folder; s.out = open(os.path.join(folder, 'out.txt'), 'wb'); s.p = subprocess.Popen([exe or BIN + '/GemDriver.exe', s.path], stdout=s.out, stderr=subprocess.STDOUT, creationflags=0x08000000); s.id = 0; s.wait = {}; s.notes = []; s.cv = threading.Condition(); s.verbose = False; e = now() + 8
        while True:
            try: s.s = socket.create_connection(('127.0.0.1', s.cfg['apiPort']), 1); break
            except OSError:
                if now() > e or s.p.poll() is not None: raise RuntimeError('driver not started: ' + open(os.path.join(folder, 'out.txt'), encoding='utf-8', errors='replace').read())
                time.sleep(0.05)
        s.s.settimeout(None); s.s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1); s.f = s.s.makefile('rb'); threading.Thread(target=s.read, daemon=True).start()

    def read(s):
        try:
            for l in s.f:
                d = json.loads(l)
                with s.cv:
                    if 'evt' in d:
                        s.notes.append((now(), d['evt'], d))
                        if s.verbose: log('   {drv} ' + json.dumps({k: v for k, v in d.items() if k not in ('eventsEnabled',)}, ensure_ascii=False)[:300])
                    else: s.wait[d['id']] = d
                    s.cv.notify_all()
        except (OSError, ValueError): pass

    def post(s, cmd, **kw):
        with s.cv: s.id += 1; i = s.id
        kw.update(id=i, cmd=cmd); s.s.sendall(json.dumps(kw).encode() + b'\n'); return i

    def answer(s, i, t=60):
        e = now() + t
        with s.cv:
            while i not in s.wait:
                if now() > e: return None
                s.cv.wait(0.5)
            return s.wait.pop(i)

    def call(s, cmd, t=60, **kw): return s.answer(s.post(cmd, **kw), t)
    def status(s): return s.call('status')['result']

    def until(s, f, t):
        e = now() + t
        while not f():
            if now() > e: return False
            time.sleep(0.01)
        return True

    def ready(s, t=10): return s.until(lambda: (lambda x: x['communicating'] and x['control'].startswith('Online'))(s.status()), t)
    def seen(s, what, since=0, **kw): return [(t, d) for t, e, d in s.notes if e == what and t >= since and all(d.get(k) == v for k, v in kw.items())]
    def usage(s): return usage(s.p.pid)
    def log(s):
        d = s.cfg.get('logDir') or os.path.join(s.dir, 'log'); r = ''
        for f in sorted(os.listdir(d)): r += open(os.path.join(d, f), encoding='utf-8', errors='replace').read()
        return r

    def close(s):
        try: s.s.close()
        except OSError: pass
        if s.p.poll() is None: s.p.kill(); s.p.wait()
        s.out.close()


class Dll(Exe):
    """같은 드라이버를 GemDriver.dll 로 이 프로세스 안에서 켠다. 여러 개를 동시에 켤 수 있어 시험을 나란히 돌린다."""
    CB = C.CFUNCTYPE(None, C.c_void_p, C.c_char_p, C.c_char_p, C.c_void_p); dll = None
    def __init__(s, folder, **kw):
        s.cfg, s.path = config(folder, **kw); s.dir = folder; s.notes = []; s.verbose = False
        if not Dll.dll:
            d = Dll.dll = C.CDLL(BIN + '/x64/GemDriver.dll'); d.gem_start.restype = d.gem_json_call.restype = C.c_void_p; d.gem_start.argtypes = [C.c_char_p, Dll.CB, C.c_void_p]; d.gem_json_call.argtypes = [C.c_void_p, C.c_char_p, C.c_int]; d.gem_free.argtypes = d.gem_close.argtypes = [C.c_void_p]; d.gem_last_error.argtypes = [C.c_void_p, C.c_char_p, C.c_int]
        s.cb = Dll.CB(s.told); s.g = Dll.dll.gem_start(s.path.encode(), s.cb, None)
        if not s.g: b = C.create_string_buffer(2000); Dll.dll.gem_last_error(None, b, 2000); raise RuntimeError(b.value.decode())

    def told(s, g, kind, text, user):
        if kind != b'connected': d = json.loads(text); s.notes.append((now(), d['evt'], d))

    def call(s, cmd, t=60, **kw): kw['cmd'] = cmd; p = Dll.dll.gem_json_call(s.g, json.dumps(kw).encode(), int(t * 1000)); r = json.loads(C.string_at(p).decode()); Dll.dll.gem_free(p); return r
    def close(s): Dll.dll.gem_close(s.g)


# XGEM 이름의 함수(DLL)를 파이썬에서 바로 부른다. 부르는 데 걸린 시간을 잰다
class XGem:
    CB = C.CFUNCTYPE(None, C.c_void_p, C.c_char_p, C.c_char_p, C.c_void_p); dll = None
    def __init__(s, folder, dll=None, **kw):
        s.cfg, s.path = config(folder, **kw); s.dir = folder; s.events = []; s.cost = {}; s.on = {}; s.verbose = False
        if not XGem.dll:
            d = XGem.dll = C.CDLL(dll or BIN + '/x64/GemDriver.dll'); d.xgem_create.restype = C.c_void_p; d.xgem_create.argtypes = [XGem.CB, C.c_void_p]; d.xgem_call.restype = C.c_void_p; d.xgem_call.argtypes = [C.c_void_p, C.c_char_p, C.c_char_p]; d.gem_free.argtypes = [C.c_void_p]; d.xgem_destroy.argtypes = [C.c_void_p]
        s.cb = XGem.CB(s.told); s.x = XGem.dll.xgem_create(s.cb, None)

    def told(s, x, name, args, user):
        n = name.decode(); a = json.loads(args); s.events.append((now(), n, a))
        if s.verbose: log('   <%s %s>' % (n, str(a)[:200]))
        if n == 'OnXGemStateEvent' and a[0] == 4: s.call('GEMSetEstablish', 1)
        if n in s.on: s.on[n](a)

    def call(s, name, *a):
        t = now(); p = XGem.dll.xgem_call(s.x, name.encode(), json.dumps(list(a)).encode()); r = json.loads(C.string_at(p).decode()); XGem.dll.gem_free(p); dt = now() - t
        s.cost.setdefault(name, []).append((t, dt)); s.last = r; return r['ret']

    def start(s): return s.call('Initialize', s.path), s.call('Start')
    def worst(s, since=0): return {k: round(max([d for t, d in v if t >= since] or [0]) * 1000, 1) for k, v in s.cost.items()}
    def close(s): s.call('Stop'); s.call('Close'); XGem.dll.xgem_destroy(s.x)
    def state(s, name): r = [a[0] for t, n, a in s.events if n == name]; return r[-1] if r else None


def work(name):
    return tempfile.mkdtemp(prefix=name + '_', dir=WORK)


passed = failed = 0


gate = threading.Lock()


def check(name, ok, detail=''):
    global passed, failed
    with gate:
        if ok: passed += 1
        else: failed += 1
    print(('PASS ' if ok else 'FAIL ') + name + ('  (' + str(detail) + ')' if detail != '' else ''), flush=True); return ok


def finish(title):
    print('== %s: %d 통과, %d 실패 (%.0f초)' % (title, passed, failed, now() - T0), flush=True); shutil.rmtree(WORK, ignore_errors=True); sys.stdout.flush(); os._exit(1 if failed else 0) # 남은 스레드를 기다리지 않는다
