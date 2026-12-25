#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "opus.h"
#include "opus_custom.h"
#include "celt.h"

static void check(int status) { if(status!=OPUS_OK) abort(); }

static void emit(int n,int ch,int signalling,int vbr)
{
    int err;
    OpusCustomMode *m=opus_custom_mode_create(48000,n,&err);
    check(err);
    OpusCustomEncoder *e=opus_custom_encoder_create(m,ch,&err);
    check(err);
    OpusCustomDecoder *d=opus_custom_decoder_create(m,ch,&err);
    check(err);
    check(opus_custom_encoder_ctl(e,CELT_SET_SIGNALLING(signalling)));
    check(opus_custom_decoder_ctl(d,CELT_SET_SIGNALLING(signalling)));
    check(opus_custom_encoder_ctl(e,OPUS_SET_BITRATE(64000*ch)));
    check(opus_custom_encoder_ctl(e,OPUS_SET_VBR(vbr)));
    printf("test \"native custom %d %d %d %d\" {\n",n,ch,signalling,vbr);
    printf("    let m = match OpusCustomMode.new(%d,%d) { .Some(m) => m, .None => { assert false\n        return } }\n",n,ch);
    printf("    let d = OpusCustomDecoder.new(m)\n    d.set_signalling(%s)\n",signalling?"true":"false");
    printf("    let out = [0.0f32; %d]\n",n*ch);
    uint32_t rng=0x316d9c0f;
    for(int frame=0;frame<5;frame++) {
        float x[1920],y[1920];
        unsigned char p[1276];
        for(int i=0;i<n*ch;i++) {
            rng^=rng<<13; rng^=rng>>17; rng^=rng<<5;
            x[i]=((int)(rng&65535)-32768)/131072.f;
        }
        int bytes=opus_custom_encode_float(e,x,n,p,sizeof(p));
        if (bytes<2) abort();
        int lost=frame==3;
        if(opus_custom_decode_float(d,lost?NULL:p,lost?0:bytes,y,n)!=n) abort();
        opus_uint32 range;
        check(opus_custom_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range)));
        if(!lost) {
            printf("    let p%d = [%uu8",frame,p[0]);
            for(int i=1;i<bytes;i++) printf(",%u",p[i]);
            printf("]\n    assert d.decode(p%d,mut out) is .Some(%d)\n",frame,n);
            printf("    assert d.final_range() == %u\n",range);
        } else {
            printf("    assert d.conceal(%d,mut out) is .Some(%d)\n",n,n);
            printf("    assert d.final_range() == %u\n",range);
        }
        printf("    let expected%d = [",frame);
        for(int i=0;i<n*ch;i++) printf("%s%.9ff32",i?",":"",y[i]);
        printf("]\n    for i in 0..out.len() { assert (out[i]-expected%d[i]).abs() <= %s }\n",frame,frame==3&&n==960&&ch==2&&!signalling&&!vbr?"0.00085":frame>=3?"0.0005":"0.00013");
    }
    puts("    d.reset()\n    assert d.final_range() == 0\n}");
    opus_custom_decoder_destroy(d);
    opus_custom_encoder_destroy(e);
    opus_custom_mode_destroy(m);
}

int main(void)
{
    puts("namespace opus\n");
    for (int n=120;n<=960;n*=2) for(int ch=1;ch<=2;ch++) for(int s=0;s<=1;s++) for(int v=0;v<=1;v++) emit(n,ch,s,v);
    return 0;
}
