#include <stdint.h>
#include <stdio.h>
#include "opus_custom.h"
#include "opus.h"
static void put32(uint32_t v){for(int i=0;i<4;++i)putchar((v>>(8*i))&255);}
int main(void){
 uint32_t seed=0x2e4b8a31;int id=0;
 for(int rate=48000;rate<=96000;rate*=2)for(int shortn=90;shortn<=120;shortn+=30)
 for(int lm=0;lm<4;lm++)for(int ch=1;ch<=2;ch++)for(int b=0;b<2;b++){
  int err,n=(shortn<<lm)*rate/48000;
  OpusCustomMode*m=opus_custom_mode_create(rate,n,&err);
  if(!m||err)return 1;
  OpusCustomEncoder*e=opus_custom_encoder_create(m,ch,&err);
  OpusCustomDecoder*d=opus_custom_decoder_create(m,ch,&err);
  if(!e||!d||err)return 2;
  if(opus_custom_encoder_ctl(e,OPUS_SET_QEXT(1))!=OPUS_OK)return 3;
  opus_custom_encoder_ctl(e,OPUS_SET_BITRATE((b+2)*128000*ch));
  opus_custom_encoder_ctl(e,OPUS_SET_VBR(0));
  id++;
  for(int t=0;t<6;t++){
    float pcm[3840],decoded[3840];unsigned char packet[3826];
    for(int i=0;i<n*ch;i++){seed=seed*1664525u+1013904223u;pcm[i]=((int)(seed>>16)-32768)/65536.f;if(t==2&&i<n*ch/2)pcm[i]*=.001f;}
    int len=opus_custom_encode_float(e,pcm,n,packet,sizeof(packet));
    if(len<=0){fprintf(stderr,"encode %d %d %d %d %d\n",rate,shortn,n,ch,len);return 4;}
    int got=opus_custom_decode_float(d,packet,len,decoded,n);
    if(got!=n){fprintf(stderr,"decode %d %d %d %d %d\n",rate,shortn,n,ch,got);return 5;}
    uint32_t range,erange;
    opus_custom_encoder_ctl(e,OPUS_GET_FINAL_RANGE(&erange));opus_custom_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range));
    if(range!=erange)return 6;
    put32(id);put32(rate);put32(ch);put32(n);put32(len);put32(range);
    fwrite(packet,1,len,stdout);fwrite(decoded,sizeof(float),n*ch,stdout);
  }
  opus_custom_encoder_destroy(e);opus_custom_decoder_destroy(d);opus_custom_mode_destroy(m);
 }
 return 0;
}
