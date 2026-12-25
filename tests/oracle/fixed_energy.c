#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "opus_custom.h"
#include "modes.h"
#include "quant_bands.h"
#include "entenc.h"
#include "entdec.h"

int main(void)
{
    int rate,frame,lm,ch,storage,trial,count=0,want_delay;
    unsigned range;
    char hex[201];
    while(scanf("%d %d %d %d %d %d %u %d %200s",&rate,&frame,&lm,&ch,&storage,&trial,&range,&want_delay,hex)==9) {
        int err;
        CELTMode *m=opus_custom_mode_create(rate,frame,&err);
        if(!m||err||storage>100||strlen(hex)!=(size_t)storage*2) return 1;
        int stride=m->nbEBands,end=m->effEBands,start=trial==1?2:0,budget=storage*8;
        int32_t log[50]={0},old[50]={0},decoded[50]={0},error[50]={0},amp[50]={0},amps[50]={0},delay=3;
        int fine[25]={0},late[25]={0},prev[25]={0};
        unsigned char native[100]={0},packet[100];
        for(int i=0;i<stride*ch;i++) {
            log[i]=(((i*37+trial*13)%89)-48)*(1<<22);
            old[i]=decoded[i]=(((i*19+trial*7)%41)-32)*(1<<22);
            amp[i]=(i*310367+trial*287)%65535;
        }
        for(int i=start;i<end;i++) { fine[i]=i%4; late[i]=i&1; prev[i]=trial==3?i%3:0; }
        for(int i=0;i<storage;i++) {
            unsigned b;
            if(sscanf(hex+2*i,"%2x",&b)!=1) return 2;
            packet[i]=b;
        }
        ec_enc e;
        ec_enc_init(&e,native,storage);
        quant_coarse_energy(m,start,end,end,log,old,budget,error,&e,ch,lm,storage,trial==0,&delay,trial>=2,10,trial==3);
        quant_fine_energy(m,start,end,old,error,prev,fine,&e,ch);
        int left=budget-ec_tell(&e);
        quant_energy_finalise(m,start,end,old,error,fine,late,left<0?0:left>7?7:left,&e,ch);
        ec_enc_done(&e);
        if(e.rng!=range || memcmp(native,packet,storage) || delay!=want_delay) {
            fprintf(stderr,"case %d rate %d frame %d lm %d ch %d storage %d trial %d native range %u/%u delay %d/%d\n",count,rate,frame,lm,ch,storage,trial,e.rng,range,delay,want_delay);
            return 3;
        }
        ec_dec d;
        ec_dec_init(&d,packet,storage);
        int intra=ec_tell(&d)+3<=budget&&ec_dec_bit_logp(&d,3);
        unquant_coarse_energy(m,start,end,decoded,intra,&d,ch,lm);
        unquant_fine_energy(m,start,end,decoded,prev,fine,&d,ch);
        left=budget-ec_tell(&d);
        unquant_energy_finalise(m,start,end,decoded,fine,late,left<0?0:left>7?7:left,&d,ch);
        if(d.rng!=range) return 4;
        amp2Log2(m,end,end,amp,amps,ch);
        for(int i=0;i<stride*ch;i++) {
            int o,e,v,a;
            if(scanf("%d %d %d %d",&o,&e,&v,&a)!=4) return 5;
            if(o!=old[i] || ((i%stride)>=start && (i%stride)<end && e!=error[i]) || v!=decoded[i] || a!=amps[i]) {
                fprintf(stderr,"case %d band %d rate %d frame %d lm %d ch %d storage %d trial %d old %d/%d error %d/%d dec %d/%d amp %d/%d\n",
                    count,i,rate,frame,lm,ch,storage,trial,o,old[i],e,error[i],v,decoded[i],a,amps[i]);
                return 6;
            }
        }
        opus_custom_mode_destroy(m);
        count++;
    }
    printf("%d fixed energy configurations, exact packets, ranges, q24 energies and state\n",count);
    return count==0;
}
