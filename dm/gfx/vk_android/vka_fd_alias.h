// Optional implementation-dependent CPU alias of exported Vulkan memory. OPAQUE_FD does not promise mmap support: never use this path until the actual device's
// export and bidirectional alias probe passes. The driver's original map stays alive; replacing the guest alias never moves the driver's own mapping.
#pragma once
#include <errno.h>
#include <fcntl.h>
#include <linux/dma-heap.h>
#include <sys/ioctl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

static VkBufferUsageFlags vka_guest_usage(int bda) {
    return VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
           VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT |
           VK_BUFFER_USAGE_UNIFORM_TEXEL_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_TEXEL_BUFFER_BIT | (bda ? VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT : 0);
}

typedef struct { VkBuffer buf; VkDeviceMemory mem; void *mapped; int fd; } vka_fd_memory;

static void vka_fd_destroy(vka_fns *f, VkDevice dev, vka_fd_memory *m) {
    if (m->fd >= 0) close(m->fd);
    if (m->mapped) f->vkUnmapMemory(dev, m->mem);
    if (m->buf) f->vkDestroyBuffer(dev, m->buf, NULL);
    if (m->mem) f->vkFreeMemory(dev, m->mem, NULL);
    *m = (vka_fd_memory){.fd = -1};
}

static VkResult vka_fd_create(vka_fns *f, VkPhysicalDevice pd, VkDevice dev, const VkPhysicalDeviceMemoryProperties *mp,
                              VkDeviceSize n, int bda, VkExternalMemoryHandleTypeFlagBits handle, vka_fd_memory *out) {
    *out = (vka_fd_memory){.fd = -1};
    if (!f->vkGetMemoryFdKHR || !f->vkGetPhysicalDeviceExternalBufferProperties) return VK_ERROR_EXTENSION_NOT_PRESENT;
    VkPhysicalDeviceExternalBufferInfo qi = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_BUFFER_INFO, .usage = vka_guest_usage(bda),
                                            .handleType = handle};
    VkExternalBufferProperties ep = {VK_STRUCTURE_TYPE_EXTERNAL_BUFFER_PROPERTIES}; f->vkGetPhysicalDeviceExternalBufferProperties(pd, &qi, &ep);
    const int importing = handle == VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;
    VkExternalMemoryFeatureFlags needed = importing ? VK_EXTERNAL_MEMORY_FEATURE_IMPORTABLE_BIT : VK_EXTERNAL_MEMORY_FEATURE_EXPORTABLE_BIT;
    if (!(ep.externalMemoryProperties.externalMemoryFeatures & needed)) return VK_ERROR_FEATURE_NOT_PRESENT;
    int import_fd = -1;
    VkExternalMemoryBufferCreateInfo ei = {VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_BUFFER_CREATE_INFO, .handleTypes = qi.handleType};
    VkBufferCreateInfo bi = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .pNext = &ei, .size = n, .usage = qi.usage, .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
    VkResult r = f->vkCreateBuffer(dev, &bi, NULL, &out->buf); if (r) return r;
    VkMemoryRequirements mr; f->vkGetBufferMemoryRequirements(dev, out->buf, &mr);
    // G925 r49p1 exposes DMA-BUF import only. Keep one descriptor for the
    // guest mapping. Vulkan consumes its own duplicate on successful import.
    if (importing) {
        if (!f->vkGetMemoryFdPropertiesKHR) { r = VK_ERROR_EXTENSION_NOT_PRESENT; goto fail; }
        int heap = open("/dev/dma_heap/system-uncached", O_RDONLY | O_CLOEXEC);
        if (heap < 0) { r = VK_ERROR_INITIALIZATION_FAILED; goto fail; }
        struct dma_heap_allocation_data alloc = {.len = mr.size, .fd_flags = O_RDWR | O_CLOEXEC};
        int rc = ioctl(heap, DMA_HEAP_IOCTL_ALLOC, &alloc);
        close(heap);
        if (rc < 0) { r = VK_ERROR_OUT_OF_DEVICE_MEMORY; goto fail; }
        out->fd = (int)alloc.fd;
        VkMemoryFdPropertiesKHR props = {VK_STRUCTURE_TYPE_MEMORY_FD_PROPERTIES_KHR};
        r = f->vkGetMemoryFdPropertiesKHR(dev, handle, out->fd, &props);
        if (r) goto fail;
        mr.memoryTypeBits &= props.memoryTypeBits;
        import_fd = fcntl(out->fd, F_DUPFD_CLOEXEC, 0);
        if (import_fd < 0) { r = VK_ERROR_TOO_MANY_OBJECTS; goto fail; }
    }
    uint32_t type = UINT32_MAX; const VkMemoryPropertyFlags hv = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | (importing ? 0 : VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    for (uint32_t i = 0; i < mp->memoryTypeCount; i++) if ((mr.memoryTypeBits & (1u << i)) && (mp->memoryTypes[i].propertyFlags & hv) == hv) {
        if (type == UINT32_MAX || (mp->memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_HOST_CACHED_BIT)) type = i;
    }
    if (type == UINT32_MAX) { r = VK_ERROR_FEATURE_NOT_PRESENT; goto fail; }
    VkMemoryAllocateFlagsInfo af = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO, .flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT};
    VkMemoryDedicatedAllocateInfo ded = {VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO, .pNext = bda ? &af : NULL, .buffer = out->buf};
    VkExportMemoryAllocateInfo ex = {VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO, .pNext = &ded, .handleTypes = qi.handleType};
    VkImportMemoryFdInfoKHR im = {VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR, .pNext = &ded, .handleType = handle, .fd = import_fd};
    VkMemoryAllocateInfo ai = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = importing ? (void *)&im : (void *)&ex, .allocationSize = mr.size, .memoryTypeIndex = type};
    if ((r = f->vkAllocateMemory(dev, &ai, NULL, &out->mem))) goto fail;
    import_fd = -1;
    if ((r = f->vkBindBufferMemory(dev, out->buf, out->mem, 0)) ||
        (r = f->vkMapMemory(dev, out->mem, 0, VK_WHOLE_SIZE, 0, &out->mapped))) goto fail;
    if (importing) return VK_SUCCESS;
    VkMemoryGetFdInfoKHR gi = {VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR, .memory = out->mem, .handleType = qi.handleType};
    if ((r = f->vkGetMemoryFdKHR(dev, &gi, &out->fd))) goto fail;
    return VK_SUCCESS;
fail:
    if (import_fd >= 0) close(import_fd);
    vka_fd_destroy(f, dev, out); return r;
}

static int vka_fd_enabled(void) { const char *e = getenv("DM_VK_FD_ALIAS"); return !e || strcmp(e, "0"); }

// The uncached heap can be reported as HOST_CACHED and non-coherent by Arm.
// Require an actual transfer through the guest alias before selecting this path.
// Called before the queue is shared with renderer threads.
static int vka_dma_roundtrip(vka_fns *f, VkDevice dev, uint32_t qf, VkBuffer buf, volatile uint32_t *alias) {
    VkQueue q;
    f->vkGetDeviceQueue(dev, qf, 0, &q);
    VkCommandPoolCreateInfo pi = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .queueFamilyIndex = qf};
    VkCommandPool pool;
    if (f->vkCreateCommandPool(dev, &pi, NULL, &pool)) return 0;
    VkCommandBufferAllocateInfo ai = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = pool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1};
    VkCommandBuffer cb;
    VkCommandBufferBeginInfo bi = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    int ok = 0;
    if (f->vkAllocateCommandBuffers(dev, &ai, &cb) || f->vkBeginCommandBuffer(cb, &bi)) goto done;
    for (unsigned i = 0; i < 8192; i++) {
        alias[i] = i ^ 0x9375ad31u;
        alias[i + 8192] = 0;
    }
    VkBufferCopy copy = {0, 32768, 32768};
    f->vkCmdCopyBuffer(cb, buf, buf, 1, &copy);
    VkMemoryBarrier mb = {VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_HOST_READ_BIT};
    f->vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &mb, 0, NULL, 0, NULL);
    VkSubmitInfo si = {VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cb};
    if (f->vkEndCommandBuffer(cb) || f->vkQueueSubmit(q, 1, &si, VK_NULL_HANDLE) || f->vkQueueWaitIdle(q)) goto done;
    for (unsigned i = 0; i < 8192; i++) if (alias[i + 8192] != (i ^ 0x9375ad31u)) goto done;
    ok = 1;
done:
    f->vkDestroyCommandPool(dev, pool, NULL);
    return ok;
}

static int vka_fd_try(vka_fns *f, VkPhysicalDevice pd, VkDevice dev, const VkPhysicalDeviceMemoryProperties *mp, int bda, uint32_t qf, VkExternalMemoryHandleTypeFlagBits handle, char *why, size_t whyn) {
    const size_t n = 65536; vka_fd_memory m; VkResult r = vka_fd_create(f, pd, dev, mp, n, bda, handle, &m);
    if (r) { snprintf(why, whyn, "allocation failed (%d)", r); return 0; }
    void *at = mmap(NULL, n, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); int ok = 0;
    if (at != MAP_FAILED) {
        void *a = mmap(at, n, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, m.fd, 0);
        if (a != MAP_FAILED) {
            volatile uint32_t *original = m.mapped, *alias = a; ok = 1;
            for (size_t i = 0; i < n / 4; i++) original[i] = (uint32_t)i ^ 0x5eed1234;
            for (size_t i = 0; i < n / 4; i++) if (alias[i] != ((uint32_t)i ^ 0x5eed1234)) { ok = 0; break; }
            for (size_t i = 0; i < n / 4; i++) alias[i] = (uint32_t)i ^ 0xc0ffee00;
            if (mprotect((char *)a + 4096, 4096, PROT_READ) || mprotect((char *)a + 4096, 4096, PROT_READ | PROT_WRITE)) ok = 0;
            for (size_t i = 0; i < n / 4; i++) if (original[i] != ((uint32_t)i ^ 0xc0ffee00) || alias[i] != original[i]) { ok = 0; break; }
            if (ok && handle == VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT) {
                ok = vka_dma_roundtrip(f, dev, qf, m.buf, alias);
                snprintf(why, whyn, "%s CPU-GPU-CPU copy (8192 words), fixed alias and mprotect", ok ? "passed" : "failed");
            } else snprintf(why, whyn, "%s bidirectional fixed alias and mprotect", ok ? "passed" : "failed");
        } else snprintf(why, whyn, "exported fd mmap failed (errno %d)", errno);
        munmap(at, n);
    } else snprintf(why, whyn, "alias reservation failed (errno %d)", errno);
    vka_fd_destroy(f, dev, &m); return ok;
}

// Arm's system driver may export an opaque descriptor that cannot be mmap'ed.
// Use the same tested handle for every guest pool, including GPU coherence probes.
static int vka_fd_probe(vka_fns *f, VkPhysicalDevice pd, VkDevice dev, const VkPhysicalDeviceMemoryProperties *mp,
                        int bda, uint32_t qf, int dma, VkExternalMemoryHandleTypeFlagBits *selected, char *why, size_t whyn) {
    char detail[128];
    *selected = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT;
    if (dma && vka_fd_try(f, pd, dev, mp, bda, qf, VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT, detail, sizeof detail)) {
        *selected = VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;
        snprintf(why, whyn, "DMA_BUF: %s", detail);
        return 1;
    }
    char opaque[128];
    int ok = vka_fd_try(f, pd, dev, mp, bda, qf, *selected, opaque, sizeof opaque);
    if (dma) snprintf(why, whyn, "DMA_BUF: %.65s; OPAQUE_FD: %.65s", detail, opaque);
    else snprintf(why, whyn, "OPAQUE_FD: %s", opaque);
    return ok;
}
