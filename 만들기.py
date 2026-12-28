# 문서를 고친 뒤에 python 만들기.py. 코드 브랜치(main)의 xgem/api.txt와 API설명.txt로 API문서.md의 함수 목록과 API 폴더를 만들고, .md 파일마다 html 폴더에 같은 내용의 HTML을 만든다.
# html\API문서.html에는 API 폴더의 내용까지 모두 들어간다
import base64, html, io, os, re, subprocess

here = os.path.dirname(os.path.abspath(__file__)); DOCS = ['개요', '사용설명서', 'API문서', '시험결과']

# ---------------- 함수와 이벤트 ----------------
# 이름과 인자는 코드 브랜치의 xgem/api.txt에서, 뜻과 예시는 API설명.txt에서 가져와 API 폴더에 묶음마다 .md 하나를 만든다
def api():
    for ref in ('origin/main', 'main'):
        r = subprocess.run(['git', '-C', here, 'show', ref + ':xgem/api.txt'], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        if r.returncode == 0: return r.stdout.decode('utf-8')
    raise SystemExit('코드 브랜치를 찾지 못했습니다. 먼저 git fetch origin main')

class Arg: # 인자 하나. key는 api.txt의 이름, name은 C#의 이름
    def __init__(s, owner, text):
        s.key, t = text.split(':'); s.out = t[0] == '&'; t = t.lstrip('&'); s.array = '[' in t; m = re.search(r'\[(\w+)\]', t); s.count = m[1] if m else ''
        s.name = {'auto': 'autoStart', 'params': 'parameters' if s.array else 'paramCount'}.get(s.key, s.key); s.type = {'i': 'long', 's': 'string', 'b': 'byte'}[t[0]] + ('[]' if s.array else '')
        s.ref = s.out and owner != 'GEMGetVarName' or (owner == 'GEMGetVariable' and s.key == 'ids')
class Api:
    def __init__(s, group, m): s.group, s.off, s.name, s.text = group, bool(m[1]), m[2], m[4]; s.args = [Arg(m[2], x) for x in m[3].split(', ')] if m[3] else []; s.event = s.name.startswith('On')
    def form(s): return '%s %s(%s)' % ('void' if s.event else 'long', s.name, ', '.join(('ref ' if a.ref else '') + a.type + ' ' + a.name for a in s.args))
    def has(s, key): return any(a.key == key for a in s.args)

groups = []; every = {}
def load():
    for line in api().splitlines():
        if line.startswith('## '): groups.append((line[3:], []))
        m = re.match(r'(!?)(\w+)\((.*?)\) -- (.*)$', line)
        if m: x = Api(len(groups) - 1, m); groups[-1][1].append(x); every[x.name] = x
notes = {}
def loadNotes():
    now = None
    for n, line in enumerate(io.open(os.path.join(here, 'API설명.txt'), encoding='utf-8').read().split('\n'), 1):
        if not line.strip() or line[0] == '#': continue
        m = re.match(r'\[(.+)\]$', line)
        if m: now = notes.setdefault(m[1], {'args': {}, 'more': [], 'codes': [], 'next': [], 'code': [], 'reply': []}); continue
        if line[:2] == '> ' or line == '>': now['code'].append(line[2:]); continue
        k, _, v = line.partition(': ')
        if k == '설명': now['text'] = v
        elif k == '더': now['more'].append(v)
        elif k == '이어서': now['next'] = v.split(', ')
        elif re.match(r'-\d+$', k): now['codes'].append((k, v))
        elif re.match(r'[?-]?\w+$', k) and ' | ' in v: text, _, sample = v.rpartition(' | '); now['args'][k.lstrip('?-')] = (k[0] if k[0] in '?-' else '', text, sample)
        else: raise SystemExit('API설명.txt %d번째 줄을 알 수 없음: %s' % (n, line))
    known = {'공통'} | {g for g, _ in groups} | set(every); wrong = [k for k in notes if k not in known] + ['%s의 %s' % (k, a) for k in notes if k in every for a in notes[k]['args'] if not every[k].has(a)] + ['%s 뒤의 %s' % (k, e) for k in notes for e in notes[k]['next'] if e not in every]
    if wrong: raise SystemExit('API설명.txt에 api.txt와 다른 이름이 있음: ' + ', '.join(wrong))

def size(sample): m = re.search(r'\{(.*)\}', sample); return len(re.findall(r'"(?:[^"\\]|\\.)*"|[^,\s]+', m[1])) if m else 0
def about(x, a): # 인자의 (비워도 되는지, 뜻, 예). 함수, 묶음, 공통 순으로 찾고, 개수를 담은 인자는 배열에서 만든다
    if a.key == 'obj' and x.has('index'): return '', '`%s`로 받은 번호' % opener(x), 'obj'
    for k in (x.name, groups[x.group][0], '공통'):
        r = notes.get(k, {'args': {}})['args'].get(a.key)
        if r: break
    else:
        lists = [b for b in x.args if b.count == a.key]
        if not lists: raise SystemExit('API설명.txt에 설명이 없음: %s의 %s' % (x.name, a.key))
        flags = {about(x, b)[0] for b in lists}; r = (flags.pop() if len(flags) == 1 else '', '%s의 개수' % ', '.join('`%s`' % b.name for b in lists), str(size(about(x, lists[0])[2])))
    for b in x.args:
        if b.count == a.key and str(size(about(x, b)[2])) != r[2]: raise SystemExit('예의 개수가 맞지 않음: %s의 %s와 %s' % (x.name, a.key, b.key))
    return r
def opener(x): return {'GetCar': 'CMSGetAllCarrierInfo', 'GetPRJ': 'PJGetAllJobInfo', 'GetCtr': 'CJGetAllJobInfo', 'GetSub': 'STSGetAllSubstrateInfo'}[x.name[:6]]

ODD = {'OnPJReqSetRecipeVariable': 'PJRspSetRcpVariable', 'OnGEMReqPPFmtSend2': 'GEMRspPPFmtSend'}
def answerer(e): n = ODD.get(e.name) or e.name[2:].replace('Req', 'Rsp', 1); return every.get(n) if e.event and 'Req' in e.name else None  # 서버의 요청 → 답하는 함수
def asker(f): return [e for e in every.values() if e.event and answerer(e) is f] or ([every['OnGEMReqPPFmt']] if f.name == 'GEMRspPPFmt2' else []) # 답하는 함수 → 서버의 요청
def result(f): return every.get('On' + f.name.replace('Req', 'Rsp', 1)) if not f.event and 'Req' in f.name else None                               # 부른 함수 → 결과 이벤트
TOHOST = set('GEMSetTerminalMessage GEMReqGetDateTime GEMReqLoopback GEMReqPPLoadInquire GEMReqPPSend GEMReqPP GEMReqPPFmt GEMReqPPFmtSend GEMReqPPFmtSend2 GEMReqPPFmtVerification GEMReqPPSendEx GEMReqPPEx'.split())

def polite(s): # 넣는다 → 넣습니다, 켠다 → 켭니다. 이름씨꼴(바뀜)은 그대로 둔다
    def verb(m):
        if m[1] == '는': return '습니다'
        if m[1] in '않없있같': return m[1] + '습니다'
        c = ord(m[1]) - 0xAC00; return chr(0xAC00 + c - c % 28 + 17) + '니다' if 0 <= c < 11172 and c % 28 == 4 else m[0]
    return re.sub(r'([가-힣])다(?=[.\s]|$)', verb, s)
def summary(x): s = notes.get(x.name, {}).get('text') or polite(x.text); return ('지원하지 않습니다. ' + s if x.off else s)
def fileOf(g): return '%02d-%s.md' % (g + 1, anchor(re.sub(r'\(.*?\)', '', groups[g][0])))
def link(name, frm): x = every[name]; return '[`%s`](%s#%s)' % (name, '' if x.group == frm else fileOf(x.group), name.lower())
def linked(s, x): # 글 속의 함수 이름을 그 설명으로 잇는다
    s = re.sub(r'\]\(#(\w+)\)', lambda m: '](%s#%s)' % (next('' if y.group == x.group else fileOf(y.group) for y in every.values() if y.name.lower() == m[1]), m[1]), s).replace('](API문서.md', '](../API문서.md')
    return re.sub(r'(?<!\[)`(\w+)`(?!\])', lambda m: link(m[1], x.group) if m[1] in every and m[1] != x.name else m[0], s)
def show(sample): return re.sub(r'new \w+\[\] ', '', re.sub(r'new \w+\[0\]', '{ }', sample))

def call(f, inside=None): # 함수를 부르는 한 줄. inside: 이벤트를 받는 곳이면 그 이벤트
    return 'gem.%s(%s)' % (f.name, ', '.join(('ref ' if a.ref else '') + (a.name if a.out or a.ref or inside and any(b.name == a.name and b.type == a.type and a.key not in ('codes', 'texts') for b in inside.args) else about(f, a)[2]) for a in f.args))
def handler(e):
    if notes.get(e.name, {}).get('code'): return notes[e.name]['code']
    f = answerer(e); body = call(f, e) + ';' if f else 'Console.WriteLine(%s);' % ' + " " + '.join(['"%s"' % e.name] + ['string.Join(",", %s)' % a.name if a.array else a.name for a in e.args]); return ['gem.%s += (%s) =>' % (e.name, ', '.join(a.name for a in e.args)), '{', '    ' + body, '};']
def example(f):
    own = notes.get(f.name, {}).get('code')
    if own: return own
    ask = asker(f)
    if ask and 'Rsp' in f.name: e = ask[0]; return ['gem.%s += (%s) =>' % (e.name, ', '.join(a.name for a in e.args)), '{', '    ' + call(f, e) + ';', '};']
    empty = {'long': '0', 'string': '""', 'long[]': 'null', 'string[]': 'null', 'byte[]': 'null'}; r = ['// obj는 %s로 받은 번호' % opener(f)] if f.has('index') else []
    for a in f.args:
        if a.ref or a.out: r.append('%s %s = %s;' % (a.type, a.name, about(f, a)[2] if not a.out else 'new string[%s]' % about(f, f.args[0])[2] if not a.ref else empty[a.type]))
    return r + ['long ret = %s;' % call(f)]

def entry(x):
    n = notes.get(x.name, {'more': [], 'codes': [], 'next': []}); r = ['## ' + x.name, '', ('**지원하지 않습니다.** ' + polite(x.text) + ('.' if not x.text.endswith('.') else '') if x.off else ('**오는 때:** ' if x.event else '') + linked(summary(x), x)), '']; add = r.append
    if n['more']: r += ['- ' + linked(m, x) for m in n['more']] + ['']
    add('**%s 형식**' % ('이벤트' if x.event else '요청')); r += ['', '```csharp', x.form(), '```', '']
    if x.event:
        if x.args: r += ['**이벤트 파라미터**', '', '| 필드 | 타입 | 설명 | 예 |', '|---|---|---|---|'] + ['| `%s` | %s | %s | `%s` |' % (a.name, a.type, linked(about(x, a)[1], x), show(about(x, a)[2]) if about(x, a)[2] not in ('msg', 'sys') else '15') for a in x.args] + ['']
        else: r += ['파라미터가 없습니다.', '']
        if x.off: return r
        r += ['**받는 예시**', '', '```csharp'] + handler(x) + ['```', '']; f = answerer(x); back = [y.name for y in every.values() if not y.event and (result(y) is x or x.name in notes.get(y.name, {'next': []})['next'])]
        if f: names = [f.name] + (['GEMRspPPFmt2'] if f.name == 'GEMRspPPFmt' else []); r += ['**답하는 함수:** ' + ', '.join(link(y, x.group) for y in names) + '. 20초 안에 답하지 않으면 드라이버가 거절합니다.', '']
        elif back: r += ['**관련 함수:** ' + ', '.join(link(y, x.group) for y in back), '']
        return r
    ins = [a for a in x.args if not a.out]; outs = [a for a in x.args if a.out]; need = {'': '필수', '?': '선택', '-': '쓰지 않음'}
    if ins: r += ['**요청 파라미터**', '', '| 필드 | 타입 | 필수 여부 | 설명 |', '|---|---|---|---|'] + ['| `%s` | %s | %s | %s |' % (a.name, a.type, need[about(x, a)[0]], linked(about(x, a)[1], x)) for a in ins] + ['']
    else: r += ['요청 파라미터가 없습니다.', '']
    if not x.off: r += ['**요청 예시**', '', '```csharp'] + example(x) + ['```', '']
    if outs and not x.off: r += ['**응답 파라미터**', '', '| 필드 | 타입 | 설명 |', '|---|---|---|'] + ['| `%s` | %s | %s |' % (a.name, a.type, linked(about(x, a)[1], x)) for a in outs] + ['']
    codes = dict(n['codes']); end = result(x); far = x.name in TOHOST; told = end and end.has('result') and x.name[:3] != 'GEM'
    if far: codes.setdefault('-30010', '온라인이 아님')
    if asker(x) and 'Rsp' in x.name: codes.setdefault('-10018', '이미 답했거나 답할 시간(20초)이 지났음')
    if x.has('index'): codes.setdefault('-10007', '`index`가 범위를 벗어남'); codes.setdefault('-10018', '없는 `obj`이거나 이미 닫았음')
    r += ['**응답 상태 코드**', '', '| 코드 | 설명 |', '|---|---|']
    if x.off: return r + ['| `-10999` | 항상 이 값을 돌려줌 |', '']
    r += ['| `0` | %s |' % ('서버에 묻기 시작함. 서버가 답하지 않으면 %s가 옴' % link('OnGEMErrorEvent', x.group) if far else '함수를 처리함. 요청이 되었는지는 %s의 `result`로 확인' % link(end.name, x.group) if told else '성공')]
    r += ['| `%s` | %s |' % (k, linked(v, x)) for k, v in sorted(codes.items(), key=lambda c: -int(c[0]))] + ['| 그 밖의 음수 | [공통 오류 번호](../API문서.md#오류-번호) |', '']
    if outs: r += ['**응답 예시**', '', '```', 'ret = 0'] + ['%s = %s' % (a.name, show(about(x, a)[2])) for a in outs] + ['```', '']
    after = [e for e in n['next'] + ([end.name] if end else [])]; after = list(dict.fromkeys(after))
    if after: r += ['**이어서 오는 이벤트:** ' + ', '.join(link(e, x.group) for e in after), '']
    return r

HELPERS = """## 값 넣고 읽기

메시지에 값 하나를 넣거나 읽는 함수입니다. 넣는 함수와 읽는 함수가 형식마다 하나씩 있습니다.

| 형식 | 넣기 | 읽기 | C#의 타입 |
|---|---|---|---|
| A, 글자 | `SetStringItem(obj, value)` | `GetStringItem(obj, ref value)` | string |
| B | `SetBinaryItem(obj, value)` | `GetBinaryItem(obj, ref values)` | byte |
| BL | `SetBoolItem(obj, value)` | `GetBoolItem(obj, ref values)` | bool |
| U1 | `SetUint1Item(obj, value)` | `GetUint1Item(obj, ref values)` | byte |
| U2 | `SetUint2Item(obj, value)` | `GetUint2Item(obj, ref values)` | ushort |
| U4 | `SetUint4Item(obj, value)` | `GetUint4Item(obj, ref values)` | uint |
| U8 | `SetUint8Item(obj, value)` | `GetUint8Item(obj, ref values)` | ulong |
| I1 | `SetInt1Item(obj, value)` | `GetInt1Item(obj, ref values)` | sbyte |
| I2 | `SetInt2Item(obj, value)` | `GetInt2Item(obj, ref values)` | short |
| I4 | `SetInt4Item(obj, value)` | `GetInt4Item(obj, ref values)` | int |
| I8 | `SetInt8Item(obj, value)` | `GetInt8Item(obj, ref values)` | long |
| F4 | `SetFloat4Item(obj, value)` | `GetFloat4Item(obj, ref values)` | float |
| F8 | `SetFloat8Item(obj, value)` | `GetFloat8Item(obj, ref values)` | double |

- 넣을 때 값이 여러 개면 배열을 넘깁니다. 읽을 때는 글자를 빼고 모두 배열로 받습니다.
- 다 쓴 메시지는 `CloseObject(obj)`로 닫습니다. 보낸 메시지는 저절로 닫힙니다.

**요청 예시**

```csharp
long obj = 0;
gem.MakeObject(ref obj);
gem.SetListItem(obj, 2);                          // 2개짜리 목록
gem.SetStringItem(obj, "LOT-1");
gem.SetUint4Item(obj, new uint[] { 10, 20, 30 }); // 값이 여러 개

long count = 0;
string lot = "";
uint[] values = null;
gem.GetListItem(obj, ref count);                  // count = 2
gem.GetStringItem(obj, ref lot);                  // lot = "LOT-1"
gem.GetUint4Item(obj, ref values);                // values = { 10, 20, 30 }
gem.CloseObject(obj);
```

**응답 상태 코드**

| 코드 | 설명 |
|---|---|
| `0` | 성공 |
| `-10015` | 더 읽을 것이 없음 |
| `-10016` | 다음 항목의 형식이 다름 |
| `-10018` | 없는 `obj` |
| 그 밖의 음수 | [공통 오류 번호](../API문서.md#오류-번호) |
"""
def groupPage(g):
    title, items = groups[g]; on = title.endswith(')') and title[-5:-1].strip('(')[0] == 'E' and title[-2].isdigit(); r = ['# ' + title, '', '[API 문서](../API문서.md)의 한 묶음입니다. 공통으로 쓰는 말과 오류 번호는 거기에 있습니다.', '']
    if on: r += ['설정의 `gem300.enabled`를 켜야 쓸 수 있습니다. 켜지 않고 부르면 `-10999`를 돌려줍니다.', '']
    for word, yes in (('함수', False), ('이벤트', True)):
        v = [x for x in items if x.event == yes]
        if v: r += ['**%s:** ' % word + ' · '.join(link(x.name, g).replace('`', '') for x in v), '']
    if title.startswith('메시지'): r += [HELPERS]
    for x in items: r += entry(x)
    return '\n'.join(r).rstrip() + '\n'

def functions():
    out = []
    for g, (title, items) in enumerate(groups):
        out += ['### ' + title, '', '| 이름 | 하는 일 |', '|---|---|'] + ['| [`%s`](API/%s#%s) | %s |' % (x.name, fileOf(g), x.name.lower(), re.sub(r'\[([^\]]+)\]\([^)]+\)', r'\1', summary(x))) for x in items] + ([] if not title.startswith('메시지') else ['| [`SetStringItem` 등 26개](API/%s#값-넣고-읽기) | 메시지에 값 하나를 넣거나 읽습니다 |' % fileOf(g)]) + ['']
    events = sum(x.event for x in every.values()); return '함수 %d개, 이벤트 %d개입니다. 이름을 누르면 인자의 뜻, 예시, 오류 번호가 나옵니다.\n\n%s' % (len(every) - events, events, '\n'.join(out))

def fill():
    load(); loadNotes(); p = os.path.join(here, 'API문서.md'); t = io.open(p, encoding='utf-8').read(); a = re.search(r'<!-- 함수 목록:.*?-->\n', t).end(); b = t.index('<!-- 함수 목록 끝 -->'); t = t[:a] + '\n' + functions() + '\n' + t[b:] # 다 만든 뒤에 연다. 여는 순간 원래 내용이 지워진다
    pages = [groupPage(g) for g in range(len(groups))]; io.open(p, 'w', encoding='utf-8', newline='\n').write(t); os.makedirs(os.path.join(here, 'API'), exist_ok=True)
    for g, s in enumerate(pages): io.open(os.path.join(here, 'API', fileOf(g)), 'w', encoding='utf-8', newline='\n').write(s)

# ---------------- .md를 .html로. 이 문서들에 쓰는 문법만 안다 ----------------
def anchor(s): return re.sub(r'[^\w\- ]', '', re.sub(r'[`*]', '', s).strip().lower()).replace(' ', '-') # GitHub과 같은 규칙
def picture(path, alt): # 그림을 HTML 안에 넣는다. 파일 하나만 보내도 그림이 보인다
    f = os.path.join(here, path); src = 'data:image/png;base64,' + base64.b64encode(open(f, 'rb').read()).decode() if os.path.exists(f) else '../' + path; return '<img src="%s" alt="%s">' % (src, alt)

def inline(s):
    keep = []
    def hold(x): keep.append(x); return '\0%d\0' % (len(keep) - 1)
    s = re.sub(r'`([^`]+)`', lambda m: hold('<code>%s</code>' % html.escape(m[1], False)), s); s = html.escape(s, False).replace(r'\_', '_').replace(r'\*', '\1')
    s = re.sub(r'!\[([^\]]*)\]\(([^)]+)\)', lambda m: hold(picture(m[2], m[1])), s)
    s = re.sub(r'\[([^\]]+)\]\(([^)]+)\)', lambda m: '<a href="%s">%s</a>' % (m[2] if m[2].startswith('http') else re.sub(r'\.md(?=#|$)', '.html', m[2]), m[1]), s); s = re.sub(r'\*\*(.+?)\*\*', r'<b>\1</b>', s).replace('\1', '*')
    while '\0' in s: s = re.sub('\0(\\d+)\0', lambda m: keep[int(m[1])], s)
    return s
def cells(l): return [c.strip() for c in re.split(r'(?<!\\)\|', l.strip().strip('|'))]
def code(lang, lines):
    if lang != 'diff': return '<pre>%s</pre>' % html.escape('\n'.join(lines), False)
    return '<pre>%s</pre>' % '\n'.join(('<s>%s</s>' if l[:1] == '-' else '<ins>%s</ins>' if l[:1] == '+' else '%s') % html.escape(l[2:], False) for l in lines)
def table(rows):
    head, body = cells(rows[0]), [cells(r) for r in rows[2:]]; h = '<thead><tr>%s</tr></thead>' % ''.join('<th>%s</th>' % inline(c) for c in head); kind = {'이름': 'api', '필드': 'args', '코드': 'codes'}.get(head[0]) or ('nums' if head[0] == '번호' and len(head) > 2 else '')
    return '<div class="scroll"><table%s>%s<tbody>%s</tbody></table></div>' % (' class="%s"' % kind if kind else '', h, ''.join('<tr%s>%s</tr>' % (' class="ev"' if kind and '`On' in r[0] else '', ''.join('<td>%s</td>' % (inline(c) if kind == 'api' else re.sub(r'<code>([^<]{1,44})</code>', r'<code class="w">\1</code>', inline(c))) for c in r)) for r in body))
def blocks(lines):
    out = []; i = 0
    while i < len(lines):
        l = lines[i]
        if not l.strip() or l.startswith('<!--'): i += 1; continue
        m = re.match(r'(#+) (.*)', l)
        if m: out.append('<h%d id="%s">%s</h%d>' % (len(m[1]), anchor(m[2]), inline(m[2]), len(m[1]))); i += 1; continue
        if l.startswith('```'):
            j = i + 1
            while lines[j] != '```': j += 1
            out.append(code(l[3:].strip(), lines[i + 1:j])); i = j + 1; continue
        if l.startswith('|'):
            j = i
            while j < len(lines) and lines[j].startswith('|'): j += 1
            out.append(table(lines[i:j])); i = j; continue
        if l.startswith('> '):
            j = i
            while j < len(lines) and lines[j].startswith('>'): j += 1
            out.append('<blockquote>%s</blockquote>' % blocks([x[2:] for x in lines[i:j]])); i = j; continue
        m = re.match(r'(- |\d+\. )', l)
        if m: # 목록. 들여 쓴 줄은 그 항목에 든다
            tag = 'ul' if l[0] == '-' else 'ol'; items = []; start = re.match(r'\d+', l)
            while i < len(lines):
                k = re.match(r'- ' if tag == 'ul' else r'\d+\. ', lines[i])
                if not k: break
                w = len(k[0]); item = [lines[i][w:]]; i += 1
                while i < len(lines) and (lines[i].startswith(' ' * 2) and lines[i].strip() or (not lines[i].strip() and i + 1 < len(lines) and lines[i + 1].startswith('  '))): item.append(lines[i][w:] if lines[i][:w].strip() == '' else lines[i].lstrip()); i += 1
                items.append(item)
                if i < len(lines) and not lines[i].strip() and i + 1 < len(lines) and re.match(r'- ' if tag == 'ul' else r'\d+\. ', lines[i + 1]): i += 1
            if all(len(x) == 1 and re.fullmatch(r'\[[^\]]+\]\(#[^)]+\)', x[0]) for x in items): out.append('<nav>%s</nav>' % ''.join('<span>%d. %s</span>' % (n, inline(x[0])) for n, x in enumerate(items, int(start[0]) if start else 1))); continue
            out.append('<%s%s>%s</%s>' % (tag, ' start="%s"' % start[0] if start and start[0] != '1' else '', ''.join('<li>%s</li>' % (inline(x[0]) + blocks(x[1:])) for x in items), tag)); continue
        j = i
        while j < len(lines) and lines[j].strip() and not re.match(r'(#|```|\||> |- |\d+\. |<!--)', lines[j]): j += 1
        out.append('<p>%s</p>' % inline(' '.join(x.strip() for x in lines[i:j]))); i = j
    return '\n'.join(out)

CSS = '''
:root { --bg: #eef1f5; --sheet: #fff; --ink: #17202b; --muted: #5a6575; --line: #d6dce5; --head: #f3f6fa; --accent: #1c5db4; --ok: #1d7543; --bad: #b3261e; }
@media screen and (prefers-color-scheme: dark) { :root { --bg: #0e131a; --sheet: #161d27; --ink: #e5eaf1; --muted: #9ba7b7; --line: #2a3442; --head: #1d2632; --accent: #78a9ef; --ok: #5fca8c; --bad: #ff8078; color-scheme: dark; } }
* { box-sizing: border-box; }
body { margin: 0; background: var(--bg); color: var(--ink); font: 16px/1.65 "Malgun Gothic", "Apple SD Gothic Neo", "Noto Sans KR", sans-serif; word-break: keep-all; overflow-wrap: break-word; }
.page { max-width: 940px; margin: 0 auto; padding: 32px 16px 40px; display: grid; gap: 16px; }
section { background: var(--sheet); border: 1px solid var(--line); border-radius: 8px; padding: 18px 20px; display: grid; gap: 12px; min-width: 0; } section > * { min-width: 0; }
h1 { margin: 0; font-size: 28px; line-height: 1.3; } h2 { margin: 0; font-size: 19px; } h3 { margin: 8px 0 0; font-size: 16px; break-after: avoid; } p { margin: 0; } a { color: var(--accent); } img { max-width: 100%; height: auto; border: 1px solid var(--line); border-radius: 6px; }
ul, ol { margin: 0; padding-left: 22px; display: grid; gap: 7px; grid-template-columns: minmax(0, 1fr); } li > pre, li > ul, li > ol, li > .scroll { margin-top: 7px; }
nav { display: flex; flex-wrap: wrap; gap: 4px 18px; font-size: 15px; } blockquote { margin: 0; padding: 10px 14px; border: 1px solid var(--accent); border-radius: 6px; }
.scroll { overflow-x: auto; } table { width: 100%; border-collapse: collapse; font-size: 15px; } th, td { padding: 8px 11px; border-bottom: 1px solid var(--line); text-align: left; vertical-align: top; } thead th { background: var(--head); font-size: 14px; } tbody tr:last-child > * { border-bottom: 0; } tr { break-inside: avoid; }
code, pre { font-family: Consolas, "D2Coding", monospace; } code { font-size: .93em; background: var(--head); border-radius: 4px; padding: 1px 5px; overflow-wrap: anywhere; }
pre { margin: 0; padding: 12px 14px; background: var(--head); border-radius: 6px; font-size: 13.5px; line-height: 1.6; overflow-x: auto; } pre s { color: var(--bad); } pre ins { color: var(--ok); text-decoration: none; font-weight: 700; }
.api { font-size: 14px; } .api td:first-child { width: 40%; } .api code { background: none; padding: 0; overflow-wrap: break-word; } .api a { text-decoration: none; } .api a:hover { text-decoration: underline; } .nums { font-size: 14px; } .nums td:first-child { color: var(--muted); }
.w { white-space: nowrap; }
.wide { max-width: 1240px; grid-template-columns: 250px minmax(0, 1fr); align-items: start; } .wide > h1 { grid-column: 1 / -1; } .main { display: grid; gap: 16px; min-width: 0; }
.side { position: sticky; top: 0; max-height: 100vh; overflow-y: auto; padding: 8px 4px 24px 0; display: grid; gap: 2px; align-content: start; font-size: 14px; } .side a { display: block; padding: 3px 8px; border-radius: 4px; color: var(--ink); text-decoration: none; overflow-wrap: anywhere; } .side a:hover { background: var(--line); } .side details a { padding-left: 20px; font: 12.5px/1.5 Consolas, "D2Coding", monospace; } .side summary { padding: 3px 8px; cursor: pointer; } .side input { font: inherit; padding: 6px 8px; margin-bottom: 6px; width: 100%; border: 1px solid var(--line); border-radius: 6px; background: var(--sheet); color: var(--ink); } .side [hidden] { display: none; }
.args td:nth-child(1), .codes td:nth-child(1) { width: 150px; } .args td:nth-child(2) { width: 90px; } .args th:nth-child(3) { white-space: nowrap; } .args td:nth-child(1) code { white-space: nowrap; }
.item h3 { margin: 0; font: 700 18px/1.4 Consolas, "D2Coding", monospace; } .item, .main > section { scroll-margin-top: 12px; }
@media (max-width: 900px) { .wide { grid-template-columns: minmax(0, 1fr); } .side { position: static; max-height: 50vh; } }
@media (max-width: 600px) { .w { white-space: normal; } table { font-size: 14px; } th, td { padding: 7px 6px; } .api td { display: block; width: auto !important; } .api td:first-child { border-bottom: 0; padding-bottom: 0; } .api td:last-child { padding-top: 2px; } .api thead { display: none; } }
@page { size: A4; margin: 12mm 14mm; }
@media print { .side { display: none; } body { background: #fff; font-size: 10pt; line-height: 1.45; -webkit-print-color-adjust: exact; print-color-adjust: exact; } .page { max-width: none; padding: 0; display: block; } section { display: block; padding: 10px 14px; margin-top: 9px; } section > * + * { margin-top: 7px; } h1 { font-size: 22px; } h3 { font-size: 11.5pt; } ul, ol { gap: 4px; } table, .api, .nums { font-size: 9pt; } th, td { padding: 4px 8px; } pre { font-size: 8.8pt; padding: 7px 10px; white-space: pre-wrap; } a { color: inherit; text-decoration: none; } img { max-width: 110mm; } }
'''

def split(lines): # ## 마다 한 덩이로 나눈다
    parts = [[]]; fence = False
    for l in lines:
        fence ^= l.lstrip().startswith('```')
        if l.startswith('## ') and not fence: parts.append([])
        parts[-1].append(l)
    return [p for p in parts if any(x.strip() for x in p)]
def details(): # API 폴더의 내용을 한 장에 이어 붙인다
    out = []
    for g, (title, items) in enumerate(groups):
        lines = io.open(os.path.join(here, 'API', fileOf(g)), encoding='utf-8').read().split('\n')
        for i, p in enumerate(split(lines[1:])):
            s = re.sub(r'\(\.\./API문서\.md(#[^)]*)?\)', lambda m: '(%s)' % (m[1] or '#1-읽는-법'), re.sub(r'\(\d\d-[^)#]+\.md(#[^)]+)\)', r'(\1)', '\n'.join(p))).replace('\n**', '\n\n**'); s = re.sub(r'^## ', '### ', s)
            out.append('<section id="api-%02d">\n<h2>%s</h2>\n%s\n</section>' % (g + 1, inline(title), blocks([l for l in s.split('\n') if not l.startswith('[API 문서]')])) if i == 0 else '<section class="item">\n%s\n</section>' % blocks(s.split('\n')))
    return '\n'.join(out)
def side(parts): # 왼쪽 차례
    r = ['<input type="search" placeholder="이름 찾기" aria-label="이름 찾기" id="find">'] + ['<a href="#%s">%s</a>' % (anchor(p[0][3:]), inline(p[0][3:])) for p in parts if p[0].startswith('## ')]
    for g, (title, items) in enumerate(groups): r.append('<details><summary>%s</summary><a href="#api-%02d">이 묶음의 처음</a>%s</details>' % (inline(title), g + 1, ''.join('<a href="#%s">%s</a>' % (x.name.lower(), x.name) for x in items)))
    return '<nav class="side" aria-label="차례">%s</nav>' % ''.join(r)
FIND = """<script>
document.getElementById('find').addEventListener('input', function () {
  var q = this.value.trim().toLowerCase();
  document.querySelectorAll('.side details').forEach(function (d) {
    var n = 0; d.querySelectorAll('a').forEach(function (a) { var on = !q || a.textContent.toLowerCase().indexOf(q) >= 0; a.hidden = !on; if (on) n++; });
    d.hidden = !n; d.open = !!q && n > 0;
  });
});
</script>
"""
def page(name):
    lines = io.open(os.path.join(here, name + '.md'), encoding='utf-8').read().split('\n'); title = lines[0][2:]; parts = split(lines[1:]); full = name == 'API문서'
    head = '<h1>%s</h1>\n' % inline(title); body = '\n'.join('<section>\n%s\n</section>' % blocks(p) for p in parts)
    if full: body = '%s\n<div class="main">\n%s\n%s\n</div>\n%s' % (side(parts), re.sub(r'href="API/[^"#]+(#[^"]+)"', r'href="\1"', body), details(), FIND)
    text = '<!doctype html>\n<html lang="ko">\n<head>\n<meta charset="utf-8">\n<meta name="viewport" content="width=device-width, initial-scale=1">\n<title>%s</title>\n<style>%s</style>\n</head>\n<body>\n<main class="page%s">\n%s%s\n</main>\n</body>\n</html>\n' % (html.escape(title), CSS, ' wide' if full else '', head, body)
    io.open(os.path.join(here, 'html', name + '.html'), 'w', encoding='utf-8', newline='\n').write(text); return text

if __name__ == '__main__':
    fill(); os.makedirs(os.path.join(here, 'html'), exist_ok=True); made = {n: page(n) for n in DOCS if os.path.exists(os.path.join(here, n + '.md'))}; bad = []
    for n, t in made.items(): # 문서끼리 이어 둔 곳이 맞는지
        for link in re.findall(r'<a href="([^"]+)"', t):
            f, _, a = link.partition('#'); to = made.get(f[:-5] if f else n) if not f or f.endswith('.html') else None
            if not link.startswith('http') and (to is None or (a and 'id="%s"' % a not in to)): bad.append('%s: %s' % (n, link))
        bad += ['%s: 그림 %s 없음' % (n, x) for x in re.findall(r'<img src="\.\./([^"]+)"', t) if not os.path.exists(os.path.join(here, x))]
    print('\n'.join('%s.html %s자' % (n, format(len(t), ',')) for n, t in made.items())); raise SystemExit('이어지지 않는 곳\n' + '\n'.join(bad) if bad else 0)
