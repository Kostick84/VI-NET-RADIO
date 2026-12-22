#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
d=build-tls-host
curl=build-tls-src/curl-8.24.0
flags=(-std=gnu11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -fno-pie -no-pie -DMBEDTLS_X509_TRUSTED_CERTIFICATE_CALLBACK '-DVINET_CA_STORE="ca-roots.bin"' -Iinclude -I"$curl/include" -I"$d/install/include")
libs=("$d/curl/lib/.libs/libcurl.a" "$d/install/lib/libmbedtls.a" "$d/install/lib/libmbedx509.a" "$d/install/lib/libmbedcrypto.a" -pthread -lm)
[[ -s "${libs[0]}" && -s build-tls-vita/ca-roots.bin ]]
gcc "${flags[@]}" tests/https_transport_test.c src/net/https_transport.c src/net/https_roots.c "${libs[@]}" -o "$d/https_test_0612"
ASAN_OPTIONS=detect_leaks=0 python3 tests/test_https_local.py "$d/https_test_0612" build-tls-vita/ca-roots.bin segment
ASAN_OPTIONS=detect_leaks=0 python3 tests/test_https_local.py "$d/https_test_0612" build-tls-vita/ca-roots.bin receive
ASAN_OPTIONS=detect_leaks=0 python3 tests/test_https_local.py "$d/https_test_0612" build-tls-vita/ca-roots.bin
gcc "${flags[@]}" -DVINET_TLS_ENDPOINT_TEST=1 tests/https_endpoint_test.c src/net/https_transport.c src/net/https_roots.c "${libs[@]}" -o "$d/https_endpoint_test_0612"
ASAN_OPTIONS=detect_leaks=0 python3 tests/test_https_local.py "$d/https_endpoint_test_0612" build-tls-vita/ca-roots.bin endpoints
gcc "${flags[@]}" -DVINET_TLS_ENDPOINT_TEST=1 tests/http_transport_test.c src/net/https_transport.c src/net/https_roots.c "${libs[@]}" -o "$d/http_test_0612"
ASAN_OPTIONS=detect_leaks=0 python3 tests/test_https_local.py "$d/http_test_0612" build-tls-vita/ca-roots.bin http
