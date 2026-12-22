#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build-host-0619
gcc -std=gnu11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -fno-pie -no-pie -DMBEDTLS_X509_TRUSTED_CERTIFICATE_CALLBACK -DVINET_UI_0615_RELEASE=1 -DVINET_UI_0619_RELEASE=1 -Iinclude -Ibuild-tls-src/mbedtls-3.6.8/include $(pkg-config --cflags libcurl) tests/fast_reconnect_0619.c src/net/https_transport.c $(pkg-config --libs libcurl) -o build-host-0619/fast_test
python3 tests/fast_reconnect_0619.py build-host-0619/fast_test
