# api.txt로 XGemNet.cs, XGem.h, 사용설명서의 '만들어진 부분'과 test\xgem_every.hpp를 다시 쓴다. api.txt를 고친 뒤에 python xgem\generate.py
import io, os, re

here = os.path.dirname(os.path.abspath(__file__))
class Arg: pass
class Call: pass

def read():
    calls = []; title = ''
    for line in io.open(os.path.join(here, 'api.txt'), encoding='utf-8'):
        line = line.rstrip()
        if line.startswith('## '): title = line[3:]
        m = re.match(r'(!?)(\w+)\((.*?)\) -- (.*)$', line)
        if not m: continue
        c = Call(); c.title = title; c.off = m[1] == '!'; c.name = m[2]; c.about = m[4]; c.args = []; c.event = c.name.startswith('On')
        for a in m[3].split(', ') if m[3] else []:
            name, t = a.split(':'); x = Arg(); x.out = t[0] == '&'; t = t.lstrip('&'); x.kind = t[0]; n = re.match(r'\w\[(\+?)(\w+)\]$', t); x.many = n is not None; x.total = bool(n and n[1]); x.size = n[2] if n else ''
            x.name = rename(name, x.many); x.size = rename(x.size, x.total) if x.size else ''; c.args.append(x)
        calls.append(c)
    return calls

def rename(n, many): return {'auto': 'autoStart', 'params': 'parameters' if many else 'paramCount'}.get(n, n)      # 다른 뜻으로 쓰이는 말은 피한다

def put(path, parts, comment):
    text = io.open(path, encoding='utf-8-sig', newline='').read(); nl = '\r\n' if '\r\n' in text else '\n'
    for key, lines in parts.items():
        a, b = comment % ('<만들어진 부분: %s>' % key), comment % ('</만들어진 부분: %s>' % key); i, j = text.index(a) + len(a), text.index(b); tail = re.search(r'[ \t]*$', text[:j])[0]
        text = text[:i] + nl + nl.join(lines) + nl + tail + text[j:]
    raw = io.open(path, 'rb').read(3) == b'\xef\xbb\xbf'; io.open(path, 'w', encoding='utf-8-sig' if raw else 'utf-8', newline='').write(text)

ITEMS = [('Binary', 'B', 1, 'byte', 'BYTE'), ('Bool', 'BL', 1, 'bool', 'BYTE'), ('Uint1', 'U1', 1, 'byte', 'BYTE'), ('Uint2', 'U2', 2, 'ushort', 'USHORT'), ('Uint4', 'U4', 4, 'uint', 'ULONG'), ('Uint8', 'U8', 8, 'ulong', 'ULONGLONG'),
         ('Int1', 'I1', 1, 'sbyte', 'char'), ('Int2', 'I2', 2, 'short', 'short'), ('Int4', 'I4', 4, 'int', 'long'), ('Int8', 'I8', 8, 'long', 'LONGLONG'), ('Float4', 'F4', 4, 'float', 'float'), ('Float8', 'F8', 8, 'double', 'double')]

# ---------------- C# ----------------
def xml(s): return s.replace('&', '&amp;').replace('<', '&lt;')
def cs(calls):
    kind = {'i': 'long', 's': 'string', 'b': 'byte'}; read = {('i', 0): 'I', ('s', 0): 'S', ('i', 1): 'Is', ('s', 1): 'Ss', ('b', 1): 'B'}; types = []; events = []; fire = []; funcs = []; title = ''
    def declare(c, one=False):
        r = []
        for x in c.args:
            t = kind[x.kind] + ('[]' if x.many or (one and x.out) else ''); ref = x.out and c.name != 'GEMGetVarName' or (c.name == 'GEMGetVariable' and x.name == 'ids'); r.append(('ref ' if ref else '') + t + ' ' + x.name)
        return ', '.join(r)
    for c in calls:
        if c.event:
            types.append('    /// <summary>%s</summary>' % xml(c.about)); types.append('    public delegate void %s(%s);' % (c.name, declare(c))); events.append('        /// <summary>%s</summary>' % xml(c.about)); events.append('        public event %s %s;' % (c.name, c.name))
            fire.append('                case "%s": { %s h = this.%s; if (h != null) h(%s); return; }' % (c.name, c.name, c.name, ', '.join('%s(a, %d)' % (read[x.kind, int(x.many)], i) for i, x in enumerate(c.args)))); continue
        if c.title != title: title = c.title; funcs.append('        // ---- %s ----' % title)
        for one in ([False, True] if c.name in ('GetCarrierID', 'GetCarrierIDStatus') else [False]): # XGEM 설명서에는 배열로 되어 있어 둘 다 받는다
            give = []; gets = []; k = 0
            for x in c.args:
                if x.out:
                    f = read[x.kind, int(x.many)]; gets.append('Fill(r, %d, %s)' % (k, x.name) if c.name == 'GEMGetVarName' else '%s = %s' % (x.name, 'new %s[] { %s(r, %d) }' % (kind[x.kind], f, k) if one else '%s(r, %d)' % (f, k))); k += 1
                elif x.many: give.append('.%s(%s, %s)' % (read[x.kind, 1], x.name, 'Total(%s)' % x.size if x.total else x.size))
                else: give.append('.%s(%s)' % (read[x.kind, 0], x.name))
            funcs.append('        /// <summary>%s</summary>' % xml(c.about)); head = '        public long %s(%s) { ' % (c.name, declare(c, one)); call = 'new Args()%s' % ''.join(give)
            funcs.append(head + ('return Run("%s", %s); }' % (c.name, call) if not gets else 'List<object> r; long code = Run("%s", %s, out r); if (code == 0) { %s; } return code; }' % (c.name, call, '; '.join(gets))))
    funcs.append('        // ---- 메시지의 항목 하나하나 ----')
    for n, t, w, c, _ in ITEMS:
        funcs.append('        public long Set%sItem(long obj, %s value) { return SetItem("%s", %d, obj, new %s[] { value }); }' % (n, c, t, w, c)); funcs.append('        public long Set%sItem(long obj, %s[] values) { return SetItem("%s", %d, obj, values); }' % (n, c, t, w)); funcs.append('        public long Get%sItem(long obj, ref %s[] values) { return GetItem("%s", %d, obj, ref values); }' % (n, c, t, w))
    return {'이벤트 형식': types, '이벤트': events, '이벤트 부르기': fire, '함수': funcs}

# ---------------- C++ ----------------
def cpp(calls):
    funcs = []; events = []; title = ''; get = {('i', 0): 'i', ('s', 0): 's', ('i', 1): 'is', ('s', 1): 'ss', ('b', 1): 'b'}
    for c in calls:
        if c.event:
            args = ', '.join('a.%s(%d)' % (get[x.kind, int(x.many)], i) for i, x in enumerate(c.args)); n = len(c.args); names = ', '.join('A%d' % i for i in range(n)); types = ''.join(', class A%d' % i for i in range(n)); shown = ', '.join({('i', 0): 'long', ('s', 0): 'LPCTSTR', ('i', 1): 'long*', ('s', 1): 'BSTR*', ('b', 1): 'BYTE*'}[x.kind, int(x.many)] + ' ' + x.name for x in c.args)
            events.append('    // (%s) %s' % (shown, c.about)); events.append('    template<class O, class T%s> void %s(O* o, void (T::*f)(%s)) { struct H : xgem::Handler { O* o; void (T::*f)(%s); void run(xgem::Args& a) { (void)a; (o->*f)(%s); } }; H* h = new H; h->o = o; h->f = f; listen("%s", h); }' % (types, c.name, names, names, args, c.name))
            events.append('    template<class F> void %s(F f) { struct H : xgem::Handler { F f; H(const F& g) : f(g) {} void run(xgem::Args& a) { (void)a; f(%s); } }; listen("%s", new H(f)); }' % (c.name, args, c.name)); continue
        if c.title != title: title = c.title; funcs.append('    // ---- %s ----' % title)
        sig = []; give = []; gets = []; k = 0
        for x in c.args:
            if x.out: sig.append(('long* ' if x.kind == 'i' else 'const xgem::Out& ') + x.name); gets.append('c.give(%d, %s%s);' % (k, x.name, ', ' + x.size if x.many else '')); k += 1
            elif x.many: sig.append({'i': 'const long* ', 's': 'const xgem::Texts& ', 'b': 'const BYTE* '}[x.kind] + x.name); give.append('.%s(%s, %s)' % (get[x.kind, 1], x.name, 'xgem::total(%s, %s)' % (x.size, next(y.size for y in c.args if y.name == x.size)) if x.total else x.size))
            else: sig.append(('long ' if x.kind == 'i' else 'const xgem::Text& ') + x.name); give.append('.%s(%s)' % (get[x.kind, 0], x.name))
        body = 'xgem::Call c; %sreturn run("%s", c); ' % ('c%s; ' % ''.join(give) if give else '', c.name) if not gets else 'xgem::Call c; %sconst long r = run("%s", c); if (r == 0) { %s } return r; ' % ('c%s; ' % ''.join(give) if give else '', c.name, ' '.join(gets))
        funcs.append('    long %s(%s) { %s} // %s' % (c.name, ', '.join(sig), body, c.about))
    funcs.append('    // ---- 메시지의 항목 하나하나 ----')
    for n, t, w, _, c in ITEMS: funcs.append('    long Set%sItem(long obj, const %s* values, long count) { return setItem(obj, "%s", values, count, %d); }' % (n, c, t, w)); funcs.append('    long Get%sItem(long obj, %s* values, long* count, long size) { return getItem(obj, "%s", values, count, size, %d); }' % (n, c, t, w))
    return {'함수': funcs, '이벤트': events}

# ---------------- 시험용 ----------------
def every(calls): # XGem.h의 이벤트를 XGEM 모양의 멤버 함수와 람다 두 가지로 모두 받아 보고, 함수를 모두 한 번씩 불러 보는 코드
    a = {('i', 0): 'long ', ('s', 0): 'LPCTSTR ', ('i', 1): 'long FAR* ', ('s', 1): 'BSTR FAR* ', ('b', 1): 'BYTE FAR* '}; b = {('i', 0): 'long ', ('s', 0): 'const std::string& ', ('i', 1): 'const long* ', ('s', 1): 'std::wstring* ', ('b', 1): 'const BYTE* '}; one = []; two = []; three = []; four = []
    for c in calls:
        if not c.event: four.append('        run("%s", g.%s(%s));' % (c.name, c.name, ', '.join('0' if x.many or x.out or x.kind == 'i' else '""' for x in c.args))); continue
        size = lambda x: 'xgem::total(%s, %s)' % (x.size, next(y.size for y in c.args if y.name == x.size)) if x.total else x.size; row = 'Row(*this, "%s")%s;' % (c.name, ''.join('.%s(%s%s)' % ({'i': 'i', 's': 's', 'b': 'b'}[x.kind] + ('s' if x.many and x.kind != 'b' else ''), x.name, ', ' + size(x) if x.many else '') for x in c.args))
        sig = lambda t: ', '.join(t[x.kind, int(x.many)] + x.name for x in c.args); one.append('    void %s(%s) { %s }' % (c.name, sig(a), row)); two.append('        g.%s(this, &Every::%s);' % (c.name, c.name)); three.append('        g.%s([this](%s) { %s });' % (c.name, sig(b), row))
    for n, *_ in ITEMS: four.append('        run("Set%sItem", g.Set%sItem(0, 0, 0)); run("Get%sItem", g.Get%sItem(0, 0, 0, 0));' % (n, n, n, n))
    return ['// generate.py가 만든다. 직접 고치지 않는다', 'struct Every : Rows', '{'] + one + ['    void members(CXGem& g)', '    {'] + two + ['    }', '    void lambdas(CXGem& g)', '    {'] + three + ['    }', '    void functions(CXGem& g)', '    {'] + four + ['    }', '};']

# ---------------- 사용설명서 ----------------
def table(calls):
    def esc(s): return s.replace('&', '&amp;').replace('<', '&lt;')
    rows = []; title = ''
    for c in calls:
        if c.title != title:
            if title: rows.append('</tbody></table></details>')
            title = c.title; same = [x for x in calls if x.title == title]; rows.append('<details><summary>%s <span class="n">함수 %d · 이벤트 %d</span></summary><table class="api"><tbody>' % (esc(title), sum(not x.event for x in same), sum(x.event for x in same)))
        rows.append('<tr%s><td><code>%s</code></td><td>%s</td></tr>' % (' class="off"' if c.off else ' class="ev"' if c.event else '', c.name, esc(c.about) + (' <b>지원 안 함</b>' if c.off else '')))
    rows.append('</tbody></table></details>'); return {'함수 목록': rows}

if __name__ == '__main__':
    calls = read(); put(os.path.join(here, 'XGemNet.cs'), cs(calls), '// %s'); put(os.path.join(here, 'XGem.h'), cpp(calls), '// %s'); manual = os.path.join(here, '사용설명서.html')
    if os.path.exists(manual): put(manual, table(calls), '<!-- %s -->')
    io.open(os.path.join(here, '..', 'test', 'xgem_every.hpp'), 'w', encoding='utf-8', newline='\n').write('\n'.join(every(calls)) + '\n')
    print('함수 %d개, 이벤트 %d개' % (sum(not c.event for c in calls), sum(c.event for c in calls)))
