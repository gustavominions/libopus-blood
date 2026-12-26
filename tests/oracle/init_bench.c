#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <opus.h>

int main(int argc, char **argv) {
    int rate, enc, i, error, sample_rate, lookahead;
    uint64_t h = 0;
    if (argc != 3) return 1;
    rate = !strcmp(argv[1], "96") ? 96000 : 48000;
    enc = !strcmp(argv[2], "enc");
    for (i = 0; i < 65536; i++) {
        int channels = 1 + (i & 1);
        if (enc) {
            OpusEncoder *e = opus_encoder_create(rate, channels, OPUS_APPLICATION_RESTRICTED_LOWDELAY, &error);
            if (!e || error != OPUS_OK) return 2;
            if (opus_encoder_ctl(e, OPUS_SET_QEXT(1)) ||
                opus_encoder_ctl(e, OPUS_GET_SAMPLE_RATE(&sample_rate)) ||
                opus_encoder_ctl(e, OPUS_GET_LOOKAHEAD(&lookahead))) return 3;
            h = h * 31 + sample_rate + lookahead + channels;
            opus_encoder_destroy(e);
        } else {
            OpusDecoder *d = opus_decoder_create(rate, channels, &error);
            if (!d || error != OPUS_OK) return 4;
            if (opus_decoder_ctl(d, OPUS_GET_SAMPLE_RATE(&sample_rate))) return 5;
            h = h * 31 + sample_rate + channels;
            opus_decoder_destroy(d);
        }
    }
    printf("%llu\n", (unsigned long long)h);
    return 0;
}
