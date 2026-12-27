#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "nndsp.h"

static uint32_t seed=0x13762bac;
static float noise(void)
{
    seed=1664525u*seed+1013904223u;
    return ((int)(seed>>16)-32768)/32768.f;
}
static LinearLayer layer(int inputs,int outputs)
{
    float *w=malloc(inputs*outputs*sizeof(*w));
    float *b=malloc(outputs*sizeof(*b));
    if(!w||!b) abort();
    for(int i=0;i<inputs*outputs;i++) w[i]=noise()/16;
    for(int i=0;i<outputs;i++) b[i]=noise()/16;
    LinearLayer l={0};
    l.float_weights=w;l.bias=b;l.nb_inputs=inputs;l.nb_outputs=outputs;
    return l;
}
static void destroy(LinearLayer l)
{
    free((void*)l.float_weights);
    free((void*)l.bias);
}
static int count[3],diffs[3];
static float max_error[3];
static void compare(const float *v,int n,int kind)
{
    for(int i=0;i<n;i++){
        uint32_t expected,actual;
        if(scanf("%u",&expected)!=1) exit(2);
        memcpy(&actual,v+i,4);
        if(expected!=actual) diffs[kind]++;
        float x;memcpy(&x,&expected,4);
        float error=fabsf(x-v[i]);
        if(!isfinite(error)) exit(3);
        if(error>max_error[kind])max_error[kind]=error;
        count[kind]++;
    }
}
int main(void)
{
    int ns[]={80,160,240,79,161,239};
    for(int j=0;j<6;j++)for(int ic=1;ic<=3;ic++)for(int oc=1;oc<=3;oc++){
        int n=ns[j],k=(n==160||n==161)?32:16;
        float x[720],y[720],f[32],w[120];
        AdaConvState s={0};
        LinearLayer kl=layer(32,k*ic*oc),gl=layer(32,oc);
        compute_overlap_window(w,n/2);
        for(int t=0;t<8;t++){
            for(int i=0;i<32;i++)f[i]=noise();
            for(int i=0;i<n*ic;i++)x[i]=noise();
            adaconv_process_frame(&s,y,x,f,&kl,&gl,32,n,n/2,ic,oc,k,k-1,1.381551f,0,1,w,0);
            compare(y,n*oc,0);
        }
        destroy(kl);destroy(gl);
    }
    for(int n=80;n>=79;n--)for(int k=8;k<=16;k*=2){
        float x[80],y[80],f[32],w[40];
        AdaCombState s={0};
        LinearLayer kl=layer(32,k),gl=layer(32,1),gg=layer(32,1);
        compute_overlap_window(w,n/2);
        for(int t=0;t<32;t++){
            for(int i=0;i<32;i++)f[i]=noise();
            for(int i=0;i<n;i++)x[i]=noise();
            adacomb_process_frame(&s,y,x,f,&kl,&gl,&gg,7+(97*t)%294,32,n,n/2,k,k/2,0.690776f,0,-0.3f,w,0);
            compare(y,n,1);
        }
        destroy(kl);destroy(gl);destroy(gg);
    }
    for(int j=0;j<3;j++){
        int n=ns[j],pool=n/20,interp=n==80?1:2,hidden=n/interp;
        float x[240],y[240],f[32];
        AdaShapeState s={0};
        LinearLayer a=layer(64,hidden),b=layer(42,hidden),c=layer(2*hidden,hidden);
        for(int t=0;t<16;t++){
            for(int i=0;i<32;i++)f[i]=noise();
            for(int i=0;i<n;i++){float v=noise();x[i]=t==0?0:v;}
            adashape_process_frame(&s,y,x,f,&a,&b,&c,32,n,pool,interp,0);
            compare(y,n,2);
        }
        destroy(a);destroy(b);destroy(c);
    }
    int fail=0;
    for(int i=0;i<3;i++){
        printf("kernel %d: %d values, %d bit differences, max error %.9g\n",i,count[i],diffs[i],max_error[i]);
        if(diffs[i])fail=1;
    }
    return fail||count[0]!=138096||count[1]!=10176||count[2]!=7680;
}
