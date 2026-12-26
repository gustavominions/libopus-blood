#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include <math.h>
#include "opus.h"
#include "dred_decoder.h"

static int digit(char c) {return c>='a'?c-'a'+10:c-'0';}
static uint64_t add(uint64_t h,uint64_t v) {return (h^v)*UINT64_C(1099511628211);}
static uint64_t floats(uint64_t h,const float *x,int n) {
    for(int i=0;i<n;i++) {
        uint32_t v;
        if(!isfinite(x[i]))return 0;
        memcpy(&v,x+i,4);
        h=add(h,v);
    }
    return h;
}
int main(void) {
    int err,index,rate,max,found,first,last,n=0,present=0,absent=0,invalid=0;
    uint64_t want;
    char hex[2801];
    unsigned char packet[1400];
    OpusDREDDecoder *dd=opus_dred_decoder_create(&err);
    if(!dd||err)return 1;
    while(scanf("%d%d%d%d%d%d%" SCNu64 "%2800s",&index,&rate,&max,&found,&first,&last,&want,hex)==8) {
        int len=hex[0]=='-'?0:strlen(hex)/2;
        for(int i=0;i<len;i++)packet[i]=16*digit(hex[2*i])+digit(hex[2*i+1]);
        OpusDRED d;
        memset(&d,0,sizeof(d));
        int end=-1;
        int start=opus_dred_parse(dd,&d,packet,len,max,rate,&end,1);
        int have=d.process_stage==1;
        int status=start<0?start:have;
        uint64_t h=0;
        if(have) {
            if(start<0||d.nb_latents<0||d.nb_latents>DRED_NUM_REDUNDANCY_FRAMES/2)return 2;
            h=add(UINT64_C(14695981039346656037),(uint32_t)d.dred_offset);
            h=add(h,d.nb_latents);
            h=floats(h,d.state,DRED_STATE_DIM);
            h=floats(h,d.latents,d.nb_latents*(DRED_LATENT_DIM+1));
            present++;
        } else {if(status<0)invalid++;else absent++;start=end=0;}
        if(status!=found||first!=start||last!=end||h!=want) {
            fprintf(stderr,"dred mutation %d rate=%d len=%d found=%d/%d start=%d/%d end=%d/%d hash=%" PRIu64 "/%" PRIu64 "\n",index,rate,len,status,found,start,first,end,last,h,want);
            return 3;
        }
        n++;
    }
    opus_dred_decoder_destroy(dd);
    printf("%d DRED framing cases, %d present, %d absent, %d invalid, exact status, latent state and extent\n",n,present,absent,invalid);
    return n!=3584||!present||!absent||!invalid;
}
