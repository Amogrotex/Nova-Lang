#!/usr/bin/env python3
"""Exercise bundled HTTP helpers against a local server, without the Internet."""
import os
from pathlib import Path
import subprocess
import tempfile
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

ROOT = Path(__file__).resolve().parent.parent
seen_paths = []


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *_):
        pass

    def do_GET(self):
        seen_paths.append(self.path)
        if self.path == "/redirect":
            self.send_response(302)
            self.send_header("Location", "/final")
            self.send_header("X-Old", "discard")
            self.end_headers()
            return
        if self.path == "/blocked-redirect":
            self.send_response(302)
            self.send_header("Location", "file:///etc/passwd")
            self.end_headers()
            return
        if self.path == "/missing":
            self.send_response(404)
            self.end_headers()
            self.wfile.write(b"missing")
            return
        self.send_response(200)
        self.send_header("X-Final", "yes")
        self.end_headers()
        self.wfile.write(b"hello\x00world")

    def do_POST(self):
        seen_paths.append(self.path)
        data = self.rfile.read(int(self.headers["Content-Length"]))
        self.send_response(201)
        self.send_header("X-Echo", self.headers.get("X-Test", ""))
        self.end_headers()
        self.wfile.write(data)


PROGRAM = r'''import "requests";
let base = args()[2];
let r = get(base + "/redirect", nil, 5);
assert(r.status == 200 and r.ok);
assert(r.body == "hello" + char_from(0) + "world");
assert(r.headers["x-final"] == "yes" and r.headers["x-old"] == nil);
let body = "quote ' and $()" + char_from(0) + "tail";
let p = post(base + "/post", body, {"X-Test": "it's safe"}, 5);
assert(p.status == 201 and p.ok and p.body == body);
assert(p.headers["x-echo"] == "it's safe");
let missing = get(base + "/missing", nil, 5);
assert(missing.status == 404 and !missing.ok and missing.body == "missing");
let blocked = get(base + "/blocked-redirect", nil, 5);
assert(blocked.status == 0 and !blocked.ok);
let glob = get(base + "/items/{one,two}", nil, 5);
assert(glob.status == 200);
let literal = get(base + "/literal?x=$(touch${IFS}" + args()[3] + ")", nil, 5);
assert(literal.status == 200);
print("local HTTP integration: ok");
'''

server = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
thread = threading.Thread(target=server.serve_forever, daemon=True)
thread.start()
try:
    with tempfile.TemporaryDirectory(prefix="nova-http-test-") as temp:
        program = Path(temp) / "http_test.nv"
        program.write_text(PROGRAM)
        # curl's first-argument -q must prevent user configuration from
        # silently writing response data to a different output path.
        (Path(temp) / ".curlrc").write_text('output = "' + str(Path(temp) / "curlrc-output") + '"\n')
        env = dict(os.environ, HOME=temp, CURL_HOME=temp,
                   NO_PROXY="127.0.0.1,localhost", no_proxy="127.0.0.1,localhost")
        result = subprocess.run([str(ROOT / "nova"), str(program), f"http://127.0.0.1:{server.server_port}", str(Path(temp) / "injected")],
                                cwd=ROOT, text=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                timeout=30, env=env)
        assert result.returncode == 0, (result.stdout, result.stderr)
        assert "local HTTP integration: ok" in result.stdout
        assert seen_paths[:6] == ["/redirect", "/final", "/post", "/missing", "/blocked-redirect", "/items/{one,two}"], seen_paths
        assert len(seen_paths) == 7 and seen_paths[-1].startswith("/literal?x=$(touch${IFS}"), seen_paths
        assert not (Path(temp) / "injected").exists()
        assert not (Path(temp) / "curlrc-output").exists()
finally:
    server.shutdown()
    server.server_close()
    thread.join()
print("requests local integration: ok")
