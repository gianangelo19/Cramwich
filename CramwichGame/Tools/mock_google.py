"""A stand-in Google for Cramwich's -cramwichaccounttest: OAuth sign-in (with a real PKCE check), token refresh and
revoke, and Gemini's streamGenerateContent answering each of the three passes from the game's own sample bank.
Accounts come from the login hint the test signs in with: deny@... refuses in the browser, beta@... gets a nearly spent
access token, expire@... has its sign-in ended at the first refresh. Pasted keys (x-goog-api-key) are accepted when they
start with "AQ.good" and refused otherwise. Nothing here talks to the real Google.

From CramwichGame/, in one terminal:
    python3 Tools/mock_google.py 47615 Content/Cramwich/Quiz/SampleBank.json Saved/mock_google.log
then launch the game with -game -cramwichaccounttest -cramwichaiini="$PWD/Tools/mock_google.ini"
"""
import base64, hashlib, json, re, secrets, sys, time, urllib.parse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

PORT = int(sys.argv[1])
BANK = json.load(open(sys.argv[2]))
LOG = open(sys.argv[3], "a", buffering=1)
CLIENT_ID, CLIENT_SECRET = "mock-client", "mock-secret"

codes = {}       # code -> {challenge, redirect_uri, email, scope}
access = {}      # access token -> (email, expires)
refresh = {}     # refresh token -> email
revoked = set()


def log(*a):
    LOG.write(time.strftime("%H:%M:%S ") + " ".join(str(x) for x in a) + "\n")


def b64url(b):
    return base64.urlsafe_b64encode(b).decode().rstrip("=")


def id_token(email):
    sub = str(int(hashlib.sha256(email.encode()).hexdigest()[:12], 16))
    claims = {"iss": "mock", "sub": sub, "email": email, "name": email.split("@")[0].title()}
    return b64url(b'{"alg":"none"}') + "." + b64url(json.dumps(claims).encode()) + ".c2ln"


def new_access(email, ttl):
    tok = "mock-access-%s-%s" % (email, secrets.token_hex(4))
    access[tok] = (email, time.time() + ttl)
    return tok


BAD_KEY = {"error": {"code": 400, "message": "API key not valid. Please pass a valid API key.", "status": "INVALID_ARGUMENT",
                     "details": [{"@type": "type.googleapis.com/google.rpc.ErrorInfo", "reason": "API_KEY_INVALID"}]}}


def key_ok(key):
    return key.startswith("AQ.good")


def mask(key):
    return key[:4] + "..." + key[-4:]


def questions_by_format():
    out = {}
    for q in BANK["questions"]:
        q = dict(q)
        fmt = q.pop("format")
        q.pop("id", None)
        out.setdefault(fmt, []).append(q)
    return out


def read_reply(email):
    topics = {}
    for q in BANK["questions"]:
        fact = q.get("statement") or q.get("question") or q.get("instruction")
        topics.setdefault(q["topic"], []).append({"statement": fact, "quote": q["quote"]})
    return {"title": "Notes of " + email, "subject": BANK.get("subject", ""), "summary": "Mock notes.",
            "topics": [{"name": n, "facts": f} for n, f in topics.items()]}


def check_reply(body):
    text = " ".join(p.get("text", "") for c in body.get("contents", []) for p in c.get("parts", []))
    m = re.search(r"<questions>\s*(.*?)\s*</questions>", text, re.S)
    ids = [q.get("id") for q in json.loads(m.group(1)).get("questions", [])] if m else []
    return {"verdicts": [{"id": i, "ok": True, "problem": "", "extra_accepted": []} for i in ids]}


class H(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def send(self, code, obj=None, headers=None, raw=None, ctype="application/json"):
        data = raw if raw is not None else json.dumps(obj or {}).encode()
        self.send_response(code)
        for k, v in (headers or {}).items():
            self.send_header(k, v)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def form(self):
        n = int(self.headers.get("Content-Length") or 0)
        return {k: v[0] for k, v in urllib.parse.parse_qs(self.rfile.read(n).decode(), keep_blank_values=True).items()}

    def do_GET(self):
        u = urllib.parse.urlparse(self.path)
        q = {k: v[0] for k, v in urllib.parse.parse_qs(u.query).items()}
        if u.path == "/auth":
            problems = []
            if q.get("client_id") != CLIENT_ID: problems.append("client_id")
            if not q.get("redirect_uri", "").startswith("http://127.0.0.1:"): problems.append("redirect_uri")
            if q.get("response_type") != "code": problems.append("response_type")
            if q.get("code_challenge_method") != "S256" or len(q.get("code_challenge", "")) != 43: problems.append("challenge")
            if "openid" not in q.get("scope", "").split() or q.get("access_type") != "offline": problems.append("scope/offline")
            if "consent" not in q.get("prompt", ""): problems.append("prompt")
            email = q.get("login_hint", "someone@example.test")
            log("auth", email, "problems=" + (",".join(problems) or "none"))
            sep = "&" if "?" in q.get("redirect_uri", "") else "?"
            if problems:
                return self.send(400, {"error": "invalid_request", "problems": problems})
            if email.startswith("deny"):
                loc = q["redirect_uri"] + sep + urllib.parse.urlencode({"error": "access_denied", "state": q["state"]})
            else:
                code = "4/0mock-" + secrets.token_urlsafe(12)
                codes[code] = {"challenge": q["code_challenge"], "redirect_uri": q["redirect_uri"], "email": email, "scope": q["scope"]}
                loc = q["redirect_uri"] + sep + urllib.parse.urlencode({"state": q["state"], "code": code, "scope": q["scope"]})
            return self.send(302, {}, {"Location": loc})
        if u.path.startswith("/v1beta/models"):
            key = self.headers.get("x-goog-api-key")
            if key is not None:
                log("key check", mask(key), "ok" if key_ok(key) else "refused")
                if not key_ok(key):
                    return self.send(400, BAD_KEY)
            return self.send(200, {"models": [{"name": "models/gemini-mock"}]})
        self.send(404, {"error": "not found"})

    def do_POST(self):
        u = urllib.parse.urlparse(self.path)
        if u.path == "/token":
            f = self.form()
            if f.get("client_id") != CLIENT_ID or f.get("client_secret") != CLIENT_SECRET:
                log("token bad client")
                return self.send(401, {"error": "invalid_client"})
            if f.get("grant_type") == "authorization_code":
                c = codes.pop(f.get("code", ""), None)
                if not c:
                    log("token unknown code")
                    return self.send(400, {"error": "invalid_grant", "error_description": "unknown code"})
                pkce = b64url(hashlib.sha256(f.get("code_verifier", "").encode()).digest()) == c["challenge"]
                same_uri = f.get("redirect_uri") == c["redirect_uri"]
                log("token exchange", c["email"], "pkce=%s redirect=%s" % (pkce, same_uri))
                if not pkce or not same_uri:
                    return self.send(400, {"error": "invalid_grant", "error_description": "PKCE or redirect mismatch"})
                email = c["email"]
                ttl = 70 if email.startswith(("beta", "expire")) else 3599
                rt = "1//mock-refresh-%s-%s" % (email, secrets.token_hex(4))
                refresh[rt] = email
                return self.send(200, {"access_token": new_access(email, ttl), "expires_in": ttl, "refresh_token": rt,
                                       "scope": c["scope"], "token_type": "Bearer", "id_token": id_token(email)})
            if f.get("grant_type") == "refresh_token":
                rt = f.get("refresh_token", "")
                email = refresh.get(rt)
                log("token refresh", email, "revoked" if rt in revoked else "")
                if not email or rt in revoked or email.startswith("expire"):
                    return self.send(400, {"error": "invalid_grant", "error_description": "Token has been expired or revoked."})
                return self.send(200, {"access_token": new_access(email, 3599), "expires_in": 3599, "scope": "openid", "token_type": "Bearer"})
            return self.send(400, {"error": "unsupported_grant_type"})
        if u.path == "/revoke":
            tok = self.form().get("token", "")
            revoked.add(tok)
            log("revoke", refresh.get(tok, "?"))
            return self.send(200, {})
        m = re.match(r"/v1beta/models/([^:]+):streamGenerateContent", u.path)
        if m:
            n = int(self.headers.get("Content-Length") or 0)
            body = json.loads(self.rfile.read(n) or b"{}")
            auth = self.headers.get("Authorization", "")
            key = self.headers.get("x-goog-api-key")
            tok = auth[7:] if auth.startswith("Bearer ") else ""
            who = access.get(tok)
            if key and not tok:
                # a pasted key instead of a sign-in
                if not key_ok(key):
                    log("gemini refused key", mask(key))
                    return self.send(400, BAD_KEY)
                who, key = ("key " + mask(key), time.time() + 3600), None
            props = body.get("generationConfig", {}).get("responseJsonSchema", {}).get("properties", {})
            kind = "read" if "topics" in props else "write" if "true_false" in props else "check" if "verdicts" in props else "?"
            log("gemini", kind, "bearer" if tok else "no-bearer", "key" if key else "no-key", who[0] if who else "unknown-token",
                "expired" if who and who[1] < time.time() else "")
            if not who or key:
                return self.send(401, {"error": {"code": 401, "message": "Request had invalid authentication credentials.", "status": "UNAUTHENTICATED"}})
            reply = read_reply(who[0]) if kind == "read" else questions_by_format() if kind == "write" else check_reply(body)
            chunk = {"candidates": [{"content": {"parts": [{"text": json.dumps(reply)}], "role": "model"}, "finishReason": "STOP"}],
                     "usageMetadata": {"promptTokenCount": 100, "candidatesTokenCount": 50}}
            return self.send(200, raw=("data: " + json.dumps(chunk) + "\r\n\r\n").encode(), ctype="text/event-stream")
        self.send(404, {"error": "not found"})


log("mock up on", PORT)
ThreadingHTTPServer(("127.0.0.1", PORT), H).serve_forever()
