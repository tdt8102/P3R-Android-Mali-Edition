// Synthetic instruction streams for the G925 shader module adapter.
#include "../vka_g925_spv.h"
#include <assert.h>
#include <stdio.h>

#define OP(n, op) (((n) << 16) | (op))
int main(void) {
    uint32_t pool[] = {
        0x07230203, 0x10500, 0, 10, 0,
        OP(4,71), 6, 34, 1, OP(4,71), 6, 33, 0,
        OP(4,21), 1, 32, 0, OP(4,43), 1, 2, 1048576,
        OP(4,28), 3, 7, 2, OP(4,32), 4, 0, 3,
        OP(4,28), 5, 7, 2, OP(4,59), 4, 6, 0
    };
    size_t n = sizeof(pool) / 4, before = n;
    assert(!g925_module(pool, &n, 1048576) && n == before);
    uint32_t *fixed = g925_module(pool, &n, 400000);
    assert(fixed && fixed[3] == 11 && n == before + 4);
    assert(fixed[20] == 1048576 && pool[24] == 2);
    assert(fixed[23] == 10 && fixed[24] == 400000 && fixed[28] == 10);
    assert(fixed[36] == 2); // unrelated array still uses the original constant
    assert(!g925_module(fixed, &n, 400000));
    free(fixed);
    pool[8] = 0;
    n = before;
    assert(!g925_module(pool, &n, 400000));
    pool[5] = 0;
    assert(!g925_module(pool, &n, 400000));
    uint32_t image[] = {0x07230203, 0x10500, 0, 3, 0, OP(3,22), 1, 32,
                        OP(9,25), 2, 1, 5, 0, 0, 0, 2, 0};
    n = sizeof(image) / 4;
    fixed = g925_module(image, &n, 400000);
    assert(fixed && fixed[16] == 3 && !image[16]);
    free(fixed);
    image[11] = 1;
    assert(!g925_module(image, &n, 400000));
    uint32_t vertex[] = {
        0x07230203, 0x10500, 0, 10, 0, OP(4,15), 0, 1, 0,
        OP(4,71), 6, 34, 0, OP(4,71), 6, 33, 4,
        OP(4,59), 4, 6, 12, OP(5,65), 3, 7, 6, 2,
        OP(4,61), 2, 8, 7
    };
    before = n = sizeof(vertex) / 4;
    fixed = g925_module(vertex, &n, 400000);
    assert(fixed && n == before + 3 && fixed[9] == OP(3,71));
    assert(fixed[10] == 6 && fixed[11] == 24);
    assert(!g925_module(fixed, &n, 400000));
    free(fixed);
    n = before;
    vertex[6] = 4; // fragment stage
    assert(!g925_module(vertex, &n, 400000));
    vertex[6] = 0;
    vertex[26] = OP(3,62); // store through the access chain
    vertex[27] = 7;
    n--;
    assert(!g925_module(vertex, &n, 400000));
    uint32_t legacy[] = {
        0x07230203, 0x10500, 0, 10, 0, OP(4,15), 0, 1, 0,
        OP(3,71), 5, 3, OP(4,71), 6, 34, 0, OP(4,71), 6, 33, 4,
        OP(4,32), 4, 2, 5, OP(4,59), 4, 6, 2
    };
    before = n = sizeof(legacy) / 4;
    fixed = g925_module(legacy, &n, 400000);
    assert(fixed && n == before + 3 && fixed[14] == 24);
    free(fixed);
    n = before;
    legacy[11] = 2; // Block instead of BufferBlock
    assert(!g925_module(legacy, &n, 400000));
    uint32_t cs[] = {
        0x07230203, 0x10500, 0, 20, 0, OP(4,15), 5, 1, 0,
        OP(4,71), 6, 34, 1, OP(4,71), 6, 33, 0,
        OP(4,71), 7, 34, 1, OP(4,71), 7, 33, 1,
        OP(2,20), 2, OP(4,21), 3, 32, 1, OP(5,54), 4, 1, 0, 5,
        OP(4,124), 3, 8, 9, OP(5,65), 10, 11, 6, 8,
        OP(5,65), 10, 12, 7, 8, OP(5,65), 10, 13, 14, 8
    };
    unsigned guards = 0;
    before = n = sizeof(cs) / 4;
    fixed = g925_compute_indices(cs, &n, 401376, 0, &guards);
    assert(fixed && guards == 2 && n == before + 34 && fixed[3] == 27);
    assert(fixed[38] == 401376 && fixed[42] == 4096);
    assert(fixed[n-22] == 24 && fixed[n-6] == 26 && fixed[n-1] == 8);
    free(fixed);
    n = before;
    fixed = g925_compute_indices(cs, &n, 401376, 1, &guards);
    assert(fixed && fixed[n-22] == 20 && fixed[n-6] == 26);
    free(fixed);
    n = before;
    cs[6] = 0;
    assert(!g925_compute_indices(cs, &n, 401376, 0, &guards));
    uint32_t depth[] = {
        0x07230203, 0x10500, 0, 12, 0, OP(7,15), 0, 1, 0x6e69616d, 0, 4, 5,
        OP(4,5), 5, 0x705f6d64, 0x306461, OP(4,71), 5, 30, 0,
        OP(4,59), 2, 4, 3, OP(4,59), 2, 5, 3, OP(3,62), 5, 7, OP(3,62), 4, 7
    };
    n = sizeof(depth) / 4;
    depth[29] = 4;
    depth[30] = 5;
    assert(!g925_strip_padding(depth, n)); // unexpected use as a value
    depth[29] = 5;
    depth[30] = 7;
    assert(g925_strip_padding(depth, n) == 18);
    assert(depth[5] == OP(6,15) && depth[10] == 4 && depth[16] == 4);
    puts("G925 module checks passed");
    return 0;
}
