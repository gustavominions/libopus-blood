#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "opus.h"

int main(void)
{
    unsigned id, channels, samples, expected_range, prior = 0;
    unsigned tested = 0, bad = 0;
    char hex[16384];
    unsigned char packet[8192];
    opus_int16 pcm[11520];
    OpusDecoder *decoder = NULL;
    while (scanf("%u %u %u %u %16383s", &id, &channels, &samples, &expected_range, hex) == 5) {
        if (channels < 1 || channels > 2 || samples > 5760 || strlen(hex) % 2) return 2;
        if (id != prior) {
            int status;
            if (decoder) opus_decoder_destroy(decoder);
            decoder = opus_decoder_create(48000, channels, &status);
            if (!decoder || status) return 2;
            prior = id;
        }
        unsigned len = strlen(hex) / 2;
        for (unsigned i = 0; i < len; i++) {
            unsigned value;
            if (sscanf(hex + i*2, "%2x", &value) != 1) return 2;
            packet[i] = value;
        }
        int n = opus_decode(decoder, packet, len, pcm, 5760, 0);
        opus_uint32 range;
        opus_decoder_ctl(decoder, OPUS_GET_FINAL_RANGE(&range));
        tested++;
        if (n != (int)samples || range != expected_range) {
            fprintf(stderr, "case %u toc=%02x size=%u samples=%d/%u range=%u/%u\n", id, packet[0], len, n,samples,range,expected_range);
            bad++;
        }
    }
    if (decoder) opus_decoder_destroy(decoder);
    printf("%u tested, %u mismatches\n", tested, bad);
    return !feof(stdin) || bad || tested != 240;
}
