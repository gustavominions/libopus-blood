#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include "opus.h"
#include "opus_private.h"
static uint64_t hash(const unsigned char *data,int n)
{
    uint64_t h=UINT64_C(14695981039346656037);
    for(int i=0;i<n;i++)h=(h^data[i])*UINT64_C(1099511628211);
    return (h^n)*UINT64_C(1099511628211);
}
int main(void)
{
    int kind,a,b,c,d,e,count=0;
    uint64_t expected;
    char hex[100001];
    unsigned char packet[50000],out[50000];
    while(scanf("%d %d %d %d %d %d %" SCNu64 " %100000s",&kind,&a,&b,&c,&d,&e,&expected,hex)==8){
        int len=strlen(hex)/2;
        for(int i=0;i<len;i++){unsigned v;if(sscanf(hex+2*i,"%2x",&v)!=1)return 1;packet[i]=v;}
        int n;
        if(kind==0){
            OpusRepacketizer *r=opus_repacketizer_create();
            if(opus_repacketizer_cat(r,packet,len))return 2;
            n=opus_repacketizer_out_range_impl(r,a,b,out,c,d,e,NULL,0);
            opus_repacketizer_destroy(r);
        }else{
            memcpy(out,packet,len);
            if(kind==1)n=opus_packet_pad(out,len,a)==0?a:-1;
            else if(kind==2)n=opus_packet_unpad(out,len);
            else if(kind==3)n=opus_multistream_packet_pad(out,len,a,b)==0?a:-1;
            else n=opus_multistream_packet_unpad(out,len,b);
        }
        uint64_t got=n<0?0:hash(out,n);
        if(got!=expected){
            fprintf(stderr,"case %d kind %d %d %d %d %d %d len=%d n=%d %" PRIu64 "/%" PRIu64 "\n",count,kind,a,b,c,d,e,len,n,got,expected);
            return 3;
        }
        count++;
    }
    printf("%d repacketizer and padding cases match native exactly\n",count);
    return count!=6931;
}
