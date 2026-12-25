#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "entenc.h"
#include "entdec.h"

static uint32_t next(uint32_t *s)
{
    *s ^= *s << 13;
    *s ^= *s >> 17;
    *s ^= *s << 5;
    return *s;
}

static uint64_t mix(uint64_t h, uint64_t x)
{
    return (h ^ x) * UINT64_C(1099511628211);
}

static const unsigned char icdf[] = {192, 124, 2, 0};

int main(void)
{
    uint8_t buf[1275];
    uint64_t hash = UINT64_C(14695981039346656037);
    for (unsigned i = 1; i <= 256; i++) {
        uint32_t seed = 0x8d12e579 ^ i;
        uint32_t state = seed;
        ec_enc enc;
        ec_enc_init(&enc, buf, sizeof(buf));
        for (unsigned j = 0; j < 180; j++) {
            uint32_t x = next(&state);
            uint32_t y = next(&state);
            unsigned k = x % 6;
            unsigned bits = (x >> 8) % 25 + 1;
            unsigned total = (x >> 8) + 2;
            unsigned v = y % total;
            if (k == 0) ec_enc_uint(&enc, v, total);
            if (k == 1) ec_enc_bits(&enc, y & ((1u << bits) - 1), bits);
            if (k == 2) ec_enc_bit_logp(&enc, y & 1, bits % 15 + 1);
            if (k == 3) ec_enc_icdf(&enc, y & 3, icdf, 8);
            if (k == 4) { total = (x >> 8) % 254 + 2; v = y % total; ec_encode(&enc, v, v + 1, total); }
            if (k == 5) { bits = (x >> 8) % 15 + 1; v = y & ((1u << bits) - 1); ec_encode_bin(&enc, v, v + 1, bits); }
            hash = mix(hash, enc.rng);
            hash = mix(hash, ec_tell(&enc));
            hash = mix(hash, ec_tell_frac(&enc));
        }
        unsigned bytes = (ec_tell(&enc) + 7) / 8 + 1;
        ec_enc_shrink(&enc, bytes);
        ec_enc_done(&enc);
        if (enc.error) abort();
        hash = mix(hash, bytes);
        for (unsigned j = 0; j < bytes; j++) hash = mix(hash, buf[j]);

        ec_dec dec;
        ec_dec_init(&dec, buf, bytes);
        state = seed;
        for (unsigned j = 0; j < 180; j++) {
            uint32_t x = next(&state);
            next(&state);
            unsigned k = x % 6;
            unsigned bits = (x >> 8) % 25 + 1;
            unsigned total = (x >> 8) + 2;
            unsigned v = 0;
            if (k == 0) v = ec_dec_uint(&dec, total);
            if (k == 1) v = ec_dec_bits(&dec, bits);
            if (k == 2) v = ec_dec_bit_logp(&dec, bits % 15 + 1);
            if (k == 3) v = ec_dec_icdf(&dec, icdf, 8);
            if (k == 4) { total = (x >> 8) % 254 + 2; v = ec_decode(&dec, total); ec_dec_update(&dec, v, v + 1, total); }
            if (k == 5) { bits = (x >> 8) % 15 + 1; v = ec_decode_bin(&dec, bits); ec_dec_update(&dec, v, v + 1, 1u << bits); }
            hash = mix(hash, v);
            hash = mix(hash, dec.rng);
            hash = mix(hash, ec_tell(&dec));
            hash = mix(hash, ec_tell_frac(&dec));
        }
        if (dec.error) abort();
    }
    printf("%llu\n", (unsigned long long)hash);
}
