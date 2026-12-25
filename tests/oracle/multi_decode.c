#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "opus_multistream.h"

int main(void)
{
    const unsigned char mapping[] = {2, 1, 0, 0, 255};
    unsigned char bytes[15332];
    char hex[30665];
    opus_int16 pcm[5760*5];
    unsigned id, range, cbr;
    int rate, n, err, count = 0;
    OpusMSDecoder *d = NULL;
    while (scanf("%u %d %d %u %u %30664s", &id, &rate, &n, &cbr, &range, hex) == 6) {
        if (count % 3 == 0) {
            if (d) opus_multistream_decoder_destroy(d);
            d = opus_multistream_decoder_create(rate, 5, 2, 1, mapping, &err);
            if (!d || err) return 1;
        }
        int len = strlen(hex)/2;
        for (int i=0; i<len; i++) {
            unsigned x;
            if (sscanf(hex+2*i, "%2x", &x) != 1) return 2;
            bytes[i] = x;
        }
        opus_uint32 got;
        int samples = opus_multistream_decode(d, bytes, len, pcm, n, 0);
        if (opus_multistream_decoder_ctl(d, OPUS_GET_FINAL_RANGE(&got)) || samples != n || got != range ||
            (cbr && len != n*12000/rate)) {
            fprintf(stderr, "case %u: rate %d n %d samples %d range %u/%u bytes %d cbr %u\n",
                    id, rate, n, samples, got, range, len, cbr);
            return 3;
        }
        for (int i=0; i<n; i++)
            if (pcm[i*5+2] != pcm[i*5+3] || pcm[i*5+4] != 0) return 4;
        count++;
    }
    if (d) opus_multistream_decoder_destroy(d);
    printf("%d multistream packets match native duration, range and mapping\n", count);
    return count == 150 ? 0 : 5;
}
