#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "opus_multistream.h"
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

static void emit_case(int rate, int ms, int fec)
{
    const unsigned char in_map[] = {0, 1, 2};
    const unsigned char out_map[] = {2, 0, 1, 0, 255};
    int error, frame = 48*ms, samples = rate*ms/1000;
    uint32_t seed = 0x42a32f5b;
    int filtered[3] = {0};
    OpusMSEncoder *enc = opus_multistream_encoder_create(48000, 3, 2, 1, in_map, OPUS_APPLICATION_VOIP, &error);
    check(error);
    OpusMSDecoder *dec = opus_multistream_decoder_create(rate, 5, 2, 1, out_map, &error);
    check(error);
    for (int s = 0; s < 2; s++) {
        OpusEncoder *stream;
        check(opus_multistream_encoder_ctl(enc, OPUS_MULTISTREAM_GET_ENCODER_STATE(s, &stream)));
        check(opus_encoder_ctl(stream, OPUS_SET_FORCE_MODE(s == 0 ? MODE_SILK_ONLY : MODE_HYBRID)));
        check(opus_encoder_ctl(stream, OPUS_SET_BANDWIDTH(s == 0 ? OPUS_BANDWIDTH_WIDEBAND : OPUS_BANDWIDTH_SUPERWIDEBAND)));
        check(opus_encoder_ctl(stream, OPUS_SET_INBAND_FEC(fec)));
        check(opus_encoder_ctl(stream, OPUS_SET_PACKET_LOSS_PERC(30)));
    }
    check(opus_multistream_encoder_ctl(enc, OPUS_SET_VBR(0)));
    check(opus_multistream_encoder_ctl(enc, OPUS_SET_BITRATE(112000)));

    unsigned char packets[8][4096];
    int lengths[8];
    for (int f = 0; f < 8; f++) {
        opus_int16 input[2880];
        for (int i = 0; i < frame*3; i++) {
            int x = (int)(next(&seed)&65535)-32768;
            int c = i%3;
            filtered[c] = (3*filtered[c]+x)/4;
            input[i] = filtered[c]/2;
        }
        lengths[f] = opus_multistream_encode(enc, input, frame, packets[f], sizeof packets[f]);
        if (lengths[f] <= 0) abort();
    }

    const unsigned char *frames[48];
    opus_int16 sizes[48];
    opus_int32 offset;
    unsigned char toc;
    if (opus_packet_parse_impl(packets[3], lengths[3], 1, &toc, frames, sizes, NULL, &offset, NULL, NULL) < 1) abort();
    int first_lbrr = !(toc & 128) && sizes[0] && ((frames[0][0] & 64) || ((toc & 4) && (frames[0][0] & 16)));
    int second_lbrr = opus_packet_has_lbrr(packets[3] + offset, lengths[3] - offset);
    if (fec && (!first_lbrr || second_lbrr != 1)) abort();
    if (!fec && (first_lbrr || second_lbrr != 0)) abort();

    printf("test \"upstream multistream %dHz %dms fec%d\" {\n", rate, ms, fec);
    printf("    let decoder = match OpusMultiDecoder.new_rate(%d, 5, 2, 1, [2u8,0,1,0,255]) { .Some(d) => d, .None => { assert false; return } }\n", rate);
    printf("    let pcm = [0i16; %d]\n    let fp = [0.0f32; %d]\n", samples*10, samples*10);
    printf("    let pcm24 = [0i32; %d]\n", samples*5);
    const int order[] = {0, 3, 3, -1, -1, 6, 7};
    for (int i = 0; i < 7; i++) {
        int size = i == 1 ? 2*samples : samples;
        int at = order[i];
        opus_int16 output[5760*5];
        float float_output[5760*5];
        opus_int32 output24[5760*5];
        int n;
        opus_uint32 range;
        if (i == 6) {
            check(opus_multistream_decoder_ctl(dec, OPUS_SET_GAIN(-1536)));
            puts("    assert decoder.set_gain(-1536)");
            n = opus_multistream_decode24(dec, packets[at], lengths[at], output24, size, 0);
        } else if (i == 5)
            n = opus_multistream_decode_float(dec, packets[at], lengths[at], float_output, size, 0);
        else
            n = opus_multistream_decode(dec, at < 0 ? NULL : packets[at], at < 0 ? 0 : lengths[at], output, size, i == 1);
        if (n != size) abort();
        check(opus_multistream_decoder_ctl(dec, OPUS_GET_FINAL_RANGE(&range)));
        if (at >= 0) {
            printf("    let packet%d = [%uu8", i, packets[at][0]);
            for (int j = 1; j < lengths[at]; j++) printf(",%u", packets[at][j]);
            puts("]");
        }
        if (i == 1)
            printf("    assert decoder.decode_fec(packet%d, %d, mut pcm) is .Some(%d)\n", i, size, size);
        else if (at < 0)
            printf("    assert decoder.conceal(%d, mut pcm) == %d\n", size, size);
        else if (i == 6)
            printf("    assert decoder.decode24(packet%d, mut pcm24) is .Some(%d)\n", i, size);
        else if (i == 5)
            printf("    assert decoder.decode_float(packet%d, mut fp) is .Some(%d)\n", i, size);
        else
            printf("    assert decoder.decode(packet%d, mut pcm) is .Some(%d)\n", i, size);
        printf("    assert decoder.final_range() == %u\n", range);
        printf("    assert decoder.last_packet_duration() == %d\n", size);
        if (i == 6) {
            puts("    assert decoder.gain() == -1536");
            printf("    let expected%d = [%di32", i, output24[0]);
            for (int j = 1; j < size*5; j++) printf(",%d", output24[j]);
            printf("]\n    let worst%d: i32 = 0\n", i);
            printf("    for j in 0..%d { let diff = (pcm24[j] - expected%d[j]).abs(); if diff > worst%d { worst%d = diff } }\n", size*5, i, i, i);
            printf("    assert worst%d <= 512\n", i);
        } else if (i == 5) {
            printf("    let expected%d = [%.9ff32", i, float_output[0]);
            for (int j = 1; j < size*5; j++) printf(",%.9f", float_output[j]);
            printf("]\n    let worst%d: f32 = 0.0\n", i);
            printf("    for j in 0..%d { let diff = (fp[j] - expected%d[j]).abs(); if diff > worst%d { worst%d = diff } }\n", size*5, i, i, i);
            printf("    assert worst%d <= 0.0001\n", i);
        } else {
            printf("    let expected%d = [%di16", i, output[0]);
            for (int j = 1; j < size*5; j++) printf(",%d", output[j]);
            printf("]\n    let worst%d: i32 = 0\n", i);
            printf("    for j in 0..%d { let diff = (pcm[j].to_i32() - expected%d[j].to_i32()).abs(); if diff > worst%d { worst%d = diff } }\n", size*5, i, i, i);
            printf("    assert worst%d <= 3\n", i);
        }
    }
    puts("}");
    opus_multistream_encoder_destroy(enc);
    opus_multistream_decoder_destroy(dec);
}

int main(void)
{
    const int rates[] = {8000, 12000, 16000, 24000, 48000};
    puts("namespace opus\n");
    for (unsigned r = 0; r < sizeof rates/sizeof rates[0]; r++)
        for (int ms = 10; ms <= 20; ms += 10)
            for (int f = 0; f <= 1; f++)
                emit_case(rates[r], ms, f);
    return 0;
}
