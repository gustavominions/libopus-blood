#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include "opus_private.h"

static uint32_t next(uint32_t *s){return *s=1664525u*(*s)+1013904223u;}
static uint64_t add(uint64_t h,uint64_t v){return (h^v)*UINT64_C(1099511628211);}
static uint64_t read_ext(const unsigned char *data,int len,int frames,int max)
{
    OpusExtensionIterator it;
    opus_extension_data ext;
    opus_extension_iterator_init(&it,data,len,frames);
    opus_extension_iterator_set_frame_max(&it,max);
    uint64_t h=UINT64_C(14695981039346656037);
    int ret,n=0;
    while((ret=opus_extension_iterator_next(&it,&ext))>0) {
        h=add(h,ext.id);h=add(h,ext.frame);h=add(h,ext.data-data);h=add(h,ext.len);
        n++;
        if(n>100000)abort();
    }
    return add(h,ret<0?1:0);
}
int main(void)
{
    int trial,kind,frames,pad,max,limit,count=0;
    uint64_t expect;
    while(scanf("%d %d %d %d %d %d %" SCNu64,&kind,&trial,&frames,&pad,&max,&limit,&expect)==7) {
        uint32_t seed=0x49371f13+trial;
        unsigned char data[16384],payload[16384];
        int len=0;
        for(int i=0;i<16384;i++)payload[i]=next(&seed)>>24;
        uint64_t h;
        if(kind==0){
            len=limit;
            for(int i=0;i<len;i++)data[i]=next(&seed)>>24;
            h=read_ext(data,len,frames,max);
        }else if(kind==2){
            OpusRepacketizer *rp=opus_repacketizer_create();
            unsigned char packets[3][1024];
            int group=1+trial%3;
            int sizes=1+trial%4;
            int total=group*sizes;
            for(int i=0;i<group;i++){
                unsigned char *p=packets[i], extdata[64];
                opus_extension_data ext[8];
                int n=0;
                for(int f=0;f<sizes;f++) {
                    if((f+i+trial)%3==0)continue;
                    ext[n].id=(f%2?32:3);ext[n].frame=f;ext[n].data=payload+2*n;ext[n].len=f%2?2:1;n++;
                }
                int extlen=opus_packet_extensions_generate(extdata,sizeof(extdata),ext,n,sizes,0);
                int pos=0;
                p[pos++]=0x83;
                p[pos++]=sizes+(extlen?64:0);
                if(extlen)p[pos++]=extlen;
                for(int f=0;f<sizes;f++)p[pos++]=next(&seed)>>24;
                memcpy(p+pos,extdata,extlen);pos+=extlen;
                if(opus_repacketizer_cat(rp,p,pos)!=0)abort();
            }
            int begin=trial%total;
            int end=begin+1+(trial/7)%(total-begin);
            len=opus_repacketizer_out_range(rp,begin,end,data,sizeof(data));
            opus_repacketizer_destroy(rp);
            if(len<0)h=0;
            else {
                h=UINT64_C(14695981039346656037);
                for(int i=0;i<len;i++)h=add(h,data[i]);
                h=add(h,len);
            }
        }else{
            opus_extension_data ext[384];
            int n=0,off=0;
            /* Mix repeated prefixes, short zero-length extensions, sparse frames, and unordered entries. */
            for(int i=0;i<frames;i++){
                int f=trial%3==0?frames-1-i:i;
                if(trial%7==0&&f%3==1)continue;
                for(int j=0;j<1+trial%5;j++){
                    int id=(trial%4==0||j<2)?(j%2==0?3:32+j):(3+(next(&seed)%125));
                    int l=id<32?(trial+j)%2:(int)(next(&seed)%270);
                    if(off+l>16384)l=0;
                    ext[n].id=id;ext[n].frame=f;ext[n].len=l;ext[n].data=payload+off;
                    off+=l;n++;
                }
            }
            len=opus_packet_extensions_generate(data,limit,ext,n,frames,pad);
            if(len<0)h=0;
            else {
                h=UINT64_C(14695981039346656037);
                for(int i=0;i<len;i++)h=add(h,data[i]);
                h=add(h,len);
                h=add(h,read_ext(data,len,frames,max));
            }
        }
        if(h!=expect){fprintf(stderr,"extension %d %d %d %d %d %d len=%d %" PRIu64 "/%" PRIu64 "\n",kind,trial,frames,pad,max,limit,len,h,expect);return 2;}
        count++;
    }
    printf("%d extension iterator/generator configurations match native exactly\n",count);
    return count==0;
}
