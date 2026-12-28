#include <opus.h>
#include "opus_private.h"
#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc != 6) return 1;
    int payload=atoi(argv[1]), pad=atoi(argv[2]), count=atoi(argv[3]), streams=atoi(argv[4]);
    int vbr=!strcmp(argv[5],"vbr");
    unsigned char packets[48][1276], tail[62000], first[62000];
    OpusRepacketizer *rp=opus_repacketizer_create();
    for (int j=0;j<count;j++) {
        int n=payload-(vbr?j%3:0);
        packets[j][0]=128;
        for (int i=1;i<=n;i++) packets[j][i]=(i*73+j*17+11)&255;
        if (opus_repacketizer_cat(rp,packets[j],n+1)) return 2;
    }
    int tail_len=opus_repacketizer_out(rp,tail,sizeof(tail));
    if (tail_len<=0) return 3;
    int first_len=streams>1?opus_repacketizer_out_range_impl(rp,0,count,first,sizeof(first),1,0,NULL,0):0;
    if (first_len<0) return 4;
    opus_repacketizer_destroy(rp);
    size_t len=tail_len+(streams-1)*first_len;
    unsigned char *data=malloc(len);
    if (!data) return 5;
    for (int j=0;j<streams-1;j++) memcpy(data+j*first_len,first,first_len);
    memcpy(data+(streams-1)*first_len,tail,tail_len);
    uint64_t h=UINT64_C(14695981039346656037);
    uint64_t cycles=len>4096?65536:1048576; if(cycles>268435456/(len+pad))cycles=268435456/(len+pad);
    for (uint64_t k=0;k<cycles;k++) {
        unsigned char *p=malloc(len+pad);
        if (!p) return 6;
        memcpy(p,data,len);
        int rc=streams==1?opus_packet_pad(p,len,len+pad):opus_multistream_packet_pad(p,len,len+pad,streams);
        if (rc) return 7;
        h=(h^(len+pad))*UINT64_C(1099511628211);
        h=(h^p[k%(len+pad)])*UINT64_C(1099511628211);
        free(p);
    }
    printf("%" PRIu64 " %" PRIu64 "\n",h,cycles);
    free(data);
    return 0;
}
