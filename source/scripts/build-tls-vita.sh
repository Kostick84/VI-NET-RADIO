#!/usr/bin/env bash
# Build the pinned target libraries from the original archives. No network.
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD
[ "$#" = 3 ] || { echo "Usage: $0 curl-8.24.0.tar.xz mbedtls-3.6.8.tar.bz2 cacert.pem"; exit 2; }
curlarchive=$(realpath "$1"); mbedarchive=$(realpath "$2"); ca=$(realpath "$3")
: "${VITASDK:?Set VITASDK}"; export PATH="$VITASDK/bin:$PATH"
echo "fc2186817a3966cc99567da5d7284bcd5ed0538d654a634f666ebeeeebe4b174  $curlarchive" | sha256sum -c
echo "bc54b818e87f49c0b3281dd85d24adaede0e63b4e822e3fbd49c005a38b9595b  $mbedarchive" | sha256sum -c
[[ ! -e build-tls-src && ! -e build-tls-vita ]] || { echo "Use a fresh source/build directory"; exit 2; }
mkdir build-tls-src build-tls-vita
tar -xf "$curlarchive" -C build-tls-src
tar -xf "$mbedarchive" -C build-tls-src
m="$root/build-tls-src/mbedtls-3.6.8"
p="$root/build-tls-vita/install"
mkdir -p "$p/lib" "$p/include"
flags="-Os -ffunction-sections -fdata-sections -fno-short-enums"
cfg="-DMBEDTLS_USER_CONFIG_FILE=\\\"$root/third_party/tls/vita_config.h\\\""
make -C "$m" -j"${JOBS:-6}" lib CC=arm-vita-eabi-gcc AR=arm-vita-eabi-ar CFLAGS="$flags $cfg" 2>&1 | tee build-tls-vita/build-mbed.log
cp "$m"/library/libmbed*.a "$p/lib/"
cp -r "$m/include/mbedtls" "$m/include/psa" "$p/include/"
arm-vita-eabi-gcc $flags -I"$p/include" "-DMBEDTLS_USER_CONFIG_FILE=\"$root/third_party/tls/vita_config.h\"" -c third_party/tls/vita_entropy.c -o "$p/lib/vita_entropy.o"
arm-vita-eabi-ar crs "$p/lib/libvita_entropy.a" "$p/lib/vita_entropy.o"
python3 scripts/make-ca-roots.py "$ca" build-tls-vita/ca-roots.bin
mkdir build-tls-vita/curl; cd build-tls-vita/curl
CC=arm-vita-eabi-gcc AR=arm-vita-eabi-ar RANLIB=arm-vita-eabi-ranlib CFLAGS="$flags" CPPFLAGS="-I$p/include $cfg" LIBS="$p/lib/libvita_entropy.a -lSceNet_stub -lSceNetCtl_stub -lSceSysmodule_stub -lSceLibKernel_stub -lSceProcessmgr_stub -lSceIofilemgr_stub -lSceRtc_stub -lSceSysmem_stub" \
 "$root/build-tls-src/curl-8.24.0/configure" --host=arm-vita-eabi --disable-shared --enable-static --with-mbedtls="$p" --without-ca-bundle --without-ca-path --without-ca-fallback \
 --without-libpsl --without-zlib --without-brotli --without-zstd --without-libidn2 --without-nghttp2 --disable-threaded-resolver --disable-ipv6 --disable-ftp --disable-file --disable-ldap --disable-ldaps --disable-rtsp --disable-proxy --disable-dict --disable-telnet --disable-tftp --disable-pop3 --disable-imap --disable-smb --disable-smtp --disable-gopher --disable-mqtt --disable-manual --disable-cookies --disable-http-auth --disable-doh --disable-mime --disable-netrc --disable-alt-svc --disable-hsts --disable-websockets --disable-socketpair --disable-verbose --disable-docs 2>&1 | tee ../configure-curl.log
make -C lib -j"${JOBS:-6}" libcurl.la 2>&1 | tee ../build-curl.log
