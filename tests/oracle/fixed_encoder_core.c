#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdlib.h>
#include "opus.h"
#include "celt.h"
#include "entenc.h"

static void check(int code) {if(code!=OPUS_OK)abort();}

int main(void)
{
    for(int rate=8000;rate<=48000;rate=rate==8000?12000:rate==12000?16000:rate==16000?24000:rate==24000?48000:48001) {
        for(int lm=0;lm<4;lm++)for(int ch=1;ch<=2;ch++)for(int start=0;start<=17;start+=17)for(int vbr=0;vbr<2;vbr++) {
            int n=120<<lm,up=48000/rate,count=n/up;
            CELTEncoder *e=malloc(celt_encoder_get_size(ch));
            if(!e)abort();
            check(celt_encoder_init(e,rate,ch,0));
            check(opus_custom_encoder_ctl(e,CELT_SET_SIGNALLING(0)));
            check(opus_custom_encoder_ctl(e,CELT_SET_START_BAND(start)));
            check(opus_custom_encoder_ctl(e,OPUS_SET_BITRATE(64000*ch)));
            check(opus_custom_encoder_ctl(e,OPUS_SET_COMPLEXITY(9)));
            check(opus_custom_encoder_ctl(e,OPUS_SET_VBR(vbr)));
            printf("test \"native fixed core encoder %d %d %d %d %d\" {\n",rate,lm,ch,start,vbr);
            printf("    let owned=match celt_mode_new(48000,960) { .Some(m)=>m, .None=>{ assert false; return } }\n");
            printf("    let mode=celt_mode_view(owned,CELT_STATIC_MODE_TABLES)\n    let m=match celt_fixed_mdct_new(mode) { .Some(m)=>m, .None=>{ assert false; return } }\n");
            printf("    let e=celt_fixed_encoder_new(mode,%d)\n    let k=CeltFixedEncScratch {}\n",ch);
            printf("    e.signalling=false\n    e.start=%d\n    e.upsample=%d\n    e.bitrate=%d\n    e.complexity=9\n    e.vbr=%s\n",start,up,64000*ch,vbr?"true":"false");
            printf("    let pcm=[0i16;%d]\n    let seed:u32=0x376d9c0f\n",count*ch);
            uint32_t seed=0x376d9c0f;
            for(int f=0;f<8;f++) {
                int16_t pcm[2048];
                unsigned char p[512]={0};
                for(int i=0;i<count*ch;i++) {
                    seed=1664525u*seed+1013904223u;
                    int32_t noise=((int32_t)(seed&65535)-32768)>>2;
                    int32_t wave=((i/ch+f*count)%103<35?3932:-1966)+((int32_t)(seed&65535)-32768)/32;
                    pcm[i]=f==0||f==7?0:f==1?noise:f==2&&i/ch<count/2?0:wave;
                }
                ec_enc enc;
                ec_enc_init(&enc,p,512);
                if(start) {ec_enc_uint(&enc,27+f,64);ec_enc_bit_logp(&enc,f%2,2);}
                int bytes=celt_encode_with_ec(e,pcm,count,p,512,&enc);
                if(bytes<2)abort();
                uint32_t range;
                check(opus_custom_encoder_ctl(e,OPUS_GET_FINAL_RANGE(&range)));
                uint64_t h=UINT64_C(14695981039346656037);
                for(int i=0;i<bytes;i++)h=(h^p[i])*UINT64_C(1099511628211);
                printf("    fixed_encoder_input(mut pcm,%d,%d,mut seed)\n    let r%d=OpusRangeEnc.new(512)\n",ch,f,f);
                if(start)printf("    r%d.uint(%d,64)\n    r%d.bit_logp(%s,2)\n",f,27+f,f,f%2?"true":"false");
                printf("    assert celt_fixed_encode_frame(mut e,mode,m,mut k,mut r%d,pcm,%d,512)==%d\n    assert e.s.rng==%uu32\n    assert fixed_encoder_digest(r%d.output())==%" PRIu64 "u64\n",f,n,bytes,range,f,h);
            }
            printf("}\n");
            free(e);
        }
    }
}
