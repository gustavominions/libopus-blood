#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include "cwrs.h"

static int fits(int n,int k)
{
    const int maxn[]={32767,32767,32767,1476,283,109,60,40,29,24,20,18,16,14,13};
    const int maxk[]={32767,32767,32767,32767,1172,238,95,53,36,27,22,18,16,15,13};
    return n>=14?k<14&&n<=maxn[k]:k<=maxk[n];
}

int main(void)
{
    uint64_t digest=UINT64_C(14695981039346656037), count=0;
    uint32_t seed=0x462bcf75;
    for(int n=2;n<=208;n++) for(int k=1;k<=128;k++) {
        if(!fits(n,k)) continue;
        for(int trial=0;trial<4;trial++) {
            int y[208]={0}, x[208];
            unsigned char packet[16]={0};
            for(int pulse=0;pulse<k;pulse++) {
                seed^=seed<<13;
                seed^=seed>>17;
                seed^=seed<<5;
                int j=seed%n;
                y[j]+=(j+trial)%2==0?1:-1;
            }
            ec_enc e;
            ec_enc_init(&e,packet,sizeof(packet));
            encode_pulses(y,n,k,&e);
            ec_enc_done(&e);
            ec_dec d;
            ec_dec_init(&d,packet,sizeof(packet));
            int yy=(int)decode_pulses(x,n,k,&d), expected=0;
            for(int j=0;j<n;j++) expected+=y[j]*y[j];
            if(memcmp(x,y,n*sizeof(int))||yy!=expected||d.rng!=e.rng) return 1;
            for(unsigned i=0;i<sizeof(packet);i++) digest=(digest^packet[i])*UINT64_C(1099511628211);
            digest=(digest^e.rng)*UINT64_C(1099511628211);
            digest=(digest^(unsigned)yy)*UINT64_C(1099511628211);
            count++;
        }
    }
    printf("%" PRIu64 " %" PRIu64 "\n",count,digest);
    return 0;
}
