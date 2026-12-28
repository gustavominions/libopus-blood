#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "opus.h"
#include "opus_private.h"

static int generate(int rate,int ch,int ms,const char *path,int out_rate,int force_stereo,int hybrid)
{
    if((ms!=10&&ms!=20&&ms!=40&&ms!=60)||(hybrid&&rate!=48000))return 1;
    int n=rate*ms/1000,err,period=rate/125;
    OpusEncoder *e=opus_encoder_create(rate,ch,OPUS_APPLICATION_VOIP,&err);
    if(!e||err)return 1;
    opus_encoder_ctl(e,OPUS_SET_FORCE_MODE(hybrid?MODE_HYBRID:MODE_SILK_ONLY));
    if(force_stereo&&opus_encoder_ctl(e,OPUS_SET_FORCE_CHANNELS(2)))return 1;
    opus_encoder_ctl(e,OPUS_SET_BANDWIDTH(hybrid?OPUS_BANDWIDTH_FULLBAND:rate==8000?OPUS_BANDWIDTH_NARROWBAND:rate==12000?OPUS_BANDWIDTH_MEDIUMBAND:OPUS_BANDWIDTH_WIDEBAND));
    opus_encoder_ctl(e,OPUS_SET_BITRATE((hybrid?32000:24000)*ch));
    opus_encoder_ctl(e,OPUS_SET_COMPLEXITY(5));
    opus_encoder_ctl(e,OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE));
    opus_encoder_ctl(e,OPUS_SET_VBR_CONSTRAINT(0));
    FILE *out=fopen(path,"wb");
    if(!out)return 2;
    uint32_t header[]={out_rate,ch,out_rate*ms/1000,64},seed=0x7de1b637u;
    if(fwrite(header,4,4,out)!=4)return 3;
    for(int f=0;f<64;f++){
        opus_int16 pcm[n*ch];unsigned char packet[1276];
        for(int i=0;i<n;i++){
            int phase=(f*n+i)%period,p=phase<period/2?phase:period-phase;
            int tri=48000*p/period-12000;
            for(int c=0;c<ch;c++){
                int v=tri;
                if(force_stereo&&c==1){
                    int p2=rate/193,phase2=(f*n+i)%p2;
                    v=48000*(phase2<p2/2?phase2:p2-phase2)/p2-12000;
                }
                seed=1664525u*seed+1013904223u;
                pcm[i*ch+c]=v+((int16_t)(seed>>16)>>6)/(c+1);
            }
        }
        int bytes=opus_encode(e,pcm,n,packet,sizeof(packet));
        if(bytes<1||(force_stereo&&opus_packet_get_nb_channels(packet)!=2))return 4;
        if(hybrid?(packet[0]>>3)<12||(packet[0]>>3)>=16:(packet[0]>>3)>=12)return 4;
        uint32_t len=bytes;
        if(fwrite(&len,4,1,out)!=1||fwrite(packet,1,len,out)!=len)return 3;
    }
    fclose(out);opus_encoder_destroy(e);
    return 0;
}

static int decode(const char *path,int loss,int verify)
{
    FILE *in=fopen(path,"rb");if(!in)return 1;
    uint32_t header[4],lengths[64];
    unsigned char packets[64][1276];
    if(fread(header,4,4,in)!=4||header[3]!=64)return 2;
    int rate=header[0],ch=header[1],n=header[2],err;
    if(ch<1||ch>2||n<1||n*ch>11520)return 2;
    for(int i=0;i<64;i++){
        if(fread(&lengths[i],4,1,in)!=1||lengths[i]<1||lengths[i]>1276)return 2;
        if(fread(packets[i],1,lengths[i],in)!=lengths[i])return 2;
    }
    fclose(in);
    OpusDecoder *d=opus_decoder_create(rate,ch,&err);if(!d||err)return 3;
    uint64_t h=UINT64_C(14695981039346656037);
    opus_int16 pcm[n*ch];
    for(int f=0;f<(verify?256:8192);f++){
        int j=f%64,lost=loss&&f%4!=0;
        int got=opus_decode(d,lost?NULL:packets[j],lost?0:lengths[j],pcm,n,0);
        if(got!=n)return 4;
        uint32_t range;opus_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range));
        h=(h^range)*UINT64_C(1099511628211);
        if(verify)for(int i=0;i<n*ch;i++)h=(h^(uint16_t)pcm[i])*UINT64_C(1099511628211);
        else h=(h^(uint16_t)pcm[f%(n*ch)])*UINT64_C(1099511628211);
    }
    printf("%" PRIu64 "\n",h);
    opus_decoder_destroy(d);
    return 0;
}

int main(int argc,char **argv)
{
    if((argc==6||argc==7||argc==8||argc==9)&&strcmp(argv[1],"generate")==0)return generate(atoi(argv[2]),atoi(argv[3]),atoi(argv[4]),argv[5],argc>=7?atoi(argv[6]):atoi(argv[2]),argc>=8?atoi(argv[7]):0,argc==9&&!strcmp(argv[8],"hybrid"));
    if((argc==4||argc==5)&&strcmp(argv[1],"decode")==0)return decode(argv[2],strcmp(argv[3],"loss")==0,argc==5&&!strcmp(argv[4],"verify"));
    return 1;
}
