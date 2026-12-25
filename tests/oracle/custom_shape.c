#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "opus_custom.h"
#include "modes.h"
#include "rate.h"
#include "bands.h"
#include "entdec.h"

int main(void)
{
    int id,rate,frame,lm,ch,short_blocks,storage,count=0;
    unsigned range;
    while(scanf("%d %d %d %d %d %d %d %u",&id,&rate,&frame,&lm,&ch,&short_blocks,&storage,&range)==8) {
        char hex[2049]; unsigned char packet[1024],masks[50];
        if(storage<1||storage>1024||scanf("%2048s",hex)!=1||strlen(hex)!=(size_t)storage*2) return 1;
        for(int j=0;j<storage;j++) {
            unsigned b;
            if(sscanf(hex+2*j,"%2x",&b)!=1) return 2;
            packet[j]=b;
        }
        int err;
        CELTMode *m=opus_custom_mode_create(rate,frame,&err);
        if(!m||err) return 3;
        int end=m->effEBands;
        int offsets[25]={0},cap[25],pulses[25],fine[25],late[25],ni=0,nd=0,balance,tf[25]={0};
        for(int i=0;i<m->nbEBands;i++) cap[i]=(m->cache.caps[(2*lm+ch-1)*m->nbEBands+i]+64)*ch*((m->eBands[i+1]-m->eBands[i])<<lm)>>2;
        ec_dec d;
        ec_dec_init(&d,packet,storage);
        int total=storage*64-1,budget=total-8;
        int coded=clt_compute_allocation(m,0,end,offsets,cap,5,&ni,&nd,budget,&balance,pulses,fine,late,ch,lm,&d,0,0,0);
        float x[1024]={0},y[1024]={0},energy[50]={0};
        unsigned seed=0x456731cf;
        quant_all_bands(0,m,0,end,x,ch==2?y:NULL,masks,energy,pulses,short_blocks,2,nd,ni,tf,total,balance,&d,lm,coded,&seed,4,0,0);
        if(d.rng!=range) {
            fprintf(stderr,"case %d rate %d frame %d lm %d ch %d short %d range %u/%u\n",id,rate,frame,lm,ch,short_blocks,d.rng,range);
            return 4;
        }
        opus_custom_mode_destroy(m);
        count++;
    }
    printf("%d dynamic spectrum configurations match native entropy range\n",count);
    return count==0;
}
