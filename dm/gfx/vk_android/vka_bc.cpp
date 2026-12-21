#include "vka_bc.h"
#include <cstdlib>
#include <cstring>
#include "../../peanuts/third_party/bc_decoder/bc_decoder.h"

extern "C" void vka_bc_decode(int nf, const uint8_t *src, size_t pitch, uint8_t *dst, unsigned w, unsigned h) {
    const unsigned block = (nf == 0x41 || nf == 0x42 || nf == 0x45 || nf == 0x46 || nf == 0x49 || nf == 0x4a) ? 8 : 16;
    // Decode to cached memory before streaming to the Vulkan mapping. Some
    // decoders repeatedly read back individual channels of the output block.
    const unsigned pixel = nf == 0x49 || nf == 0x4a ? 1 : nf == 0x4b || nf == 0x4c ? 2 : nf >= 0x4f ? 8 : 4;
    const size_t output = size_t(w) * h * pixel;
    auto *target = dst;
    auto *cache = output >= 4096 ? static_cast<uint8_t *>(malloc(output)) : nullptr;
    if (cache) dst = cache;
    for (unsigned y = 0; y < h; y += 4) {
        const uint8_t *p = src + (y / 4) * pitch;
        for (unsigned x = 0; x < w; x += 4, p += block) {
            switch (nf) {
            case 0x41: case 0x42: case 0x45: case 0x46:
                bcn::DecodeBc1(p, dst, x, y, w, h);
                if (nf == 0x41 || nf == 0x45)
                    for (unsigned j = y; j < y + 4 && j < h; ++j)
                        for (unsigned i = x; i < x + 4 && i < w; ++i) dst[4 * (size_t(j) * w + i) + 3] = 255;
                break;
            case 0x43: case 0x47: bcn::DecodeBc2(p, dst, x, y, w, h); break;
            case 0x44: case 0x48: bcn::DecodeBc3(p, dst, x, y, w, h); break;
            case 0x49: case 0x4a: bcn::DecodeBc4(p, dst, x, y, w, h, nf == 0x4a); break;
            case 0x4b: case 0x4c: bcn::DecodeBc5(p, dst, x, y, w, h, nf == 0x4c); break;
            case 0x4d: case 0x4e: bcn::DecodeBc7(p, dst, x, y, w, h); break;
            case 0x4f: case 0x50: bcn::DecodeBc6(p, dst, x, y, w, h, nf == 0x4f); break;
            }
        }
    }
    if (cache) {
        memcpy(target, cache, output);
        free(cache);
    }
}
