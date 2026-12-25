#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "opus.h"
#include "opus_custom.h"
#include "celt.h"
#include "modes.h"

static void check(int status) { if (status != OPUS_OK) abort(); }

static void emit(int rate, int n, int channels, int coded, int lm, int signalling)
{
    int err;
    OpusCustomMode *m = opus_custom_mode_create(rate, n, &err);
    check(err);
    OpusCustomEncoder *e = opus_custom_encoder_create(m, coded, &err);
    check(err);
    OpusCustomDecoder *d = opus_custom_decoder_create(m, channels, &err);
    check(err);
    check(opus_custom_encoder_ctl(e, CELT_SET_SIGNALLING(signalling)));
    check(opus_custom_decoder_ctl(d, CELT_SET_SIGNALLING(signalling)));
    check(opus_custom_decoder_ctl(d, CELT_SET_CHANNELS(coded)));
    check(opus_custom_encoder_ctl(e, OPUS_SET_BITRATE(64000*coded)));
    check(opus_custom_encoder_ctl(e, OPUS_SET_VBR(0)));
    int count = m->shortMdctSize << lm;
    printf("test \"native dynamic %d %d %d %d %d %d\" {\n",rate,n,channels,coded,lm,signalling);
    printf("    let m = match celt_mode_new(%d,%d) { .Some(m) => m, .None => { assert false\n        return } }\n",rate,n);
    printf("    let d = celt_dynamic_decoder_new(m,%d)\n    let k = CeltDynamicScratch {}\n",channels);
    printf("    d.signalling=%s\n    d.coded=%d\n",signalling?"true":"false",coded);
    printf("    let left = [0.0f32;%d]\n    let right = [0.0f32;%d]\n",count,count);
    uint32_t rng=0x376d9c0f;
    for (int frame=0;frame<7;frame++) {
        float x[2048], y[2048];
        unsigned char p[1275];
        for (int i=0;i<count*coded;i++) {
            rng^=rng<<13; rng^=rng>>17; rng^=rng<<5;
            x[i]=frame==0?0:frame>=2?(((i/coded+frame*count)%101)<35?0.12f:-0.06f)+((int)(rng&65535)-32768)/1048576.f:((int)(rng&65535)-32768)/131072.f;
        }
        int bytes=opus_custom_encode_float(e,x,count,p,sizeof(p));
        int lost=frame==0 || frame==4 || frame==5;
        if (bytes<=1 || opus_custom_decode_float(d,lost?NULL:p,lost?0:bytes,y,count)!=count) abort();
        uint32_t range;
        check(opus_custom_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range)));
        if (lost) printf("    let p%d=[0u8",frame);
        else {
            printf("    let p%d=[%uu8",frame,p[0]);
            for (int i=1;i<bytes;i++) printf(",%u",p[i]);
        }
        printf("]\n");
        printf("    assert celt_dynamic_packet(mut d,m,mut k,p%d[..%d],%d,mut left,mut right) is .Some(%d)\n",frame,lost?0:bytes,count,count);
        printf("    assert d.rng==%u\n",range);
        printf("    let expected%d=[",frame);
        for (int i=0;i<count*channels;i++) printf("%s%.10ff32",i?",":"",y[i]);
        double tol=0.00025;
        if (frame>=4 && rate==16000 && n==60 && lm==0 && coded==2 && channels==2 && signalling) tol=0.0045;
        if (frame>=4 && rate==96000 && n==240 && lm==0 && coded==1 && channels==1 && !signalling) tol=0.001;
        printf("]\n    for i in 0..%du64 { assert (left[i]-expected%d[%d*i]).abs()<%.8f",count,frame,channels,tol);
        if (channels==2) printf("\n        assert (right[i]-expected%d[2*i+1]).abs()<%.8f",frame,tol);
        printf(" }\n");
    }
    printf("}\n");
    opus_custom_encoder_destroy(e);
    opus_custom_decoder_destroy(d);
    opus_custom_mode_destroy(m);
}

int main(void)
{
    puts("namespace opus\n");
    const int rates[]={8000,16000,22050,32000,44100,48000,64000,96000};
    const int sizes[]={40,48,60,64,80,96,120,160,240,320,480,512,720,960,1024};
    for (unsigned r=0;r<sizeof(rates)/sizeof(*rates);r++) {
        for (unsigned s=0;s<sizeof(sizes)/sizeof(*sizes);s++) {
            int err;
            /* Restrict to smooth FFT lengths. */
            int n=sizes[s]/2;
            while (n%2==0) n/=2;
            while (n%3==0) n/=3;
            while (n%5==0) n/=5;
            if(n!=1) continue;
            OpusCustomMode *m=opus_custom_mode_create(rates[r],sizes[s],&err);
            if (!m) continue;
            int lm=m->maxLM;
            opus_custom_mode_destroy(m);
            for(int c=1;c<=2;c++) for(int coded=1;coded<=2;coded++) {
                emit(rates[r],sizes[s],c,coded,lm,(c+coded+s)%2);
                if (lm>0 && (c+coded+s)%3==0) emit(rates[r],sizes[s],c,coded,lm-1,(c+coded+s+1)%2);
            }
        }
    }
    return 0;
}
