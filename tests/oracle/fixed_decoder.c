#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <inttypes.h>
#include "opus.h"
#include "opus_custom.h"
#include "celt.h"
#include "modes.h"

static void check(int status) { if(status!=OPUS_OK) abort(); }

static void emit(int rate,int n,int channels,int coded,int lm,int signalling,int down,int start)
{
    int err;
    OpusCustomMode *m=opus_custom_mode_create(rate,n,&err);
    check(err);
    OpusCustomEncoder *e=opus_custom_encoder_create(m,coded,&err);
    check(err);
    OpusCustomDecoder *d;
    if(down>1) {
        d=malloc(celt_decoder_get_size(channels));
        if(!d) abort();
        check(celt_decoder_init(d,48000/down,channels));
    } else {
        d=opus_custom_decoder_create(m,channels,&err);
        check(err);
    }
    check(opus_custom_encoder_ctl(e,CELT_SET_SIGNALLING(signalling)));
    check(opus_custom_decoder_ctl(d,CELT_SET_SIGNALLING(signalling)));
    check(opus_custom_decoder_ctl(d,CELT_SET_CHANNELS(coded)));
    check(opus_custom_encoder_ctl(e,CELT_SET_START_BAND(start)));
    check(opus_custom_decoder_ctl(d,CELT_SET_START_BAND(start)));
    check(opus_custom_encoder_ctl(e,OPUS_SET_BITRATE(64000*coded)));
    check(opus_custom_encoder_ctl(e,OPUS_SET_VBR(0)));
    int count=m->shortMdctSize<<lm;
    printf("test \"native fixed decoder %d %d %d %d %d %d %d %d\" {\n",rate,n,channels,coded,lm,signalling,down,start);
    if(down==1) {
        printf("    let mode=match OpusCustomMode.new_rate(%d,%d,%d) { .Some(m)=>m, .None=>{ assert false; return } }\n",rate,n,channels);
        printf("    let d=match OpusCustomFixedDecoder.new(mode) { .Some(d)=>d, .None=>{ assert false; return } }\n");
        printf("    let pcm=[0i16;%d]\n",count*channels);
        printf("    d.set_signalling(%s)\n    assert d.set_channels(%d)\n    assert d.set_bands(%d,%d)\n",signalling?"true":"false",coded,start,m->effEBands);
        printf("    assert d.lookahead()==%d\n",m->overlap);
    } else {
        printf("    let owned=match celt_mode_new(%d,%d) { .Some(m)=>m, .None=>{ assert false; return } }\n",rate,n);
        printf("    let mode=celt_mode_view(owned,CELT_STATIC_MODE_TABLES)\n    let m=match celt_fixed_mdct_new(mode) { .Some(m)=>m, .None=>{ assert false; return } }\n");
        printf("    let d=celt_fixed_decoder_new(mode,%d)\n    let k=CeltFixedDecoderScratch {}\n    let pcm=[0i16;%d]\n",channels,count*channels/down);
        printf("    d.signalling=%s\n    d.coded=%d\n    d.downsample=%d\n    d.start=%d\n",signalling?"true":"false",coded,down,start);
    }
    uint32_t rng=0x376d9c0f;
    int frames=8;
#ifdef TEST_LONG_PLC
    frames=49;
#endif
    for(int frame=0;frame<frames;frame++) {
        int16_t x[2048],y[2048];
        unsigned char p[1275];
        for(int i=0;i<count*coded;i++) {
            rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
            x[i]=frame==0||frame==7?0:frame>=2?(((i/coded+frame*count)%101)<35?3932:-1966)+((int)(rng&65535)-32768)/32:((int)(rng&65535)-32768)/4;
        }
        int bytes=opus_custom_encode(e,x,count,p,sizeof(p));
        int lost=0;
#ifdef TEST_NOISE_PLC
        lost=frame==0||frame==2||frame==3||frame==5||frame==7;
#endif
#ifdef TEST_PERIODIC_PLC
        lost=frame==3||frame==4||frame==6;
#endif
#ifdef TEST_LONG_PLC
        lost=(frame>=3&&frame<=45);
#endif
        if(bytes<=1||opus_custom_decode(d,lost?NULL:p,lost?0:bytes,y,count/down)!=count/down) abort();
        uint32_t range;
        check(opus_custom_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range)));
        uint64_t h=UINT64_C(14695981039346656037);
        for(int i=0;i<count*channels/down;i++) h=(h^(uint32_t)(int32_t)y[i])*UINT64_C(1099511628211);
        if(lost) {
            if(down==1) printf("    assert d.conceal(%d,mut pcm) is .Some(%d)\n",count,count);
            else printf("    assert celt_fixed_packet(mut d,mode,m,mut k,[],%d,mut pcm) is .Some(%d)\n",count/down,count/down);
        }
        else {
            printf("    let p%d=[%uu8",frame,p[0]);
            for(int i=1;i<bytes;i++) printf(",%u",p[i]);
            printf("]\n");
            if(down==1) printf("    assert d.decode_frame(p%d,%d,mut pcm) is .Some(%d)\n",frame,count,count);
            else printf("    assert celt_fixed_packet(mut d,mode,m,mut k,p%d,%d,mut pcm) is .Some(%d)\n",frame,count/down,count/down);
        }
        if(down==1) {
            int pitch;
            check(opus_custom_decoder_ctl(d,OPUS_GET_PITCH(&pitch)));
            printf("    assert d.final_range()==%uu32\n    assert d.pitch()==%d\n",range,pitch);
        } else printf("    assert d.rng==%uu32\n",range);
        printf("    assert fixed_decoder_digest(pcm)==%" PRIu64 "u64\n",h);
    }
    printf("}\n");
    opus_custom_encoder_destroy(e);
    if(down>1) free(d); else opus_custom_decoder_destroy(d);
    opus_custom_mode_destroy(m);
}

int main(void)
{
#ifdef TEST_LONG_PLC
    for(int ch=1;ch<=2;ch++) {
        for(int lm=0;lm<4;lm++) {
            emit(48000,960,ch,ch,lm,0,1,0);
            emit(48000,960,ch,ch,lm,0,3,0);
        }
        emit(8000,80,ch,ch,0,1,1,0);
        emit(96000,960,ch,ch,0,1,1,0);
    }
    return 0;
#endif
    const int rates[]={8000,16000,22050,32000,44100,48000,64000,96000};
    const int sizes[]={40,48,60,64,80,96,120,160,240,320,480,512,720,960,1024};
    for(unsigned r=0;r<sizeof(rates)/sizeof(*rates);r++) {
        for(unsigned s=0;s<sizeof(sizes)/sizeof(*sizes);s++) {
            int err,n=sizes[s]/2;
            while(n%2==0)n/=2;
            while(n%3==0)n/=3;
            while(n%5==0)n/=5;
            if(n!=1||(rates[r]==48000&&(sizes[s]==120||sizes[s]==240||sizes[s]==480))) continue;
            OpusCustomMode *m=opus_custom_mode_create(rates[r],sizes[s],&err);
            if(!m) continue;
            int lm=m->maxLM;
            opus_custom_mode_destroy(m);
            for(int c=1;c<=2;c++) for(int coded=1;coded<=2;coded++) {
                emit(rates[r],sizes[s],c,coded,lm,(c+coded+s)%2,1,0);
                if(lm>0&&(c+coded+s)%3==0) emit(rates[r],sizes[s],c,coded,lm-1,(c+coded+s+1)%2,1,0);
            }
        }
    }
    const int downs[]={1,2,3,4,6};
    for(unsigned j=0;j<sizeof(downs)/sizeof(*downs);j++)
        for(int lm=0;lm<4;lm++) for(int c=1;c<=2;c++) for(int coded=1;coded<=2;coded++)
        {
            emit(48000,960,c,coded,lm,0,downs[j],17);
            if(downs[j]>1) emit(48000,960,c,coded,lm,0,downs[j],0);
        }
    return 0;
}
