// Translate only the final device module. Keep shared SPIR-V constants and disk caches unchanged.
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const uint32_t *def;
    unsigned pool, binding0, resize, set0, binding4, readonly, derived, buffer_block;
} g925_id;

static uint32_t *g925_module(const uint32_t *src, size_t *count, uint32_t slots) {
    const size_t n = *count;
    if (n < 5 || src[0] != 0x07230203 || !src[3] || src[3] > 1048576 || !slots) return NULL;
    uint32_t bound = src[3], extra = 0;
    g925_id *ids = calloc(bound, sizeof(*ids));
    if (!ids) return NULL;
    uint32_t *out = NULL;
    int typed = 0, vertex = 0;
    size_t annotations = 0;
    uint32_t read_only = 0;
    for (size_t i = 5; i < n;) {
        const uint32_t *p = src + i;
        unsigned len = p[0] >> 16, op = p[0] & 65535;
        if (!len || len > n - i) goto done;
        if (op == 15 && len >= 4 && p[1] == 0) vertex = 1;
        if (op == 71 && len == 3 && p[1] < bound && p[2] == 3) ids[p[1]].buffer_block = 1;
        if (op == 71 && len == 3 && p[1] < bound && p[2] == 24) ids[p[1]].readonly = 1;
        if (op == 71 && len == 4 && p[1] < bound) { // OpDecorate
            if (!annotations) annotations = i;
            if (p[2] == 34 && p[3] == 0) ids[p[1]].set0 = 1;
            if (p[2] == 33 && p[3] == 4) ids[p[1]].binding4 = 1;
            if (p[2] == 34 && p[3] == 1) ids[p[1]].pool = 1;
            if (p[2] == 33 && !p[3]) ids[p[1]].binding0 = 1;
        }
        if ((op == 21 || op == 22 || op == 25 || op == 28 || op == 32) && len >= 3 && p[1] < bound)
            ids[p[1]].def = p;
        if (op == 43 && len == 4 && p[2] < bound) ids[p[2]].def = p;
        // OpVariable UniformConstant -> OpTypePointer -> OpTypeArray -> OpConstant
        if (op == 59 && len >= 4 && p[3] == 0 && p[2] < bound && ids[p[2]].pool && ids[p[2]].binding0 && p[1] < bound) {
            const uint32_t *ptr = ids[p[1]].def;
            if (ptr && ptr[0] == ((4u << 16) | 32) && ptr[3] < bound) {
                const uint32_t *arr = ids[ptr[3]].def;
                if (arr && arr[0] == ((4u << 16) | 28) && arr[3] < bound) {
                    const uint32_t *c = ids[arr[3]].def;
                    if (c && c[0] == ((4u << 16) | 43) && c[3] > slots && !ids[ptr[3]].resize)
                        ids[ptr[3]].resize = bound + extra++;
                }
            }
        }
        // vp_s0 on devices lacking vertexPipelineStoresAndAtomics. Only annotate
        // a storage buffer whose pointer and derived pointers are used for reads.
        if (vertex && op == 59 && len >= 4 && p[2] < bound && p[1] < bound &&
            ids[p[2]].set0 && ids[p[2]].binding4 && !ids[p[2]].readonly) {
            // Legacy SPIR-V uses Uniform + BufferBlock for SSBOs. Exclude ordinary UBOs.
            const uint32_t *ptr = ids[p[1]].def;
            if (p[3] == 12 || (p[3] == 2 && ptr && ptr[0] == ((4u << 16) | 32) &&
                               ptr[2] == 2 && ptr[3] < bound && ids[ptr[3]].buffer_block))
                read_only = p[2];
            if (read_only) ids[read_only].derived = 1;
        }
        if (read_only && (op == 65 || op == 66 || op == 67 || op == 70 || op == 83) && len >= 4 &&
            p[3] < bound && ids[p[3]].derived && p[2] < bound) ids[p[2]].derived = 1;
        if (read_only && (op == 62 || op == 63 || op == 64) && len > 1 &&
            p[1] < bound && ids[p[1]].derived) read_only = 0;
        if (read_only && ((op >= 227 && op <= 242) || op == 57 || op == 245 || op == 169))
            for (unsigned k = 1; k < len; k++) if (p[k] < bound && ids[p[k]].derived) read_only = 0;
        // Unformatted storage texel buffers use the matching typed R32 view on Arm.
        if (op == 25 && len >= 9 && p[3] == 5 && p[7] == 2 && !p[8]) typed = 1;
        i += len;
    }
    if (!extra && !typed && !read_only) goto done;
    out = malloc((n + 4u * extra + (read_only ? 3 : 0)) * sizeof(*out));
    if (!out) goto done;
    memcpy(out, src, 5 * sizeof(*out));
    out[3] += extra;
    size_t j = 5;
    for (size_t i = 5; i < n;) {
        const uint32_t *p = src + i;
        unsigned len = p[0] >> 16, op = p[0] & 65535;
        if (read_only && i == annotations) {
            out[j++] = (3u << 16) | 71;
            out[j++] = read_only;
            out[j++] = 24; // NonWritable
        }
        uint32_t size_id = op == 28 && len == 4 && p[1] < bound ? ids[p[1]].resize : 0;
        if (size_id) {
            out[j++] = (4u << 16) | 43;
            out[j++] = ids[p[3]].def[1];
            out[j++] = size_id;
            out[j++] = slots;
        }
        memcpy(out + j, p, len * sizeof(*out));
        if (size_id) out[j + 3] = size_id;
        if (op == 25 && len >= 9 && p[3] == 5 && p[7] == 2 && !p[8] && p[2] < bound) {
            const uint32_t *t = ids[p[2]].def;
            if (t && t[2] == 32) {
                if (t[0] == ((3u << 16) | 22)) out[j + 8] = 3; // R32f
                if (t[0] == ((4u << 16) | 21)) out[j + 8] = t[3] ? 24 : 33; // R32i or R32ui
            }
        }
        j += len;
        i += len;
    }
    *count = j;
done:
    free(ids);
    return out;
}

// Bound the translator's signed 32-bit pool indices before descriptor lookup.
// The guest masks texture handles to 20 bits even on smaller device tables.
// Diagnostic bits force sampled images (1) or samplers (2) to the seeded slot.
static uint32_t *g925_compute_indices(const uint32_t *src, size_t *count, uint32_t slots,
                                      unsigned diagnostic, unsigned *guards) {
    size_t n = *count, start = 0, sites = 0;
    if (n < 5 || src[0] != 0x07230203 || !slots || !src[3] || src[3] > 1048576) return NULL;
    uint32_t bound = src[3], boolean = 0, integer = 0;
    int compute = 0;
    for (size_t i = 5; i < n;) {
        const uint32_t *p = src + i;
        unsigned len = p[0] >> 16, op = p[0] & 65535;
        if (!len || len > n - i) return NULL;
        if (op == 15 && len >= 4 && p[1] == 5) compute = 1;
        if (op == 20 && len == 2) boolean = p[1];
        if (op == 21 && len == 4 && p[2] == 32 && p[3] == 1) integer = p[1];
        if (op == 54 && !start) start = i;
        i += len;
    }
    if (!compute || !start || !integer || !boolean) return NULL;
    unsigned char *flags = calloc(bound, 1);
    if (!flags) return NULL;
    uint32_t *out = NULL;
    for (size_t i = 5; i < n; i += src[i] >> 16) {
        const uint32_t *p = src + i;
        unsigned len = p[0] >> 16, op = p[0] & 65535;
        if (op == 71 && len == 4 && p[1] < bound) {
            if (p[2] == 34 && p[3] == 1) flags[p[1]] |= 4;
            if (p[2] == 33 && p[3] < 2) flags[p[1]] |= 1u << p[3];
        }
        if (op == 124 && len == 4 && p[1] == integer && p[2] < bound) flags[p[2]] |= 8;
        if ((op == 65 || op == 66) && len == 5 && i >= start &&
            p[2] < bound && p[3] < bound && p[4] < bound &&
            (flags[p[3]] == 5 || flags[p[3]] == 6) && (flags[p[4]] & 8)) {
            flags[p[2]] = flags[p[3]] & 3;
            sites++;
        }
    }
    if (!sites || bound + 3 + sites * 2 > 0x3fffff) goto done;
    out = malloc((n + 12 + sites * 11) * sizeof(*out));
    if (!out) goto done;
    memcpy(out, src, start * sizeof(*out));
    size_t j = start;
    uint32_t id = bound;
    const uint32_t limits[] = {0, slots, 4096};
    for (unsigned k = 0; k < 3; ++k) {
        out[j++] = (4u << 16) | 43;
        out[j++] = integer;
        out[j++] = id++;
        out[j++] = limits[k];
    }
    for (size_t i = start; i < n; i += src[i] >> 16) {
        const uint32_t *p = src + i;
        unsigned len = p[0] >> 16, op = p[0] & 65535;
        unsigned kind = (op == 65 || op == 66) && len == 5 && p[2] < bound ? flags[p[2]] : 0;
        if (kind == 1 || kind == 2) {
            uint32_t ok = id++, safe = id++;
            uint32_t check[] = {(5u << 16) | 176, boolean, ok, p[4], bound + kind,
                                (6u << 16) | 169, integer, safe, ok, p[4], bound};
            memcpy(out + j, check, sizeof check);
            j += 11;
            memcpy(out + j, p, len * sizeof(*out));
            out[j + 4] = (diagnostic & kind) ? bound : safe;
        } else memcpy(out + j, p, len * sizeof(*out));
        j += len;
    }
    out[3] = id;
    *count = j;
    *guards = (unsigned)sites;
done:
    free(flags);
    return out;
}

// Drop translator-only varyings from a vertex-only pass. Preserve all built-ins.
// Reject unfamiliar references rather than leaving dangling IDs.
static size_t g925_strip_padding(uint32_t *w, size_t n) {
    if (n < 5 || w[0] != 0x07230203 || !w[3] || w[3] > 1048576) return 0;
    unsigned char *pad = calloc(w[3], 1);
    if (!pad) return 0;
    size_t names = 0, vars = 0, entries = 0, result = 0;
    for (size_t i = 5; i < n; i += w[i] >> 16) {
        uint32_t *p = w + i;
        unsigned len = p[0] >> 16, op = p[0] & 65535;
        if (!len || len > n - i) goto done;
        if (op == 5 && len >= 4 && p[1] < w[3] && !memcmp(p + 2, "dm_pad", 6)) {
            pad[p[1]] = 1;
            names++;
        }
    }
    if (!names) goto done;
    for (size_t i = 5; i < n; i += w[i] >> 16) {
        uint32_t *p = w + i;
        unsigned len = p[0] >> 16, op = p[0] & 65535;
        for (unsigned k = 1; k < len; ++k) if (p[k] < w[3] && pad[p[k]]) {
            if (op == 59 && k == 2 && len == 4 && p[3] == 3) vars++;
            else if (op == 15 && k >= 5 && p[1] == 0 && p[3] == 0x6e69616d && !p[4]) entries++;
            else if (k != 1 || (op != 5 && op != 71 && op != 62)) goto done;
        }
    }
    if (names != vars || names != entries) goto done;
    result = 5;
    for (size_t i = 5; i < n;) {
        uint32_t *p = w + i;
        unsigned len = p[0] >> 16, op = p[0] & 65535;
        unsigned k = op == 59 ? 2 : (op == 5 || op == 71 || op == 62) ? 1 : 0;
        if (op == 15) {
            size_t begin = result;
            for (unsigned j = 0; j < len; ++j)
                if (j < 5 || p[j] >= w[3] || !pad[p[j]]) w[result++] = p[j];
            w[begin] = ((uint32_t)(result - begin) << 16) | 15;
        } else if (!k || k >= len || p[k] >= w[3] || !pad[p[k]]) {
            memmove(w + result, p, len * sizeof(*p));
            result += len;
        }
        i += len;
    }
done:
    free(pad);
    return result;
}
