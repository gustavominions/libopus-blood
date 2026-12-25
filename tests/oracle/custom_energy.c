#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "opus_custom.h"
#include "modes.h"
#include "quant_bands.h"
#include "entenc.h"
#include "entdec.h"

int main(void)
{
    int rate,frame,lm,ch,storage,trial,count=0;
    unsigned range;
    float maxdiff=0;
    char hex[201];
    while(scanf("%d %d %d %d %d %d %u %200s",&rate,&frame,&lm,&ch,&storage,&trial,&range,hex)==8) {
        int err;
        CELTMode *m=opus_custom_mode_create(rate,frame,&err);
        if(!m||err||storage>100||strlen(hex)!=(size_t)storage*2) return 1;
        int stride=m->nbEBands,end=m->effEBands,start=trial==1?2:0,budget=storage*8;
        float log[50],initial[50],old[50],decoded[50],error[50],delay=3.f;
        int fine[25]={0},late[25]={0};
        unsigned char native[100]={0},packet[100];
        for(int i=0;i<stride*ch;i++) {
            log[i]=((i*37+trial*13)%89)*.25f-12.f;
            old[i]=initial[i]=decoded[i]=((i*19+trial*7)%41)*.25f-8.f;
        }
        for(int i=start;i<end;i++) { fine[i]=i%4; late[i]=i&1; }
        for(int i=0;i<storage;i++) {
            unsigned b;
            if(sscanf(hex+2*i,"%2x",&b)!=1) return 2;
            packet[i]=b;
        }
        ec_enc e;
        ec_enc_init(&e,native,storage);
        quant_coarse_energy(m,start,end,end,log,old,budget,error,&e,ch,lm,storage,trial==0,&delay,trial==2,10,0);
        quant_fine_energy(m,start,end,old,error,NULL,fine,&e,ch);
        int left=budget-ec_tell(&e);
        quant_energy_finalise(m,start,end,old,error,fine,late,left<0?0:left>7?7:left,&e,ch);
        ec_enc_done(&e);
        if(e.rng!=range || memcmp(native,packet,storage)) {
            fprintf(stderr,"case %d rate %d frame %d lm %d ch %d storage %d trial %d native range %u/%u\n",count,rate,frame,lm,ch,storage,trial,e.rng,range);
            return 3;
        }
        ec_dec d;
        ec_dec_init(&d,packet,storage);
        int intra=ec_tell(&d)+3<=budget&&ec_dec_bit_logp(&d,3);
        unquant_coarse_energy(m,start,end,decoded,intra,&d,ch,lm);
        unquant_fine_energy(m,start,end,decoded,NULL,fine,&d,ch);
        left=budget-ec_tell(&d);
        unquant_energy_finalise(m,start,end,decoded,fine,late,left<0?0:left>7?7:left,&d,ch);
        if(d.rng!=range) return 4;
        for(int i=0;i<stride*ch;i++) {
            int q;
            if(scanf("%d",&q)!=1) return 5;
            float v=q/1000000.f,diff=fabsf(v-decoded[i]);
            if(diff>maxdiff) maxdiff=diff;
            if(diff>0.00001f || fabsf(v-old[i])>0.00001f) return 6;
        }
        opus_custom_mode_destroy(m);
        count++;
    }
    printf("%d dynamic energy configurations, exact native bytes/ranges, max absolute %.8g\n",count,maxdiff);
    return count==0;
}
