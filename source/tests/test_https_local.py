#!/usr/bin/env python3
"""Only localhost TLS fixture; no real stations or Internet required."""
import http.server, pathlib, ssl, threading, subprocess, sys, struct, tempfile, time, socket
exe, bundle = map(lambda x: pathlib.Path(x).resolve(), sys.argv[1:3])
with tempfile.TemporaryDirectory() as td:
    d = pathlib.Path(td)
    def run(*a): subprocess.run(a, cwd=d, check=True, stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    for name in ('root','untrusted'):
        run("openssl","req","-x509","-newkey","rsa:2048","-nodes","-days","2","-subj",f"/CN=Test {name}","-keyout",f"{name}.key","-out",f"{name}.pem","-addext","basicConstraints=critical,CA:TRUE","-addext","keyUsage=critical,keyCertSign,cRLSign")
    for name,root in [('valid','root'),('bad','untrusted'),('expired','root')]:
        run("openssl","req","-newkey","rsa:2048","-nodes","-subj","/CN=localhost","-keyout",f"{name}.key","-out",f"{name}.csr")
        (d/"ext").write_text("subjectAltName=DNS:localhost\nbasicConstraints=critical,CA:FALSE\nextendedKeyUsage=serverAuth\n")
        run("openssl","x509","-req","-in",f"{name}.csr","-CA",f"{root}.pem","-CAkey",f"{root}.key","-CAcreateserial",*(("-not_before","20200101000000Z","-not_after","20200102000000Z") if name=="expired" else ("-days","1")),"-extfile","ext","-out",f"{name}.pem")
    run("openssl","x509","-in","root.pem","-outform","DER","-out","root.der")
    data=bundle.read_bytes(); root=(d/"root.der").read_bytes()
    # Add test CA to a temporary host-only copy, not packaged CA store.
    test_store=d/"ca-roots.bin"
    test_store.write_bytes(data[:4]+struct.pack(">H",int.from_bytes(data[4:6],"big")+1)+data[6:]+struct.pack(">H",len(root))+root)
    payload=bytes(i%251 for i in range(100000))
    class Handler(http.server.BaseHTTPRequestHandler):
        protocol_version="HTTP/1.1"
        def do_GET(self):
            if self.path=="/compressed":
                assert self.headers.get("Icy-MetaData")=="1"
                long_payload=bytes(i%251 for i in range(4*1024*1024+193))
                self.send_response(200);self.send_header("Content-Type","audio/mpeg")
                self.send_header("icy-metaint","113");self.send_header("Content-Length",str(len(long_payload)));self.end_headers()
                try:
                    for i in range(0,len(long_payload),8191):self.wfile.write(long_payload[i:i+8191])
                except (BrokenPipeError,ConnectionResetError,ssl.SSLError):pass
                return
            if self.path=="/receive-recovery":
                # Both TLS versions and plain HTTP stall after the initial
                # burst until a test-only server behavior changes on ICY=0.
                # This exercises recovery; it does not claim the real station
                # has the same metadata behavior.
                icy=self.headers.get("Icy-MetaData")
                if icy not in ("0","1"):self.send_error(400);return
                is_tls=isinstance(self.connection,ssl.SSLSocket)
                self.send_response(200);self.send_header("Content-Type","audio/mpeg")
                if icy=="1":self.send_header("icy-metaint","16000")
                self.send_header("Transfer-Encoding","chunked");self.end_headers()
                def chunk(data):
                    self.wfile.write(f"{len(data):x}\r\n".encode()+data+b"\r\n")
                    self.wfile.flush()
                try:
                    if icy=="1":
                        chunk(payload[:15799 if is_tls else 30066]);time.sleep(12);return
                    chunk(payload[:32000])
                    for i in range(32000,len(payload),4093):chunk(payload[i:i+4093])
                    self.wfile.write(b"0\r\n\r\n");self.wfile.flush()
                except (BrokenPipeError,ConnectionResetError,ssl.SSLError):pass
                return
            if self.headers.get("Icy-MetaData")!="1":
                self.send_error(400);return
            if self.path=="/legacy-http" and self.request_version!="HTTP/1.0":
                time.sleep(7);return
            if self.path=="/early-body":
                # Simulate the Vita trace: a complete initial burst, followed
                # by a silent connection only with the modern TLS profile.
                self.send_response(200);self.send_header("Content-Type","audio/mpeg")
                self.send_header("icy-metaint","113");self.send_header("Transfer-Encoding","chunked")
                self.end_headers()
                def chunk(data):
                    self.wfile.write(f"{len(data):x}\r\n".encode()+data+b"\r\n")
                    self.wfile.flush()
                try:
                    if self.connection.version()=="TLSv1.3":
                        chunk(payload[:15768]);time.sleep(7);return
                    for i in range(0,len(payload),4093):chunk(payload[i:i+4093])
                    self.wfile.write(b"0\r\n\r\n");self.wfile.flush()
                except (BrokenPipeError,ConnectionResetError,ssl.SSLError):pass
                return
            if self.path=="/stall" and getattr(self.server,"stall_headers",False):
                time.sleep(8)
                return
            if self.path in ("/redirect301","/upgrade","/bad-upgrade","/downgrade-after-upgrade"):
                self.send_response(301)
                self.send_header("Location",{
                    "/redirect301":"/audio",
                    "/upgrade":getattr(self.server,"upgrade",""),
                    "/bad-upgrade":getattr(self.server,"bad_upgrade",""),
                    "/downgrade-after-upgrade":getattr(self.server,"downgrade_upgrade",""),
                }[self.path])
                self.send_header("Content-Length","0");self.end_headers();return
            if self.path=="/unavailable":
                self.send_response(503);self.send_header("Content-Length","0");self.end_headers();return
            if self.path in ("/redirect","/downgrade","/loop"):
                self.send_response(302)
                self.send_header("Location",{"/redirect":"/audio","/downgrade":"http://localhost:1/audio","/loop":"/loop"}[self.path])
                self.send_header("Content-Length","0"); self.end_headers(); return
            if self.path=="/icy":
                self.wfile.write(f"ICY 200 OK\r\nContent-Type: audio/mpeg\r\nicy-metaint: 113\r\nContent-Length: {len(payload)}\r\nConnection: close\r\n\r\n".encode())
                self.close_connection=True
            else:
                self.send_response(200);self.send_header("Content-Type","audio/mpeg")
                self.send_header("icy-metaint","113")
                self.send_header("Content-Length",str(len(payload)));self.end_headers()
            try:
                for i in range(0,len(payload),4093): self.wfile.write(payload[i:i+4093])
            except (BrokenPipeError,ConnectionResetError,ssl.SSLError): pass
        def log_message(self,*a): pass
    def server(cert,version,max_version=None):
        s=http.server.ThreadingHTTPServer(("127.0.0.1",0),Handler)
        ctx=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);ctx.minimum_version=version;ctx.maximum_version=max_version or version
        ctx.load_cert_chain(str(d/f"{cert}.pem"),str(d/f"{cert}.key"))
        s.socket=ctx.wrap_socket(s.socket,server_side=True)
        threading.Thread(target=s.serve_forever,daemon=True).start();return s
    class StallFirstServer(http.server.ThreadingHTTPServer):
        # Simulate a server accepting TCP then ignoring the first ClientHello.
        # A second connection negotiates normally. No real network needed.
        def get_request(self):
            conn,addr=super().get_request()
            self.connections+=1
            if self.connections==self.stall_at:
                self.stalled=True
                def hold():
                    try: time.sleep(12)
                    finally: conn.close()
                threading.Thread(target=hold,daemon=True).start()
                raise OSError("fixture first TLS handshake stall")
            return self.ctx.wrap_socket(conn,server_side=True),addr
    def stalled_server(cert,version=ssl.TLSVersion.TLSv1_2,stall_at=1,bind=("127.0.0.1",0)):
        s=StallFirstServer(bind,Handler);s.stalled=False;s.connections=0;s.stall_at=stall_at
        ctx=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);ctx.minimum_version=ctx.maximum_version=version
        ctx.load_cert_chain(str(d/f"{cert}.pem"),str(d/f"{cert}.key"));s.ctx=ctx
        threading.Thread(target=s.serve_forever,daemon=True).start();return s
    def test(s,path,mode,host="localhost"):
        subprocess.run([str(exe),f"https://{host}:{s.server_port}{path}",mode],cwd=d,check=True,timeout=30)
    if len(sys.argv)>3 and sys.argv[3]=="compressed":
        https_server=server("valid",ssl.TLSVersion.TLSv1_2,ssl.TLSVersion.TLSv1_3)
        http_server=http.server.ThreadingHTTPServer(("127.0.0.1",0),Handler)
        threading.Thread(target=http_server.serve_forever,daemon=True).start()
        for scheme,s in (("https",https_server),("http",http_server)):
            subprocess.run([str(exe),f"{scheme}://localhost:{s.server_port}/compressed"],cwd=d,check=True,timeout=45)
        for s in (https_server,http_server):s.shutdown();s.server_close()
        sys.exit(0)
    if len(sys.argv)>3 and sys.argv[3]=="segment":
        https=server("valid",ssl.TLSVersion.TLSv1_2,ssl.TLSVersion.TLSv1_3)
        http=http.server.ThreadingHTTPServer(("127.0.0.1",0),Handler)
        threading.Thread(target=http.serve_forever,daemon=True).start()
        for scheme,s in (("https",https),("http",http)):
            subprocess.run([str(exe),f"{scheme}://localhost:{s.server_port}/audio","segment-profile"],cwd=d,check=True,timeout=30)
        stall=stalled_server("valid")
        test(stall,"/audio","segment-handshake")
        for s in (https,http,stall):s.shutdown();s.server_close()
        print("PASS: optional MSS policy and simulated handshake recovery (not a real MTU failure)")
        sys.exit(0)
    if len(sys.argv)>3 and sys.argv[3]=="receive":
        https=server("valid",ssl.TLSVersion.TLSv1_2,ssl.TLSVersion.TLSv1_3)
        http=http.server.ThreadingHTTPServer(("127.0.0.1",0),Handler)
        threading.Thread(target=http.serve_forever,daemon=True).start()
        jobs=[subprocess.Popen([str(exe),f"{scheme}://localhost:{s.server_port}/receive-recovery","receive-recovery"],cwd=d) for scheme,s in (("https",https),("http",http))]
        assert all(j.wait(timeout=30)==0 for j in jobs)
        for s in (https,http):s.shutdown();s.server_close()
        print("PASS: HTTP and HTTPS recovery fixture")
        sys.exit(0)
    if len(sys.argv)>3 and sys.argv[3]=="http":
        good=http.server.ThreadingHTTPServer(("127.0.0.1",0),Handler)
        port=good.server_port
        tls_good=server("valid",ssl.TLSVersion.TLSv1_3)
        tls_bad=server("bad",ssl.TLSVersion.TLSv1_2)
        good.upgrade=f"https://localhost:{tls_good.server_port}/audio"
        good.bad_upgrade=f"https://localhost:{tls_bad.server_port}/audio"
        good.downgrade_upgrade=f"https://localhost:{tls_good.server_port}/downgrade"
        threading.Thread(target=good.serve_forever,daemon=True).start()
        origin=f"http://localhost:{port}"
        def plain(mode):
            subprocess.run([str(exe),origin,mode],cwd=d,check=True,timeout=30)
        plain("cache")
        plain("legacy-http")
        plain("cold-failover")
        plain("upgrade")
        alternate=http.server.ThreadingHTTPServer(("127.0.0.2",port),Handler)
        alternate.stall_headers=True
        threading.Thread(target=alternate.serve_forever,daemon=True).start()
        plain("warm-failover")
        good.stall_headers=True
        plain("cancel")
        for s in (good,alternate,tls_good,tls_bad):
            s.shutdown();s.server_close()
        print("PASS: HTTP 200/ICY/301, bounded fresh DNS after connect failure and header stall, 503 isolation, HTTPS upgrade and trust checks, cancellation")
        sys.exit(0)
    if len(sys.argv)>3 and sys.argv[3]=="endpoints":
        good=server("valid",ssl.TLSVersion.TLSv1_3)
        origin=f"https://localhost:{good.server_port}"
        subprocess.run([str(exe),origin,"cache"],cwd=d,check=True,timeout=25)
        alternative=stalled_server("valid",ssl.TLSVersion.TLSv1_3,stall_at=2,bind=("127.0.0.2",good.server_port))
        subprocess.run([str(exe),origin,"failover"],cwd=d,check=True,timeout=30)
        alternative.shutdown();alternative.server_close();good.shutdown();good.server_close()
        sys.exit(0)
    recovery=server("valid",ssl.TLSVersion.TLSv1_2,ssl.TLSVersion.TLSv1_3)
    test(recovery,"/early-body","early-body")
    recovery.shutdown();recovery.server_close()
    for version in (ssl.TLSVersion.TLSv1_2,ssl.TLSVersion.TLSv1_3):
        server_good=server("valid",version)
        for path,mode,host in [("/unavailable","retry","localhost"),("/audio","ok12" if version==ssl.TLSVersion.TLSv1_2 else "ok13","localhost"),("/redirect","ok","localhost"),("/icy","ok","localhost"),("/audio","stop","localhost"),("/audio","reject","127.0.0.1"),("/downgrade","reject","localhost"),("/loop","reject","localhost")]:
            test(server_good,path,mode,host)
        server_good.shutdown()
    server_bad=server("bad",ssl.TLSVersion.TLSv1_2)
    test(server_bad,"/audio","reject")
    server_bad.shutdown()
    server_expired=server("expired",ssl.TLSVersion.TLSv1_2)
    test(server_expired,"/audio","reject")
    server_expired.shutdown()
    # Reserve but do not listen on a loopback TCP port; no external network.
    with socket.socket(socket.AF_INET,socket.SOCK_STREAM) as refused:
        refused.bind(("127.0.0.1",0))
        subprocess.run([str(exe),f"https://127.0.0.1:{refused.getsockname()[1]}/audio","retry-connect"],cwd=d,check=True,timeout=30)
    for cert,mode in [("valid","fallback-cache"),("bad","fallback-reject"),("valid","cancel-handshake")]:
        s=stalled_server(cert)
        test(s,"/audio",mode)
        s.shutdown();s.server_close()
    s=stalled_server("valid",ssl.TLSVersion.TLSv1_3)
    test(s,"/audio","fallback-protocol")
    s.shutdown();s.server_close()
    s=stalled_server("valid",ssl.TLSVersion.TLSv1_3,stall_at=2)
    test(s,"/audio","fresh-round")
    s.shutdown();s.server_close()
    print("PASS: TLS 1.2/1.3, CA chain, hostname, expiry, rejection, redirects, pause/read, cancel, connection failure telemetry, bounded handshake fallback, cached verified profile and strict rejection after fallback")
