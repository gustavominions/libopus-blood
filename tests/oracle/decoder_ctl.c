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

static const char *bandwidth_name(int bandwidth)
{
    switch (bandwidth) {
        case OPUS_BANDWIDTH_NARROWBAND: return "Narrow";
        case OPUS_BANDWIDTH_MEDIUMBAND: return "Medium";
        case OPUS_BANDWIDTH_WIDEBAND: return "Wide";
        case OPUS_BANDWIDTH_SUPERWIDEBAND: return "SuperWide";
        case OPUS_BANDWIDTH_FULLBAND: return "Full";
        default: return "Auto";
    }
}

static void emit_state(OpusDecoder *dec)
{
    int value;
    opus_uint32 range;
    check(opus_decoder_ctl(dec, OPUS_GET_FINAL_RANGE(&range)));
    printf("    assert decoder.final_range() == %u\n", range);
    check(opus_decoder_ctl(dec, OPUS_GET_LAST_PACKET_DURATION(&value)));
    printf("    assert decoder.last_packet_duration() == %d\n", value);
    check(opus_decoder_ctl(dec, OPUS_GET_SAMPLE_RATE(&value)));
    printf("    assert decoder.sample_rate() == %d\n", value);
    check(opus_decoder_ctl(dec, OPUS_GET_BANDWIDTH(&value)));
    printf("    assert decoder.bandwidth() == .%s\n", bandwidth_name(value));
    check(opus_decoder_ctl(dec, OPUS_GET_PITCH(&value)));
    printf("    assert decoder.pitch() == %d\n", value);
    check(opus_decoder_ctl(dec, OPUS_GET_GAIN(&value)));
    printf("    assert decoder.gain() == %d\n", value);
    check(opus_decoder_ctl(dec, OPUS_GET_COMPLEXITY(&value)));
    printf("    assert decoder.complexity() == %d\n", value);
    check(opus_decoder_ctl(dec, OPUS_GET_PHASE_INVERSION_DISABLED(&value)));
    printf("    assert decoder.phase_inversion_disabled() == %s\n", value ? "true" : "false");
}

static void emit_case(int mode, int channels, int rate, int gain)
{
    int error, filtered = 0, samples = rate/50;
    uint32_t seed = 0x013a7562;
    OpusEncoder *enc = opus_encoder_create(48000, channels, OPUS_APPLICATION_VOIP, &error);
    check(error);
    OpusDecoder *dec = opus_decoder_create(rate, channels, &error);
    check(error);
    check(opus_encoder_ctl(enc, OPUS_SET_FORCE_MODE(mode)));
    check(opus_encoder_ctl(enc, OPUS_SET_BANDWIDTH(mode == MODE_SILK_ONLY ? OPUS_BANDWIDTH_WIDEBAND :
        mode == MODE_HYBRID ? OPUS_BANDWIDTH_SUPERWIDEBAND : OPUS_BANDWIDTH_FULLBAND)));
    check(opus_encoder_ctl(enc, OPUS_SET_BITRATE(channels*(mode == MODE_SILK_ONLY ? 24000 : mode == MODE_HYBRID ? 40000 : 96000))));
    check(opus_encoder_ctl(enc, OPUS_SET_VBR(0)));

    printf("test \"upstream ctl %d %dch %dHz %d gain\" {\n", mode, channels, rate, gain);
    printf("    let decoder = match OpusDecoder.new_rate(%d, %d) { .Some(d) => d, .None => { assert false; return } }\n", rate, channels);
    printf("    let scratch = OpusScratch.new()\n    let pcm = [0i32; %d]\n    let fp = [0.0f32; %d]\n", samples*channels, samples*channels);
    emit_state(dec);
    check(opus_decoder_ctl(dec, OPUS_SET_GAIN(gain)));
    check(opus_decoder_ctl(dec, OPUS_SET_COMPLEXITY(5)));
    check(opus_decoder_ctl(dec, OPUS_SET_PHASE_INVERSION_DISABLED(gain > 0)));
    printf("    assert decoder.set_gain(%d)\n    assert decoder.set_complexity(5)\n    decoder.set_phase_inversion_disabled(%s)\n", gain, gain > 0 ? "true":"false");
    puts("    assert !decoder.set_gain(32768)\n    assert !decoder.set_complexity(11)");
    for (int f = 0; f < 2; f++) {
        opus_int32 input[1920], output[1920];
        float fp[1920];
        unsigned char packet[2048];
        for (int i = 0; i < 960*channels; i++) {
            int x = (int)(next(&seed)&0xffffff)-8388608;
            filtered = (3*filtered+x)/4;
            input[i] = mode == MODE_CELT_ONLY ? x/4 : filtered/2;
        }
        int len = opus_encode24(enc, input, 960, packet, sizeof packet);
        if (len <= 0) abort();
        printf("    let packet%d = [%uu8", f, packet[0]);
        for (int i = 1; i < len; i++) printf(",%u", packet[i]);
        puts("]");
        if (f == 0) {
            if (opus_decode24(dec, packet, len, output, samples, 0) != samples) abort();
            printf("    assert decoder.decode24(mut scratch, packet%d, mut pcm) is .Some(%d)\n", f, samples);
            printf("    let expected%d = [%di32", f, output[0]);
            for (int i = 1; i < samples*channels; i++) printf(",%d", output[i]);
            puts("]");
            printf("    let error%d: i32 = 0\n", f);
            printf("    for i in 0..%d { let diff = (pcm[i] - expected%d[i]).abs(); if diff > error%d { error%d = diff } }\n", samples*channels, f, f, f);
            printf("    assert error%d <= 1024\n", f);
        } else {
            if (opus_decode_float(dec, packet, len, fp, samples, 0) != samples) abort();
            printf("    assert decoder.decode_float(mut scratch, packet%d, mut fp) is .Some(%d)\n", f, samples);
            printf("    let expected%d = [%.9ff32", f, fp[0]);
            for (int i = 1; i < samples*channels; i++) printf(",%.9f", fp[i]);
            puts("]");
            printf("    let error%d: f32 = 0.0\n", f);
            printf("    for i in 0..%d { let diff = (fp[i] - expected%d[i]).abs(); if diff > error%d { error%d = diff } }\n", samples*channels, f, f, f);
            printf("    assert error%d <= 0.000123\n", f);
        }
        emit_state(dec);
    }
    check(opus_decoder_ctl(dec, OPUS_RESET_STATE));
    puts("    decoder.reset()");
    emit_state(dec);
    puts("}");
    opus_encoder_destroy(enc);
    opus_decoder_destroy(dec);
}

int main(void)
{
    const int rates[] = {8000, 12000, 16000, 24000, 48000};
    puts("namespace opus\n");
    for (int mode = MODE_SILK_ONLY; mode <= MODE_CELT_ONLY; mode++)
        for (int ch = 1; ch <= 2; ch++)
            for (unsigned r = 0; r < sizeof rates/sizeof rates[0]; r++)
                for (int gain = -1536; gain <= 1536; gain += 3072)
                    emit_case(mode, ch, rates[r], gain);
    return 0;
}
