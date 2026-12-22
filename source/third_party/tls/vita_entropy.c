#include <psp2/kernel/rng.h>
#include <mbedtls/entropy.h>
#include <stddef.h>
int mbedtls_hardware_poll(void *data, unsigned char *output, size_t len, size_t *olen) {
    (void)data;
    *olen=0;
    while (*olen<len) {
        size_t remain=len-*olen;
        SceSize n=(SceSize)(remain>64?64:remain);
        if (sceKernelGetRandomNumber(output+*olen,n)<0) {
            *olen=0;
            return MBEDTLS_ERR_ENTROPY_SOURCE_FAILED;
        }
        *olen+=n;
    }
    return 0;
}
#include <mbedtls/platform_time.h>
#include <psp2/kernel/processmgr.h>
mbedtls_ms_time_t mbedtls_ms_time(void) {
    return (mbedtls_ms_time_t)(sceKernelGetSystemTimeWide()/1000u);
}
