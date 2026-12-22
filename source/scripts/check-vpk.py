#!/usr/bin/env python3
"""Validate a diagnostic VPK without modifying the archive; stdlib only."""
import argparse, hashlib, struct, zipfile, zlib
from pathlib import Path
import xml.etree.ElementTree as ET

BASE = "sce_sys/livearea/contents/"
PNG_SIZES = {
    "sce_sys/icon0.png": (128, 128),
    BASE + "bg0.png": (840, 500),
    BASE + "startup.png": (280, 158),
}
EXPECTED = {"eboot.bin", "sce_sys/param.sfo", BASE+"template.xml", *PNG_SIZES}

def require(cond, msg):
    if not cond:
        raise ValueError(msg)

def sfo_parse(data):
    require(len(data) >= 20, "SFO is too short")
    magic, version, keys, values, count = struct.unpack_from("<4s4I", data)
    require(magic == b"\0PSF" and version == 0x101, "Invalid SFO signature/version")
    require(20+count*16 <= keys <= values <= len(data), "Invalid SFO table bounds")
    fields = {}
    for i in range(count):
        ko, typ, size, cap, off = struct.unpack_from("<HHIII", data, 20+i*16)
        kpos = keys + ko
        require(keys <= kpos < values, "SFO key outside bounds")
        end = data.find(b"\0", kpos, values)
        require(end != -1, "Unterminated SFO key")
        key = data[kpos:end].decode("ascii")
        require(key not in fields and 0 < size <= cap and values+off+cap <= len(data),
                "Invalid SFO value bounds")
        val = data[values+off:values+off+size]
        if typ == 0x204:
            require(val.endswith(b"\0"), "Unterminated SFO string")
            fields[key] = val[:-1].decode("utf-8")
        elif typ == 0x404:
            require(size == 4, "Invalid SFO integer")
            fields[key] = struct.unpack("<I",val)[0]
        else:
            fields[key] = val.hex()
    return fields

def png_check(data, dims):
    require(data[:8] == b"\x89PNG\r\n\x1a\n", "Bad PNG signature")
    off = 8
    seen = []
    while off < len(data):
        require(off+12 <= len(data), "Truncated PNG chunk")
        size, kind = struct.unpack_from(">I4s",data,off)
        pos = off+8
        end = pos+size
        require(end+4 <= len(data), "Invalid PNG chunk length")
        require(zlib.crc32(data[off+4:end]) & 0xffffffff ==
                struct.unpack_from(">I",data,end)[0], "PNG CRC mismatch")
        if kind == b"IHDR":
            require(size == 13,"Invalid IHDR")
            w,h,depth,ctype,comp,fil,inter = struct.unpack_from(">IIBBBBB",data,pos)
            require((w,h)==dims and depth==8 and ctype==3 and
                    (comp,fil,inter)==(0,0,0),"Unexpected PNG size/type")
        seen.append(kind)
        off = end+4
        if kind == b"IEND": break
    require(off == len(data) and seen[0]==b"IHDR" and b"PLTE" in seen
            and b"IDAT" in seen and seen[-1]==b"IEND","PNG structure invalid")

def self_profile(e, system, boot_override=None):
    # vita-make-fself layout: offsets to app info, ELF, program headers,
    # segment info and control records. No changes to the input SELF.
    app, elf, ph, _, sec, _, ctrl, ctrl_len = struct.unpack_from("<8Q", e, 0x38)
    expected_auth = 0x2f00000000000001 if system else 0x2f00000000000002
    require(struct.unpack_from("<Q", e, app)[0] == expected_auth, "Unexpected SELF authid")
    require(ctrl + ctrl_len <= len(e), "SELF control info bounds")
    records = {}
    off = ctrl
    while off < ctrl + ctrl_len:
        typ, size, more = struct.unpack_from("<IIQ", e, off)
        require(size >= 16 and off + size <= ctrl + ctrl_len and typ not in records,
                "Invalid SELF control record")
        records[typ] = e[off + 16:off + size]
        off += size
        require(bool(more) == (off < ctrl + ctrl_len), "Invalid control chain")
    boot = struct.unpack_from("<4I", records[6])
    require(boot == (boot_override if boot_override else (1, 14, 0, 8192) if system else (1, 0, 0, 0)),
            "Unexpected SELF boot parameters")
    print(f"SELF authid={expected_auth:#018x}, boot={boot}")
    if not system:
        return
    require(e[elf:elf+6] == b"\x7fELF\x01\x01", "Invalid embedded ELF")
    entry = struct.unpack_from("<I", e, elf+24)[0]
    n = struct.unpack_from("<H", e, elf+44)[0]
    require(1 <= n <= 16, "Invalid segment count")
    segments = []
    for i in range(n):
        typ, _, va, _, filesz, _, _, _ = struct.unpack_from("<8I", e, ph+i*32)
        so, sl, compression, encryption = struct.unpack_from("<4Q", e, sec+i*32)
        require(so+sl <= len(e) and encryption == 2 and compression in (1, 2),
                "Unexpected segment metadata")
        data = zlib.decompress(e[so:so+sl]) if compression == 2 else e[so:so+sl]
        require(len(data) == filesz, "Segment length mismatch")
        if typ == 1:
            segments.append((va, data))
    # vita-elf-create emits the 0x5c-byte module info before process params.
    # The entry encodes the offset within load segment 0 for this build.
    require(entry >> 30 == 0, "Unexpected module info segment")
    params = struct.unpack_from("<13I", segments[0][1], entry+0x5c)
    require(params[:3] == (0x34, 0x32505350, 6), "Unexpected process params format")
    def read_u32(pointer):
        for va, data in segments:
            if va <= pointer <= va+len(data)-4:
                return struct.unpack_from("<I", data, pointer-va)[0]
        raise ValueError("Process parameter pointer outside loaded data")
    priority, stack, affinity = (read_u32(params[i]) for i in (5, 6, 10))
    require((priority, stack, affinity) == (0x10000100, 0x10000, 0x80000),
            "Incorrect system thread parameters")
    print(f"Process priority={priority:#x}, stack={stack}, affinity={affinity:#x}")

def validate(path, system=False, bg_probe=False, bg_tls=False, bg_continuous=False, bg_metadata=False, bg_reconnect=False, bg_adaptive=False, bg_compat=False, bg_power=False, bg_adoption=False, bg_local_adoption=False, bg_repeat_adoption=False, bg_owner_exit=False, bg_groups=False, bg_ime=False, bg_tls_recovery=False, bg_ui_060=False,bg_ui_061=False,bg_ui_062=False,bg_ui_063=False,bg_ui_064=False,bg_ui_065=False,bg_ui_066=False,bg_ui_067=False,bg_ui_068=False,bg_ui_069=False,bg_ui_0610=False,bg_ui_0611=False,bg_ui_0612=False,version_0615=False,version_0616=False,version_0617=False,version_0618=False,version_0619=False,version_0620=False,version_0621=False,version_0622=False,version_0623=False,version_100=False):
    if version_100: version_0623=True
    if bg_ui_0612: bg_ui_0611=True
    if bg_ui_0611: bg_ui_0610=True
    if bg_ui_0610: bg_ui_069=True
    if bg_ui_069: bg_ui_068=True
    if bg_ui_068: bg_ui_067=True
    if bg_ui_067: bg_ui_066=True
    if bg_ui_066: bg_ui_065=True
    if bg_ui_065: bg_ui_064=True
    if bg_ui_064: bg_ui_063=True
    if bg_ui_063: bg_ui_062=True
    if bg_ui_062: bg_ui_061=True
    if bg_ui_061: bg_ui_060=True
    if bg_ui_060: bg_tls_recovery=True
    if bg_tls_recovery: bg_ime=True
    if bg_ime: bg_groups=True
    if bg_groups: bg_owner_exit=True
    if bg_owner_exit: bg_repeat_adoption=True
    if bg_repeat_adoption: bg_local_adoption=True
    if bg_local_adoption: bg_adoption=True
    if bg_adoption: bg_power=True
    if bg_power: bg_compat=True
    if bg_compat: bg_adaptive=True
    if bg_adaptive: bg_reconnect=True
    if bg_reconnect: bg_metadata=True
    if bg_metadata: bg_continuous=True
    if bg_continuous: bg_tls=True
    if bg_tls: bg_probe=True
    ver="01.00" if version_100 else "00.85" if version_0623 else "00.84" if version_0622 else "00.83" if version_0621 else "00.82" if version_0620 else "00.81" if version_0619 else "00.80" if version_0618 else "00.79" if version_0617 else "00.78" if version_0616 else "00.77" if version_0615 else "00.76" if bg_ui_0612 else "00.74" if bg_ui_0611 else "00.73" if bg_ui_0610 else "00.72" if bg_ui_069 else "00.71" if bg_ui_068 else "00.70" if bg_ui_067 else "00.69" if bg_ui_066 else "00.68" if bg_ui_065 else "00.67" if bg_ui_064 else "00.66" if bg_ui_063 else "00.65" if bg_ui_062 else "00.64" if bg_ui_061 else "00.63" if bg_ui_060 else "00.62" if bg_tls_recovery else "00.61" if bg_ime else "00.60" if bg_groups else "00.54" if bg_owner_exit else "00.53" if bg_repeat_adoption else "00.52" if bg_local_adoption else "00.51" if bg_adoption else "00.50" if bg_power else "00.49" if bg_compat else "00.48" if bg_adaptive else "00.47" if bg_reconnect else "00.46" if bg_metadata else "00.45" if bg_continuous else "00.44" if bg_tls else "00.43"
    with zipfile.ZipFile(path) as z:
        names = z.namelist()
        require(len(names)==len(set(names)),"Duplicate ZIP path")
        require(set(names)==(EXPECTED | ({'licenses/VI_NET_RADIO_MIT.txt', 'licenses/FFMPEG_LICENSE.md', 'licenses/THIRD_PARTY_NOTICES.md', 'licenses/COPYING.NEWLIB.txt', 'licenses/GCC_COPYING3.txt', 'licenses/GCC_COPYING.RUNTIME.txt', 'licenses/MINIMP3_CC0.txt', 'licenses/VITA_HEADERS_LICENSE.txt', 'licenses/FFMPEG_COPYING.LGPLv2.1.txt'} if version_100 else set()) | ({"vinet_quickcontrol.suprx","stop.png","licenses/QUICK_CONTROL_GPL-3.0.txt","licenses/QUICK_CONTROL_NOTICE.txt","licenses/QUICK_CONTROL_APACHE-2.0.txt"} if (version_0622 or version_0623) else set()) | {"eboot2.bin","sce_sys/param2.sfo","default_playlist.m3u"} | (set() if bg_ui_060 else {"diagnostic.mp3","diagnostic.aac"}) | ({"record_radio.m3u"} if bg_groups else set()) | ({"dfm_radio.m3u"} if bg_ui_068 else set()) | ({"custom_default.m3u"} if bg_ui_0612 else set()) | ({"ca-roots.bin","licenses/CURL_COPYING.txt","licenses/MBEDTLS_LICENSE.txt","licenses/CA_ROOTS_NOTICE.txt"} if bg_tls else set()) | ({"licenses/LIBERATION_FONT_OFL.txt"} if bg_ui_060 else set()) if bg_probe else EXPECTED),f"Unexpected ZIP entries: {names}")
        require(z.testzip() is None,"ZIP CRC mismatch")
        fields=sfo_parse(z.read("sce_sys/param.sfo"))
        expected = {"TITLE_ID":"VINET0001","TITLE":"VI-NET RADIO",
                    "APP_VER":"00.10","CATEGORY":"gd"}
        if system:
            expected.update(TITLE_ID="VINET0003", TITLE="VI-NET RADIO BGM", APP_VER="00.28")
        if bg_probe:
            expected.update(TITLE_ID="VINET0004", TITLE="VI-NET RADIO" if bg_ui_0612 else "VI-NET RADIO BG TEST", APP_VER=ver,
                            CATEGORY="gdc", ATTRIBUTE=32768, PUBTOOLINFO="has_bg=1")
            bg=sfo_parse(z.read("sce_sys/param2.sfo"))
            wanted={"TITLE_ID":"VINET0005","TITLE":"VI-NET RADIO BG SERVICE","APP_VER":ver,
                    "CATEGORY":"gdd","ATTRIBUTE":4096,"INSTALL_DIR_ADDCONT":"VINET0004","INSTALL_DIR_SAVEDATA":"VINET0004"}
            for k,v in wanted.items():require(bg.get(k)==v,f"BG SFO {k}: {bg.get(k)!r} != {v!r}")
            if bg_tls:
                roots=z.read("ca-roots.bin")
                require(roots[:4]==b"VCA1" and int.from_bytes(roots[4:6],"big")==113,"invalid root store")
                off=6
                for _ in range(113):
                    length=int.from_bytes(roots[off:off+2],"big")
                    require(1<=length<=4096 and off+2+length<=len(roots),"invalid DER entry")
                    off+=2+length
                require(off==len(roots),"unexpected root store trailing data")
            playlist=z.read("default_playlist.m3u")
            require(playlist.startswith(b"#EXTM3U") and playlist.count(b"#EXTINF:")==(45 if bg_ui_0612 else 35 if bg_ui_068 else 32),"Default playlist missing entries")
            if bg_ui_068:
                for name,count in (("default_playlist.m3u",45 if bg_ui_0612 else 35),("record_radio.m3u",97),("dfm_radio.m3u",9)) + ((("custom_default.m3u",2),) if bg_ui_0612 else ()):
                    content=z.read(name)
                    require(content.startswith(b"#EXTM3U") and content.count(b"#EXTINF:")==count,f"Wrong {name} count")
                    lines=content.decode("utf-8-sig").splitlines()
                    urls=[line for line in lines if line.startswith(("http://","https://"))]
                    require(len(urls)==len(set(urls))==count,f"Invalid or duplicate URLs in {name}")
                    asset=Path(__file__).resolve().parent.parent/"assets"/"system"/name
                    require(content==asset.read_bytes(),f"Packaged {name} differs from source")
                    print("PLAYLIST",name,count)
            if not bg_ui_060:
                aac=z.read("diagnostic.aac")
                require(len(aac)>4096 and aac[0]==255 and aac[1]&0xf6==0xf0,"Invalid local AAC ADTS asset")
                fixture=z.read("diagnostic.mp3")
                require(len(fixture)>4096 and fixture[0]==255 and fixture[1]&224==224,"Invalid local MP3 asset")
            second=z.read("eboot2.bin")
            require(len(second)>=0x100 and second[:4]==b"SCE\0","Second executable is not SELF")
            sh,sl,ss=struct.unpack_from("<QQQ",second,16)
            require(0x100<=sh<len(second) and sl>0 and ss==len(second),"Invalid second SELF length")
            self_profile(second,True,(1,3,0,4096))
            print("BG SFO",wanted)
        for k,v in expected.items():
            require(fields.get(k)==v,f"SFO {k}: {fields.get(k)!r} != {v!r}")
        e=z.read("eboot.bin")
        require(len(e)>=0x100 and e[:4]==b"SCE\0","Eboot is not a SELF")
        hdr,elflen,selflen=struct.unpack_from("<QQQ",e,16)
        require(0x100 <= hdr < len(e) and elflen>0 and selflen==len(e),"Invalid SELF length")
        self_profile(e, system)
        for f,dims in PNG_SIZES.items():
            png_check(z.read(f),dims)
        root=ET.fromstring(z.read(BASE+"template.xml"))
        require(root.tag=="livearea" and
                root.findtext("livearea-background/image")=="bg0.png" and
                root.findtext("gate/startup-image")=="startup.png","LiveArea references invalid")
        for i in z.infolist(): print(f"{i.file_size:8d} bytes  {i.filename}")
        print("SFO",expected,"PSP2_SYSTEM_VER",hex(fields["PSP2_SYSTEM_VER"]))
        print("Eboot SHA256",hashlib.sha256(e).hexdigest())
    print("VPK SHA256",hashlib.sha256(path.read_bytes()).hexdigest())
    print("PASS: static package validation; hardware installation/launch NOT RUN.")

if __name__=="__main__":
    p=argparse.ArgumentParser()
    p.add_argument("vpk",type=Path)
    p.add_argument("--system",action="store_true")
    p.add_argument("--bg-probe",action="store_true")
    p.add_argument("--bg-tls-probe",action="store_true")
    p.add_argument("--bg-continuous-probe",action="store_true")
    p.add_argument("--bg-metadata-probe",action="store_true")
    p.add_argument("--bg-reconnect-probe",action="store_true")
    p.add_argument("--bg-adaptive-probe",action="store_true")
    p.add_argument("--bg-compat-probe",action="store_true")
    p.add_argument("--bg-power-probe",action="store_true")
    p.add_argument("--bg-adoption-probe",action="store_true")
    p.add_argument("--bg-local-adoption-probe",action="store_true")
    p.add_argument("--bg-repeat-adoption-probe",action="store_true")
    p.add_argument("--bg-owner-exit-probe",action="store_true")
    p.add_argument("--bg-groups-probe",action="store_true")
    p.add_argument("--bg-ime-probe",action="store_true")
    p.add_argument("--bg-tls-recovery-probe",action="store_true")
    p.add_argument("--bg-ui-060-probe",action="store_true")
    p.add_argument("--bg-ui-061-probe",action="store_true")
    p.add_argument("--bg-ui-062-probe",action="store_true")
    p.add_argument("--bg-ui-063-probe",action="store_true")
    p.add_argument("--bg-ui-064-probe",action="store_true")
    p.add_argument("--bg-ui-065-probe",action="store_true")
    p.add_argument("--bg-ui-066-probe",action="store_true")
    p.add_argument("--bg-ui-067-probe",action="store_true")
    p.add_argument("--bg-ui-068-probe",action="store_true")
    p.add_argument("--bg-ui-069-probe",action="store_true")
    p.add_argument("--bg-ui-0610-probe",action="store_true")
    p.add_argument("--bg-ui-0611-probe",action="store_true")
    p.add_argument("--bg-ui-0612-probe",action="store_true")
    p.add_argument("--version-0615",action="store_true")
    p.add_argument("--version-0616",action="store_true")
    p.add_argument("--version-0617",action="store_true")
    p.add_argument("--version-0618",action="store_true")
    p.add_argument("--version-0619",action="store_true")
    p.add_argument("--version-0620",action="store_true")
    p.add_argument("--version-0621",action="store_true")
    p.add_argument("--version-0622",action="store_true")
    p.add_argument("--version-0623",action="store_true")
    p.add_argument("--version-100",action="store_true")
    args=p.parse_args()
    validate(args.vpk,args.system or args.bg_probe or args.bg_tls_probe or args.bg_continuous_probe or args.bg_metadata_probe or args.bg_reconnect_probe or args.bg_adaptive_probe or args.bg_compat_probe or args.bg_power_probe or args.bg_adoption_probe or args.bg_local_adoption_probe or args.bg_repeat_adoption_probe or args.bg_owner_exit_probe or args.bg_groups_probe or args.bg_ime_probe or args.bg_tls_recovery_probe or args.bg_ui_060_probe or args.bg_ui_061_probe or args.bg_ui_062_probe or args.bg_ui_063_probe or args.bg_ui_064_probe or args.bg_ui_065_probe or args.bg_ui_066_probe or args.bg_ui_067_probe or args.bg_ui_068_probe or args.bg_ui_069_probe or args.bg_ui_0610_probe or args.bg_ui_0611_probe or args.bg_ui_0612_probe,args.bg_probe,args.bg_tls_probe,args.bg_continuous_probe,args.bg_metadata_probe,args.bg_reconnect_probe,args.bg_adaptive_probe,args.bg_compat_probe,args.bg_power_probe,args.bg_adoption_probe,args.bg_local_adoption_probe,args.bg_repeat_adoption_probe,args.bg_owner_exit_probe,args.bg_groups_probe,args.bg_ime_probe,args.bg_tls_recovery_probe,args.bg_ui_060_probe,args.bg_ui_061_probe,args.bg_ui_062_probe,args.bg_ui_063_probe,args.bg_ui_064_probe,args.bg_ui_065_probe,args.bg_ui_066_probe,args.bg_ui_067_probe,args.bg_ui_068_probe,args.bg_ui_069_probe,args.bg_ui_0610_probe,args.bg_ui_0611_probe,args.bg_ui_0612_probe,args.version_0615,args.version_0616,args.version_0617,args.version_0618,args.version_0619,args.version_0620,args.version_0621,args.version_0622,args.version_0623,args.version_100)
