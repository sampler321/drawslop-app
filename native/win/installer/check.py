"""check.py FOLDER [PRIVATE FOLDER..]: stops the release when a file in FOLDER holds something about the people or computers it was made by, or a piece of a private brush set or drawing.
What it looks for is asked of this computer and never printed."""
import getpass, json, os, re, socket, subprocess, sys

def run(*a):
    try: return subprocess.run(a, capture_output=True, text=True, timeout=10).stdout.strip()
    except Exception: return ''

def words():
    """Names that only this place has, each with what to call it."""
    v = {}
    def put(what, s):
        s = (s or '').strip()
        if len(s) >= 4: v[s.lower()] = what
    put('the account name', getpass.getuser())
    full = run('id', '-F'); put('the full name', full)
    if len(full.split()) > 1: put('the family name', full.split()[-1])
    put('the home folder', os.path.expanduser('~'))
    for h in (socket.gethostname(), run('scutil', '--get', 'ComputerName'), run('scutil', '--get', 'LocalHostName')): put('the name of this computer', h); put('the name of this computer', h.split('.')[0])
    put('the e-mail address', run('git', 'config', 'user.email')); put('the git name', run('git', 'config', 'user.name'))
    w = os.environ.get('WIN', '')
    if '@' in w: put('the account on Windows', w.split('@')[0]); put('the address of Windows', w.split('@')[1]); put('the name of the Windows computer', run('ssh', '-o', 'BatchMode=yes', w, 'hostname'))
    for s in os.environ.get('SECRET', '').split(','): put('a word from SECRET', s)
    return v

# A name before .pdb: those four signs alone turn up by chance in the packed installer, once in some 50 builds.
PATTERNS = [('a home path', rb'(?i)[/\\]users[/\\](?!public)[a-z0-9]'), ('a path of a build', rb'(?i)[\w /\\:-]{4}\.pdb\b|build ?tools[/\\]'),
    ('an e-mail address', rb'(?i)\b[a-z0-9._+-]{2,}@[a-z0-9-]{2,}\.(com|nl|net|org|pl|eu|io|agency)\b'), ('an IP address', rb'(?<![\d.])(?!127\.0\.0\.1|0\.0\.0\.0|255\.)(?:10|100|172|192)\.\d{1,3}\.\d{1,3}\.\d{1,3}(?![\d.])')]

def pieces(folder):
    """A few long pieces out of every private file, and what the brushes in it are called."""
    for root, _, files in os.walk(folder):
        for f in files:
            if not f.endswith(('.slop', '.slopbrush')): continue
            b = open(os.path.join(root, f), 'rb').read(); n = len(b)
            for i in range(1, 40): # spread over the file; only pieces that look like data, no settings every brush has
                q = b[n * i // 40:][:64]
                if len(q) == 64 and (len(re.findall(rb'\d', q)) > 30 or re.fullmatch(rb'[A-Za-z0-9+/=]{64}', q)) and len(set(q)) > 9: yield 'a piece of a private file', q
            if f.endswith('.slopbrush'):
                yield 'the name of a private brush set', os.path.splitext(f)[0].encode()
                try: names = [p['name'] for p in json.loads(b)['presets']]
                except Exception: names = []
                for k in names:
                    if len(k) >= 12: yield 'the name of a private brush', k.encode()

def main():
    bad = []; w = words(); private = {}
    for d in sys.argv[2:]:
        if not os.path.isdir(d): sys.exit('STOPPED: no folder ' + d)
        for what, q in pieces(d): private[q] = what
    seen = 0
    for root, _, files in os.walk(sys.argv[1]):
        for f in files:
            p = os.path.join(root, f); b = open(p, 'rb').read(); seen += 1; low = b.lower()
            wide = [b[k::2] for k in (0, 1)] # text of two bytes a letter, as Windows keeps it: every other byte is the plain text
            for t in [low] + [x.lower() for x in wide]:
                for s, what in w.items():
                    if s.encode() in t: bad.append((f, what))
            for t in [b] + wide:
                for what, r in PATTERNS:
                    if re.search(r, t): bad.append((f, what))
            for q, what in private.items():
                if q in b: bad.append((f, what + (': ' + q.decode() if what.startswith('the name') else '')))
    if not seen: sys.exit('STOPPED: nothing to look at')
    for f, what in sorted(set(bad)): print(f'  {f} holds {what}')
    if bad: sys.exit('STOPPED: nothing was made')
    print(f'private things: none in {seen} files, looked for {len(w)} words, {len(PATTERNS)} kinds, {len(private)} pieces of private files' + ('' if private else ' (NO private folders given)'))
main()
