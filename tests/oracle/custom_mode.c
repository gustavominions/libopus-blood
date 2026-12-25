#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>
#include "opus.h"
#include "opus_custom.h"
#include "modes.h"
#include "mdct.h"

#define CHECK(x) do { if(!(x)) { fprintf(stderr,"rate %d frame %d line %d\n",rate,frame,__LINE__); return 1; } } while(0)
int main(void)
{
    int rate,frame,valid,count=0,total=0,transforms=0,values=0,unsupported=0;
    float max_forward=0,max_backward=0;
    while(scanf("%d %d %d",&rate,&frame,&valid)==3) {
        int size=frame;
        if (rate==48000 && (frame==120 || frame==240 || frame==480 || frame==960)) size=960;
        int shift=size*75>=rate && size%16==0?3:size*150>=rate && size%8==0?2:size*300>=rate && size%4==0?1:0;
        int short_size=size>>shift;
        int fft=short_size/2;
        for(int p=2;p<=5;p++) while(fft>0 && fft%p==0) fft/=p;
        if (rate>=8000 && rate<=96000 && size>=40 && size<=1024 && !(size%2) && size*1000>=rate && short_size*300<=rate && fft!=1) {
            /* The pinned C release double-frees some unsupported FFT plans. */
            CHECK(!valid);
            unsupported++;
            total++;
            continue;
        }
        int err;
        CELTMode *m=opus_custom_mode_create(rate,frame,&err);
        CHECK(valid==(m!=NULL));
        total++;
        if(!m) continue;
        int lm,shortn,overlap,eff,bands,bits;
        CHECK(scanf("%d %d %d %d %d %d",&lm,&shortn,&overlap,&eff,&bands,&bits)==6);
        CHECK(lm==m->maxLM && shortn==m->shortMdctSize && overlap==m->overlap && eff==m->effEBands && bands==m->nbEBands && bits==m->cache.size);
        int v;
        for(int i=0;i<=bands;i++) { CHECK(scanf("%d",&v)==1); CHECK(v==m->eBands[i]); }
        for(int i=0;i<11*bands;i++) { CHECK(scanf("%d",&v)==1); CHECK(v==m->allocVectors[i]); }
        for(int i=0;i<bands;i++) { CHECK(scanf("%d",&v)==1); CHECK(v==m->logN[i]); }
        for(int i=0;i<(lm+2)*bands;i++) { CHECK(scanf("%d",&v)==1); CHECK(v==m->cache.index[i]); }
        for(int i=0;i<bits;i++) { CHECK(scanf("%d",&v)==1); CHECK(v==m->cache.bits[i]); }
        for(int i=0;i<2*(lm+1)*bands;i++) { CHECK(scanf("%d",&v)==1); CHECK(v==m->cache.caps[i]); }
        for(int i=0;i<4;i++) { CHECK(scanf("%d",&v)==1); CHECK(fabsf(v/1000000.f-m->preemph[i])<0.000002f); }
        for(int i=0;i<overlap;i++) { CHECK(scanf("%d",&v)==1); CHECK(fabsf(v/1000000.f-m->window[i])<0.000002f); }
        for(int l=0;l<=lm;l++) {
            int n=shortn<<l;
            float x[2160],freq[1920],out[2040];
            uint32_t seed=0x39a2f45c;
            for(int i=0;i<n+overlap;i++) {
                seed^=seed<<13; seed^=seed>>17; seed^=seed<<5;
                x[i]=((int)(seed&65535)-32768)/32768.f;
            }
            for(int i=0;i<overlap/2;i++) out[i]=x[i];
            clt_mdct_forward(&m->mdct,x,freq,m->window,overlap,lm-l,1,0);
            for(int i=0;i<n;i++) {
                CHECK(scanf("%d",&v)==1);
                float d=fabsf(v/1000000.f-freq[i]);
                if(d>max_forward) max_forward=d;
                if(d>0.000005f) { fprintf(stderr,"forward %d/%d lm%d index%d %.8g %.8g\n",rate,frame,l,i,v/1000000.f,freq[i]); return 2; }
            }
            clt_mdct_backward(&m->mdct,freq,out,m->window,overlap,lm-l,1,0);
            for(int i=0;i<n+overlap/2;i++) {
                CHECK(scanf("%d",&v)==1);
                float d=fabsf(v/1000000.f-out[i]);
                if(d>max_backward) max_backward=d;
                if(d>0.00001f) { fprintf(stderr,"backward %d/%d lm%d index%d %.8g %.8g\n",rate,frame,l,i,v/1000000.f,out[i]); return 3; }
            }
            values+=2*n+overlap/2;
            transforms++;
        }
        opus_custom_mode_destroy(m);
        count++;
    }
    printf("%d/%d valid modes (%d unsupported FFT lengths rejected before native allocation); %d transform pairs, %d values; max forward %.8g backward %.8g\n",count,total,unsupported,transforms,values,max_forward,max_backward);
#ifdef ENABLE_QEXT
    return total!=4;
#else
    return total!=200;
#endif
}
