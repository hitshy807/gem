# 문서를 고친 뒤에 python 만들기.py. 코드 브랜치(main)의 xgem/api.txt로 API문서.md의 함수 목록을 채우고, .md 파일마다 html 폴더에 같은 내용의 HTML을 만든다
import base64, html, io, os, re, subprocess

here = os.path.dirname(os.path.abspath(__file__)); DOCS = ['개요', '사용설명서', 'API문서', '시험결과']

# ---------------- 함수 목록 ----------------
def api():
    for ref in ('origin/main', 'main'):
        r = subprocess.run(['git', '-C', here, 'show', ref + ':xgem/api.txt'], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        if r.returncode == 0: return r.stdout.decode('utf-8')
    raise SystemExit('코드 브랜치를 찾지 못했습니다. 먼저 git fetch origin main')

def signature(name, args): # C#에서 쓰는 모양
    r = []
    for a in args.split(', ') if args else []:
        n, t = a.split(':'); out = t[0] == '&'; t = t.lstrip('&'); n = {'auto': 'autoStart', 'params': 'parameters' if '[' in t else 'paramCount'}.get(n, n); ref = out and name != 'GEMGetVarName' or (name == 'GEMGetVariable' and n == 'ids')
        r.append(('ref ' if ref else '') + {'i': 'long', 's': 'string', 'b': 'byte'}[t[0]] + ('[]' if '[' in t else '') + ' ' + n)
    return '%s(%s)' % (name, ', '.join(r))

def functions():
    out = []; names = []; group = []
    def close():
        if group: out.extend(['| ' + a + ' | ' + b + ' |' for a, b in group] + ['']); group.clear()
    for line in api().splitlines():
        if line.startswith('## '): close(); out.extend(['### ' + line[3:], '', '| 이름과 인자 | 하는 일 |', '|---|---|'])
        m = re.match(r'(!?)(\w+)\((.*?)\) -- (.*)$', line)
        if m: names.append(m[2]); group.append(('`%s`' % signature(m[2], m[3]), ('**지원하지 않음.** ' if m[1] else '') + m[4]))
    close(); events = sum(n.startswith('On') for n in names); return '함수 %d개, 이벤트 %d개입니다. Ctrl+F로 이름을 찾으세요.\n\n%s' % (len(names) - events, events, '\n'.join(out))

def fill():
    p = os.path.join(here, 'API문서.md'); t = io.open(p, encoding='utf-8').read(); a = re.search(r'<!-- 함수 목록:.*?-->\n', t).end(); b = t.index('<!-- 함수 목록 끝 -->'); t = t[:a] + '\n' + functions() + '\n' + t[b:] # 다 만든 뒤에 연다. 여는 순간 원래 내용이 지워진다
    io.open(p, 'w', encoding='utf-8', newline='\n').write(t)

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
    head, body = cells(rows[0]), [cells(r) for r in rows[2:]]; h = '<thead><tr>%s</tr></thead>' % ''.join('<th>%s</th>' % inline(c) for c in head); kind = 'api' if head[0] == '이름과 인자' else 'nums' if head[0] == '번호' and len(head) > 2 else ''
    return '<div class="scroll"><table%s>%s<tbody>%s</tbody></table></div>' % (' class="%s"' % kind if kind else '', h, ''.join('<tr%s>%s</tr>' % (' class="ev"' if kind and r[0].startswith('`On') else '', ''.join('<td>%s</td>' % (inline(c) if kind == 'api' else re.sub(r'<code>([^<]{1,44})</code>', r'<code class="w">\1</code>', inline(c))) for c in r)) for r in body))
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
.api { font-size: 14px; } .api td:first-child { width: 58%; } .api code { background: none; padding: 0; overflow-wrap: break-word; } .api .ev code { color: var(--accent); } .nums { font-size: 14px; } .nums td:first-child { color: var(--muted); }
.w { white-space: nowrap; }
@media (max-width: 600px) { .w { white-space: normal; } table { font-size: 14px; } th, td { padding: 7px 6px; } .api td { display: block; width: auto !important; } .api td:first-child { border-bottom: 0; padding-bottom: 0; } .api td:last-child { padding-top: 2px; } .api thead { display: none; } }
@page { size: A4; margin: 12mm 14mm; }
@media print { body { background: #fff; font-size: 10pt; line-height: 1.45; -webkit-print-color-adjust: exact; print-color-adjust: exact; } .page { max-width: none; padding: 0; display: block; } section { display: block; padding: 10px 14px; margin-top: 9px; } section > * + * { margin-top: 7px; } h1 { font-size: 22px; } h3 { font-size: 11.5pt; } ul, ol { gap: 4px; } table, .api, .nums { font-size: 9pt; } th, td { padding: 4px 8px; } pre { font-size: 8.8pt; padding: 7px 10px; white-space: pre-wrap; } a { color: inherit; text-decoration: none; } img { max-width: 110mm; } }
'''

def page(name):
    lines = io.open(os.path.join(here, name + '.md'), encoding='utf-8').read().split('\n'); title = lines[0][2:]; parts = [[]]; fence = False
    for l in lines[1:]:
        fence ^= l.lstrip().startswith('```')
        if l.startswith('## ') and not fence: parts.append([])
        parts[-1].append(l)
    body = '<h1>%s</h1>\n' % inline(title) + '\n'.join('<section>\n%s\n</section>' % blocks(p) for p in parts if any(x.strip() for x in p))
    text = '<!doctype html>\n<html lang="ko">\n<head>\n<meta charset="utf-8">\n<meta name="viewport" content="width=device-width, initial-scale=1">\n<title>%s</title>\n<style>%s</style>\n</head>\n<body>\n<main class="page">\n%s\n</main>\n</body>\n</html>\n' % (html.escape(title), CSS, body)
    io.open(os.path.join(here, 'html', name + '.html'), 'w', encoding='utf-8', newline='\n').write(text); return text

if __name__ == '__main__':
    fill(); os.makedirs(os.path.join(here, 'html'), exist_ok=True); made = {n: page(n) for n in DOCS if os.path.exists(os.path.join(here, n + '.md'))}; bad = []
    for n, t in made.items(): # 문서끼리 이어 둔 곳이 맞는지
        for link in re.findall(r'<a href="([^"]+)"', t):
            f, _, a = link.partition('#'); to = made.get(f[:-5] if f else n) if not f or f.endswith('.html') else None
            if not link.startswith('http') and (to is None or (a and 'id="%s"' % a not in to)): bad.append('%s: %s' % (n, link))
        bad += ['%s: 그림 %s 없음' % (n, x) for x in re.findall(r'<img src="\.\./([^"]+)"', t) if not os.path.exists(os.path.join(here, x))]
    print('\n'.join('%s.html %s자' % (n, format(len(t), ',')) for n, t in made.items())); raise SystemExit('이어지지 않는 곳\n' + '\n'.join(bad) if bad else 0)
