#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "opus.h"
#include "opus_custom.h"
#include "celt.h"
#include "modes.h"

int main(void)
{
    int rate,frame,n,ch,vbr,sig,complexity,trial,bytes,err,count=0;
    uint32_t range;
    OpusCustomMode *m=NULL;
    OpusCustomDecoder *d=NULL,*reference=NULL;
    OpusCustomEncoder *encoder=NULL;
    uint32_t seed=0x376d9c0f;
    double error=0,ref_error=0,min_delta=1e9,max_delta=-1e9,min_ratio=1e9,max_ratio=0;
    int bytes_total=0,ref_total=0,configs=0;
    float previous[2048]={0};
    while (scanf("%d %d %d %d %d %d %d %d %d %u",&rate,&frame,&n,&ch,&vbr,&sig,&complexity,&trial,&bytes,&range)==10) {
        if (trial==0) {
            if (d) {
                opus_custom_decoder_destroy(d);
                opus_custom_decoder_destroy(reference);
                opus_custom_encoder_destroy(encoder);
                double delta=10*log10((ref_error+1e-20)/(error+1e-20));
                double ratio=(double)bytes_total/ref_total;
                if(delta<min_delta) min_delta=delta;
                if(delta>max_delta) max_delta=delta;
                if(ratio<min_ratio) min_ratio=ratio;
                if(ratio>max_ratio) max_ratio=ratio;
                configs++;
            }
            seed=0x376d9c0f;
            error=ref_error=0;
            bytes_total=ref_total=0;
            memset(previous,0,sizeof(previous));
            if (m) opus_custom_mode_destroy(m);
            m=opus_custom_mode_create(rate,frame,&err);
            if(!m||err) return 1;
            d=opus_custom_decoder_create(m,ch,&err);
            if(!d||err||opus_custom_decoder_ctl(d,CELT_SET_SIGNALLING(sig))) return 2;
            reference=opus_custom_decoder_create(m,ch,&err);
            if(!reference||err||opus_custom_decoder_ctl(reference,CELT_SET_SIGNALLING(sig))) return 2;
            encoder=opus_custom_encoder_create(m,ch,&err);
            if(!encoder||err||opus_custom_encoder_ctl(encoder,CELT_SET_SIGNALLING(sig))
                ||opus_custom_encoder_ctl(encoder,OPUS_SET_BITRATE(64000*ch))
                ||opus_custom_encoder_ctl(encoder,OPUS_SET_COMPLEXITY(complexity))
                ||opus_custom_encoder_ctl(encoder,OPUS_SET_VBR(vbr))) return 2;
        }
        char hex[2553];
        unsigned char p[1276];
        float y[2048];
        if (bytes<2 || bytes>1276 || scanf("%2552s",hex)!=1 || strlen(hex)!=(size_t)bytes*2) return 3;
        for (int i=0;i<bytes;i++) {
            unsigned v;
            if(sscanf(hex+2*i,"%2x",&v)!=1) return 4;
            p[i]=v;
        }
        uint32_t got=0;
        int decoded=opus_custom_decode_float(d,p,bytes,y,n);
        opus_custom_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&got));
        int expected=(64000*ch*n+4*rate)/(8*rate);
        if(expected<2+sig) expected=2+sig;
        if (decoded!=n || got!=range || (!vbr && bytes!=expected)) {
            fprintf(stderr,"%d %d %d %d vbr=%d trial=%d bytes=%d/%d range=%u/%u duration=%d/%d\n",rate,frame,n,ch,vbr,trial,bytes,expected,got,range,decoded,n);
            return 5;
        }
        float x[2048],z[2048];
        unsigned char native_packet[1276];
        for(int i=0;i<n*ch;i++) {
            seed^=seed<<13; seed^=seed>>17; seed^=seed<<5;
            x[i]=trial==0?0:trial>=2?(((i/ch+trial*n)%101)<35?0.12f:-0.06f)+((int)(seed&65535)-32768)/1048576.f:((int)(seed&65535)-32768)/131072.f;
        }
        int native_bytes=opus_custom_encode_float(encoder,x,n,native_packet,sizeof(native_packet));
        if(native_bytes<2 || opus_custom_decode_float(reference,native_packet,native_bytes,z,n)!=n) return 7;
        bytes_total+=bytes;
        ref_total+=native_bytes;
        int delay=m->overlap*ch;
        for(int i=0;i<n*ch;i++) {
            if(!isfinite(y[i])||!isfinite(z[i])) return 6;
            float v=i<delay?previous[n*ch-delay+i]:x[i-delay];
            error+=(double)(y[i]-v)*(y[i]-v);
            ref_error+=(double)(z[i]-v)*(z[i]-v);
        }
        memcpy(previous,x,n*ch*sizeof(float));
        count++;
    }
    if(d) {
        opus_custom_decoder_destroy(d);
        opus_custom_decoder_destroy(reference);
        opus_custom_encoder_destroy(encoder);
        double delta=10*log10((ref_error+1e-20)/(error+1e-20));
        double ratio=(double)bytes_total/ref_total;
        if(delta<min_delta) min_delta=delta;
        if(delta>max_delta) max_delta=delta;
        if(ratio<min_ratio) min_ratio=ratio;
        if(ratio>max_ratio) max_ratio=ratio;
        configs++;
    }
    if(m) opus_custom_mode_destroy(m);
    printf("%d dynamic encoder packets decoded by native opus; %d configs, SNR delta %.5f..%.5f dB, byte ratio %.5f..%.5f\n",count,configs,min_delta,max_delta,min_ratio,max_ratio);
    return count==0;
}
