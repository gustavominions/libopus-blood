#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include "lpcnet_private.h"
#include "arch.h"
void update_plc_state(LPCNetPLCState *,celt_sig *[2],float *,int);
static const float sinc_filter[49] = {
    4.2931e-05f, -0.000190293f, -0.000816132f, -0.000637162f, 0.00141662f, 0.00354764f, 0.00184368f, -0.00428274f,
    -0.00856105f, -0.0034003f, 0.00930201f, 0.0159616f, 0.00489785f, -0.0169649f, -0.0259484f, -0.00596856f,
    0.0286551f, 0.0405872f, 0.00649994f, -0.0509284f, -0.0716655f, -0.00665212f,  0.134336f,  0.278927f,
    0.339995f,  0.278927f,  0.134336f, -0.00665212f, -0.0716655f, -0.0509284f, 0.00649994f, 0.0405872f,
    0.0286551f, -0.00596856f, -0.0259484f, -0.0169649f, 0.00489785f, 0.0159616f, 0.00930201f, -0.0034003f,
    -0.00856105f, -0.00428274f, 0.00184368f, 0.00354764f, 0.00141662f, -0.000637162f, -0.000816132f, -0.000190293f,
    4.2931e-05f
};
static const float window[120] = {
6.7286966e-05f, 0.00060551348f, 0.0016815970f, 0.0032947962f, 0.0054439943f,
0.0081276923f, 0.011344001f, 0.015090633f, 0.019364886f, 0.024163635f,
0.029483315f, 0.035319905f, 0.041668911f, 0.048525347f, 0.055883718f,
0.063737999f, 0.072081616f, 0.080907428f, 0.090207705f, 0.099974111f,
0.11019769f, 0.12086883f, 0.13197729f, 0.14351214f, 0.15546177f,
0.16781389f, 0.18055550f, 0.19367290f, 0.20715171f, 0.22097682f,
0.23513243f, 0.24960208f, 0.26436860f, 0.27941419f, 0.29472040f,
0.31026818f, 0.32603788f, 0.34200931f, 0.35816177f, 0.37447407f,
0.39092462f, 0.40749142f, 0.42415215f, 0.44088423f, 0.45766484f,
0.47447104f, 0.49127978f, 0.50806798f, 0.52481261f, 0.54149077f,
0.55807973f, 0.57455701f, 0.59090049f, 0.60708841f, 0.62309951f,
0.63891306f, 0.65450896f, 0.66986776f, 0.68497077f, 0.69980010f,
0.71433873f, 0.72857055f, 0.74248043f, 0.75605425f, 0.76927895f,
0.78214257f, 0.79463430f, 0.80674445f, 0.81846456f, 0.82978733f,
0.84070669f, 0.85121779f, 0.86131698f, 0.87100183f, 0.88027111f,
0.88912479f, 0.89756398f, 0.90559094f, 0.91320904f, 0.92042270f,
0.92723738f, 0.93365955f, 0.93969656f, 0.94535671f, 0.95064907f,
0.95558353f, 0.96017067f, 0.96442171f, 0.96834849f, 0.97196334f,
0.97527906f, 0.97830883f, 0.98106616f, 0.98356480f, 0.98581869f,
0.98784191f, 0.98964856f, 0.99125274f, 0.99266849f, 0.99390969f,
0.99499004f, 0.99592297f, 0.99672162f, 0.99739874f, 0.99796667f,
0.99843728f, 0.99882195f, 0.99913147f, 0.99937606f, 0.99956527f,
0.99970802f, 0.99981248f, 0.99988613f, 0.99993565f, 0.99996697f,
0.99998518f, 0.99999457f, 0.99999859f, 0.99999982f, 1.0000000f,
};
static uint32_t next(uint32_t *s){return *s=1664525u*(*s)+1013904223u;}
static uint64_t floats(uint64_t h,const float *x,int n)
{
    for(int i=0;i<n;i++){uint32_t v;memcpy(&v,x+i,4);h=(h^v)*UINT64_C(1099511628211);}
    return h;
}
int main(int argc,char **argv)
{
    if(argc!=2)return 1;
    FILE *f=fopen(argv[1],"rb");if(!f)return 1;
    fseek(f,0,SEEK_END);long size=ftell(f);rewind(f);
    unsigned char *blob=malloc(size);
    if(!blob||fread(blob,1,size,f)!=(size_t)size)return 1;fclose(f);
    LPCNetPLCState st;memset(&st,0,sizeof(st));
    if(lpcnet_plc_load_model(&st,blob,size))return 3;
    int trial,count=0;uint64_t expected;
    while(scanf("%d %" SCNu64,&trial,&expected)==2){
        lpcnet_plc_reset(&st);
        uint32_t seed=0x44bcd89f+trial;
        int ch=1+trial%2,fill=0;
        float buf[2][2168],fec[20],preemph;
        float *mem[2]={buf[0],buf[1]};
        int16_t pcm[640];
        for(int i=0;i<ch;i++)for(int j=0;j<2168;j++)buf[i][j]=((int32_t)(next(&seed)>>16)-32768)*.25f;
        if(trial%3==1)for(int i=0;i<8;i++){
            for(int j=0;j<20;j++)fec[j]=((int32_t)(next(&seed)>>16)-32768)*(1.f/16384);
            lpcnet_plc_fec_add(&st,fec);
        }
        update_plc_state(&st,mem,&preemph,ch);
        uint64_t h=floats(UINT64_C(14695981039346656037),st.pcm,2400);
        h=floats(h,&preemph,1);
        for(int k=0;k<1+trial%8;k++){
            int n=120<<((trial+k)%4),at=2048-n;
            float old[2][120];
            for(int c=0;c<ch;c++)memcpy(old[c],buf[c]+at,120*sizeof(float));
            int needed=(n+168)/3;
            while(fill<needed){lpcnet_plc_conceal(&st,pcm+fill);fill+=160;}
            for(int i=0;i<(n+120)/3;i++){
                float a=0,b=0,c=0;
                for(int j=0;j<17;j++)a+=3*pcm[i+j]*sinc_filter[3*j];
                for(int j=0;j<16;j++){b+=3*pcm[i+j+1]*sinc_filter[3*j+2];c+=3*pcm[i+j+1]*sinc_filter[3*j+1];}
                buf[0][at+3*i]=a;buf[0][at+3*i+1]=b;buf[0][at+3*i+2]=c;
            }
            memmove(pcm,pcm+n/3,(fill-n/3)*sizeof(int16_t));fill-=n/3;
            for(int i=0;i<n;i++){float t=buf[0][at+i];buf[0][at+i]-=.85f*preemph;preemph=t;}
            float overlap_mem=preemph;
            for(int i=0;i<120;i++){float t=buf[0][2048+i];buf[0][2048+i]-=.85f*overlap_mem;overlap_mem=t;}
            if(ch==2)memcpy(buf[1],buf[0],sizeof(buf[0]));
            if(!k)for(int c=0;c<ch;c++)for(int i=0;i<120;i++)buf[c][at+i]=(1-window[i])*old[c][i]+window[i]*buf[c][at+i];
            for(int c=0;c<ch;c++)h=floats(h,buf[c],2168);
        }
        if(h!=expected){fprintf(stderr,"celt neural %d %" PRIu64 "/%" PRIu64 "\n",trial,h,expected);return 2;}
        count++;
    }
    free(blob);
    printf("%d celt neural resampling sequences match scalar native exactly\n",count);
    return count==0;
}
