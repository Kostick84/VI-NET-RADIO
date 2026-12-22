from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import os, threading, time, subprocess, sys
class Handler(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    count = 0
    def do_GET(self):
        Handler.count += 1
        first = Handler.count == 1
        payload = b'A'*81920 if first else b'B'*49152
        self.send_response(200)
        self.send_header('Content-Type','audio/mpeg')
        self.send_header('icy-metaint','113' if first else '17')
        self.send_header('Content-Length',str(len(payload)+(4096 if first else 0)))
        self.send_header('Connection','close')
        self.end_headers()
        self.wfile.write(payload);self.wfile.flush()
        if first: time.sleep(.65)
        self.close_connection=True
    def log_message(self,*_): pass
with ThreadingHTTPServer(('127.0.0.1',0),Handler) as server:
    threading.Thread(target=server.serve_forever,daemon=True).start()
    env=dict(os.environ,NO_PROXY='127.0.0.1',no_proxy='127.0.0.1',ASAN_OPTIONS='detect_leaks=0')
    subprocess.run([sys.argv[1],f'http://127.0.0.1:{server.server_port}/radio'],env=env,check=True,timeout=30)
    assert Handler.count==2
