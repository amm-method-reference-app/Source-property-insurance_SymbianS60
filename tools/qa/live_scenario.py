# -*- coding: utf-8 -*-
"""Live scenario against the real PINS backend (extracted unchanged from the BlackBerry edition contract check)."""
import contextlib, datetime, inspect, io, json, os, sys, threading, urllib.error, urllib.request, uuid
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tests", "py"))
sys.path.insert(0, os.path.join(ROOT, "backend"))

def jtype(v):
    if v is None:
        return 'null'
    if isinstance(v, bool):
        return 'boolean'
    if isinstance(v, int):
        return 'number'
    return 'string'


def collect_keys(v, out):
    if isinstance(v, dict):
        for k, x in v.items():
            out.add(k)
            collect_keys(x, out)
    elif isinstance(v, list):
        for x in v:
            collect_keys(x, out)


class Wire(object):
    def __init__(self, port):
        self.base = 'http://127.0.0.1:%d' % port

    def post(self, path, obj, token=None):
        req = urllib.request.Request(self.base + path, data=json.dumps(obj).encode('utf-8'), headers={'Content-Type': 'application/json'})
        if token:
            req.add_header('X-Pins-Token', token)
        try:
            r = urllib.request.urlopen(req, timeout=30)
            status, body = r.status, r.read()
        except urllib.error.HTTPError as e:
            status, body = e.code, e.read()
        return status, json.loads(body.decode('utf-8'))


GATES = {
    'CUSTOMER_READ': ['customers/search', 'policies/search'],
    'CUSTOMER_WRITE': ['customers/create', 'customers/update', 'customers/add_property'],
    'POLICY_QUOTE': ['policies/quote'],
    'POLICY_BIND': ['policies/bind', 'policies/activate'],
    'CLAIM_WRITE': ['claims/search', 'claims/fnol'],
    'CLAIM_PAY': ['claims/pay'],
}


def run_live():
    import support
    from pins import dbtool
    from pins import server as pins_server
    live = {'calls': {}, 'sigs': {}, 'routes': [], 'problems': [], 'login_keys': None, 'gate_checked': 0}
    with contextlib.redirect_stdout(io.StringIO()):
        env = support.Env(customers=15)
    app = env.app
    live['routes'] = sorted(app.routes())
    for g, svc in app.groups.items():
        for name in dir(svc):
            r = '%s/%s' % (g, name)
            if r in live['routes']:
                ps = inspect.signature(getattr(svc, name)).parameters
                live['sigs'][r] = {'params': [p for p in ps if p != 'token'], 'required': [p for p, v in ps.items() if p != 'token' and v.default is inspect._empty]}
    pins_server.Handler.log_message = lambda self, fmt, *args: None      # keep the report readable; the checker prints its own results
    srv = pins_server.make_server(app, 0)
    port = srv.server_address[1]
    t = threading.Thread(target=srv.serve_forever)
    t.daemon = True
    t.start()
    w = Wire(port)
    try:
        def login(user):
            st, body = w.post('/api/login', dict([('username', user), ('password', support.PASSWORD)]))
            assert st == 200 and body['ok'], 'login as %s failed: %s' % (user, body)
            k = set()
            collect_keys(body['data'], k)
            live['login_keys'] = k
            return body['data']['token']

        def call(route, token, **kw):
            st, body = w.post('/api/' + route, kw, token)
            rec = live['calls'].setdefault(route, {'args': list(kw.keys()), 'types': dict((a, jtype(v)) for a, v in kw.items()), 'keys': set(), 'kind': None})
            if st != 200 or not body.get('ok'):
                live['problems'].append('scenario step %s was refused by the backend (HTTP %s): %s' % (route, st, body.get('message')))
                return None
            d = body['data']
            collect_keys(d, rec['keys'])
            rec['kind'] = 'int' if (isinstance(d, int) and not isinstance(d, bool)) else 'null' if d is None else 'array' if isinstance(d, list) else 'object'
            return d

        admin = login('demo05')
        call('auth/whoami', admin)
        today = datetime.date.today()
        cid = call('customers/create', admin, name='Contract ' + uuid.uuid4().hex[:8], email='c@example.invalid', phone='555-0100', dob='1980-01-01')
        call('customers/update', admin, customer_id=cid, email='d@example.invalid', phone='555-0101')
        pid = call('customers/add_property', admin, customer_id=cid, address='9 Wire Road', city='Riverton', region='N1', year_built=1995,
                   construction='BRICK', replacement_value='300000.00', flood_zone=False)
        pol = call('policies/quote', admin, property_id=pid, sum_insured='250000.00', deductible='2500.00', effective=(today - datetime.timedelta(days=30)).isoformat())
        call('policies/bind', admin, policy_id=pol)
        call('policies/activate', admin, policy_id=pol)
        call('customers/search', admin, text='Contract')
        call('customers/get', admin, customer_id=cid)
        call('policies/search', admin, status=None, text=None)
        call('policies/get', admin, policy_id=pol)
        c1 = call('claims/fnol', admin, policy_id=pol, loss_date=(today - datetime.timedelta(days=5)).isoformat(), description='Water damage in the kitchen')
        call('claims/set_reserve', admin, claim_id=c1, reserve='1000.00')
        call('claims/flag_fraud', admin, claim_id=c1, flag=True)
        call('claims/pay', admin, claim_id=c1, amount='500.00')
        call('claims/settle', admin, claim_id=c1)
        call('claims/close', admin, claim_id=c1)
        c2 = call('claims/fnol', admin, policy_id=pol, loss_date=(today - datetime.timedelta(days=4)).isoformat(), description='Second loss')
        call('claims/deny', admin, claim_id=c2)
        call('claims/get', admin, claim_id=c1)
        call('claims/search', admin, status=None, fraud_only=False)
        # permission gates: a role without the permission must get 403, a role with it must not
        roles = dict((user, role) for user, role in dbtool.USERS)
        by_role = {}
        for user, role in dbtool.USERS:
            by_role.setdefault(role, user)
        dummy = {
            'customers/search': dict(text=None), 'policies/search': dict(status=None, text=None),
            'customers/create': dict(name='Gate ' + uuid.uuid4().hex[:8], email=None, phone=None, dob='1980-01-01'),
            'customers/update': dict(customer_id=999999999, email=None, phone=None),
            'customers/add_property': dict(customer_id=999999999, address='x', city='y', region='N1', year_built=1990, construction='BRICK', replacement_value='1000.00', flood_zone=False),
            'policies/quote': dict(property_id=999999999, sum_insured='1000.00', deductible='0.00', effective=today.isoformat()),
            'policies/bind': dict(policy_id=999999999), 'policies/activate': dict(policy_id=999999999),
            'claims/search': dict(status=None, fraud_only=False),
            'claims/fnol': dict(policy_id=999999999, loss_date=today.isoformat(), description='x'),
            'claims/pay': dict(claim_id=999999999, amount='1.00'),
        }
        for perm, rts in GATES.items():
            have = [r for r, ps in dbtool.PERMS.items() if perm in ps or perm == 'CUSTOMER_READ']
            lack = [r for r in dbtool.PERMS if r not in have]
            for route in rts:
                for role, expect_denied in [(have[0], False)] + ([(lack[0], True)] if lack else []):
                    tok = login(by_role[role])
                    st, body = w.post('/api/' + route, dummy[route], tok)
                    live['gate_checked'] += 1
                    if expect_denied and st != 403:
                        live['problems'].append('gate %s: role %s lacks it but %s answered HTTP %s' % (perm, role, route, st))
                    if not expect_denied and st == 403:
                        live['problems'].append('gate %s: role %s has it but %s answered 403' % (perm, role, route))
        login('demo05')                                      # restore login_keys from a normal login
    finally:
        srv.shutdown()
        srv.server_close()
        env.close()
    return live
