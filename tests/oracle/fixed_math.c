#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include "mathops.h"

int main(void)
{
    int32_t v[26];
    int count=0;
    const char *names[]={"sqrt","sqrt32","rsqrt16","rsqrt32","cos","cos32","rcp","rcp32","frac","frac29","log","exp","atan","atan2","atan16"};
    for(;;) {
        if(scanf("%d",&v[0])!=1) break;
        for(int i=1;i<26;i++) if(scanf("%d",&v[i])!=1) return 1;
        int x=v[0],phase=v[1],q30=v[2],norm=v[3],q16=v[4],q31=v[5],exp=v[6],a=v[7],b=v[8],y=v[9],z=v[10];
        int test[15]={celt_sqrt(x),celt_sqrt32(x),celt_rsqrt_norm(q16),celt_rsqrt_norm32(q31),
            celt_cos_norm(phase),celt_cos_norm32(q30),celt_rcp(x>0?x:1),celt_rcp_norm32(norm),frac_div32(a,b),frac_div32_q29(a,b),
            celt_log2(x),celt_exp2(exp),celt_atan_norm(q30),celt_atan2p_norm(x&0x3fffffff,phase&0x3fffffff),celt_atan2p(y,z)};
        for(int i=0;i<15;i++) if(v[11+i]!=test[i]) {
            fprintf(stderr,"case %d %s x=%d phase=%d q30=%d a=%d b=%d got=%d expected=%d\n",count,names[i],x,phase,q30,a,b,v[11+i],test[i]);
            return 2;
        }
        count++;
    }
    printf("%d fixed math inputs, %d bit-exact results\n",count,count*15);
    return count!=16384;
}
