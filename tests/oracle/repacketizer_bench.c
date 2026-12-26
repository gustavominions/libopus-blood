#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "opus.h"
int main(int argc,char **argv) {
    if(argc!=2)return 1;
    int count=!strcmp(argv[1],"mono")?1:!strcmp(argv[1],"small")?8:48;
    int size=!strcmp(argv[1],"mono")?127:!strcmp(argv[1],"small")?24:!strcmp(argv[1],"large")?1275:128;
    int cycles=size>1000?20480:163840;
    unsigned char packets[48][1276],out[65536];int lengths[48];
    for(int i=0;i<count;i++) {
        int n=!strcmp(argv[1],"vbr")?size-i%3:size; lengths[i]=n+1;
        packets[i][0]=0x80;
        for(int j=1;j<=n;j++)packets[i][j]=(i*131+j*73)&255;
    }
    OpusRepacketizer *rp=opus_repacketizer_create();
    if(!rp)return 1;
    uint64_t h=14695981039346656037ULL;
    for(int k=0;k<=cycles;k++) {
        opus_repacketizer_init(rp);
        for(int i=0;i<count;i++)if(opus_repacketizer_cat(rp,packets[i],lengths[i])!=OPUS_OK)return 2;
        int n=opus_repacketizer_out(rp,out,sizeof(out));if(n<=0)return 3;
        if(k) {
            h=(h^(uint64_t)n)*1099511628211ULL;
            h=(h^out[(k-1)%n])*1099511628211ULL;
        }
    }
    opus_repacketizer_destroy(rp);
    printf("%llu\n",(unsigned long long)h);
}
