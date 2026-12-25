#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "opus_custom.h"
#include "modes.h"
#include "celt.h"
#include "bands.h"
int main(void){
 int err;const CELTMode*m=opus_custom_mode_create(96000,1920,&err);
 for(int t=0;t<128;t++){
  celt_sig x[3968];uint32_t seed=0x218c4a15u+t;
  int n=240*(1+(t%8)),p0=15+(t*31)%700,p1=15+(t*13)%700,g0=(t%5)*3072,g1=((t/5)%5)*3072;
  int tap0=t%3,tap1=(t/3)%3;
  for(int i=0;i<2048+n;i++){seed=celt_lcg_rand(seed);
#ifdef FIXED_POINT
   x[i]=((int32_t)(seed>>16)-32768)*1024;
#else
   x[i]=((int32_t)(seed>>16)-32768)/32768.f;
#endif
  }
#ifdef FIXED_POINT
  comb_filter(x+2048,x+2048,p0,p1,n,g0,g1,tap0,tap1,m->window,240,0,2);
  uint64_t h=UINT64_C(14695981039346656037);
  for(int i=0;i<n;i++)h=(h^(uint32_t)x[2048+i])*UINT64_C(1099511628211);
  printf("%d %llu\n",t,(unsigned long long)h);
#else
  comb_filter(x+2048,x+2048,p0,p1,n,g0/32768.f,g1/32768.f,tap0,tap1,m->window,240,0,2);
  uint64_t h=UINT64_C(14695981039346656037);
  for(int i=0;i<n;i++){uint32_t v;memcpy(&v,x+2048+i,4);h=(h^v)*UINT64_C(1099511628211);}
  printf("%d %llu\n",t,(unsigned long long)h);
#endif
 }
}
