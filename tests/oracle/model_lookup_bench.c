#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "parse_lpcnet_weights.c"

int main(int argc, char **argv)
{
    if (argc != 2) return 1;
    FILE *file = fopen(argv[1], "rb");
    if (!file) return 1;
    if (fseek(file, 0, SEEK_END)) return 1;
    long size = ftell(file);
    if (size <= 0 || size > INT32_MAX || fseek(file, 0, SEEK_SET)) return 1;
    unsigned char *data = malloc(size);
    if (!data || fread(data, 1, size, file) != (size_t)size) return 1;
    fclose(file);
    WeightArray *arrays;
    if (parse_weights(&arrays, data, (int)size) < 0) return 1;
    const char *volatile keys[] = {
        "dense_if_upsampler_1_weights_int8", "dec_gru1_input_subias",
        "lossgen_gru2_recurrent_bias", "lossgen_dense_in_weights_float", "none"
    };
    uint64_t h = 0;
    for (int r = 0; r < 100000; r++) {
        for (int k = 0; k < 5; k++) {
            const WeightArray *a = find_array_entry(arrays, keys[k]);
            if (a->name) h += (uint64_t)a->size + ((const unsigned char *)a->data-data);
        }
    }
    printf("%" PRIu64 "\n", h);
    opus_free(arrays);
    free(data);
    return 0;
}
