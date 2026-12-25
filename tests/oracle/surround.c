#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "opus_multistream.h"
#include "opus.h"
#include "opus_private.h"

int main(void)
{
    int family, channels, valid;
    for (int i=0;i<1275;i++) {
        if (scanf("%d %d %d",&family,&channels,&valid)!=3) return 1;
        if (valid != (opus_multistream_surround_encoder_get_size(channels,family)>0)) {
            fprintf(stderr,"layout %d/%d\n",family,channels);
            return 2;
        }
    }
    int id, rate, streams, coupled, cbr, count=0;
    unsigned range;
    char maphex[511], hex[262145];
    unsigned char mapping[255], packet[131072], native[131072];
    while (scanf("%d %d %d %d %d %d %d %510s",&id,&rate,&channels,&family,&streams,&coupled,&cbr,maphex)==8) {
        int err, ns, nc, rates[255], n=rate/50, bitrate=channels*24000;
        OpusMSEncoder *e=opus_multistream_surround_encoder_create(rate,channels,family,&ns,&nc,mapping,OPUS_APPLICATION_AUDIO,&err);
        if (!e || err || ns!=streams || nc!=coupled) return 3;
        for (int i=0;i<channels;i++) {
            unsigned b;
            if (sscanf(maphex+2*i,"%2x",&b)!=1 || b!=mapping[i]) return 4;
        }
        for (int i=0;i<streams;i++) if (scanf("%d",rates+i)!=1) return 5;
        opus_multistream_encoder_ctl(e,OPUS_SET_BITRATE(bitrate));
        opus_multistream_encoder_ctl(e,OPUS_SET_VBR(1));
        opus_multistream_encoder_ctl(e,OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE));
        opus_multistream_encoder_ctl(e,OPUS_SET_COMPLEXITY(3));
        opus_int16 *pcm=calloc(n*channels,sizeof(*pcm));
        if (!pcm || opus_multistream_encode(e,pcm,n,native,sizeof(native))<0) return 6;
        for (int i=0;i<streams;i++) {
            OpusEncoder *sub;
            int br;
            opus_multistream_encoder_ctl(e,OPUS_MULTISTREAM_GET_ENCODER_STATE(i,&sub));
            opus_encoder_ctl(sub,OPUS_GET_BITRATE(&br));
            if (br!=rates[i]) {
                fprintf(stderr,"case %d family %d channels %d stream %d rate %d/%d\n",id,family,channels,i,rates[i],br);
                return 7;
            }
        }
        if (scanf("%u %262144s",&range,hex)!=2) return 8;
        int len=strlen(hex)/2;
        for (int i=0;i<len;i++) {
            unsigned b;
            if (sscanf(hex+2*i,"%2x",&b)!=1) return 9;
            packet[i]=b;
        }
        int offset=0;
        for (int i=0;i<streams;i++) {
            unsigned char toc;
            const unsigned char *frames[48];
            opus_int16 sizes[48];
            opus_int32 consumed;
            if (opus_packet_parse_impl(packet+offset,len-offset,i<streams-1,&toc,frames,sizes,NULL,&consumed,NULL,NULL)<0) return 12;
            if ((family==2 || (family==1 && channels>2 && (i<coupled || (channels>=6 && i==streams-1)))) && !(toc&0x80)) return 13;
            if (family==1 && channels>2 && i<coupled && !(toc&4)) return 14;
            if (family==1 && channels>=6 && i==streams-1 && (toc&0x60)) return 15;
            offset+=consumed;
        }
        OpusMSDecoder *d=opus_multistream_decoder_create(rate,channels,streams,coupled,mapping,&err);
        if (!d || err) return 10;
        int got=opus_multistream_decode(d,packet,len,pcm,n,0);
        unsigned rng;
        opus_multistream_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&rng));
        if (got!=n || rng!=range || (cbr && len!=bitrate/400)) {
            fprintf(stderr,"case %d family %d channels %d: samples %d/%d range %u/%u size %d/%d\n",id,family,channels,got,n,rng,range,len,bitrate/400);
            return 11;
        }
        free(pcm);
        opus_multistream_encoder_destroy(e);
        opus_multistream_decoder_destroy(d);
        count++;
    }
    printf("1275 layout checks, %d packets with native mapping, stream rates, duration, range and CBR size\n",count);
    return count==0;
}
