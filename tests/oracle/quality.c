#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "opus.h"

enum { FRAMES = 20, MAX_PCM = 1920 * 2 * FRAMES };
static opus_int16 input[MAX_PCM], port[MAX_PCM], native[MAX_PCM];

static void check(int status)
{
    if (status != OPUS_OK) abort();
}

static double snr(const opus_int16 *x, const opus_int16 *y, int n, int delay)
{
    double power = 0, noise = 0;
    for (int i = 0; i < n - delay; i++) {
        double v = x[i], diff = v - y[i + delay];
        power += v*v;
        noise += diff*diff;
    }
    return 10*log10((power+1)/(noise+1));
}

int main(void)
{
    unsigned id, range, look;
    int rate, ch, app, bitrate, vbr;
    unsigned char packet[7664], encoded[7664];
    char hex[15329];
    OpusEncoder *enc = NULL;
    OpusDecoder *a = NULL, *b = NULL;
    uint32_t seed = 0;
    int history[2], pos = 0, sum_a = 0, sum_b = 0, count = 0;
    int mode_a[3], mode_b[3], failures = 0;
    while (scanf("%u %d %d %d %d %d %u %u %15328s", &id, &rate, &ch, &app, &bitrate, &vbr, &look, &range, hex) == 9) {
        int frame = rate/50, samples = frame*ch, err;
        if (pos == 0) {
            enc = opus_encoder_create(rate,ch,app,&err); check(err);
            a = opus_decoder_create(rate,ch,&err); check(err);
            b = opus_decoder_create(rate,ch,&err); check(err);
            check(opus_encoder_ctl(enc, OPUS_SET_BITRATE(bitrate)));
            check(opus_encoder_ctl(enc, OPUS_SET_VBR(vbr!=0)));
            check(opus_encoder_ctl(enc, OPUS_SET_COMPLEXITY(vbr==3?9:5)));
            check(opus_encoder_ctl(enc, OPUS_SET_VBR_CONSTRAINT(vbr!=2)));
            int delay;
            check(opus_encoder_ctl(enc, OPUS_GET_LOOKAHEAD(&delay)));
            if ((unsigned)delay != look) return 1;
            seed = 0x42a32f5b;
            memset(history,0,sizeof(history));
            memset(mode_a,0,sizeof(mode_a));
            memset(mode_b,0,sizeof(mode_b));
        }
        int f = pos/samples;
        for (int i = 0; i < samples; i++) {
            seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
            int c = i%ch, x = (int)(seed&65535)-32768;
            history[c] = (3*history[c]+x)/4;
            input[pos+i] = f >= 15 ? 0 : f < 8 ? history[c]/2 : x/4;
        }
        int len = strlen(hex)/2;
        for (int i = 0; i < len; i++) {
            unsigned value;
            if (sscanf(hex + 2*i, "%2x", &value) != 1) return 2;
            packet[i] = value;
        }
        int n = opus_decode(a,packet,len,port+pos,frame,0);
        opus_uint32 rng;
        check(opus_decoder_ctl(a,OPUS_GET_FINAL_RANGE(&rng)));
        if (n != frame || rng != range) {
            fprintf(stderr,"case %u frame %d duration %d/%d range %u/%u\n",id,f,n,frame,rng,range);
            return 3;
        }
        n = opus_encode(enc,input+pos,frame,encoded,sizeof(encoded));
        if (n < 1 || opus_decode(b,encoded,n,native+pos,frame,0) != frame) return 4;
        sum_a += len; sum_b += n;
        mode_a[packet[0]&128 ? 2 : (packet[0]&96)==96 ? 1 : 0]++;
        mode_b[encoded[0]&128 ? 2 : (encoded[0]&96)==96 ? 1 : 0]++;
        pos += samples;
        if (f+1 == FRAMES) {
            double qa = snr(input,port,pos,look*ch), qb = snr(input,native,pos,look*ch);
            printf("%u %d %d %d %d %d %d %d %.2f %.2f modes=%d/%d/%d:%d/%d/%d\n",id,rate,ch,app,bitrate,vbr,sum_a,sum_b,qa,qb,
                mode_a[0],mode_a[1],mode_a[2],mode_b[0],mode_b[1],mode_b[2]);
            if ((!vbr && sum_a != sum_b) ||
                sum_a*100 < sum_b*95 || sum_a*100 > sum_b*105 ||
                qa < qb-0.5) {
                fprintf(stderr,"quality regression in case %u\n",id);
                failures++;
            }
            opus_encoder_destroy(enc);
            opus_decoder_destroy(a); opus_decoder_destroy(b);
            pos = sum_a = sum_b = 0;
            count++;
        }
    }
    fflush(stdout);
    fprintf(stderr,"%d quality cases, %d regressions\n",count,failures);
#ifdef RESTRICTED
    return count != 144 || pos != 0 || failures;
#else
    return count != 216 || pos != 0 || failures;
#endif
}
