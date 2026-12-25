#include <stdio.h>
#include <stdlib.h>
#include "opus.h"

static void check(int status) { if (status != OPUS_OK) abort(); }

int main(void)
{
    puts("namespace opus\n");
    int rates[] = {8000, 12000, 16000, 24000, 48000};
    int apps[] = {OPUS_APPLICATION_VOIP, OPUS_APPLICATION_AUDIO, OPUS_APPLICATION_RESTRICTED_LOWDELAY};
    for (int r=0; r<5; r++) for (int a=0; a<3; a++) for (int c=0; c<2; c++) {
        int rate=rates[r], frame=rate/50, err, complexity=c?9:0;
        OpusEncoder *enc=opus_encoder_create(rate,1,apps[a],&err);
        check(err);
        check(opus_encoder_ctl(enc,OPUS_SET_BITRATE(32000)));
        check(opus_encoder_ctl(enc,OPUS_SET_DTX(1)));
        check(opus_encoder_ctl(enc,OPUS_SET_COMPLEXITY(complexity)));
        check(opus_encoder_ctl(enc,OPUS_SET_LSB_DEPTH(12)));
        check(opus_encoder_ctl(enc,OPUS_SET_PREDICTION_DISABLED(1)));
        opus_int16 pcm[960]={0};
        unsigned char packet[1276];
        printf("test \"upstream encoder dtx %d %d %d\" {\n",rate,apps[a],complexity);
        printf("    let e = match OpusEncoder.new(%d, 1, %s) { .Some(e) => e, .None => { assert false\n        return } }\n",rate,a==0?".Voip":a==1?".Audio":".LowDelay");
        printf("    assert e.configure_checked(OpusConfig { bitrate: 32000, dtx: true, complexity: %d })\n",complexity);
        printf("    assert e.set_lsb_depth(12)\n    e.set_prediction_disabled(true)\n");
        printf("    let k = OpusEncScratch.new()\n    let pcm = [0i16; %d]\n    let out = [0u8; 1276]\n",frame);
        printf("    let dropped = ["); 
        int drop[55], dtx[55];
        for (int f=0; f<55; f++) {
            for (int i=0; i<frame; i++) pcm[i] = f<40?0:(i*26729%16384)-8192;
            int n=opus_encode(enc,pcm,frame,packet,sizeof(packet));
            if (n<1) abort();
            drop[f]=n==1;
            check(opus_encoder_ctl(enc,OPUS_GET_IN_DTX(&dtx[f])));
            printf("%s%s",f?",":"",drop[f]?"true":"false");
        }
        printf("]\n    let states = [");
        for (int f=0; f<55; f++) printf("%s%s",f?",":"",dtx[f]?"true":"false");
        printf("]\n    for f in 0..55 {\n        if f == 40 { for i in 0..pcm.len() { pcm[i] = ((i*26729%%16384).to_i32()-8192).to_i16() } }\n");
        printf("        if e.encode(mut k, pcm, mut out) is .Some(n) {\n            assert (n == 1) == dropped[f]\n            assert e.in_dtx() == states[f]\n        } else { assert false }\n    }\n");
        printf("    e.reset()\n    assert e.lsb_depth() == 12\n    assert e.prediction_disabled()\n    assert !e.in_dtx()\n}\n");
        opus_encoder_destroy(enc);
    }
    return 0;
}
