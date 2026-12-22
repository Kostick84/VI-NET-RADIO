#include "icy_metadata.h"
#include "utf8.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void title(const char *s,const char *want){
    char out[VINET_TITLE_CAP];memset(out,0xa5,sizeof(out));
    assert(vinet_icy_title((const uint8_t *)s,strlen(s),out));
    assert(!strcmp(out,want)&&memchr(out,0,sizeof(out)));
}
int main(void){
    title("StreamTitle='Artist - Song';StreamUrl='';","Artist - Song");
    title("StreamTitle='Don't Stop - Mix';","Don't Stop - Mix");
    title("STREAMTITLE = \"Группа - Песня\";","Группа - Песня");
    title("StreamUrl='https://example.test/StreamTitle=no';StreamTitle='Actual';","Actual");
    title("StreamTitle='';","");
    title("streamtitle =   unquoted;","unquoted");
    title("StreamTitle='Line\r\nNext';","Line  Next");
    title("StreamTitle='x\\'y';","x'y");
    title("StreamTitle='\xc0\xaf';","??");
    char out[VINET_TITLE_CAP]="unchanged";
    assert(!vinet_icy_title((const uint8_t *)"StreamTitle='broken",19,out));
    assert(!strcmp(out,"unchanged"));
    assert(!vinet_icy_title((const uint8_t *)"StreamUrl='x';",14,out));
    uint8_t padded[VINET_ICY_MAX_BYTES]={0};
    memcpy(padded,"StreamTitle='Padding';",22);
    assert(vinet_icy_title(padded,sizeof(padded),out)&&!strcmp(out,"Padding"));
    assert(!vinet_icy_title(padded,sizeof(padded)+1,out));
    /* Max-length block, UTF-8 clipping without a partial code point. */
    memset(padded,'x',sizeof(padded));memcpy(padded,"StreamTitle='",13);
    for(size_t i=13;i+1<sizeof(padded)-2;i+=2){padded[i]=0xd0;padded[i+1]=0x90;}
    padded[sizeof(padded)-2]='\'';padded[sizeof(padded)-1]=';';
    assert(vinet_icy_title(padded,sizeof(padded),out));
    size_t i=0,n=strlen(out);assert(n<=VINET_TITLE_CAP-1);
    while(i<n){uint32_t cp;i+=vinet_utf8_next((const uint8_t *)out+i,n-i,&cp);assert(cp==0x410);}
    VinetBitrate b={0};unsigned result=0;
    for(unsigned x=0;x<100;x++)result=vinet_bitrate_add(&b,240,960,48000);
    assert(result==96);
    for(unsigned x=0;x<100;x++)result=vinet_bitrate_add(&b,320,960,48000);
    assert(result==128);
    puts("PASS: bounded ICY title parsing, padding, empty/malformed title, Unicode, invalid bytes, longest block, no split UTF-8, bitrate from compressed audio duration");
}
