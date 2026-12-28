#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "opus.h"

int main(int argc,char **argv) {
    if(argc!=2)return 1;
    int streams=!strcmp(argv[1],"single")||!strcmp(argv[1],"mono")?1:!strcmp(argv[1],"multi")||!strcmp(argv[1],"mono16")?16:169;
    int pad=!strcmp(argv[1],"single")||!strcmp(argv[1],"huge")?4096:!strcmp(argv[1],"multi")||!strncmp(argv[1],"mono",4)?0:64;
    int variable=!strcmp(argv[1],"vbr");
    int cycles=streams==169?20480:327680;
    unsigned char *src=malloc(1u<<20),*out=malloc(1u<<20);
    if(!src||!out)return 1;
    int len=0;
    for(int stream=0;stream<streams;stream++) {
        if(!strncmp(argv[1],"mono",4)||(!strcmp(argv[1],"mixed")&&stream+1<streams)) {
            src[len++]=128;
            if(stream+1<streams)src[len++]=127;
            for(int j=0;j<127;j++)src[len++]=(stream*73+j*17)&255;
            continue;
        }
        src[len++]=0x83;
        src[len++]=6|(pad?64:0)|(variable?128:0);
        if(pad) {
            int n=pad;
            while(n>=254) {src[len++]=255;n-=254;}
            src[len++]=n;
        }
        if(variable)for(int i=0;i<5;i++)src[len++]=40-i;
        if(stream+1<streams)src[len++]=variable?35:40;
        for(int f=0;f<6;f++) {
            int n=variable?40-f:40;
            for(int j=0;j<n;j++)src[len++]=(stream*73+f*11+j*17)&255;
        }
        memset(src+len,0,pad);
        len+=pad;
    }
    uint64_t h=14695981039346656037ULL;
    /* preserve the input, as the blood api does */
    for(int k=0;k<=cycles;k++) {
        memcpy(out,src,len);
        int n=streams==1?opus_packet_unpad(out,len):opus_multistream_packet_unpad(out,len,streams);
        if(n<=0)return 2;
        if(k) {
            h=(h^(uint64_t)n)*1099511628211ULL;
            h=(h^out[(k-1)%n])*1099511628211ULL;
        }
    }
    printf("%llu\n",(unsigned long long)h);
    free(src);
    free(out);
}
