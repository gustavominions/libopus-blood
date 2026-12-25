#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include "dred_rdovae_enc.h"
#include "dred_rdovae_dec.h"
static uint32_t next(uint32_t *s){return *s=1664525u*(*s)+1013904223u;}
static uint64_t add(uint64_t h,uint64_t v){return (h^v)*UINT64_C(1099511628211);}
static uint64_t floats(uint64_t h,const float *x,int n)
{
    for(int i=0;i<n;i++){uint32_t v;memcpy(&v,&x[i],4);h=add(h,v);}
    return h;
}
static int verify(const WeightArray *weights,const WeightArray *ref)
{
    for(int i=0;ref[i].name;i++){
        int j=0;while(weights[j].name&&strcmp(weights[j].name,ref[i].name))j++;
        if(!weights[j].name||weights[j].size!=ref[i].size||weights[j].type!=ref[i].type||memcmp(weights[j].data,ref[i].data,ref[i].size))return 0;
    }
    return 1;
}
int main(int argc,char **argv)
{
    if(argc!=2)return 1;
    FILE *f=fopen(argv[1],"rb");if(!f)return 1;
    fseek(f,0,SEEK_END);long size=ftell(f);rewind(f);
    unsigned char *blob=malloc(size);
    if(fread(blob,1,size,f)!=(size_t)size)return 1;
    fclose(f);
    WeightArray *weights=NULL;
    if(parse_weights(&weights,blob,size)<0||!verify(weights,rdovaeenc_arrays)||!verify(weights,rdovaedec_arrays))return 3;
    RDOVAEEnc enc;RDOVAEDec dec;
    if(init_rdovaeenc(&enc,weights)||init_rdovaedec(&dec,weights))return 4;
    int trial,count=0;uint64_t expected;
    while(scanf("%d %" SCNu64,&trial,&expected)==2){
        uint32_t seed=0x49371f13+trial;
        RDOVAEEncState st;
        memset(&st,0,sizeof(st));
        float input[40],latent[25],state[50],latents[26*26],features[26*80];
        uint64_t h=UINT64_C(14695981039346656037);
        int frames=1+trial%26;
        for(int i=0;i<frames;i++){
            for(int j=0;j<40;j++)input[j]=((int32_t)(next(&seed)>>16)-32768)*(1.f/32768);
            dred_rdovae_encode_dframe(&st,&enc,latent,state,input,0);
            h=floats(h,latent,25);h=floats(h,state,50);
            memcpy(latents+26*i,latent,25*sizeof(float));
            latents[26*i+25]=(trial%16)*.125f-1;
        }
        DRED_rdovae_decode_all(&dec,features,state,latents,frames,0);
        h=floats(h,features,frames*80);
        if(h!=expected){fprintf(stderr,"rdovae %d %" PRIu64 "/%" PRIu64 "\n",trial,h,expected);return 2;}
        count++;
    }
    free(weights);free(blob);
    printf("%d RDOVAE encoder/decoder sequences match scalar native exactly\n",count);
    return count==0;
}
