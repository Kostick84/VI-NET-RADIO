#include "stream_ring.h"
#include "settings.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
int main(void){
#ifdef VINET_UI_0617_RELEASE
    const unsigned sizes[]={128,256,512,1024};
#else
    const unsigned sizes[]={128,256,512,1024,2048};
#endif
    for(unsigned k=0;k<sizeof(sizes)/sizeof(sizes[0]);k++){
        size_t cap=sizes[k]*1024u;
        unsigned char *storage=malloc(cap),*chunk=malloc(cap),*result=malloc(cap);
        assert(storage&&chunk&&result);
        VinetStreamRing ring={.data=storage,.cap=cap};
        for(size_t i=0;i<cap;i++)chunk[i]=(unsigned char)(i%251);
        assert(vinet_ring_write(&ring,chunk,cap)&&ring.len==cap);
        assert(!vinet_ring_write(&ring,chunk,1)&&ring.len==cap);
        assert(vinet_ring_read(&ring,result,cap-13)==cap-13);
        assert(!memcmp(result,chunk,cap-13));
        assert(vinet_ring_write(&ring,chunk,cap-13)&&ring.len==cap);
        assert(vinet_ring_read(&ring,result,cap)==cap);
        assert(!memcmp(result,chunk+cap-13,13));
        assert(!memcmp(result+13,chunk,cap-13)&&ring.len==0);
        free(result);free(chunk);free(storage);
        for(unsigned j=0;j<3;j++){
            VinetSettings s;vinet_settings_defaults(&s);s.compressed_buffer_kib=sizes[k];s.reconnect_seconds=(unsigned[]){3,5,10}[j];assert(!s.quick_control);s.quick_control=j%2;
#ifdef VINET_UI_0623_RELEASE
            assert(!s.show_clock);s.show_clock=j%2;
#endif
            char data[8192];int n=vinet_settings_format(&s,data,sizeof(data));assert(n>0);
            VinetSettings t;assert(vinet_settings_parse(&t,data,(size_t)n));
            assert(t.compressed_buffer_kib==s.compressed_buffer_kib&&t.reconnect_seconds==s.reconnect_seconds&&t.reconnect_attempts==-1&&t.quick_control==s.quick_control);
#ifdef VINET_UI_0623_RELEASE
            assert(t.show_clock==s.show_clock);
#endif
        }
    }
    VinetSettings t;const char *old="[general]\nconfig_version=1\n[network]\ncompressed_buffer_kib=512\nreconnect_attempts=5\n";
    assert(vinet_settings_parse(&t,old,strlen(old))&&t.compressed_buffer_kib==512&&t.reconnect_seconds==3&&t.reconnect_attempts==5&&!t.quick_control);
#ifdef VINET_UI_0623_RELEASE
    assert(!t.show_clock);
#endif
    const char *invalid="[general]\nconfig_version=1\n[network]\ncompressed_buffer_kib=9999999999999999\nreconnect_seconds=7\n";
    assert(vinet_settings_parse(&t,invalid,strlen(invalid))&&t.compressed_buffer_kib==256&&t.reconnect_seconds==3);
#ifdef VINET_UI_0617_RELEASE
    const char *removed="[general]\nconfig_version=1\n[network]\ncompressed_buffer_kib=2048\n";
    assert(vinet_settings_parse(&t,removed,strlen(removed))&&t.compressed_buffer_kib==512);
    char data[8192];t.compressed_buffer_kib=2048;assert(vinet_settings_format(&t,data,sizeof(data))<0);
#endif
    puts("PASS: exact supported ring capacities, no overwrite when full, wraparound byte order, INI round-trip and old defaults");
}
