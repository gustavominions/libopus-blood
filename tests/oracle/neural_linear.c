#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include "nnet.h"

static uint32_t next(uint32_t *s){return *s=*s*1664525u+1013904223u;}

int main(void)
{
    int inputs, outputs, kind, variant, count=0;
    uint64_t want;
    while(scanf("%d %d %d %d %" SCNu64,&inputs,&outputs,&kind,&variant,&want)==5){
        uint32_t seed=0x81734e2f+variant;
        int indices[32*513],pos=0,blocks=0;
        float x[2048],y[128],bias[128],scale[128],diag[128];
        if(kind==1||kind==3){
            for(int i=0;i<outputs/8;i++){
                int n=variant==0?inputs/8:variant==1?inputs/4:inputs/4-i%(inputs/4+1);
                indices[pos++]=n;
                for(int j=0;j<n;j++)indices[pos++]=(j+i)%(inputs/4)*4;
                blocks+=n;
            }
        }
        int size=pos?32*blocks:inputs*outputs;
        float *fw=kind<2?malloc(size*sizeof(float)):NULL;
        int8_t *qw=kind>=2?malloc(size):NULL;
        if((kind<2&&!fw)||(kind>=2&&!qw))return 2;
        for(int i=0;i<size;i++){
            uint32_t v=next(&seed);
            if(qw)qw[i]=variant==1?-128:(int8_t)(v>>24);
            else fw[i]=((int)(v>>16)-32768)/65536.f;
        }
        for(int i=0;i<outputs;i++){bias[i]=0.01f;scale[i]=0.00015f;}
        if(outputs==3*inputs)
            for(int i=0;i<outputs;i++)diag[i]=((int)(next(&seed)>>16)-32768)/131072.f;
        for(int i=0;i<inputs;i++){
            uint32_t v=next(&seed);
            x[i]=variant==1?-128.f/127.f:((int)(v>>16)-32768)/32768.f;
        }
        LinearLayer l={0};
        l.nb_inputs=inputs;l.nb_outputs=outputs;l.bias=bias;l.scale=scale;
        l.diag=outputs==3*inputs?diag:NULL;l.weights_idx=pos?indices:NULL;
        l.float_weights=fw;l.weights=qw;
        compute_linear_c(&l,y,x);
        uint64_t h=UINT64_C(14695981039346656037);
        for(int i=0;i<outputs;i++){
            union {float f;uint32_t u;} bits={y[i]};
            h=(h^bits.u)*UINT64_C(1099511628211);
        }
        free(fw);free(qw);
        if(h!=want){fprintf(stderr,"linear %d %d %d %d %" PRIu64 "/%" PRIu64 "\n",inputs,outputs,kind,variant,h,want);return 3;}
        count++;
    }
    printf("%d neural linear configurations match native\n",count);
    return count!=648;
}
