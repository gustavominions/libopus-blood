#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "opus_private.h"

int main(int argc, char **argv)
{
    int mode = argc == 2 ? atoi(argv[1]) : 0;
    unsigned char source[65536], out[4096];
    uint32_t seed = 0x78482721;
    uint64_t h = UINT64_C(14695981039346656037);
    opus_extension_data ext[16];
    int frames = mode == 0 ? 1 : 8;
    int n = 0;
    for (int i = 0; i < (int)sizeof(source); i++) {
        seed = 1664525u*seed + 1013904223u;
        source[i] = seed >> 24;
    }
    for (int f = 0; f < frames; f++) {
        ext[n++] = (opus_extension_data){33, f, mode == 0 ? 1000 : 200, source + 1024*f};
        if (mode != 0)
            ext[n++] = (opus_extension_data){4, f, 1, source + 1024*f + 500};
    }
    if (mode == 3) {
        int len = opus_packet_extensions_generate(out, sizeof(out), ext, n, frames, 1);
        if (len < 0) return 2;
        for (int i = 0; i < 100000; i++) {
            OpusExtensionIterator it;
            opus_extension_data e;
            int ret;
            opus_extension_iterator_init(&it, out, len, frames);
            while ((ret = opus_extension_iterator_next(&it, &e)) > 0)
                h = (h ^ (e.data-out) ^ e.len ^ e.frame)*UINT64_C(1099511628211);
            if (ret < 0) return 4;
        }
    } else {
        for (int i = 0; i < 100000; i++) {
            ext[0].data = source + i%500;
            int len = opus_packet_extensions_generate(out, mode == 2 ? 4096 : 2048,
                                                      ext, n, frames, mode == 2);
            if (len <= 0) return 2;
            h = (h ^ len)*UINT64_C(1099511628211);
            h = (h ^ out[0])*UINT64_C(1099511628211);
            h = (h ^ out[len/2])*UINT64_C(1099511628211);
            h = (h ^ out[len-1])*UINT64_C(1099511628211);
        }
    }
    printf("%" PRIu64 "\n", h);
    return 0;
}
