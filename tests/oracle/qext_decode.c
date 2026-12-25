#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "opus.h"

static void put32(uint32_t v)
{
    for (int i = 0; i < 4; ++i) putchar((v >> (8*i)) & 255);
}

int main(void)
{
    uint32_t seed = 0x6d289a33;
    int rates[] = {8000, 12000, 16000, 24000, 48000};
    int frame[] = {120, 240, 480, 960, 1920, 2880};
    int id = 0;
    for (int ri = 0; ri < 5; ++ri)
    for (int ch = 1; ch <= 2; ++ch)
    for (int f = 0; f < 6; ++f)
    for (int b = 0; b < 3; ++b) {
        int err, n = frame[f], rate = rates[ri], out = n * rate / 48000;
        OpusEncoder *enc = opus_encoder_create(48000, ch, OPUS_APPLICATION_RESTRICTED_LOWDELAY, &err);
        OpusDecoder *dec = opus_decoder_create(rate, ch, &err);
        float pcm[5760], decoded[5760];
        unsigned char packet[16000];
        if (!enc || !dec) return 1;
        if (opus_encoder_ctl(enc, OPUS_SET_QEXT(1)) != OPUS_OK) return 2;
        opus_encoder_ctl(enc, OPUS_SET_BITRATE((b+2)*128000*ch));
        opus_encoder_ctl(enc, OPUS_SET_BANDWIDTH(OPUS_BANDWIDTH_FULLBAND));
        opus_encoder_ctl(enc, OPUS_SET_VBR(0));
        ++id;
        for (int t = 0; t < 6; ++t) {
            opus_uint32 range, enc_range;
            for (int i = 0; i < n*ch; ++i) {
                seed = seed*1664525u+1013904223u;
                pcm[i] = ((int)(seed>>16)-32768) / 65536.f;
                if (t == 2 && i < n*ch/2) pcm[i] *= 0.001f;
            }
            int len = opus_encode_float(enc, pcm, n, packet, sizeof(packet));
            if (len <= 0) return 3;
            if (opus_decode_float(dec, packet, len, decoded, out, 0) != out) return 4;
            opus_encoder_ctl(enc, OPUS_GET_FINAL_RANGE(&enc_range));
            opus_decoder_ctl(dec, OPUS_GET_FINAL_RANGE(&range));
            if (range != enc_range) return 5;
            put32(id); put32(rate); put32(ch); put32(out); put32(len); put32(range);
            fwrite(packet, 1, len, stdout);
            fwrite(decoded, sizeof(float), out*ch, stdout);
        }
        opus_encoder_destroy(enc);
        opus_decoder_destroy(dec);
    }
    return 0;
}
