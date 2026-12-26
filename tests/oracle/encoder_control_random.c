#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include "opus.h"

int main(void) {
    int rate,ch,app,f,units,reset,br,bw,maxbw,complexity,force,signal,loss,fec,dtx,vbr,constrained,pred,invert,depth,capacity,status;
    unsigned seed,rng;
    uint64_t hash;
    int cases=0,exact=0,errors=0,decode_errors=0,different=0,pcm_errors=0;
    int16_t pcm[23040],decoded[23040];
    unsigned char native[7656],packet[7656];
    char hex[15313];
    OpusEncoder *e=NULL;
    OpusDecoder *d=NULL;
    while(scanf("%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%u%d%u%" SCNu64 "%15312s",
        &rate,&ch,&app,&f,&units,&reset,&br,&bw,&maxbw,&complexity,&force,&signal,&loss,&fec,&dtx,&vbr,&constrained,&pred,&invert,&depth,&capacity,&seed,&status,&rng,&hash,hex)==26) {
        int n=rate*units/400,err;
        if(f==0) {
            if(e)opus_encoder_destroy(e);
            if(d)opus_decoder_destroy(d);
            e=opus_encoder_create(rate,ch,app,&err);
            if(!e||err)return 2;
            d=opus_decoder_create(rate,ch,&err);
            if(!d||err)return 2;
        }
        if(reset) {
            if(opus_encoder_ctl(e,OPUS_RESET_STATE)||opus_decoder_ctl(d,OPUS_RESET_STATE))return 2;
        }
        if(opus_encoder_ctl(e,OPUS_SET_BITRATE(br==0?OPUS_AUTO:br==-1?OPUS_BITRATE_MAX:br))||
           opus_encoder_ctl(e,OPUS_SET_BANDWIDTH(bw?1100+bw:OPUS_AUTO))||
           opus_encoder_ctl(e,OPUS_SET_MAX_BANDWIDTH(1100+maxbw))||
           opus_encoder_ctl(e,OPUS_SET_COMPLEXITY(complexity))||
           opus_encoder_ctl(e,OPUS_SET_FORCE_CHANNELS(force?force:OPUS_AUTO))||
           opus_encoder_ctl(e,OPUS_SET_SIGNAL(signal?3000+signal:OPUS_AUTO))||
           opus_encoder_ctl(e,OPUS_SET_PACKET_LOSS_PERC(loss))||
           opus_encoder_ctl(e,OPUS_SET_INBAND_FEC(fec))||
           opus_encoder_ctl(e,OPUS_SET_DTX(dtx))||
           opus_encoder_ctl(e,OPUS_SET_VBR(vbr))||
           opus_encoder_ctl(e,OPUS_SET_VBR_CONSTRAINT(constrained))||
           opus_encoder_ctl(e,OPUS_SET_PREDICTION_DISABLED(pred))||
           opus_encoder_ctl(e,OPUS_SET_PHASE_INVERSION_DISABLED(invert))||
           opus_encoder_ctl(e,OPUS_SET_LSB_DEPTH(depth)))return 2;
#ifdef ENABLE_QEXT
        if(opus_encoder_ctl(e,OPUS_SET_QEXT((seed&8)!=0)))return 2;
#endif
        unsigned p=seed;
        for(int i=0;i<n*ch;i++) {
            p=p*1664525u+1013904223u;
            pcm[i]=(seed&3)==0?0:(seed&3)==1?(i%97==0?16384:0):((int)(p>>16)-32768)>>((seed>>4)%7);
        }
        int len=opus_encode(e,pcm,n,native,capacity);
        if((len>0)!=(status>0)||(len<=0&&len!=status)) {
            if(errors<40)printf("status %d %d %d %d %d/%d\n",rate,ch,app,f,len,status);
            errors++;
        }
        if(status>0) {
            if(status>capacity||strlen(hex)!=2*(size_t)status)return 3;
            for(int i=0;i<status;i++){unsigned byte;if(sscanf(hex+2*i,"%2x",&byte)!=1)return 3;packet[i]=byte;}
            int got=opus_decode(d,packet,status,decoded,n,0);
            opus_uint32 r=0;
            opus_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&r));
            if(got!=n||r!=rng) {
                if(decode_errors<40)printf("decode %d %d %d %d %d/%d %u/%u\n",rate,ch,app,f,got,n,r,rng);
                decode_errors++;
            }
            uint64_t native_hash=UINT64_C(0xcbf29ce484222325);
            if(got==n) {
                for(int i=0;i<n*ch;i++)native_hash=(native_hash^(uint16_t)decoded[i])*UINT64_C(1099511628211);
                if(native_hash!=hash) {
                    if(pcm_errors<40)printf("pcm %d %d %d %d %" PRIu64 "/%" PRIu64 "\n",rate,ch,app,f,native_hash,hash);
                    pcm_errors++;
                }
            }
            if(len==status&&!memcmp(native,packet,status))exact++;
            else {
                if(different<40)printf("packet %d %d %d %d %d/%d\n",rate,ch,app,f,len,status);
                different++;
            }
        } else if(len==status)exact++;
        cases++;
    }
    if(e)opus_encoder_destroy(e);
    if(d)opus_decoder_destroy(d);
    printf("%d cases %d exact %d packet differences %d status differences %d decode differences %d pcm differences\n",cases,exact,different,errors,decode_errors,pcm_errors);
#ifdef ORACLE_RATE96
    if(cases!=1280)return 4;
#else
    if(cases!=6400)return 4;
#endif
    return exact!=cases||errors||decode_errors||pcm_errors;
}
