#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "celt_lpc.h"

int main(void)
{
    uint32_t seed=0xb3276ea1;
    for(int t=0;t<64;t++){
        float x[1024],ac[25],lpc[24],buf[267],mem[24];
        float v=0;
        for(int i=0;i<1024;i++){
            seed=1664525u*seed+1013904223u;
            float sample=((int)(seed>>16)-32768)/2048.f;
            v=t%2?v*.875f+sample:sample;
            x[i]=v;
        }
        _celt_autocorr(x,ac,0,0,24,1024,0);
        ac[0]*=1.0001f;
        for(int i=1;i<=24;i++)ac[i]-=ac[i]*(.008f*.008f)*i*i;
        _celt_lpc(lpc,ac,24,t%2?.00003f:.001f);
        for(int i=0;i<267;i++){
            seed=1664525u*seed+1013904223u;
            buf[i]=((int)(seed>>16)-32768)/4096.f;
        }
        for(int i=0;i<24;i++)mem[i]=buf[23-i];
        fwrite(x,sizeof(float),1024,stdout);
        fwrite(ac,sizeof(float),25,stdout);
        fwrite(lpc,sizeof(float),24,stdout);
        fwrite(buf,sizeof(float),267,stdout);
        celt_iir(buf+24,lpc,buf+24,240+t%4,24,mem,0);
        fwrite(buf+24,sizeof(float),243,stdout);
    }
    return 0;
}
