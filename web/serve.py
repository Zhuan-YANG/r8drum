#!/usr/bin/env python3
"""Show the browser version on this computer: python3 web/serve.py [port]   ->  http://localhost:8008
Any web server will do instead; this one sets the right types, forbids caching and serves nothing outside web/. Standard library only."""
import http.server, os, sys
ROOT = os.path.abspath(os.environ.get('SITE') or os.path.dirname(os.path.abspath(__file__)))           # SITE=web/out/site: what web/dist.sh made

class H(http.server.SimpleHTTPRequestHandler):
    extensions_map = {**http.server.SimpleHTTPRequestHandler.extensions_map, '.js': 'text/javascript', '.mjs': 'text/javascript', '.wasm': 'application/wasm', '.json': 'application/json'}
    def __init__(self, *a, **k): super().__init__(*a, directory=ROOT, **k)
    def end_headers(self): self.send_header('Cache-Control', 'no-store'); super().end_headers()
    def log_message(self, f, *a):
        if len(a) > 1 and str(a[1]) >= '400': super().log_message(f, *a)

def server(port): return http.server.ThreadingHTTPServer(('127.0.0.1', port), H)
if __name__ == '__main__':
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8008
    if not os.path.exists(os.path.join(ROOT, 'out', 'drum.wasm')): sys.exit('build first: web/build.sh')
    print(f'http://localhost:{port}   (Ctrl-C ends it)\nFrom this computer the page keeps nothing, so every visit is a first one; ?keep keeps, as the published page does', flush=True)
    try: server(port).serve_forever()
    except KeyboardInterrupt: pass
