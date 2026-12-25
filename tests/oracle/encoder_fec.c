#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "opus.h"

static void check(int status) { if (status != OPUS_OK) abort(); }

static int mode(const unsigned char *p)
{
    return p[0] & 128 ? 2 : (p[0]&96)==96 ? 1 : 0;
}

int main(void)
{
    unsigned id, range;
    int rate, ch, ms, fec, voice, count=0, f=0, err;
    int lbrr_a=0, lbrr_b=0, recover=0, total=0;
    int ma[3], mb[3], pc=0, nc=0;
    uint32_t seed=0;
    int filtered=0;
    unsigned char p[7664], q[7664];
    char hex[15329];
    opus_int16 pcm[5760], decoded[5760], recovered[5760];
    OpusEncoder *e=NULL;
    OpusDecoder *a=NULL, *b=NULL;
    while (scanf("%u %d %d %d %d %d %u %15328s",&id,&rate,&ch,&ms,&fec,&voice,&range,hex)==8) {
        int n=rate*ms/1000;
        if (!f) {
            e=opus_encoder_create(rate,ch,OPUS_APPLICATION_VOIP,&err); check(err);
            a=opus_decoder_create(rate,ch,&err); check(err);
            b=opus_decoder_create(rate,ch,&err); check(err);
            check(opus_encoder_ctl(e,OPUS_SET_BITRATE(ch*(voice?24000:96000))));
            check(opus_encoder_ctl(e,OPUS_SET_SIGNAL(voice?OPUS_SIGNAL_VOICE:OPUS_SIGNAL_MUSIC)));
            check(opus_encoder_ctl(e,OPUS_SET_PACKET_LOSS_PERC(30)));
            check(opus_encoder_ctl(e,OPUS_SET_VBR(0)));
            check(opus_encoder_ctl(e,OPUS_SET_COMPLEXITY(5)));
            check(opus_encoder_ctl(e,OPUS_SET_INBAND_FEC(fec)));
            seed=0x43531312; filtered=0;
            memset(ma,0,sizeof(ma)); memset(mb,0,sizeof(mb));
        }
        int len=strlen(hex)/2;
        for (int i=0;i<len;i++) { unsigned x; if(sscanf(hex+2*i,"%2x",&x)!=1) return 1; p[i]=x; }
        for (int i=0;i<n*ch;i++) {
            seed ^= seed<<13; seed ^= seed>>17; seed ^= seed<<5;
            int x=(int)(seed&65535)-32768;
            filtered=(3*filtered+x)/4; pcm[i]=filtered/2;
        }
        int size=opus_encode(e,pcm,n,q,sizeof(q));
        if(size<1) return 2;
        int actual=opus_packet_has_lbrr(p,len), expected=opus_packet_has_lbrr(q,size);
        if (actual<0 || expected<0) return 3;
        if (actual != expected) {
            fprintf(stderr,"unexpected LBRR case %u frame %d %d/%d\n",id,f,actual,expected);
            return 9;
        }
        if (rate==16000 && ch==1 && ms==60 && voice && fec) {
            opus_uint32 native_range;
            check(opus_encoder_ctl(e,OPUS_GET_FINAL_RANGE(&native_range)));
            if (native_range!=range) {
                fprintf(stderr,"60 ms FEC range mismatch case %u frame %d %u/%u\n",id,f,range,native_range);
                return 11;
            }
            if (size!=len || memcmp(p,q,len)) {
                fprintf(stderr,"60 ms FEC packet mismatch case %u frame %d\n",id,f);
                return 12;
            }
        }
        lbrr_a+=actual; lbrr_b+=expected; ma[mode(p)]++; mb[mode(q)]++;
        pc+=len; nc+=size;
        opus_uint32 rng;
        if(opus_decode(a,p,len,decoded,n,0)!=n) return 4;
        check(opus_decoder_ctl(a,OPUS_GET_FINAL_RANGE(&rng)));
        if(rng!=range) { fprintf(stderr,"case %u frame %d range %u/%u\n",id,f,rng,range); return 5; }
        if (f%3==2 && actual) {
            if(opus_decode(b,p,len,recovered,n,1)!=n) return 6;
            recover++; total++;
        }
        if (f%3!=1) {
            if(opus_decode(b,p,len,recovered,n,0)!=n) return 7;
        }
        if (++f==8) {
            if(pc!=nc || memcmp(ma,mb,sizeof(ma))) return 10;
            printf("%u %d %d %d %d %d lbrr %d/%d modes %d,%d,%d/%d,%d,%d bytes %d/%d recovered %d\n",id,rate,ch,ms,fec,voice,lbrr_a,lbrr_b,
                ma[0],ma[1],ma[2],mb[0],mb[1],mb[2],pc,nc,recover);
            if(!fec && lbrr_a) return 8;
            opus_encoder_destroy(e); opus_decoder_destroy(a); opus_decoder_destroy(b);
            f=lbrr_a=lbrr_b=recover=pc=nc=0; count++;
        }
    }
    fflush(stdout);
    fprintf(stderr,"%d configs, all LBRR flags match, %d FEC recoveries\n",count,total);
    return f || count!=240 || total!=234;
}
