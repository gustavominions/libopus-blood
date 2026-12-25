#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdlib.h>
#include "opus_custom.h"
#include "opus.h"
#include "celt.h"
#include "modes.h"

static void check(int code) {if(code!=OPUS_OK)abort();}

static void emit(int rate,int size,int channels,int coded,int lm,int signal,int complexity,int vbr,int constrained,int bitrate,int prediction,int loss,int lsb)
{
    int err;
    CELTMode *m=opus_custom_mode_create(rate,size,&err);
    check(err);
    CELTEncoder *e=opus_custom_encoder_create(m,channels,&err);
    check(err);
    check(opus_custom_encoder_ctl(e,CELT_SET_SIGNALLING(signal)));
    check(opus_custom_encoder_ctl(e,CELT_SET_CHANNELS(coded)));
    check(opus_custom_encoder_ctl(e,OPUS_SET_COMPLEXITY(complexity)));
    check(opus_custom_encoder_ctl(e,OPUS_SET_BITRATE(bitrate)));
    check(opus_custom_encoder_ctl(e,OPUS_SET_VBR(vbr)));
    check(opus_custom_encoder_ctl(e,OPUS_SET_VBR_CONSTRAINT(constrained)));
    check(opus_custom_encoder_ctl(e,CELT_SET_PREDICTION(prediction)));
    check(opus_custom_encoder_ctl(e,OPUS_SET_PACKET_LOSS_PERC(loss)));
    check(opus_custom_encoder_ctl(e,OPUS_SET_LSB_DEPTH(lsb)));
    int n=m->shortMdctSize<<lm;
    printf("test \"native fixed encoder %d %d %d %d %d %d %d %d %d %d %d %d %d\" {\n",rate,size,channels,coded,lm,signal,complexity,vbr,constrained,bitrate,prediction,loss,lsb);
    printf("    let mode=match OpusCustomMode.new_rate(%d,%d,%d) { .Some(m)=>m, .None=>{ assert false; return } }\n",rate,size,channels);
    printf("    let e=match OpusCustomFixedEncoder.new(mode) { .Some(e)=>e, .None=>{ assert false; return } }\n");
    printf("    e.set_signalling(%s)\n    assert e.set_channels(%d)\n    assert e.set_complexity(%d)\n    assert e.set_bitrate(%d)\n    e.set_vbr(%s)\n    e.set_vbr_constraint(%s)\n    assert e.set_prediction(%d)\n    assert e.set_packet_loss(%d)\n    assert e.set_lsb_depth(%d)\n",
        signal?"true":"false",coded,complexity,bitrate,vbr?"true":"false",constrained?"true":"false",prediction,loss,lsb);
    printf("    let pcm=[0i16;%d]\n    let packet=[0u8;1276]\n    let seed:u32=0x376d9c0f\n",n*channels);
    uint32_t seed=0x376d9c0f;
    for(int f=0;f<8;f++) {
        int16_t pcm[2048];
        uint8_t p[1276]={0};
        for(int i=0;i<n*channels;i++) {
            seed=1664525u*seed+1013904223u;
            int32_t noise=((int32_t)(seed&65535)-32768)>>2;
            int32_t wave=((i/channels+f*n)%103<35?3932:-1966)+((int32_t)(seed&65535)-32768)/32;
            pcm[i]=f==0||f==7?0:f==1?noise:f==2&&i/channels<n/2?0:wave;
        }
        int bytes=opus_custom_encode(e,pcm,n,p,1276);
        if(bytes<2)abort();
        uint32_t range;
        check(opus_custom_encoder_ctl(e,OPUS_GET_FINAL_RANGE(&range)));
        uint64_t h=UINT64_C(14695981039346656037);
        for(int i=0;i<bytes;i++)h=(h^p[i])*UINT64_C(1099511628211);
        printf("    fixed_encoder_input(mut pcm,%d,%d,mut seed)\n",channels,f);
        printf("    assert e.encode(pcm,mut packet) is .Some(%d)\n    assert e.final_range()==%uu32\n    assert fixed_encoder_digest(packet[..%d])==%" PRIu64 "u64\n",bytes,range,bytes,h);
    }
    printf("}\n");
    opus_custom_encoder_destroy(e);
    opus_custom_mode_destroy(m);
}

int main(void)
{
    const int rates[]={8000,12000,16000,22050,24000,32000,44100,48000,64000,96000};
    const int sizes[]={40,48,60,64,80,96,120,160,240,320,480,512,720,960,1024};
    for(unsigned r=0;r<sizeof(rates)/sizeof(*rates);r++)for(unsigned s=0;s<sizeof(sizes)/sizeof(*sizes);s++) {
        int length=sizes[s]/2;
        while(length%2==0)length/=2;while(length%3==0)length/=3;while(length%5==0)length/=5;
        if(length!=1)continue;
        if(rates[r]==48000&&(sizes[s]==120||sizes[s]==240||sizes[s]==480))continue;
        int err;
        CELTMode *m=opus_custom_mode_create(rates[r],sizes[s],&err);
        if(!m)continue;
        int lm=m->maxLM;
        opus_custom_mode_destroy(m);
        for(int c=1;c<=2;c++)for(int coded=1;coded<=c;coded++) {
            emit(rates[r],sizes[s],c,coded,lm,0,0,0,0,64000*coded,2,0,16);
            emit(rates[r],sizes[s],c,coded,lm,1,5,0,1,64000*coded,2,3,24);
            emit(rates[r],sizes[s],c,coded,lm,(c+s)%2,9,1,1,64000*coded,2,0,24);
            emit(rates[r],sizes[s],c,coded,lm,(c+s+1)%2,9,1,0,64000*coded,1,9,24);
            if(lm>0)emit(rates[r],sizes[s],c,coded,lm-1,0,9,0,1,32000*coded,0,0,16);
        }
    }
    for(int c=1;c<=2;c++)for(int lm=0;lm<4;lm++) {
        emit(48000,960,c,c,lm,1,9,0,1,12000*c,2,0,16);
        emit(48000,960,c,c,lm,0,9,1,1,15000*c,2,5,16);
        emit(48000,960,c,c,lm,1,9,0,1,-1,2,0,24);
        emit(48000,960,c,c,lm,1,9,1,0,256000*c,2,0,24);
    }
    return 0;
}
