#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "entenc.h"
#include "laplace.h"
#include "dred_rdovae_stats_data.h"
#include "dred_rdovae_constants.h"

static void field(unsigned v)
{
    unsigned char b[4] = {v>>24, v>>16, v>>8, v};
    if (fwrite(b, 1, 4, stdout) != 4) exit(1);
}

static void vector(ec_enc *e, uint32_t *seed, const unsigned char *r,
                   const unsigned char *p0, int dim)
{
    for (int i = 0; i < dim; i++) {
        *seed = 1664525u*(*seed) + 1013904223u;
        int q = (int)((*seed>>16)%7)-3;
        if (r[i] && p0[i] != 255) {
            if (!p0[i] && !q) q = 1;
            ec_laplace_encode_p0(e, q, p0[i]<<7, r[i]<<7);
        }
    }
}

int main(void)
{
    unsigned char bits[100000];
    uint32_t seed = 0x7419358c;
    const int counts[] = {2, 4, 10, 26, 50};
    for (int q = 0; q < 16; q++) {
        for (size_t k = 0; k < sizeof(counts)/sizeof(counts[0]); k++) {
            ec_enc e;
            int chunks = counts[k];
            ec_enc_init(&e, bits, sizeof(bits));
            vector(&e, &seed, dred_state_r_q8 + q*DRED_STATE_DIM,
                   dred_state_p0_q8 + q*DRED_STATE_DIM, DRED_STATE_DIM);
            for (int i = 0; i < chunks/2; i++)
                vector(&e, &seed, dred_latent_r_q8 + q*DRED_LATENT_DIM,
                       dred_latent_p0_q8 + q*DRED_LATENT_DIM, DRED_LATENT_DIM);
            int len = (ec_tell(&e)+7)/8;
            ec_enc_shrink(&e, len);
            ec_enc_done(&e);
            if (e.error || len <= 0) return 2;
            field(q);
            field(chunks);
            field(len);
            if (fwrite(bits, 1, len, stdout) != (size_t)len) return 3;
        }
    }
    return 0;
}
