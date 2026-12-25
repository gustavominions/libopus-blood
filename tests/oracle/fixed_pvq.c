#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include "vq.h"

static uint64_t digest(const int32_t *x,int n)
{
    uint64_t h=UINT64_C(14695981039346656037);
    for(int i=0;i<n;i++) h=(h^(uint32_t)x[i])*UINT64_C(1099511628211);
    return h;
}

int main(void)
{
    int n,k,trial,count=0;
    uint32_t seed=0x462bcf75,mask,range;
    uint64_t norm,shape;
    char hex[33];
    while(scanf("%d %d %d %" SCNu64 " %u %u %" SCNu64 " %32s",&n,&k,&trial,&norm,&mask,&range,&shape,hex)==8) {
        int blocks=trial==3&&n%8==0?8:trial>=2&&n%4==0?4:trial>=1&&n%2==0?2:1;
        int gain=trial==0?2147483647:trial==1?1610612736:1073741824;
        int32_t x[208],y[208];
        for(int i=0;i<n;i++) {
            seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
            x[i]=(((int32_t)(seed&65535)-32768)>>4)*1024;
        }
        renormalise_vector(x,n,2147483647,0);
        uint64_t nd=digest(x,n);
        if(nd!=norm) {
            fprintf(stderr,"norm n=%d k=%d trial=%d got=%" PRIu64 " expected=%" PRIu64 "\n",n,k,trial,norm,nd);
            return 1;
        }
        unsigned char packet[16]={0},wanted[16];
        if(strlen(hex)!=32) return 2;
        for(int i=0;i<16;i++) { unsigned v; if(sscanf(hex+2*i,"%2x",&v)!=1) return 2; wanted[i]=v; }
        ec_enc e;
        ec_enc_init(&e,packet,16);
        unsigned m=alg_quant(x,n,k,trial,blocks,&e,gain,1,0);
        ec_enc_done(&e);
        uint64_t sd=digest(x,n);
        if(m!=mask||e.rng!=range||sd!=shape||memcmp(packet,wanted,16)) {
            fprintf(stderr,"quant n=%d k=%d trial=%d mask=%u/%u range=%u/%u shape=%" PRIu64 "/%" PRIu64 " bytes=%d\n",n,k,trial,mask,m,range,e.rng,shape,sd,memcmp(packet,wanted,16));
            return 3;
        }
        ec_dec d;
        ec_dec_init(&d,packet,16);
        unsigned dm=alg_unquant(y,n,k,trial,blocks,&d,gain);
        if(dm!=m||d.rng!=e.rng||memcmp(x,y,n*sizeof(*x))) return 4;
        count++;
    }
    printf("%d fixed PVQ configurations, exact packets, masks, ranges and reconstructed vectors\n",count);
    return count==0;
}
