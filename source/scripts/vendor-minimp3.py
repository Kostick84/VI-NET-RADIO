#!/usr/bin/env python3
"""Vendor exact upstream files from a supplied ZIP or two raw downloads.
No arbitrary archive extraction or execution; preserve original bytes."""
import hashlib
import json
import re
import sys
import zipfile
from pathlib import Path, PurePosixPath

target = Path(__file__).resolve().parents[1] / "third_party" / "minimp3"
if len(sys.argv) not in (2, 3):
    raise SystemExit("usage: vendor-minimp3.py upstream.zip OR minimp3.h LICENSE")
commit = None
if len(sys.argv) == 2:
    with zipfile.ZipFile(sys.argv[1]) as archive:
        def entry(name, maximum):
            matches = [
                m for m in archive.infolist()
                if not m.is_dir()
                and len(PurePosixPath(m.filename).parts) in (1, 2)
                and PurePosixPath(m.filename).name == name
            ]
            if len(matches) != 1 or matches[0].file_size > maximum:
                raise ValueError(f"Expected one bounded root file {name}")
            return archive.read(matches[0])
        header = entry("minimp3.h", 256_000)
        license_text = entry("LICENSE", 64_000)
        if re.fullmatch(rb"[0-9a-f]{40}", archive.comment):
            commit = archive.comment.decode("ascii")
else:
    header = Path(sys.argv[1]).read_bytes()
    license_text = Path(sys.argv[2]).read_bytes()
if not 30_000 <= len(header) <= 256_000 or not all(
    keyword in header for keyword in (
        b"MINIMP3_IMPLEMENTATION", b"mp3dec_decode_frame",
        b"MINIMP3_MAX_SAMPLES_PER_FRAME", b"creativecommons.org/publicdomain/zero"
    )
):
    raise ValueError("File is not a plausible complete upstream minimp3.h")
if not 500 <= len(license_text) <= 64_000 or b"CC0 1.0" not in license_text:
    raise ValueError("Expected the upstream CC0 1.0 LICENSE")
target.mkdir(parents=True, exist_ok=True)
manifest = {"upstream": "https://github.com/lieff/minimp3",
            "source": "user-supplied upstream download",
            "archive_commit": commit, "files": {}}
for name, data in (("minimp3.h", header), ("LICENSE", license_text)):
    path = target / name
    if path.exists() and path.read_bytes() != data:
        raise ValueError(f"Refusing to overwrite an existing different {name}")
    path.write_bytes(data)
    manifest["files"][name] = {
        "size": len(data), "sha256": hashlib.sha256(data).hexdigest(),
        "git_blob_sha1": hashlib.sha1(f"blob {len(data)}\0".encode()+data).hexdigest()
    }
(target / "upstream-lock.json").write_text(json.dumps(manifest, indent=2)+"\n")
print(json.dumps(manifest, indent=2))
