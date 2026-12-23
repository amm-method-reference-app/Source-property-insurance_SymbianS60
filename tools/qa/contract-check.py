# -*- coding: utf-8 -*-
"""Contract and consistency check for the PINS mobile client (JavaFX Script edition or Symbian C++ edition; detected from the layout).

WHAT RUNS: a real PINS backend is started in-process on 127.0.0.1 (throw-away demo database) and a scripted scenario sends requests over
HTTP (live_scenario.py). The client source is parsed as TEXT and compared with what the backend accepted. The client is never executed.

WHAT IT PROVES: every route the client calls exists; argument names match the backend signatures and all required ones are sent; argument
JSON types agree; every response field the client reads exists in a live reply; the rating constants equal the backend's; every
permission name used exists; the expected premiums in the client self-test equal the backend's own Rating.rate output; module and
class cross-references resolve with the right arity; era-banned constructs are absent.

WHAT IT DOES NOT PROVE: that the client compiles or runs (no JavaFX SDK / Symbian SDK was available), anything about the UI.

Usage: python -W ignore -I tools/qa/contract-check.py [--mutate]
"""
from __future__ import print_function
import io
import os
import re
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
FX_DIR = os.path.join(ROOT, 'src', 'pins', 'fx')
CPP_SRC = os.path.join(ROOT, 'src')
CPP_INC = os.path.join(ROOT, 'inc')
ENVELOPE = set(['ok', 'data', 'message', 'code'])


def flavour():
    return 'fx' if os.path.isdir(FX_DIR) else 'cpp'


def read(p):
    with io.open(p, 'r', encoding='utf-8') as f:
        return f.read()


def load_texts():
    t = {}
    if flavour() == 'fx':
        for n in sorted(os.listdir(FX_DIR)):
            if n.endswith('.fx'):
                t['src/pins/fx/' + n] = read(os.path.join(FX_DIR, n))
        t['tests/pins/fx/SelfTest.fx'] = read(os.path.join(ROOT, 'tests', 'pins', 'fx', 'SelfTest.fx'))
    else:
        for d, label in ((CPP_SRC, 'src/'), (CPP_INC, 'inc/')):
            for n in sorted(os.listdir(d)):
                if n.endswith(('.cpp', '.h', '.hrh')):
                    t[label + n] = read(os.path.join(d, n))
        t['tests/sym/SelfTest.cpp'] = read(os.path.join(ROOT, 'tests', 'sym', 'SelfTest.cpp'))
        t['group/PinsMobile.rss'] = read(os.path.join(ROOT, 'group', 'PinsMobile.rss'))
    return t


# ---------------------------------------------------------------- text helpers
def strip_comments(s):
    """Same-length copy: comments blanked, string/char literal CONTENT blanked (quotes kept)."""
    out = list(s)
    i, n = 0, len(s)
    while i < n:
        c = s[i]
        if c == '/' and i + 1 < n and s[i + 1] == '/':
            while i < n and s[i] != '\n':
                out[i] = ' '
                i += 1
        elif c == '/' and i + 1 < n and s[i + 1] == '*':
            while i < n - 1 and not (s[i] == '*' and s[i + 1] == '/'):
                if s[i] != '\n':
                    out[i] = ' '
                i += 1
            out[i] = out[min(i + 1, n - 1)] = ' '
            i += 2
        elif c == '"':
            i += 1
            while i < n and s[i] != '"':
                if s[i] == '\\':
                    out[i] = ' '
                    i += 1
                if s[i] != '\n':
                    out[i] = ' '
                i += 1
            i += 1
        elif c == "'" and flavour() == 'cpp' and (s[i + 1:i + 2] == '\\' or s[i + 2:i + 3] == "'"):
            j = i + 1                                   # C++ char literal such as '{' or '\\'
            while j < n and s[j] != "'":
                out[j] = ' '
                j += 2 if s[j] == '\\' else 1
            i = j + 1
        else:
            i += 1
    return ''.join(out)


def split_top(s):
    """Split on top-level commas, respecting quotes and brackets."""
    parts, depth, cur, q, i = [], 0, [], False, 0
    while i < len(s):
        c = s[i]
        if q:
            cur.append(c)
            if c == '\\':
                i += 1
                cur.append(s[i])
            elif c == '"':
                q = False
        elif c == '"':
            q = True
            cur.append(c)
        elif c in '([{':
            depth += 1
            cur.append(c)
        elif c in ')]}':
            depth -= 1
            cur.append(c)
        elif c == ',' and depth == 0:
            parts.append(''.join(cur).strip())
            cur = []
        else:
            cur.append(c)
        i += 1
    tail = ''.join(cur).strip()
    if tail or parts:
        parts.append(tail)
    return parts


def match_close(s, open_at):
    pairs = {'(': ')', '[': ']', '{': '}'}
    stack = []
    for i in range(open_at, len(s)):
        c = s[i]
        if c in pairs:
            stack.append(pairs[c])
        elif c in ')]}':
            if not stack or stack.pop() != c:
                return -1
            if not stack:
                return i
    return -1


def lit(s):
    m = re.match(r'^(?:_L8\()?"((?:[^"\\]|\\.)*)"\)?$', s.strip())
    return m.group(1) if m else None


# ---------------------------------------------------------------- extract client calls
FXTYPE = {'Long': 'number', 'Integer': 'number', 'Boolean': 'boolean', 'String': 'string'}


def fx_calls(texts):
    """route -> {'args': [(name, jsontype)], 'file': ...} from ApiClient.fx."""
    src = texts['src/pins/fx/ApiClient.fx']
    masked = strip_comments(src)
    calls = {}
    heads = list(re.finditer(r'public function (\w+)\(', masked))
    for k, h in enumerate(heads):
        end = heads[k + 1].start() if k + 1 < len(heads) else len(masked)
        pclose = match_close(masked, h.end() - 1)
        ptypes = {}
        for p in split_top(src[h.end():pclose]):
            m = re.match(r'(\w+)\s*:\s*(\w+)', p)
            if m:
                ptypes[m.group(1)] = FXTYPE.get(m.group(2), 'string')
        body = masked[pclose:end]
        # in the masked text a string literal keeps its quotes but its content is blank, so locate on the mask and read the original
        for m in re.finditer(r'invoke\(\s*"[ ]*"\s*,\s*\[', body):
            q1 = pclose + body.index('"', m.start())
            route = src[q1 + 1:masked.index('"', q1 + 1)]
            open_b = pclose + m.end() - 1
            close = match_close(masked, open_b)
            toks = split_top(src[open_b + 1:close])
            names = [lit(x) for x in toks[0::2]]
            args = [(nme, ptypes.get(v.strip(), 'string')) for nme, v in zip(names, toks[1::2])]
            calls[route] = {'args': args, 'fn': h.group(1)}
    return calls


ADD_TYPE = {'AddStrL': 'string', 'AddRawStrL': 'string', 'AddNumL': 'number', 'AddBoolL': 'boolean', 'AddNullL': 'null'}


def cpp_calls(texts):
    src = texts['src/ApiClient.cpp']
    calls = {}
    chunks = re.split(r'\n(?=[^\s/][^\n]*CApiClient::\w+\()', src)
    for ch in chunks:
        m = re.search(r'InvokeL\(\s*_L8\("([\w/]+)"\)\s*,', ch)
        if not m:
            continue
        args = []
        for a in re.finditer(r'w->(Add\w+)\(\s*_L8\("(\w+)"\)', ch):
            args.append((a.group(2), ADD_TYPE[a.group(1)]))
        fn = re.search(r'CApiClient::(\w+)\(', ch).group(1)
        calls[m.group(1)] = {'args': args, 'fn': fn}
    return calls


def read_keys(texts):
    keys = set()
    for name, t in texts.items():
        if 'SelfTest' in name:
            continue
        m = strip_comments(t)
        if flavour() == 'fx':
            if name.endswith('.fx'):
                for x in re.finditer(r'Json\.(?:str|lng|bool|arr)\(\s*[\w\[\]]+\s*,\s*"(\w+)"', t):
                    keys.add(x.group(1))
        elif name.endswith('.cpp'):
            for x in re.finditer(r'Member\(\s*_L8\("(\w+)"\)\s*\)', t):
                keys.add(x.group(1))
    return keys


def perms_used(texts):
    out = set()
    for name, t in texts.items():
        if 'SelfTest' in name:
            continue
        pat = r'Session\.can\("(\w+)"\)' if flavour() == 'fx' else r'HasPermission\(\s*\w+\s*,\s*_L\("(\w+)"\)\)'
        out.update(re.findall(pat, t))
    return out


# ---------------------------------------------------------------- compare
def constants(texts):
    if flavour() == 'fx':
        t = texts['src/pins/fx/Rules.fx']
        g = lambda n: int(re.search(r'def %s(?::\s*\w+)?\s*=\s*(\d+);' % n, t).group(1))
        return {'base': g('BASE_RATE_BP'), 'WOOD': g('WOOD'), 'BRICK': g('BRICK'), 'CONCRETE': g('CONCRETE'), 'STEEL': g('STEEL'),
                'threshold': g('DEFAULT_REFERRAL_THRESHOLD')}
    t = texts['inc/Rules.h']
    g = lambda n: int(re.search(r'%s\s*=\s*(\d+);' % n, t).group(1))
    return {'base': g('KBaseRateBp'), 'WOOD': g('KFactorWood'), 'BRICK': g('KFactorBrick'), 'CONCRETE': g('KFactorConcrete'),
            'STEEL': g('KFactorSteel'), 'threshold': g('KDefaultReferralThreshold')}


def rating_tables(texts):
    """The age and deductible tables and the status machine are compared by evaluating the client's literals against the backend."""
    p = []
    from pins import rules
    t = texts['src/pins/fx/Rules.fx'] if flavour() == 'fx' else texts['src/Rules.cpp']
    # age factors: the client lists the returned values in order 90,100,115,135 with limits 10,40,70
    lim = [int(x) for x in re.findall(r'age <= (\d+)', t)]
    ret = [int(x) for x in re.findall(r'age <= \d+\)\s*(?:\{\s*)?return (\d+);', t)]
    if lim != [10, 40, 70] or ret != [90, 100, 115]:
        p.append('age factor table in the client is %s -> %s, expected limits 10,40,70 -> 90,100,115' % (lim, ret))
    for age, exp in ((0, 90), (10, 90), (11, 100), (40, 100), (41, 115), (70, 115), (71, 135)):
        if rules.Rating.age_factor(2010 - age, 2010) != exp:
            p.append('backend age factor for age %d is not %d' % (age, exp))
    pct = re.findall(r'pct >= (\d+)\)\s*(?:\{\s*)?return (\d+);', t)
    if pct != [('2', '90'), ('1', '95')]:
        p.append('deductible credit table in the client is %s, expected 2->90, 1->95' % (pct,))
    if rules.Rating.deductible_credit(2, 100) != 90 or rules.Rating.deductible_credit(1, 100) != 95 or rules.Rating.deductible_credit(0, 100) != 100:
        p.append('backend deductible credit differs from the documented table')
    # status machine: evaluate every pair against the backend table
    allst = rules.ClaimStatus.ALL
    for a in allst:
        for b in allst:
            want = rules.ClaimStatus.can(a, b)
            got = client_can_move(t, a, b)
            if got != want:
                p.append('claim move %s -> %s: client says %s, backend says %s' % (a, b, got, want))
    return p


def client_can_move(t, a, b):
    """Evaluate the client's canMove / CanMove text for one pair by reading its if-chain."""
    body = re.search(r'(?:function canMove|TBool Rules::CanMove)\(.*?\n(?:\}|    \})\n', t, re.S)
    text = body.group(0)
    for m in re.finditer(r'if \(\(?\s*(?:aFrom|from)\s*==\s*(?:_L\()?"(\w+)"\)?(?:\s*(?:\|\||or)\s*(?:aFrom|from)\s*==\s*(?:_L\()?"(\w+)"\)?)?\s*\)\s*\{?\s*return ([^;]+);', text):
        froms = [x for x in m.group(1, 2) if x]
        if a in froms:
            targets = re.findall(r'"(\w+)"', m.group(3))
            return b in targets
    return False


def selftest_values(texts):
    from pins import rules
    st = texts['tests/pins/fx/SelfTest.fx'] if flavour() == 'fx' else texts['tests/sym/SelfTest.cpp']
    p = []
    cases = (('estimate basic', (25000000, 250000, 'BRICK', 1995, 2010, False)), ('estimate flood', (25000000, 250000, 'BRICK', 1995, 2010, True)))
    for label, a in cases:
        want = rules.Rating.rate(a[0], a[1], a[2], a[3], a[4], a[5], 50000000).premium
        m = re.search(r'%s"\)?\s*,\s*[^\n]*?==\s*(\d+)' % label, st)
        if not m or int(m.group(1)) != want:
            p.append('self-test "%s" expects %s, backend says %s' % (label, m.group(1) if m else 'nothing', want))
    return p


def era_bans(texts):
    p = []
    for name, t in texts.items():
        m = strip_comments(t)
        if flavour() == 'fx' and name.endswith('.fx'):
            for pat, why in ((r'->', 'lambda arrow (Java 8+)'), (r'<>', 'diamond operator (Java 7+)'), (r'\btry\s*\(', 'try-with-resources (Java 7+)'),
                             (r'javafx\.scene\.control\.\*', 'wildcard import hides what is used'), (r'\bvar\s+\w+\s*=\s*new\s+\w+<', 'generic instance')):
                if re.search(pat, m):
                    p.append('%s: %s' % (name, why))
        if flavour() == 'cpp' and name.endswith(('.cpp', '.h')):
            for pat, why in ((r'\bnullptr\b', 'nullptr (C++11)'), (r'\bauto\s+\w+\s*=', 'auto (C++11)'), (r'\bstd::', 'STL (not in S60 3rd Ed)'),
                             (r'\btemplate\s*<', 'templates (avoid in S60 code)'), (r'\btry\s*\{', 'C++ exceptions (use leaves and TRAP)'),
                             (r'\bcatch\s*\(', 'C++ exceptions'), (r'\bthrow\b', 'C++ exceptions'), (r'\bnew\s+(?!\(ELeave\))(?!CPinsApplication)\w+', 'new without (ELeave)'),
                             (r'\bmalloc\s*\(|\bprintf\s*\(', 'C runtime allocation / stdio')):
                if re.search(pat, m):
                    p.append('%s: %s' % (name, why))
    return p


def fx_crossrefs(texts):
    p = []
    mods = {}
    for n, t in texts.items():
        if n.startswith('src/pins/fx/'):
            mods[os.path.basename(n)[:-3]] = strip_comments(t)
    decl = {}
    for mname, m in mods.items():
        for d in re.finditer(r'public function (\w+)\(', m):
            inner = m[d.end():match_close(m, d.end() - 1)]
            decl[(mname, d.group(1))] = len(split_top(inner)) if inner.strip() else 0
        for d in re.finditer(r'public (?:var|def) (\w+)', m):
            decl[(mname, d.group(1))] = None
        for d in re.finditer(r'public class (\w+)', m):
            decl[(mname, d.group(1))] = None
    for name, t in texts.items():
        m = strip_comments(t)
        for r in re.finditer(r'\b(Json|Money|Rules|ApiClient|Session)\.(\w+)(\()?', m):
            key = (r.group(1), r.group(2))
            if key not in decl:
                p.append('%s: %s.%s is not a public member of that module' % (name, r.group(1), r.group(2)))
            elif r.group(3) and decl[key] is not None:
                close = match_close(m, r.end() - 1)
                inner = m[r.end():close].strip()
                n = len(split_top(inner)) if inner else 0
                if n != decl[key]:
                    p.append('%s: %s.%s called with %d args, declared with %d' % (name, r.group(1), r.group(2), n, decl[key]))
    return p


def cpp_crossrefs(texts):
    p = []
    hdr = strip_comments(texts['inc/Rules.h'])
    decl = {}
    for d in re.finditer(r'static\s+[\w&:<>\s\*]+?\s+(\w+)\(([^;]*?)\);', hdr):
        ps = split_top(d.group(2)) if d.group(2).strip() else []
        decl[d.group(1)] = (len([x for x in ps if '=' not in x]), len(ps))
    for name, t in texts.items():
        if not name.endswith('.cpp'):
            continue
        m = strip_comments(t)
        for r in re.finditer(r'\bRules::(\w+)\(', m):
            fn = r.group(1)
            if fn not in decl:
                p.append('%s: Rules::%s is not declared in Rules.h' % (name, fn))
                continue
            close = match_close(m, r.end() - 1)
            inner = m[r.end():close].strip()
            n = len(split_top(inner)) if inner else 0
            if not (decl[fn][0] <= n <= decl[fn][1]):
                p.append('%s: Rules::%s called with %d args, declared with %d' % (name, fn, n, decl[fn][1]))
    # every ApiClient method used by the UI is declared
    ah = strip_comments(texts['inc/ApiClient.h'])
    declared = set(re.findall(r'\b(\w+L)\(', ah))
    for r in re.finditer(r'iApi->(\w+)\(', strip_comments(texts['src/PinsApp.cpp'])):
        if r.group(1) not in declared and r.group(1) != 'IsSignedIn' and not r.group(1).startswith('LastError'):
            p.append('PinsApp.cpp: iApi->%s is not declared in ApiClient.h' % r.group(1))
    # every ApiClient.h *L() op has a definition
    defined = set(re.findall(r'CApiClient::(\w+)\(', texts['src/ApiClient.cpp']))
    for fn in declared:
        if fn not in defined and fn not in ('ConstructL',):
            p.append('ApiClient.h declares %s with no definition in ApiClient.cpp' % fn)
    # command ids: rss vs hrh vs cpp
    hrh = set(re.findall(r'\b(EPinsCmd\w+)\b', texts['inc/PinsApp.hrh']))
    for name in ('group/PinsMobile.rss', 'src/PinsApp.cpp'):
        for c in set(re.findall(r'\b(EPinsCmd\w+)\b', texts[name])):
            if c not in hrh:
                p.append('%s uses %s which PinsApp.hrh does not define' % (name, c))
    used = set(re.findall(r'\b(EPinsCmd\w+)\b', texts['group/PinsMobile.rss']))
    for c in hrh - used - set(['EPinsCmdServer']):
        p.append('command %s is defined but has no menu item' % c)
    for c in hrh - set(re.findall(r'case (EPinsCmd\w+)', texts['src/PinsApp.cpp'])) - set(['EPinsCmdServer']):
        p.append('command %s has no case in DoCommandL' % c)
    return p


def balance(texts):
    p = []
    for name, t in texts.items():
        if name.endswith('.rss') or name.endswith('.hrh'):
            continue
        m = strip_comments(t)
        # remove char literals like '{' that strip_comments leaves with a blank body, they are already blanked
        for o, c in (('{', '}'), ('(', ')'), ('[', ']')):
            if m.count(o) != m.count(c):
                p.append('%s: unbalanced %s%s (%d vs %d)' % (name, o, c, m.count(o), m.count(c)))
    return p


def leave_naming(texts):
    """Symbian rule: a function that can leave must end in L. Heuristic: body calls an *L( function or User::Leave outside a TRAP line."""
    warn = []
    for name in ('src/ApiClient.cpp', 'src/PinsApp.cpp', 'src/Json.cpp', 'src/Rules.cpp'):
        t = strip_comments(texts[name])
        for h in re.finditer(r'\n[\w:<>\*&\s]+?\s+((?:\w+::)?[~\w]+)\(([^)]*)\)\s*(?:const)?\s*\n\s*\{', t):
            fn = h.group(1).split('::')[-1]
            close = match_close(t, h.end() - 1)
            body = t[h.end():close]
            lines = [l for l in body.split('\n') if 'TRAP' not in l]
            code = '\n'.join(lines)
            if re.search(r'(?<![_\w])[A-Za-z]\w*L\(|User::Leave|\(ELeave\)|LeaveIfError', code) and not fn.endswith(('L', 'LC')) and not fn.startswith('~'):
                if fn not in ('NewApplication', 'E32Main', 'CPinsApplication', 'MHFRunError', 'ReportError'):
                    warn.append('%s: %s may leave but its name does not end in L' % (name, fn))
    return warn


def run_checks(texts, live, mutate_label=None):
    P = []
    calls = fx_calls(texts) if flavour() == 'fx' else cpp_calls(texts)
    if len(calls) < 18:
        P.append('only %d backend operations found in the client source' % len(calls))
    for route, c in calls.items():
        if route not in live['routes']:
            P.append('route %s does not exist in the backend' % route)
            continue
        sig = live['sigs'][route]
        names = [a for a, _ in c['args']]
        for n in names:
            if n not in sig['params']:
                P.append('%s: argument "%s" is not a backend parameter %s' % (route, n, sig['params']))
        for r in sig['required']:
            if r not in names:
                P.append('%s: required argument "%s" is never sent' % (route, r))
        lc = live['calls'].get(route)
        if lc:
            for n, ty in c['args']:
                lt = lc['types'].get(n)
                if lt and lt != ty and not (lt == 'null' and ty == 'string'):
                    P.append('%s: argument "%s" is sent as %s but the backend scenario used %s' % (route, n, ty, lt))
        else:
            P.append('%s: the live scenario never exercised this route' % route)
    live_keys = set()
    for rt in live['calls'].values():
        live_keys |= rt['keys']
    live_keys |= set(live['login_keys'] or [])
    for k in sorted(read_keys(texts) - ENVELOPE):
        if k not in live_keys:
            P.append('client reads response field "%s" that no live reply contained' % k)
    if sorted(set(live['login_keys'] or [])) and 'token' not in live['login_keys']:
        P.append('login reply has no token')
    from pins import rules
    k = constants(texts)
    if k['base'] != rules.Rating.BASE_RATE_BP:
        P.append('base rate %s != backend %s' % (k['base'], rules.Rating.BASE_RATE_BP))
    for c, v in rules.Rating.CONSTRUCTION.items():
        if k[c] != v:
            P.append('construction factor %s: client %s, backend %s' % (c, k[c], v))
    if k['threshold'] != 50000000 or '50000000' not in read(os.path.join(ROOT, 'backend', 'pins', 'rules.py')) + read(os.path.join(ROOT, 'backend', 'pins', 'app.py')) + read(os.path.join(ROOT, 'backend', 'pins', 'services_core.py')) + read(os.path.join(ROOT, 'backend', 'pins', 'services_ops.py')) + read(os.path.join(ROOT, 'backend', 'pins', 'services_money.py')):
        P.append('default referral threshold 50000000 not confirmed in the backend source')
    P += rating_tables(texts)
    P += selftest_values(texts)
    from pins import dbtool
    allowed = set(['CUSTOMER_READ'])
    for v in dbtool.PERMS.values():
        allowed |= set(v)
    for pm in sorted(perms_used(texts)):
        if pm not in allowed:
            P.append('client uses permission %s which the backend does not define' % pm)
    P += era_bans(texts)
    P += balance(texts)
    P += fx_crossrefs(texts) if flavour() == 'fx' else cpp_crossrefs(texts)
    return P, calls


def mutations():
    """(label, file, old, new) deliberate breakages; each must produce at least one problem."""
    if flavour() == 'fx':
        return [
            ('argument name misspelt', 'src/pins/fx/ApiClient.fx', '"claim_id", claimId, "reserve", reserve', '"claim_id", claimId, "reserv", reserve'),
            ('required argument dropped', 'src/pins/fx/ApiClient.fx', '"dob", dob]', '"dobb", dob]'),
            ('route misspelt', 'src/pins/fx/ApiClient.fx', 'claims/settle', 'claims/settel'),
            ('argument type wrong', 'src/pins/fx/ApiClient.fx', 'function flagFraud(claimId: Long, flag: Boolean)', 'function flagFraud(claimId: Long, flag: String)'),
            ('response field misspelt', 'src/pins/fx/Main.fx', 'reserve_amt', 'reserve_amount'),
            ('base rate changed', 'src/pins/fx/Rules.fx', 'BASE_RATE_BP = 35', 'BASE_RATE_BP = 36'),
            ('construction factor changed', 'src/pins/fx/Rules.fx', 'def STEEL = 85', 'def STEEL = 80'),
            ('claim machine widened', 'src/pins/fx/Rules.fx', 'return to == "CLOSED"; }\n    return false;', 'return to == "CLOSED" or to == "OPEN"; }\n    return false;'),
            ('age table changed', 'src/pins/fx/Rules.fx', 'if (age <= 40) { return 100; }', 'if (age <= 45) { return 100; }'),
            ('permission renamed', 'src/pins/fx/Main.fx', 'Session.can("CLAIM_PAY")', 'Session.can("CLAIM_PAID")'),
            ('module member missing', 'src/pins/fx/Main.fx', 'Money.parsePositive(quoteSum.text', 'Money.parsePositif(quoteSum.text'),
            ('arity wrong', 'src/pins/fx/Main.fx', 'Rules.checkFnol(fnolDate.text, fnolText.text)', 'Rules.checkFnol(fnolDate.text)'),
            ('self-test expectation wrong', 'tests/pins/fx/SelfTest.fx', '== 83125', '== 83126'),
            ('Java 8 lambda introduced', 'src/pins/fx/Session.fx', 'var busy: Boolean = false;', 'var busy: Boolean = false; def bad = x -> x;'),
            ('brace removed', 'src/pins/fx/Money.fx', 'public function parsePositive', '}\npublic function parsePositive'),
        ]
    return [
        ('argument name misspelt', 'src/ApiClient.cpp', '_L8("reserve"), aReserve', '_L8("reserv"), aReserve'),
        ('argument dropped', 'src/ApiClient.cpp', '    w->AddStrL(_L8("dob"), aDob);\n', ''),
        ('route misspelt', 'src/ApiClient.cpp', 'claims/settle', 'claims/settel'),
        ('argument type wrong', 'src/ApiClient.cpp', 'w->AddBoolL(_L8("flag"), aFlag)', 'w->AddNumL(_L8("flag"), aFlag)'),
        ('response field misspelt', 'src/PinsApp.cpp', '_L8("full_name")', '_L8("fullname")'),
        ('base rate changed', 'inc/Rules.h', 'KBaseRateBp = 35', 'KBaseRateBp = 36'),
        ('construction factor changed', 'inc/Rules.h', 'KFactorSteel = 85', 'KFactorSteel = 80'),
        ('claim machine widened', 'src/Rules.cpp', 'return aTo == _L("CLOSED");', 'return aTo == _L("CLOSED") || aTo == _L("OPEN");'),
        ('age table changed', 'src/Rules.cpp', 'if (age <= 40) return 100;', 'if (age <= 45) return 100;'),
        ('permission renamed', 'src/PinsApp.cpp', '_L("CLAIM_PAY")', '_L("CLAIM_PAID")'),
        ('Rules function missing', 'src/PinsApp.cpp', 'Rules::ParsePositiveL(value', 'Rules::ParsePositifL(value'),
        ('arity wrong', 'src/PinsApp.cpp', 'Rules::RequireTextL(name, _L("Name"), 80)', 'Rules::RequireTextL(name, _L("Name"))'),
        ('self-test expectation wrong', 'tests/sym/SelfTest.cpp', 'iPremium == 83125', 'iPremium == 83126'),
        ('C++ exception introduced', 'src/Rules.cpp', 'static TBool IsLeap(TInt y)', 'static void Boom() { throw 1; }\nstatic TBool IsLeap(TInt y)'),
        ('menu command without handler', 'inc/PinsApp.hrh', 'EPinsCmdFraud\n', 'EPinsCmdFraud,\n    EPinsCmdOrphan\n'),
        ('brace removed', 'src/Json.cpp', 'TBool TJson::Bool() const\n    {', 'TBool TJson::Bool() const\n    {{'),
    ]


def main():
    import contextlib
    import live_scenario
    mutate = '--mutate' in sys.argv
    texts = load_texts()
    print('Flavour: %s, %d source files read' % (flavour(), len(texts)))
    live = live_scenario.run_live()
    print('Live backend scenario: %d routes known, %d exercised, %d permission probes, %d scenario problems'
          % (len(live['routes']), len(live['calls']), live['gate_checked'], len(live['problems'])))
    problems, calls = run_checks(texts, live)
    problems = list(live['problems']) + problems
    print('Client operations found: %d' % len(calls))
    for w in leave_naming(texts) if flavour() == 'cpp' else []:
        print('  note (heuristic, may be a false positive): %s' % w)
    for x in problems:
        print('PROBLEM: %s' % x)
    print('CONTRACT CHECK: %s' % ('PASS' if not problems else 'FAIL (%d problems)' % len(problems)))
    rc = 1 if problems else 0
    if mutate and not problems:
        caught = 0
        ms = mutations()
        for label, fname, old, new in ms:
            if old not in texts[fname]:
                print('  MUTATION %-34s SETUP ERROR (pattern not found in %s)' % (label, fname))
                rc = 1
                continue
            alt = dict(texts)
            alt[fname] = texts[fname].replace(old, new, 1)
            try:
                pr, _ = run_checks(alt, live)
            except Exception as e:                      # a parser tripping over broken text counts as caught
                pr = ['checker raised %s' % e.__class__.__name__]
            ok = len(pr) > 0
            caught += 1 if ok else 0
            print('  MUTATION %-34s %s' % (label, 'caught' if ok else 'NOT CAUGHT'))
        print('MUTATIONS: %d of %d caught' % (caught, len(ms)))
        if caught != len(ms):
            rc = 1
    if '--write-contract' in sys.argv:
        out = ['# API contract used by the client', '', 'Generated by `tools/qa/contract-check.py --write-contract` from the client source and a live backend scenario.', '',
               '| Route | Arguments sent (JSON type) | Backend required |', '| --- | --- | --- |']
        for r in sorted(calls):
            out.append('| `%s` | %s | %s |' % (r, ', '.join('`%s` (%s)' % a for a in calls[r]['args']) or '-', ', '.join('**%s**' % x for x in live['sigs'][r]['required']) or '-'))
        with io.open(os.path.join(ROOT, 'docs', 'modernization', 'API_CONTRACT.md'), 'w', encoding='utf-8', newline='\n') as f:
            f.write('\n'.join(out) + '\n')
        print('wrote docs/modernization/API_CONTRACT.md')
    return rc


if __name__ == '__main__':
    sys.exit(main())
