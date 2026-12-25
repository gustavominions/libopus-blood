#include <stdint.h>
#include <stdio.h>
#include "opus_custom.h"
#include "modes.h"
#include "bands.h"
#include "entdec.h"
#include "celt.h"

int main(void)
{
    int error;
    const CELTMode *m = opus_custom_mode_create(48000, 960, &error);
    if (!m) return 1;
    CELTMode high;
    compute_qext_mode(&high, m);
    for (unsigned t = 0; t < 1024; ++t) {
        const CELTMode *mode = t < 512 ? m : &high;
        int end = t < 512 ? 21 : 2;
        int lm = t % 4, channels = 1 + t / 4 % 2;
        int dual = channels == 2 && t / 8 % 2;
        int transient = t / 16 % 2, spread = t / 32 % 4;
        int intensity = t < 512 ? 12 + t / 128 % 4 : 1 + t / 128 % 2;
        int pulses[21] = {0}, extra[21] = {0}, cap[21], tf[21] = {0};
        unsigned char buf[512], ext[1024], masks[42] = {0};
        celt_norm x[960] = {0}, y[960] = {0};
        celt_ener energy[42];
        uint32_t seed = 0x2a66d07b + t;
        ec_dec r, q;
        int i;
        for (i = 0; i < 512; ++i) { seed = celt_lcg_rand(seed); buf[i] = seed >> 24; }
        for (i = 0; i < 1024; ++i) { seed = celt_lcg_rand(seed); ext[i] = seed >> 24; }
        init_caps(m, cap, lm, channels);
        for (i = 0; i < end; ++i) {
            int n = (mode->eBands[i+1]-mode->eBands[i]) << lm;
            pulses[i] = n * channels * (10 + t / 32 % 64);
            extra[i] = t < 512 ? n * channels * (18 + t / 16 % 92) : 0;
            energy[i] = energy[i+21] = 1;
        }
        ec_dec_init(&r, buf, sizeof(buf));
        ec_dec_init(&q, ext, t < 512 ? sizeof(ext) : 0);
        quant_all_bands(0, mode, 0, end, x, channels == 2 ? y : NULL,
            masks, energy, pulses, transient, spread, dual, intensity, tf,
            sizeof(buf)*64, 0, &r, lm, end, &seed, 0, 0, 0,
            &q, extra, t < 512 ? sizeof(ext)*64 : 0, t < 512 ? cap : NULL);
        printf("%u %u %u %u %u", t, r.rng, q.rng, ec_tell_frac(&r), ec_tell_frac(&q));
        for (i = 0; i < end*channels; ++i) printf(" %u", masks[i]);
#ifdef FIXED_POINT
        uint64_t h = UINT64_C(14695981039346656037);
        for (i=mode->eBands[0]<<lm; i<(mode->eBands[end]<<lm); ++i) h=(h^(uint32_t)x[i])*UINT64_C(1099511628211);
        if(channels==2) for (i=mode->eBands[0]<<lm; i<(mode->eBands[end]<<lm); ++i) h=(h^(uint32_t)y[i])*UINT64_C(1099511628211);
        printf(" %llu",(unsigned long long)h);
#endif
        putchar('\n');
    }
    return 0;
}
