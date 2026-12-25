#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include "vq.h"
#include "entenc.h"
#include "entdec.h"

static uint32_t next(uint32_t *s){return *s=1664525u*(*s)+1013904223u;}
static uint64_t add(uint64_t h,uint32_t v){return(h^v)*UINT64_C(1099511628211);}
static uint64_t shape(uint64_t h,const celt_norm *x,int n)
{
    for(int i=0;i<n;i++){uint32_t v;memcpy(&v,x+i,4);h=add(h,v);}
    return h;
}
int main(void)
{
    int sizes[]={2,4,6,8,10,12,16,24,32,40,48,64,80,128,208};
    int trial,count=0;uint64_t expected,hshape,hd;
    while(scanf("%d %" SCNu64 " %" SCNu64 " %" SCNu64,&trial,&expected,&hshape,&hd)==4){
#ifdef FIXED_POINT
        if(trial%2==0)continue;
        opus_val32 gain=1610612736;
#else
        if(trial%2!=0)continue;
        opus_val32 gain=.75f;
#endif
        int n=sizes[trial/2%15],bits=2+trial/30%13,k=n==2?1+trial/13%128:n<=8?1+trial/17%12:1+trial/17%3;
        int b=n%4==0&&trial/11%2==1?4:trial/7%2==1?2:1,spread=trial/3%4,cubic=trial/4%2==1,res=trial%31==0?0:bits;
        uint32_t seed=0x77ea6b42+trial;
        celt_norm x[208];
        for(int i=0;i<n;i++){
            int32_t a=((int32_t)(next(&seed)>>16)-32768)*128;
#ifdef FIXED_POINT
            x[i]=a;
#else
            x[i]=a*(1.f/16777216);
#endif
        }
        unsigned char data[512]={0},ext[512]={0};
        ec_enc r,e;ec_enc_init(&r,data,512);ec_enc_init(&e,ext,512);
        unsigned mask=cubic?cubic_quant(x,n,res,b,&e,gain,1):alg_quant(x,n,k,spread,b,&r,gain,1,&e,bits,0);
        uint64_t h=add(UINT64_C(14695981039346656037),mask);
        uint64_t hs=shape(h,x,n);
        ec_enc_done(&r);ec_enc_done(&e);
        for(int i=0;i<512;i++)h=add(h,data[i]);
        for(int i=0;i<512;i++)h=add(h,ext[i]);
        ec_dec d,ex;ec_dec_init(&d,data,512);ec_dec_init(&ex,ext,512);
        unsigned mask2=cubic?cubic_unquant(x,n,res,b,&ex,gain):alg_unquant(x,n,k,spread,b,&d,gain,&ex,bits);
        uint64_t hr=shape(add(UINT64_C(14695981039346656037),mask2),x,n);
        if(h!=expected||hs!=hshape||hr!=hd){
            fprintf(stderr,"qext pvq %d n=%d k=%d b=%d spread=%d bits=%d cubic=%d entropy=%d shape=%d decode=%d\n",trial,n,k,b,spread,bits,cubic,h==expected,hs==hshape,hr==hd);
            return 2;
        }
        count++;
    }
    printf("%d qext vectors match native exactly\n",count);
    return count==0;
}
