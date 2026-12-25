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
#ifdef SOURCE96
    const int scale = 2;
#else
    const int scale = 1;
#endif
#ifdef OUTPUT96
    int rates[] = {96000};
#else
    int rates[] = {8000, 12000, 16000, 24000, 48000};
#endif
    int frame[] = {120, 240, 480, 960, 1920, 2880};
    int id = 0;
    for (int ri = 0; ri < (int)(sizeof(rates)/sizeof(rates[0])); ++ri)
    for (int ch = 1; ch <= 2; ++ch)
    for (int f = 0; f < 6; ++f)
    for (int b = 0; b < 3; ++b) {
        int err, n = frame[f], rate = rates[ri], out = n * rate / 48000;
        OpusEncoder *enc = opus_encoder_create(48000*scale, ch, OPUS_APPLICATION_RESTRICTED_LOWDELAY, &err);
        OpusDecoder *dec = opus_decoder_create(rate, ch, &err);
#ifdef FIXED_POINT
# ifdef ENABLE_RES24
        int32_t pcm[11520], decoded[11520];
# else
        int16_t pcm[11520], decoded16[11520];
        int32_t decoded[11520];
# endif
#else
        float pcm[11520], decoded[11520];
#endif
        unsigned char packet[16000];
        if (!enc || !dec) return 1;
        if (opus_encoder_ctl(enc, OPUS_SET_QEXT(1)) != OPUS_OK) return 2;
        opus_encoder_ctl(enc, OPUS_SET_BITRATE((b+2)*128000*ch));
        opus_encoder_ctl(enc, OPUS_SET_BANDWIDTH(OPUS_BANDWIDTH_FULLBAND));
        opus_encoder_ctl(enc, OPUS_SET_VBR(0));
        ++id;
        #ifdef PLC
        const int frames=18;
#else
        const int frames=6;
#endif
        for (int t = 0; t < frames; ++t) {
#ifdef PLC
            int lost=(t>=3&&t<=4)||(t>=7&&t<=16);
#else
            int lost=0;
#endif
#ifdef IGNORE_EXTENSIONS
            int ignore = t == 1 || t == 2 || t == 3;
            int value;
            if (opus_decoder_ctl(dec, OPUS_SET_IGNORE_EXTENSIONS(ignore)) != OPUS_OK) return 6;
            if (t == 3) opus_decoder_ctl(dec, OPUS_RESET_STATE);
            if (opus_decoder_ctl(dec, OPUS_GET_IGNORE_EXTENSIONS(&value)) != OPUS_OK || value != ignore) return 7;
#else
            int ignore = 0;
#endif
            opus_uint32 range, enc_range;
            for (int i = 0; i < scale*n*ch; ++i) {
                seed = seed*1664525u+1013904223u;
#ifdef FIXED_POINT
# ifdef ENABLE_RES24
                pcm[i] = ((int32_t)(seed>>8)-8388608) / 2;
# else
                pcm[i] = ((int)(seed>>16)-32768) / 2;
# endif
                if (t == 2 && i < scale*n*ch/2) pcm[i] /= 1000;
#else
                pcm[i] = ((int)(seed>>16)-32768) / 65536.f;
                if (t == 2 && i < scale*n*ch/2) pcm[i] *= 0.001f;
#endif
            }
#ifdef FIXED_POINT
# ifdef ENABLE_RES24
            int len = opus_encode24(enc, pcm, scale*n, packet, sizeof(packet));
            if (len <= 0) return 3;
            if(lost)len=0;
            if (opus_decode24(dec, lost?NULL:packet, len, decoded, out, 0) != out) return 4;
# else
            int len = opus_encode(enc, pcm, scale*n, packet, sizeof(packet));
            if (len <= 0) return 3;
            if(lost)len=0;
            if (opus_decode(dec, lost?NULL:packet, len, decoded16, out, 0) != out) return 4;
            for (int i=0;i<out*ch;++i) decoded[i]=(int32_t)decoded16[i]*256;
# endif
#else
            int len = opus_encode_float(enc, pcm, scale*n, packet, sizeof(packet));
            if (len <= 0) return 3;
            if(lost)len=0;
            if (opus_decode_float(dec, lost?NULL:packet, len, decoded, out, 0) != out) return 4;
#endif
            opus_encoder_ctl(enc, OPUS_GET_FINAL_RANGE(&enc_range));
            opus_decoder_ctl(dec, OPUS_GET_FINAL_RANGE(&range));
            if (!lost && !ignore && range != enc_range) return 5;
            put32(id); put32(rate); put32(ch); put32(out); put32(len); put32(range);
            fwrite(packet, 1, len, stdout);
            fwrite(decoded, sizeof(*decoded), out*ch, stdout);
        }
        opus_encoder_destroy(enc);
        opus_decoder_destroy(dec);
    }
    return 0;
}
