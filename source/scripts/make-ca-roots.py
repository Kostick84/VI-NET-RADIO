#!/usr/bin/env python3
"""Convert the pinned Mozilla PEM bundle to a length-prefixed DER store."""
import base64, hashlib, pathlib, re, struct, sys
source = pathlib.Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(source).hexdigest() == "e356a5219f234da64b8589947e3a6f1ed9fc0906358c8d354d804bf3c0ff2f12"
certs = [base64.b64decode(re.sub(rb"\s", b"", s), validate=True)
         for s in re.findall(rb"-----BEGIN CERTIFICATE-----\s*(.*?)-----END CERTIFICATE-----",source,re.S)]
assert 100 <= len(certs) <= 200 and all(0 < len(c) <= 4096 for c in certs)
pathlib.Path(sys.argv[2]).write_bytes(b"VCA1" + struct.pack(">H", len(certs)) +
                                     b"".join(struct.pack(">H",len(c))+c for c in certs))
print(f"{len(certs)} roots, {sum(map(len,certs))} DER bytes")
