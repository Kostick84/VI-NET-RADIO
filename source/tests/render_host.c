#include "diagnostic.h"
#include <stdlib.h>
#include <stdio.h>
int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    size_t count=(size_t)VINET_PITCH*VINET_HEIGHT;
    uint32_t *p=calloc(count,sizeof *p);
    if (!p) return 1;
    diagnostic_draw(p, argv[2][0]=='1');
    FILE *f=fopen(argv[1],"wb");
    if (!f) { free(p); return 1; }
    fprintf(f,"P6\n%d %d\n255\n",VINET_WIDTH,VINET_HEIGHT);
    for(size_t i=0;i<count;i++){
        if ((p[i]>>24)!=0xffu) { fclose(f); free(p); return 1; }
        unsigned char rgb[3]={(unsigned char)p[i],(unsigned char)(p[i]>>8),(unsigned char)(p[i]>>16)};
        if(fwrite(rgb,1,3,f)!=3) { fclose(f); free(p); return 1; }
    }
    int rc=fclose(f);
    free(p);
    return rc != 0;
}
