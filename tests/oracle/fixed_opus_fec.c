#include <stdint.h>
#include <inttypes.h>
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

static uint64_t digest(const int16_t *pcm,int n)
{
    uint64_t h=UINT64_C(14695981039346656037);
    for(int i=0;i<n;i++)h=(h^(uint32_t)(int32_t)pcm[i])*UINT64_C(1099511628211);
    return h;
}

static unsigned emit_case(int mode, int channels, int ms, int rate, int fec_enabled)
{
    int error, filtered = 0;
    int frame = 48 * ms, samples = rate * ms / 1000;
    uint32_t rng = 0x43531312;
    OpusEncoder *enc = opus_encoder_create(48000, channels, OPUS_APPLICATION_VOIP, &error);
    check(error);
    OpusDecoder *dec = opus_decoder_create(rate, channels, &error);
    check(error);
    check(opus_encoder_ctl(enc, OPUS_SET_FORCE_MODE(mode)));
    check(opus_encoder_ctl(enc, OPUS_SET_BANDWIDTH(mode == MODE_SILK_ONLY ? OPUS_BANDWIDTH_WIDEBAND :
        mode == MODE_HYBRID ? OPUS_BANDWIDTH_SUPERWIDEBAND : OPUS_BANDWIDTH_FULLBAND)));
    check(opus_encoder_ctl(enc, OPUS_SET_BITRATE(channels * (mode == MODE_SILK_ONLY ? 24000 : mode == MODE_HYBRID ? 40000 : 96000))));
    check(opus_encoder_ctl(enc, OPUS_SET_INBAND_FEC(fec_enabled)));
    check(opus_encoder_ctl(enc, OPUS_SET_PACKET_LOSS_PERC(30)));
    check(opus_encoder_ctl(enc, OPUS_SET_VBR(0)));

    unsigned char packets[8][8192];
    int lengths[8], lbrr = 0;
    for (int f = 0; f < 8; f++) {
        opus_int16 pcm[5760];
        for (int i = 0; i < frame * channels; i++) {
            int x = (int)(next(&rng) & 65535)-32768;
            filtered = (3*filtered + x)/4;
            pcm[i] = filtered/2;
        }
        lengths[f] = opus_encode(enc, pcm, frame, packets[f], sizeof packets[f]);
        if (lengths[f] <= 0) abort();
        int actual = packets[f][0] & 128 ? MODE_CELT_ONLY :
            (packets[f][0] & 96) == 96 ? MODE_HYBRID : MODE_SILK_ONLY;
        if (actual != mode) abort();
        if (opus_packet_has_lbrr(packets[f], lengths[f]) > 0 && f >= 2 && !lbrr) lbrr = f;
    }
    if (fec_enabled && mode != MODE_CELT_ONLY && !lbrr) {
        opus_encoder_destroy(enc);
        opus_decoder_destroy(dec);
        return 0;
    }
    int lost = lbrr ? lbrr-1 : 1;
    printf("test \"native fixed opus fec %d %dch %dms %dHz %d\" {\n", mode, channels, ms, rate, fec_enabled);
    printf("    let decoder = match OpusFixedDecoder.new_rate(%d, %d) { .Some(d) => d, .None => { assert false; return } }\n", rate, channels);
    printf("    let scratch = OpusFixedScratch.new()\n    let pcm = [0i16; %d]\n", samples*channels);
    for (int f = 0; f < lost+2; f++) {
        int recover = f == lost;
        int at = f+recover;
        opus_int16 output[5760];
        opus_uint32 range;
        int n = opus_decode(dec, packets[at], lengths[at], output, samples, recover);
        if (n != samples) abort();
        check(opus_decoder_ctl(dec, OPUS_GET_FINAL_RANGE(&range)));
        printf("    let packet%d = [%uu8", f, packets[at][0]);
        for (int i = 1; i < lengths[at]; i++) printf(",%u", packets[at][i]);
        printf("]\n    assert opus_packet_has_lbrr(packet%d) is .Some(%s)\n", f, opus_packet_has_lbrr(packets[at], lengths[at]) ? "true" : "false");
        if (recover) printf("    assert decoder.decode_fec(mut scratch, packet%d, %d, mut pcm) is .Some(%d)\n", f, samples, samples);
        else printf("    assert decoder.decode(mut scratch, packet%d, mut pcm) is .Some(%d)\n", f, samples);
        printf("    assert decoder.final_range() == %u\n", range);
#ifdef FIXED_OPUS_DETAIL
        printf("    let worst%d: i32 = 0\n", f);
        printf("    let expected%d = [%di16", f, output[0]);
        for (int i = 1; i < samples*channels; i++) printf(",%d", output[i]);
        printf("]\n    for i in 0..%d {\n", samples*channels);
        printf("        let diff = (pcm[i].to_i32() - expected%d[i].to_i32()).abs()\n", f);
        printf("        if diff > worst%d { worst%d = diff }\n    }\n", f, f);
        printf("    assert worst%d == 0\n", f);
#else
        printf("    assert fixed_opus_digest(pcm)==%" PRIu64 "u64\n",digest(output,samples*channels));
#endif
    }
    puts("}");
    opus_encoder_destroy(enc);
    opus_decoder_destroy(dec);
    return 1;
}

int main(void)
{
    const int rates[] = {8000, 12000, 16000, 24000, 48000};
    unsigned tested = 0;
    puts("namespace opus\n");
    for (int mode = MODE_SILK_ONLY; mode <= MODE_CELT_ONLY; mode++)
        for (int channels = 1; channels <= 2; channels++)
            for (int ms = 10; ms <= (mode == MODE_SILK_ONLY ? 60 : 20); ms += 10) {
                if (ms == 30 || ms == 50) continue;
                for (unsigned r = 0; r < sizeof rates/sizeof rates[0]; r++)
                    for (int fec = 0; fec <= 1; fec++)
                        if (mode != MODE_CELT_ONLY || !fec)
                            tested += emit_case(mode, channels, ms, rates[r], fec);
            }
    fprintf(stderr, "%u cases emitted\n", tested);
    return tested != 140;
}
