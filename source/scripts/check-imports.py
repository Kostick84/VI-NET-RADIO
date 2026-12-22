#!/usr/bin/env python3
"""Match ARM ELF VitaSDK function stubs to library/function NID pairs in a 3.60 SDK database."""
import argparse, collections, re, struct
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument("elf",type=Path)
p.add_argument("db",type=Path)
args=p.parse_args()
e=args.elf.read_bytes()
if e[:6]!=b"\x7fELF\x01\x01" or struct.unpack_from("<H",e,18)[0]!=40:
    raise ValueError("Expected a little-endian 32-bit ARM ELF")
shoff=struct.unpack_from("<I",e,32)[0]
shentsize,shnum,shname=struct.unpack_from("<HHH",e,46)
ss=[struct.unpack_from("<10I",e,shoff+i*shentsize) for i in range(shnum)]
names=e[ss[shname][4]:ss[shname][4]+ss[shname][5]]
db=collections.defaultdict(dict)
for path in args.db.glob("*.yml"):
    lib=None
    for line in path.read_text(encoding="utf-8").splitlines():
        m=re.match(r"^        nid: (0x[0-9a-fA-F]+)",line)
        if m: lib=int(m.group(1),16)
        m=re.match(r"^          (\w+): (0x[0-9a-fA-F]+)",line)
        if m and lib is not None: db[lib][int(m.group(2),16)]=m.group(1)
count=0
for s in ss:
    name=names[s[0]:names.index(b"\0",s[0])].decode()
    if not name.startswith(".vitalink.fstubs."): continue
    if s[5]%16: raise ValueError("Unexpected SDK stub format")
    for off in range(s[4],s[4]+s[5],16):
        _,lib,fn,_=struct.unpack_from("<4I",e,off)
        match=db.get(lib,{}).get(fn)
        if (lib,fn)==(0xB2B67326,0xE853ABCB): match="taiLoadStartModuleForPidForUser (taiHEN, not firmware)"
        if not match: raise ValueError(f"Missing NID from the database: {name} {lib:#x} {fn:#x}")
        print(f"{lib:08x} {fn:08x} {match}")
        count+=1
if count==0: raise ValueError("No function stubs found")
print(f"PASS: {count} function/library pairs found in SDK database; not a firmware runtime test.")
