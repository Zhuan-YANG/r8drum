"""A small driver for Chrome without its window (DevTools protocol over a WebSocket). Standard library only.
    with Chrome() as c: c.open('http://..'); c.js('1 + 1'); c.shot('a.png'); c.click(x, y)"""
import base64, json, os, shutil, socket, struct, subprocess, tempfile, time, urllib.request
BIN = os.environ.get('CHROME', '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome')

class Chrome:
    def __init__(self, w=1440, h=900, scale=1, args=()):
        self.dir = tempfile.mkdtemp(prefix='r8chrome'); self.w, self.h, self.scale = w, h, scale; self.n = 0; self.log = []
        self.p = subprocess.Popen([BIN, '--headless=new', '--remote-debugging-port=0', f'--user-data-dir={self.dir}', '--no-first-run', '--no-default-browser-check', '--disable-extensions', '--mute-audio',
                                   '--autoplay-policy=no-user-gesture-required', '--use-angle=metal', '--enable-gpu', '--disable-background-timer-throttling', '--disable-renderer-backgrounding', *args, 'about:blank'],
                                  stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        f = os.path.join(self.dir, 'DevToolsActivePort')
        for _ in range(200):
            if os.path.exists(f) and len(open(f).read().split()) > 1: break
            time.sleep(0.05)
        port = int(open(f).read().split()[0])
        page = next(t for t in json.load(urllib.request.urlopen(f'http://127.0.0.1:{port}/json')) if t['type'] == 'page')
        path = page['webSocketDebuggerUrl'].split(str(port), 1)[1]
        self.s = socket.create_connection(('127.0.0.1', port)); self.s.settimeout(60)
        self.s.sendall(f'GET {path} HTTP/1.1\r\nHost: 127.0.0.1:{port}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: {base64.b64encode(os.urandom(16)).decode()}\r\nSec-WebSocket-Version: 13\r\n\r\n'.encode())
        self.buf = b''
        while b'\r\n\r\n' not in self.buf: self.buf += self.s.recv(4096)
        self.buf = self.buf.split(b'\r\n\r\n', 1)[1]
        for d in ('Page', 'Runtime', 'Log', 'Network'): self.cmd(d + '.enable')
        self.size(w, h, scale)
    def size(self, w, h, scale=1): self.cmd('Emulation.setDeviceMetricsOverride', width=w, height=h, deviceScaleFactor=scale, mobile=False)
    def __enter__(self): return self
    def __exit__(self, *a):
        self.p.terminate()
        try: self.p.wait(5)
        except subprocess.TimeoutExpired: self.p.kill(); self.p.wait()
        shutil.rmtree(self.dir, ignore_errors=True)
    def _read(self, n):
        while len(self.buf) < n:
            d = self.s.recv(1 << 16)
            if not d: raise EOFError('Chrome has gone')
            self.buf += d
        r, self.buf = self.buf[:n], self.buf[n:]; return r
    def _recv(self):
        out = b''
        while True:
            a, b = self._read(2); n = b & 127
            if n == 126: n = struct.unpack('>H', self._read(2))[0]
            elif n == 127: n = struct.unpack('>Q', self._read(8))[0]
            out += self._read(n)
            if a & 128: return json.loads(out)
    def cmd(self, method, **params):
        self.n += 1; d = json.dumps({'id': self.n, 'method': method, 'params': params}).encode(); m = os.urandom(4)
        h = bytes([0x81]) + (bytes([128 | len(d)]) if len(d) < 126 else bytes([128 | 126]) + struct.pack('>H', len(d)) if len(d) < 65536 else bytes([128 | 127]) + struct.pack('>Q', len(d)))
        self.s.sendall(h + m + bytes(c ^ m[i & 3] for i, c in enumerate(d)))
        while True:
            r = self._recv()
            if r.get('id') == self.n:
                if 'error' in r: raise RuntimeError(method + ': ' + r['error']['message'])
                return r['result']
            self._event(r)
    def _event(self, r):
        p = r.get('params', {}); m = r.get('method')
        if m == 'Runtime.exceptionThrown': self.log.append('EXCEPTION ' + (p['exceptionDetails'].get('exception', {}).get('description') or p['exceptionDetails']['text']))
        elif m == 'Runtime.consoleAPICalled' and p['type'] in ('error', 'warning', 'assert'): self.log.append(p['type'] + ' ' + ' '.join(str(a.get('value', a.get('description', ''))) for a in p['args']))
        elif m == 'Log.entryAdded' and p['entry']['level'] in ('error', 'warning'): self.log.append(p['entry']['level'] + ' ' + p['entry']['text'] + ' ' + p['entry'].get('url', ''))
        elif m == 'Network.requestWillBeSent': self.urls = getattr(self, 'urls', []) + [p['request']['url']]
    def open(self, url): self.cmd('Page.navigate', url=url); self.until('document.readyState === "complete"')
    def js(self, code):
        r = self.cmd('Runtime.evaluate', expression=code, awaitPromise=True, returnByValue=True, userGesture=True)
        if 'exceptionDetails' in r: raise RuntimeError(r['exceptionDetails'].get('exception', {}).get('description') or r['exceptionDetails']['text'])
        return r['result'].get('value')
    def until(self, code, sec=15):
        end = time.time() + sec
        while not self.js(code):
            if time.time() > end: raise TimeoutError(code + '\n' + '\n'.join(self.log))
            time.sleep(0.03)
    def sleep(self, s): self.js(f'new Promise(f => setTimeout(f, {int(s * 1000)}))')
    def shot(self, path, clip=None):
        k = {'clip': dict(x=clip[0], y=clip[1], width=clip[2], height=clip[3], scale=1)} if clip else {}
        open(path, 'wb').write(base64.b64decode(self.cmd('Page.captureScreenshot', format='png', **k)['data']))
    def mouse(self, kind, x, y, button='left', **k): self.cmd('Input.dispatchMouseEvent', type={'down': 'mousePressed', 'up': 'mouseReleased', 'move': 'mouseMoved', 'wheel': 'mouseWheel'}[kind], x=x, y=y, button='none' if kind in ('move', 'wheel') else button, clickCount=1, **k)
    def click(self, x, y, button='left'): self.mouse('move', x, y); self.mouse('down', x, y, button); self.sleep(0.05); self.mouse('up', x, y, button)
    def key(self, code, down): self.cmd('Input.dispatchKeyEvent', type='rawKeyDown' if down else 'keyUp', code=code, key=code.replace('Key', '').replace('Digit', '').lower())
