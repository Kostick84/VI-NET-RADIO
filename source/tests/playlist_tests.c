#include "playlist.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static VinetPlaylist p;
static char data[VINET_PLAYLIST_BYTES+1];
int main(void){
    const char sample[]="\xef\xbb\xbf#EXTM3U\r\n#EXTINF:-1,\xd0\xa0\xd0\xb0\xd0\xb4\xd0\xb8\xd0\xbe\r\n#EXTVLCOPT:network-caching=1000\r\nhttp://example.test/a\r\n\n#EXTINF:0,TLS\nhttps://example.test/b\n#EXTINF:0,Malformed\nfile:///bad\nhttp://example.test/c";
    assert(vinet_playlist_parse(&p,sample,sizeof(sample)-1)&&p.count==3&&p.skipped==1);
    assert(!strcmp(p.items[0].name,"\xd0\xa0\xd0\xb0\xd0\xb4\xd0\xb8\xd0\xbe"));
    assert(p.items[0].type==1&&p.items[1].type==2&&!strcmp(p.items[2].name,"example.test"));
    assert(vinet_playlist_parse(&p,"#EXTM3U\n",8)&&!p.count&&!vinet_playlist_move(&p,1));
    assert(!vinet_playlist_parse(&p,"INVALID",7));
    assert(!vinet_playlist_parse(&p,"#EXTM3U\0x",9));
    assert(!vinet_url_type("http://user@host/a",VINET_URL_CAP));
    assert(!vinet_url_type("http:///a",VINET_URL_CAP));
    char nonterminated[VINET_URL_CAP];memset(nonterminated,'x',sizeof(nonterminated));
    assert(!vinet_url_type(nonterminated,sizeof(nonterminated)));
    FILE *f=fopen("assets/system/default_playlist.m3u","rb");assert(f);
    size_t n=fread(data,1,sizeof(data),f);assert(feof(f));fclose(f);
    assert(vinet_playlist_parse(&p,data,n)&&p.count==36&&p.skipped==0);
    unsigned tls=0;for(unsigned i=0;i<p.count;i++)tls+=p.items[i].type==2;assert(tls==5);
    int idx=vinet_playlist_find(&p,"http://ep256.hostingradio.ru:8052/europaplus256.mp3");assert(idx==16);
    vinet_playlist_select(&p,(unsigned)idx);assert(p.top==17-VINET_PLAYLIST_VISIBLE&&p.selected==16);
    while(vinet_playlist_move(&p,1)){}assert(p.selected==35&&p.top==36-VINET_PLAYLIST_VISIBLE);
    while(vinet_playlist_move(&p,-1)){}assert(!p.selected&&!p.top);
    const char *names[]={"assets/system/record_radio.m3u","assets/system/dfm_radio.m3u"};
    const unsigned counts[]={97,9};
    for(unsigned i=0;i<2;i++){
        f=fopen(names[i],"rb");assert(f);
        n=fread(data,1,sizeof(data),f);assert(feof(f));fclose(f);
        assert(vinet_playlist_parse(&p,data,n)&&p.count==counts[i]&&p.skipped==0);
        for(unsigned j=0;j<p.count;j++)assert(p.items[j].type==2);
    }
    puts("PASS: all new built-in playlists parse without skipped stations: 36/97/9.");
    n=(size_t)snprintf(data,sizeof(data),"#EXTM3U\n");
    for(unsigned i=0;i<VINET_PLAYLIST_MAX+16;i++)n+=(size_t)snprintf(data+n,sizeof(data)-n,"#EXTINF:-1,S%u\nhttp://example.test/%u\n",i,i);
    assert(vinet_playlist_parse(&p,data,n)&&p.count==VINET_PLAYLIST_MAX&&p.skipped==16);
    n=(size_t)snprintf(data,sizeof(data),"#EXTM3U\nhttp://example.test/");
    memset(data+n,'a',600);n+=600;data[n++]='\n';
    assert(vinet_playlist_parse(&p,data,n)&&p.count==0&&p.skipped==1);
    puts("PASS: M3U BOM/CRLF, UTF-8 bytes, VLC comments, 36 supplied stations, HTTPS classification, bounded count/URL, empty and malformed list, cursor and scroll.");
}
