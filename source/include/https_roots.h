#ifndef VINET_HTTPS_ROOTS_H
#define VINET_HTTPS_ROOTS_H
#include <mbedtls/x509_crt.h>
/* ctx is a path to the packaged read-only trust store. */
int vinet_ca_lookup(void *ctx, const mbedtls_x509_crt *child, mbedtls_x509_crt **candidates);
#endif
