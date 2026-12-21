#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
#endif
void vka_bc_decode(int nf, const uint8_t *src, size_t pitch, uint8_t *dst, unsigned w, unsigned h);
#ifndef __cplusplus
// Keep guest block geometry in vka_fmt. Only the Vulkan image holds expanded pixels.
static inline unsigned vka_bc_bytes(const vka_fmt *f) {
    if (f->bw != 4 || f->bh != 4) return 0;
    switch (f->vk) {
    case VK_FORMAT_R8_UNORM: case VK_FORMAT_R8_SNORM: return 1;
    case VK_FORMAT_R8G8_UNORM: case VK_FORMAT_R8G8_SNORM: return 2;
    case VK_FORMAT_R8G8B8A8_UNORM: return 4;
    case VK_FORMAT_R16G16B16A16_SFLOAT: return 8;
    default: return 0;
    }
}
#endif
