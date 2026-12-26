#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>
#include "opus.h"

static uint64_t add(uint64_t h, int v)
{
    return (h ^ (v < 0 ? 65535 : (uint64_t)v)) * UINT64_C(1099511628211);
}

int main(void)
{
    static const int rates[] = {8000, 12000, 16000, 24000, 48000, 96000};
    unsigned char data[2];
    int r, toc, second, n;
    for (r=0; r<6; r++) {
        int rate=rates[r];
        uint64_t h=UINT64_C(14695981039346656037);
        for (toc=0; toc<256; toc++) {
            data[0]=toc;
            for (second=0; second<256; second++) {
                data[1]=second;
                for (n=0; n<3; n++) {
                    h=add(h,opus_packet_get_nb_frames(data,n));
                    h=add(h,opus_packet_get_nb_samples(data,n,rate));
                }
                h=add(h,opus_packet_get_nb_channels(data));
                h=add(h,opus_packet_get_samples_per_frame(data,rate));
            }
        }
        printf("%d %" PRIu64 "\n",rate,h);
    }
    return 0;
}
