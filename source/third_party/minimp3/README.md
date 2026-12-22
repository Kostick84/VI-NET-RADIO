# minimp3 — vendored dependency for 0.3.2

Original upstream: https://github.com/lieff/minimp3 (CC0-1.0).
Original minimp3.h and LICENSE supplied by the user from upstream archive.
See upstream-lock.json for provenance. The release script refuses to
compile with either missing. Do not copy a partial web-view or invent a
decoder stub in a release.
Vendor from the upstream archive:
```sh
python3 scripts/vendor-minimp3.py /path/to/minimp3-master.zip
```
Or use two individually downloaded files:
```sh
python3 scripts/vendor-minimp3.py /path/to/minimp3.h /path/to/LICENSE
```
The script records byte hashes and, if present, GitHub's archive commit SHA.
The dependency is built scalar, MP3-only for the first hardware test.
