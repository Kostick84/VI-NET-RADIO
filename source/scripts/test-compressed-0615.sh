#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
d=build-tls-host
gcc -std=gnu11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -fno-pie -no-pie -DMBEDTLS_X509_TRUSTED_CERTIFICATE_CALLBACK -DVINET_UI_0615_RELEASE=1 '-DVINET_CA_STORE="ca-roots.bin"' -Iinclude -Ibuild-tls-src/curl-8.24.0/include -I"$d/install/include" tests/compressed_transport_test.c src/net/https_transport.c src/net/https_roots.c "$d/curl/lib/.libs/libcurl.a" "$d/install/lib/libmbedtls.a" "$d/install/lib/libmbedx509.a" "$d/install/lib/libmbedcrypto.a" -pthread -lm -o "$d/compressed_test"
ASAN_OPTIONS=detect_leaks=0 python3 tests/test_https_local.py "$d/compressed_test" build-0615/ca-roots.bin compressed
