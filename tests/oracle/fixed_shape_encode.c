#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include "opus_custom.h"
#include "modes.h"
#include "bands.h"
#include "entenc.h"
#include "vq.h"

static uint64_t digest(const int32_t *x,int n)
{
    uint64_t h=UINT64_C(14695981039346656037);
    for(int i=0;i<n;i++) h=(h^(uint32_t)x[i])*UINT64_C(1099511628211);
    return h;
}

int main(void)
{
    int rate,frame,lm,ch,trial,count=0,err;
    unsigned range,expected_seed;
    OpusCustomMode *m=NULL;
    while(scanf("%d %d %d %d %d %u %u",&rate,&frame,&lm,&ch,&trial,&range,&expected_seed)==7) {
        char hex[1025];
        unsigned char packet[512],masks[50]={0};
        if(scanf("%1024s",hex)!=1||strlen(hex)!=1024) return 1;
        for(int j=0;j<512;j++) {
            unsigned b;
            if(sscanf(hex+2*j,"%2x",&b)!=1) return 2;
            packet[j]=b;
        }
        if(!m||m->Fs!=rate||(m->shortMdctSize<<m->maxLM)!=frame) {
            if(m) opus_custom_mode_destroy(m);
            m=opus_custom_mode_create(rate,frame,&err);
            if(!m||err) return 3;
        }
        int end=m->effEBands,start=trial>=8&&end>18?17:trial%2,transient=lm>0&&trial%3!=0;
        int spread=trial%4,dual=ch==2&&trial%3==1,intensity=trial>4?end/2:end,coded=trial==3?end-2:end;
        int total=512*64-1,pulses[25]={0},tf[25]={0};
        for(int i=start;i<end;i++) {
            tf[i]=transient?(i%2==0?lm:-1):(i%2==0?0:-1);
            switch(trial) {
                case 0:pulses[i]=0;break;
                case 1:pulses[i]=8+(i%4)*8;break;
                case 2:pulses[i]=32+(i%6)*31;break;
                case 3:pulses[i]=80+(i%5)*45;break;
                case 4:pulses[i]=500+(i%5)*63;break;
                case 5:pulses[i]=i%2==0?0:300;break;
                case 6:pulses[i]=700+(i%7)*71;break;
                default:pulses[i]=i%3!=0?8:400;
            }
        }
        ec_enc d;
        unsigned char actual[512]={0};
        ec_enc_init(&d,actual,512);
        int32_t x[1024]={0},y[1024]={0},energy[50]={0};
        unsigned seed=0x456731cf,probe=seed;
        int complexity=trial%2==0?4:9;
        for(int c=0;c<ch;c++) for(int b=start;b<end;b++) {
            int at=m->eBands[b]<<lm,n=(m->eBands[b+1]-m->eBands[b])<<lm;
            int32_t *v=(c?y:x)+at;
            for(int i=0;i<n;i++) {
                probe=1664525u*probe+1013904223u;
                v[i]=((int32_t)(probe&65535)-32768)*128;
            }
            renormalise_vector(v,n,Q31ONE,0);
            energy[c*m->nbEBands+b]=trial==7&&b%3==0&&c==0?1:4096+(probe&16383);
        }
        quant_all_bands(1,m,start,end,x,ch==2?y:NULL,masks,energy,pulses,transient,spread,dual,intensity,tf,total,0,&d,lm,coded,&seed,complexity,0,trial%2);
        if(d.rng!=range||seed!=expected_seed) {
            fprintf(stderr,"range/seed rate=%d frame=%d lm=%d ch=%d trial=%d %u/%u %u/%u\n",rate,frame,lm,ch,trial,d.rng,range,seed,expected_seed);
            return 4;
        }
        ec_enc_done(&d);
        if(memcmp(actual,packet,512)) {
            fprintf(stderr,"packet rate=%d frame=%d lm=%d ch=%d trial=%d\n",rate,frame,lm,ch,trial);
            return 7;
        }
        for(int b=start;b<end;b++) {
            for(int c=0;c<ch;c++) {
                unsigned mask;
                uint64_t h;
                if(scanf("%u %" SCNu64,&mask,&h)!=2) return 5;
                int at=m->eBands[b]<<lm,n=(m->eBands[b+1]-m->eBands[b])<<lm;
                uint64_t got=ch==2&&!dual&&complexity>=8?digest((c?y:x)+at,n):0;
                if(mask!=masks[b*ch+c]||h!=got) {
                    fprintf(stderr,"band rate=%d frame=%d lm=%d ch=%d trial=%d b=%d c=%d mask=%u/%u digest=%" PRIu64 "/%" PRIu64 "\n",rate,frame,lm,ch,trial,b,c,masks[b*ch+c],mask,got,h);
                    return 6;
                }
            }
        }
        count++;
    }
    if(m) opus_custom_mode_destroy(m);
    printf("%d fixed spectrum encoding configurations match native exactly\n",count);
    return count==0;
}
