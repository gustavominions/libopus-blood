#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "opus.h"
#include "opus_private.h"

static uint32_t next(uint32_t *s)
{
    *s ^= *s << 13;
    *s ^= *s >> 17;
    *s ^= *s << 5;
    return *s;
}

static void check(int status)
{
    if (status != OPUS_OK) abort();
}

static void emit_case(int mode, int channels, int samples)
{
    const char *names[] = {"silk", "hybrid", "celt"};
    int rate = mode == 0 ? 16000 : 48000;
    int n = samples * rate / 48000;
    int error, filtered = 0;
    uint32_t rng = 0x735a1823;
    OpusEncoder *enc = opus_encoder_create(rate, channels,
        mode == 2 ? OPUS_APPLICATION_RESTRICTED_LOWDELAY : OPUS_APPLICATION_VOIP, &error);
    check(error);
    OpusDecoder *dec = opus_decoder_create(48000, channels, &error);
    check(error);

    check(opus_encoder_ctl(enc, OPUS_SET_FORCE_MODE(MODE_SILK_ONLY + mode)));
    check(opus_encoder_ctl(enc, OPUS_SET_BANDWIDTH(mode == 0 ? OPUS_BANDWIDTH_WIDEBAND :
        mode == 1 ? OPUS_BANDWIDTH_SUPERWIDEBAND : OPUS_BANDWIDTH_FULLBAND)));
    check(opus_encoder_ctl(enc, OPUS_SET_BITRATE(channels * (mode == 0 ? 20000 :
        mode == 1 ? 36000 : 96000))));
    check(opus_encoder_ctl(enc, OPUS_SET_VBR(0)));

    printf("test \"upstream decoder %s %dch %d samples\" {\n", names[mode], channels, samples);
    printf("    let decoder = OpusDecoder.new(%d)\n", channels);
    printf("    let scratch = OpusScratch.new()\n    let pcm = [0i16; %d]\n", samples * channels);
    puts("    let worst: i32 = 0");
    for (int f = 0; f < 2; f++) {
        opus_int16 input[11520], output[11520];
        unsigned char packet[16384];
        opus_uint32 range;
        for (int i = 0; i < n * channels; i++) {
            int x = (int)(next(&rng) & 65535) - 32768;
            filtered = (3 * filtered + x) / 4;
            input[i] = mode == 2 ? x / 3 : filtered / 2;
        }
        int len = opus_encode(enc, input, n, packet, sizeof(packet));
        if (len <= 0) abort();
        int actual_mode = packet[0] & 128 ? 2 : (packet[0] & 96) == 96 ? 1 : 0;
        if (actual_mode != mode) abort();
        if (opus_decode(dec, packet, len, output, samples, 0) != samples) abort();
        check(opus_decoder_ctl(dec, OPUS_GET_FINAL_RANGE(&range)));

        printf("    let packet%d = [%uu8", f, packet[0]);
        for (int i = 1; i < len; i++) printf(",%u", packet[i]);
        printf("]\n    assert decoder.decode(mut scratch, packet%d, mut pcm) is .Some(%d)\n", f, samples);
        printf("    assert decoder.final_range() == %u\n", range);
        printf("    let expected%d = [%di16", f, output[0]);
        for (int i = 1; i < samples * channels; i++) printf(",%d", output[i]);
        printf("]\n    for i in 0..%d {\n", samples * channels);
        printf("        let diff = pcm[i].to_i32() - expected%d[i].to_i32()\n", f);
        puts("        if diff < 0 { diff = -diff }");
        puts("        if diff > worst { worst = diff }");
        puts("    }");
    }
    puts("    assert worst <= 3\n}");

    opus_encoder_destroy(enc);
    opus_decoder_destroy(dec);
}

int main(void)
{
    const int samples[] = {120, 240, 480, 960, 1920, 2880, 5760};
    puts("namespace opus\n");
    for (int mode = 0; mode < 3; mode++)
        for (int channels = 1; channels <= 2; channels++)
            for (unsigned i = mode == 2 ? 0 : 2; i < sizeof(samples)/sizeof(samples[0]); i++)
                emit_case(mode, channels, samples[i]);
}
