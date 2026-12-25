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
#ifdef PLC
  const int frames=18;
#else
  const int frames=6;
#endif
  for(int t=0;t<frames;t++){
#ifdef PLC
    int lost=(t>=3&&t<=4)||(t>=7&&t<=16);
#else
    int lost=0;
#endif
#if defined(FIXED_POINT) && defined(ENABLE_RES24)
    int32_t pcm[3840],decoded[3840];
#elif defined(FIXED_POINT)
    int16_t pcm[3840],decoded[3840];
#else
    float pcm[3840],decoded[3840];
#endif
    unsigned char packet[3826];
    for(int i=0;i<n*ch;i++){
      seed=seed*1664525u+1013904223u;
#if defined(FIXED_POINT) && defined(ENABLE_RES24)
      pcm[i]=((int)(seed>>8)-8388608)/2;
      if(t==2&&i<n*ch/2)pcm[i]/=1000;
#elif defined(FIXED_POINT)
      pcm[i]=((int)(seed>>16)-32768)/2;
      if(t==2&&i<n*ch/2)pcm[i]/=1000;
#else
      pcm[i]=((int)(seed>>16)-32768)/65536.f;
      if(t==2&&i<n*ch/2)pcm[i]*=.001f;
#endif
    }
#if defined(FIXED_POINT) && defined(ENABLE_RES24)
    int len=opus_custom_encode24(e,pcm,n,packet,sizeof(packet));
#elif defined(FIXED_POINT)
    int len=opus_custom_encode(e,pcm,n,packet,sizeof(packet));
#else
    int len=opus_custom_encode_float(e,pcm,n,packet,sizeof(packet));
#endif
    if(len<=0){fprintf(stderr,"encode %d %d %d %d %d\n",rate,shortn,n,ch,len);return 4;}
#if defined(FIXED_POINT) && defined(ENABLE_RES24)
    if(lost)len=0;
    int got=opus_custom_decode24(d,lost?NULL:packet,len,decoded,n);
#elif defined(FIXED_POINT)
    if(lost)len=0;
    int got=opus_custom_decode(d,lost?NULL:packet,len,decoded,n);
#else
    if(lost)len=0;
    int got=opus_custom_decode_float(d,lost?NULL:packet,len,decoded,n);
#endif
    if(got!=n){fprintf(stderr,"decode %d %d %d %d %d\n",rate,shortn,n,ch,got);return 5;}
    uint32_t range,erange;
    opus_custom_encoder_ctl(e,OPUS_GET_FINAL_RANGE(&erange));opus_custom_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range));
    if(!lost&&range!=erange)return 6;
    put32(id);put32(rate);put32(ch);put32(n);put32(len);put32(range);
    fwrite(packet,1,len,stdout);
#ifdef FIXED_POINT
    for(int i=0;i<n*ch;i++){
#ifdef ENABLE_RES24
      put32(decoded[i]);
#else
      put32((int32_t)decoded[i]*256);
#endif
    }
#else
    fwrite(decoded,sizeof(float),n*ch,stdout);
#endif
  }
  opus_custom_encoder_destroy(e);opus_custom_decoder_destroy(d);opus_custom_mode_destroy(m);
 }
 return 0;
}
