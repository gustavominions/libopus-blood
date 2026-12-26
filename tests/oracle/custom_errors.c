#include <stdio.h>
#include "opus_custom.h"

int main(void)
{
    int err;
    OpusCustomMode *m=opus_custom_mode_create(48000,960,&err);
    if(!m||err)return 1;
    OpusCustomEncoder *e=opus_custom_encoder_create(m,2,&err);
    if(!e||err)return 1;
    OpusCustomDecoder *d=opus_custom_decoder_create(m,2,&err);
    if(!d||err)return 1;
    opus_int16 pcm[1920]={0};
    unsigned char packet[1276];
    int frames[]={0,121,240,480,960};
    int caps[]={0,1,7,32,1276};
    for(int i=0;i<5;i++)for(int j=0;j<5;j++) {
        opus_custom_encoder_ctl(e,OPUS_RESET_STATE);
        int n=opus_custom_encode(e,pcm,frames[i],packet,caps[j]);
        printf("%d %d %d\n",frames[i],caps[j],n>0?1:n);
    }
    opus_custom_encoder_ctl(e,OPUS_RESET_STATE);
    int size=opus_custom_encode(e,pcm,960,packet,sizeof(packet));
    if(size<=0)return 2;
    for(int cap=120;cap<=960;cap*=2) {
        opus_custom_decoder_ctl(d,OPUS_RESET_STATE);
        printf("decode %d %d\n",cap,opus_custom_decode(d,packet,size,pcm,cap));
    }
    opus_custom_decoder_ctl(d,OPUS_RESET_STATE);
    unsigned char invalid[]={0,0,0};
    printf("invalid %d\n",opus_custom_decode(d,invalid,sizeof(invalid),pcm,960));
    opus_custom_decoder_destroy(d);
    opus_custom_encoder_destroy(e);
    opus_custom_mode_destroy(m);
    return 0;
}
