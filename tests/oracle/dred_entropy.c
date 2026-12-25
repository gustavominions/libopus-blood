#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include "dred_encoder.h"
#include "dred_decoder.h"
static uint32_t next(uint32_t *s){return *s=1664525u*(*s)+1013904223u;}
static uint64_t add(uint64_t h,uint64_t v){return (h^v)*UINT64_C(1099511628211);}
static uint64_t floats(uint64_t h,const float *x,int n)
{
    for(int i=0;i<n;i++){uint32_t v;memcpy(&v,&x[i],4);h=add(h,v);}
    return h;
}
int main(void)
{
    int trial,q0,dq,qmax,count,offset,limit,features,kind,n=0;
    uint64_t expected;
    while(scanf("%d %d %d %d %d %d %d %d %d %" SCNu64,&kind,&trial,&q0,&dq,&qmax,&count,&offset,&limit,&features,&expected)==10){
        uint32_t seed=0x49371f13+trial;
        DREDEnc enc;
        memset(&enc,0,sizeof(enc));
        enc.dred_offset=offset;
        enc.latents_buffer_fill=2*count;
        for(int i=0;i<DRED_STATE_DIM;i++)enc.state_buffer[i]=((int32_t)(next(&seed)>>16)-32768)*(1.f/8192);
        for(int i=0;i<count;i++)for(int j=0;j<DRED_LATENT_DIM;j++)enc.latents_buffer[2*i*DRED_LATENT_DIM+j]=((int32_t)(next(&seed)>>16)-32768)*(1.f/8192);
        unsigned char buf[1000]={0},act[DRED_MAX_FRAMES*4];
        memset(act,1,sizeof(act));
        int len=kind?limit:dred_encode_silk_frame(&enc,buf,count,limit,q0,dq,qmax,act,0);
        if(kind)for(int i=0;i<len;i++)buf[i]=next(&seed)>>24;
        uint64_t h=0;
        if(len>0) {
            h=UINT64_C(14695981039346656037);
            for(int i=0;i<len;i++)h=add(h,buf[i]);
            h=add(h,len);
            OpusDRED d;
            memset(&d,0,sizeof(d));
            dred_ec_decode(&d,buf,len,features,trial%8);
            h=add(h,(uint32_t)d.dred_offset);h=add(h,d.nb_latents);
            h=floats(h,d.state,DRED_STATE_DIM);
            h=floats(h,d.latents,d.nb_latents*(DRED_LATENT_DIM+1));
        }
        if(h!=expected){fprintf(stderr,"dred %d %d q0=%d dq=%d qmax=%d count=%d offset=%d limit=%d features=%d len=%d %" PRIu64 "/%" PRIu64 "\n",kind,trial,q0,dq,qmax,count,offset,limit,features,len,h,expected);return 2;}
        n++;
    }
    printf("%d DRED payload configurations match scalar native exactly\n",n);
    return n==0;
}
