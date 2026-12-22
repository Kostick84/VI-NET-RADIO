#include "quick_text.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void expect(const uint16_t *out,const char *utf8){
    unsigned i=0;uint32_t c;
    while((c=vq_decode(&utf8))){
        assert(c<=0xffff);assert(out[i++]==c);
    }
    assert(out[i]==0);
}
static unsigned count(const uint16_t *s){unsigned i=0;while(s[i])++i;return i;}
static bool has(const uint16_t *s,uint16_t c){for(;*s;++s)if(*s==c)return true;return false;}
static void endwith(const uint16_t *s,const char *suffix){
    uint16_t tail[VQ_LINE_CAP]={0};unsigned n=0;uint32_t c;
    while((c=vq_decode(&suffix)))vq_emit(tail,&n,c);
    unsigned len=count(s);assert(n<=len);assert(!memcmp(s+len-n,tail,(n+1)*sizeof(*s)));
}
int main(void){
    struct {uint16_t before;uint16_t line[VQ_LINE_CAP];uint16_t after;} guard={.before=0x9abc,.after=0xdef0};
    uint16_t *s=guard.line;
    vq_make_line(s,"Европа Плюс MSK",2,VQ_LANG_RU);expect(s,"Европа Плюс MSK · Эфир");
    vq_make_line(s,"Radio Record",1,VQ_LANG_EN);expect(s,"Radio Record · Connect");
    vq_make_line(s,"",6,VQ_LANG_RU);expect(s,"Буфер");
    vq_make_line(s,"Radio Record",5,VQ_LANG_EN);endwith(s," · Reconn.");
    vq_make_line(s,"Очень длинное название радиостанции, которое не поместится",5,VQ_LANG_RU);assert(has(s,0x2026));endwith(s," · Переподкл.");
    vq_make_line(s,"WWWWWWWWWWWWWWWWWWWWWWWWWWWWWW",4,VQ_LANG_EN);assert(has(s,0x2026));endwith(s," · Unavail.");
    vq_make_line(s,"🎵 Station",2,VQ_LANG_EN);assert(s[0]==0xd83c&&s[1]==0xdfb5);endwith(s," · Live");
    vq_make_line(s,"Invalid\xf0\x80",3,VQ_LANG_EN);assert(has(s,0xfffd));endwith(s," · Stop");
    char marks[192];for(unsigned i=0;i<190;i+=2){marks[i]=(char)0xcc;marks[i+1]=(char)0x80;}marks[190]=0;
    vq_make_line(s,marks,5,VQ_LANG_RU);endwith(s," · Переподкл.");
    assert(guard.before==0x9abc&&guard.after==0xdef0&&count(s)<VQ_LINE_CAP);
    puts("PASS: RU/EN station and status, bounded truncation preserves suffix, UTF-8/UTF-16, malformed input, buffer guards");
}
