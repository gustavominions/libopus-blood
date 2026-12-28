#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "opus.h"
#include "opus_multistream.h"
#include "opus_projection.h"
#include "opus_private.h"

static void check(int status) { if(status!=OPUS_OK) abort(); }

static void emit(int rate, int channels, int format)
{
    int err, samples=rate/50, streams=2, coupled=channels==4?2:1, coded=streams+coupled;
    unsigned char mapping[]={0,1,2,3};
    unsigned char matrix[32];
    for(int col=0;col<coded;col++) for(int row=0;row<channels;row++) {
        int v=row==col?16384:(row+col)%2? -8192:4096;
        unsigned value=(unsigned)v&65535;
        matrix[2*(col*channels+row)]=value&255;
        matrix[2*(col*channels+row)+1]=value>>8;
    }
    OpusMSEncoder *e=opus_multistream_encoder_create(48000,coded,streams,coupled,mapping,OPUS_APPLICATION_VOIP,&err);
    check(err);
    for(int s=0;s<streams;s++) {
        OpusEncoder *enc;
        check(opus_multistream_encoder_ctl(e,OPUS_MULTISTREAM_GET_ENCODER_STATE(s,&enc)));
        check(opus_encoder_ctl(enc,OPUS_SET_FORCE_MODE(MODE_SILK_ONLY)));
        check(opus_encoder_ctl(enc,OPUS_SET_BANDWIDTH(OPUS_BANDWIDTH_WIDEBAND)));
        check(opus_encoder_ctl(enc,OPUS_SET_INBAND_FEC(1)));
        check(opus_encoder_ctl(enc,OPUS_SET_PACKET_LOSS_PERC(30)));
    }
    check(opus_multistream_encoder_ctl(e,OPUS_SET_BITRATE(112000*coded/3)));
    check(opus_multistream_encoder_ctl(e,OPUS_SET_VBR(0)));
    OpusProjectionDecoder *d=opus_projection_decoder_create(rate,channels,streams,coupled,matrix,coded*channels*2,&err);
    check(err);
    unsigned char packets[8][4096];
    int lengths[8], filtered[4]={0};
    uint32_t rng=0x42a32f5b;
    for(int f=0;f<8;f++) {
        opus_int16 pcm[3840];
        for(int i=0;i<960*coded;i++) {
            rng^=rng<<13; rng^=rng>>17; rng^=rng<<5;
            int x=(int)(rng&65535)-32768,c=i%coded;
            filtered[c]=(3*filtered[c]+x)/4;
            pcm[i]=filtered[c]/2;
        }
        lengths[f]=opus_multistream_encode(e,pcm,960,packets[f],sizeof(packets[f]));
        if(lengths[f]<1) abort();
    }
    const unsigned char *frame_data[48];
    opus_int16 sizes[48];
    opus_int32 offset;
    unsigned char toc;
    if(opus_packet_parse_impl(packets[2],lengths[2],1,&toc,frame_data,sizes,NULL,&offset,NULL,NULL)<1 ||
       (toc&128) || sizes[0]==0 || !(frame_data[0][0]&80) ||
       opus_packet_has_lbrr(packets[2]+offset,lengths[2]-offset)!=1) abort();
    printf("test \"native projection %d %dch format%d\" {\n",rate,channels,format);
    printf("    let matrix = [%uu8",matrix[0]);
    for(int i=1;i<coded*channels*2;i++) printf(",%u",matrix[i]);
#if defined(FIXED_POINT) && defined(ENABLE_RES24)
    const char *decoder="OpusFixedProjectionDecoder.new_res24";
#elif defined(FIXED_POINT)
    const char *decoder="OpusFixedProjectionDecoder.new_rate";
#else
    const char *decoder="OpusProjectionDecoder.new_rate";
#endif
    printf("]\n    let d = match %s(%d,%d,%d,%d,matrix) { .Some(d) => d, .None => { assert false\n        return } }\n",decoder,rate,channels,streams,coupled);
    printf("    let output = [%s; %d]\n",format==0?"0i16":format==1?"0i32":"0.0f32",samples*channels);
    int order[]={0,2,2,3,-1,5,6};
    for(int f=0;f<7;f++) {
        int at=order[f], lost=f==1;
        const unsigned char *p=at<0?NULL:packets[at];
        int len=at<0?0:lengths[at];
        if(f==5) {
            check(opus_projection_decoder_ctl(d,OPUS_SET_GAIN(-1536)));
            puts("    assert d.set_gain(-1536)");
        }
        opus_int16 short_pcm[3840]; opus_int32 pcm24[3840]; float fp[3840];
        int n=format==0?opus_projection_decode(d,p,len,short_pcm,samples,lost):
#if defined(FIXED_POINT)
            opus_projection_decode24(d,p,len,pcm24,samples,lost);
#else
            format==1?opus_projection_decode24(d,p,len,pcm24,samples,lost):
            opus_projection_decode_float(d,p,len,fp,samples,lost);
#endif
        if(n!=samples) abort();
        opus_uint32 range;
        check(opus_projection_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range)));
        if(len) {
            printf("    let p%d = [%uu8",f,p[0]);
            for(int j=1;j<len;j++) printf(",%u",p[j]);
            puts("]");
        }
        const char *suffix=format==0?"":format==1?"24":"_float";
        if(at<0) printf("    assert d.conceal%s(%d,mut output) == %d\n",suffix,samples,samples);
        else if(lost) printf("    assert d.decode_fec%s(p%d,%d,mut output) is .Some(%d)\n",suffix,f,samples,samples);
        else printf("    assert d.decode%s(p%d,mut output) is .Some(%d)\n",suffix,f,samples);
        printf("    assert d.final_range() == %u\n",range);
        printf("    assert d.last_packet_duration() == %d\n",samples);
        printf("    let expected%d = [",f);
        for(int i=0;i<samples*channels;i++) {
            if(i) putchar(',');
            if(format==0) printf("%di16",short_pcm[i]);
            else if(format==1) printf("%di32",pcm24[i]);
            else printf("%.9ff32",fp[i]);
        }
        puts("]");
#if defined(FIXED_POINT)
        printf("    for i in 0..output.len() { assert output[i] == expected%d[i] }\n",f);
#else
        if(format==0) printf("    for i in 0..output.len() { assert (output[i].to_i32()-expected%d[i].to_i32()).abs() <= 4 }\n",f);
        else if(format==1) printf("    for i in 0..output.len() { assert (output[i]-expected%d[i]).abs() <= 1024 }\n",f);
        else printf("    for i in 0..output.len() { assert (output[i]-expected%d[i]).abs() <= 0.00013 }\n",f);
#endif
    }
    puts("    d.reset()\n    assert d.gain() == -1536\n    assert d.final_range() == 0\n}");
    opus_multistream_encoder_destroy(e);
    opus_projection_decoder_destroy(d);
}

int main(void)
{
    int rates[]={8000,12000,16000,24000,48000};
    puts("namespace opus\n");
#if defined(FIXED_POINT)
    int formats=2;
#else
    int formats=3;
#endif
    for(int r=0;r<5;r++) for(int channels=2;channels<=4;channels++) for(int format=0;format<formats;format++)
        emit(rates[r],channels,format);
    return 0;
}
