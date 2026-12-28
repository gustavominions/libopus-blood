#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include "opus_private.h"
int main(int argc,char **argv){
    if(argc!=3)return 1;
    unsigned pad=strtoul(argv[1],0,10), cycles=strtoul(argv[2],0,10);
    unsigned char *data=calloc(pad+pad/254+128,1);
    if(!data)return 1;
    unsigned at=1,left=pad;
    if(pad>0){
        data[0]=0x83;data[1]=65;at=2;
        while(left>=255){data[at++]=255;left-=254;}
        data[at++]=left;
    }
    unsigned len=at+64+pad;
    uint64_t h=UINT64_C(14695981039346656037);
    for(unsigned i=0;i<cycles;i++){
        if(pad>0)data[at-1]=i%2==0?left:left==254?253:left+1;
        else data[0]=0x80|((i&1)<<2);
        opus_int16 sizes[48];int offset;const unsigned char *padding;opus_int32 consumed,p;
        int count=opus_packet_parse_impl(data,len,0,NULL,NULL,sizes,&offset,&consumed,&padding,&p);
        if(count<=0)return 2;
        h=(h^count)*UINT64_C(1099511628211);
        h=(h^offset)*UINT64_C(1099511628211);
        h=(h^consumed)*UINT64_C(1099511628211);
        h=(h^p)*UINT64_C(1099511628211);
        h=(h^sizes[0])*UINT64_C(1099511628211);
    }
    printf("%"PRIu64"\n",h);free(data);
}
