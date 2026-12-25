#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "osce.c"
int main(int argc,char **argv)
{
    if(argc!=2)return 1;
    FILE *file=fopen(argv[1],"rb");
    if(!file)return 2;
    fseek(file,0,SEEK_END);long len=ftell(file);rewind(file);
    unsigned char *weights=malloc(len);
    if(!weights||fread(weights,1,len,file)!=(size_t)len)return 3;
    fclose(file);
    OSCEModel m={0};
    if(osce_load_models(&m,weights,len))return 4;
    silk_OSCE_BWE_struct s={0};
    uint32_t seed=0x72a149b3;
    int count=0,diffs=0,max=0;
    for(int t=0;t<96;t++){
        if(t%32==0)osce_bwe_reset(&s);
        int n=t%3==0?160:320;
        opus_int16 pcm[320],out[960];
        for(int i=0;i<n;i++){
            seed=1664525u*seed+1013904223u;
            pcm[i]=t%9==0?0:(int16_t)(seed>>16)/4;
        }
        osce_bwe(&m,&s,out,pcm,n,0);
        for(int i=0;i<3*n;i++){
            int actual;if(scanf("%d",&actual)!=1)return 5;
            int diff=abs(actual-out[i]);
            if(diff){diffs++;if(diff>max)max=diff;}
            count++;
        }
    }
    printf("%d BBWENet samples, %d differences, max %d\n",count,diffs,max);
    free(weights);
    return count!=76800||diffs;
}
