#include <stdio.h>
#include <stdlib.h>
#include "opus.h"
#include "opus_custom.h"
#include "modes.h"
#include "rate.h"
#include "entenc.h"

int main(void)
{
    int rate,frame,lm,ch,budget,start,end,trim,coded,balance,intensity,dual,count=0;
    unsigned range;
    while(scanf("%d %d %d %d %d %d %d %d %d %d %d %d %u",&rate,&frame,&lm,&ch,&budget,&start,&end,&trim,&coded,&balance,&intensity,&dual,&range)==13) {
        int err;
        CELTMode *m=opus_custom_mode_create(rate,frame,&err);
        if(!m||err||end!=m->effEBands) return 1;
        int offsets[25]={0},cap[25],pulses[25],fine[25],late[25],ni=end-2,nd=1,nb;
        if(budget==1200) offsets[start+2]=48;
        for(int i=0;i<m->nbEBands;i++) cap[i]=(m->cache.caps[(2*lm+ch-1)*m->nbEBands+i]+64)*ch*((m->eBands[i+1]-m->eBands[i])<<lm)>>2;
        unsigned char buf[1024];
        ec_enc enc;
        ec_enc_init(&enc,buf,sizeof(buf));
        int nc=clt_compute_allocation(m,start,end,offsets,cap,trim,&ni,&nd,budget,&nb,pulses,fine,late,ch,lm,&enc,1,end-1,end-1);
        if(nc!=coded||nb!=balance||ni!=intensity||nd!=dual||range!=enc.rng) {
            fprintf(stderr,"rate %d frame %d lm %d ch %d budget %d: coded %d/%d balance %d/%d intensity %d/%d dual %d/%d range %u/%u\n",rate,frame,lm,ch,budget,coded,nc,balance,nb,intensity,ni,dual,nd,range,enc.rng);
            return 2;
        }
        for(int i=start;i<end;i++) {
            int p,f,l;
            if(scanf("%d %d %d",&p,&f,&l)!=3) return 3;
            if(p!=pulses[i]||f!=fine[i]||l!=late[i]) {
                fprintf(stderr,"rate %d frame %d lm %d ch %d budget %d band %d: pulses %d/%d fine %d/%d late %d/%d\n",rate,frame,lm,ch,budget,i,p,pulses[i],f,fine[i],l,late[i]);
                return 4;
            }
        }
        opus_custom_mode_destroy(m);
        count++;
    }
    printf("%d dynamic allocation configurations match C exactly\n",count);
    return count==0;
}
