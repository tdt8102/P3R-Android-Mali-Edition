#include <vulkan/vulkan_core.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

// Only the dispatch entries needed by the two header-only upstream probes.
#define CORE(X) X(vkCreateBuffer) X(vkDestroyBuffer) X(vkGetBufferMemoryRequirements) \
    X(vkBindBufferMemory) X(vkAllocateMemory) X(vkFreeMemory) X(vkMapMemory) \
    X(vkUnmapMemory) X(vkGetPhysicalDeviceExternalBufferProperties)
#define FIELD(fn) PFN_##fn fn;
typedef struct {
    CORE(FIELD)
    FIELD(vkGetMemoryFdKHR)
    FIELD(vkMapMemory2KHR)
    FIELD(vkUnmapMemory2KHR)
} vka_fns;
#include "gfx/vk_android/vka_fd_alias.h"
#include "peanuts/peanuts_memory_probe.h"

enum { SIDE = 64, PIXELS = SIDE * SIDE };
typedef struct {
    char text[8192];
    uint32_t rgba[PIXELS];
    int rendered, bufferOK, imageOK;
} Report;

static void line(Report *out, const char *fmt, ...) {
    size_t pos = strlen(out->text);
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(out->text + pos, sizeof(out->text) - pos, fmt, ap);
    va_end(ap);
}

#define CHECK(call) do { VkResult result = (call); if (result != VK_SUCCESS) { \
    line(out, "ERROR %s = %d\n", #call, result); goto done; } } while (0)

static uint32_t memoryType(const VkPhysicalDeviceMemoryProperties *mp, uint32_t bits,
                           VkMemoryPropertyFlags flags) {
    for (uint32_t i = 0; i < mp->memoryTypeCount; i++)
        if ((bits & (1u << i)) && (mp->memoryTypes[i].propertyFlags & flags) == flags) return i;
    return UINT32_MAX;
}

static void render(Report *out, VkDevice dev, uint32_t family, VkPhysicalDeviceMemoryProperties *mp) {
    VkBuffer buf = VK_NULL_HANDLE;
    VkDeviceMemory host = VK_NULL_HANDLE, local = VK_NULL_HANDLE;
    VkImage image = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    VkRenderPass pass = VK_NULL_HANDLE;
    VkFramebuffer frame = VK_NULL_HANDLE;
    VkCommandPool pool = VK_NULL_HANDLE;
    VkQueue queue;
    vkGetDeviceQueue(dev, family, 0, &queue);
    // First word is a GPU fill sentinel. The image follows at a 256-byte boundary.
    VkBufferCreateInfo bi = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = 256 + sizeof(out->rgba), .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT};
    CHECK(vkCreateBuffer(dev, &bi, NULL, &buf));
    VkMemoryRequirements mr;
    vkGetBufferMemoryRequirements(dev, buf, &mr);
    uint32_t type = memoryType(mp, mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
    if (type == UINT32_MAX) { line(out, "ERROR no host-visible memory\n"); goto done; }
    line(out, "buffer.memoryFlags=0x%x\n", mp->memoryTypes[type].propertyFlags);
    VkMemoryAllocateInfo ai = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize = mr.size, .memoryTypeIndex = type};
    CHECK(vkAllocateMemory(dev, &ai, NULL, &host));
    CHECK(vkBindBufferMemory(dev, buf, host, 0));
    VkImageCreateInfo ii = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D, .format = VK_FORMAT_R8G8B8A8_UNORM,
        .extent = {SIDE, SIDE, 1}, .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT,
        .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT};
    CHECK(vkCreateImage(dev, &ii, NULL, &image));
    vkGetImageMemoryRequirements(dev, image, &mr);
    ai.allocationSize = mr.size;
    ai.memoryTypeIndex = memoryType(mp, mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (ai.memoryTypeIndex == UINT32_MAX) { line(out, "ERROR no local memory\n"); goto done; }
    CHECK(vkAllocateMemory(dev, &ai, NULL, &local));
    CHECK(vkBindImageMemory(dev, image, local, 0));
    VkImageViewCreateInfo vi = {VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = image, .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = ii.format,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    CHECK(vkCreateImageView(dev, &vi, NULL, &view));
    VkAttachmentDescription att = {.format = ii.format, .samples = ii.samples,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL};
    VkAttachmentReference ref = {0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sub = {.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
        .colorAttachmentCount = 1, .pColorAttachments = &ref};
    VkSubpassDependency dep = {.srcSubpass = 0, .dstSubpass = VK_SUBPASS_EXTERNAL,
        .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_TRANSFER_BIT,
        .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT};
    VkRenderPassCreateInfo rp = {VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
        .attachmentCount = 1, .pAttachments = &att, .subpassCount = 1, .pSubpasses = &sub,
        .dependencyCount = 1, .pDependencies = &dep};
    CHECK(vkCreateRenderPass(dev, &rp, NULL, &pass));
    VkFramebufferCreateInfo fi = {VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
        .renderPass = pass, .attachmentCount = 1, .pAttachments = &view, .width = SIDE, .height = SIDE, .layers = 1};
    CHECK(vkCreateFramebuffer(dev, &fi, NULL, &frame));
    VkCommandPoolCreateInfo pi = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .queueFamilyIndex = family};
    CHECK(vkCreateCommandPool(dev, &pi, NULL, &pool));
    VkCommandBufferAllocateInfo ca = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = pool, .commandBufferCount = 1};
    VkCommandBuffer cmd;
    CHECK(vkAllocateCommandBuffers(dev, &ca, &cmd));
    VkCommandBufferBeginInfo begin = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    CHECK(vkBeginCommandBuffer(cmd, &begin));
    vkCmdFillBuffer(cmd, buf, 0, 4, 0x1234abcd);
    VkClearValue blue = {.color.float32 = {0, 0, 1, 1}};
    VkRenderPassBeginInfo ri = {VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass = pass, .framebuffer = frame, .renderArea.extent = {SIDE, SIDE},
        .clearValueCount = 1, .pClearValues = &blue};
    vkCmdBeginRenderPass(cmd, &ri, VK_SUBPASS_CONTENTS_INLINE);
    VkClearAttachment cyan = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
        .clearValue.color.float32 = {0, 1, 1, 1}};
    VkClearRect rects[2] = {
        {.rect = {{0, 0}, {SIDE/2, SIDE/2}}, .layerCount = 1},
        {.rect = {{SIDE/2, SIDE/2}, {SIDE/2, SIDE/2}}, .layerCount = 1}};
    vkCmdClearAttachments(cmd, 1, &cyan, 2, rects);
    vkCmdEndRenderPass(cmd);
    VkBufferImageCopy copy = {.bufferOffset = 256,
        .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = ii.extent};
    vkCmdCopyImageToBuffer(cmd, image, att.finalLayout, buf, 1, &copy);
    VkMemoryBarrier barrier = {VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_HOST_READ_BIT};
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT,
        0, 1, &barrier, 0, NULL, 0, NULL);
    CHECK(vkEndCommandBuffer(cmd));
    VkSubmitInfo submit = {VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cmd};
    CHECK(vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE));
    CHECK(vkQueueWaitIdle(queue));
    void *data = NULL;
    CHECK(vkMapMemory(dev, host, 0, VK_WHOLE_SIZE, 0, &data));
    VkMappedMemoryRange range = {VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE, .memory = host, .size = VK_WHOLE_SIZE};
    VkResult invalidated = vkInvalidateMappedMemoryRanges(dev, 1, &range);
    if (invalidated == VK_SUCCESS) {
        out->bufferOK = *(uint32_t *)data == 0x1234abcd;
        memcpy(out->rgba, (char *)data + 256, sizeof(out->rgba));
        out->rendered = 1;
    }
    vkUnmapMemory(dev, host);
    CHECK(invalidated);
    int errors = 0;
    for (int i = 0; i < PIXELS; i++) {
        int cyanPixel = (i % SIDE < SIDE/2) == (i / SIDE < SIDE/2);
        errors += out->rgba[i] != (cyanPixel ? 0xffffff00u : 0xffff0000u);
    }
    out->imageOK = !errors;
    line(out, "buffer.fill=%s\nrender.rgba8=%s (%d/%d correct)\n",
         out->bufferOK ? "PASS" : "FAIL", errors ? "FAIL" : "PASS", PIXELS-errors, PIXELS);
done:
    vkDestroyCommandPool(dev, pool, NULL);
    vkDestroyFramebuffer(dev, frame, NULL);
    vkDestroyRenderPass(dev, pass, NULL);
    vkDestroyImageView(dev, view, NULL);
    vkDestroyImage(dev, image, NULL);
    vkFreeMemory(dev, local, NULL);
    vkDestroyBuffer(dev, buf, NULL);
    vkFreeMemory(dev, host, NULL);
}

static void formats(Report *out, VkPhysicalDevice pd) {
    static const struct { const char *name; VkFormat format; } tests[] = {
        {"RGBA8", VK_FORMAT_R8G8B8A8_UNORM}, {"BC1", VK_FORMAT_BC1_RGBA_UNORM_BLOCK},
        {"BC2", VK_FORMAT_BC2_UNORM_BLOCK}, {"BC3", VK_FORMAT_BC3_UNORM_BLOCK},
        {"BC4", VK_FORMAT_BC4_UNORM_BLOCK}, {"BC5", VK_FORMAT_BC5_UNORM_BLOCK},
        {"BC6H", VK_FORMAT_BC6H_UFLOAT_BLOCK}, {"BC7", VK_FORMAT_BC7_UNORM_BLOCK},
        {"ASTC4x4", VK_FORMAT_ASTC_4x4_UNORM_BLOCK}, {"ASTC8x8", VK_FORMAT_ASTC_8x8_UNORM_BLOCK}};
    line(out, "\nOptimal formats (sample / linear / transfer dst)\n");
    for (unsigned i = 0; i < sizeof(tests)/sizeof(*tests); i++) {
        VkFormatProperties p;
        vkGetPhysicalDeviceFormatProperties(pd, tests[i].format, &p);
        VkFormatFeatureFlags f = p.optimalTilingFeatures;
        line(out, "%-9s %d / %d / %d\n", tests[i].name, !!(f & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT),
            !!(f & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT), !!(f & VK_FORMAT_FEATURE_TRANSFER_DST_BIT));
    }
}

// OPAQUE_FD can include private driver data at offset zero. Never write via
// the second mapping unless it mirrors every word of the Vulkan allocation.
static void aliasTest(Report *out, vka_fns *fn, VkPhysicalDevice pd, VkDevice dev,
                      VkPhysicalDeviceMemoryProperties *mp, int bda) {
    const size_t size = 65536;
    vka_fd_memory m;
    VkResult r = vka_fd_create(fn, pd, dev, mp, size, bda, &m);
    if (r) { line(out, "fd.alias=0 export failed (%d)\n", r); return; }
    volatile uint32_t *src = m.mapped;
    for (size_t i = 0; i < size/4; i++) src[i] = i ^ 0x5eed1234u;
    void *ptr = mmap(NULL, size, PROT_READ, MAP_SHARED, m.fd, 0);
    if (ptr == MAP_FAILED) {
        line(out, "fd.alias=0 mmap errno=%d\n", errno);
        goto done;
    }
    volatile uint32_t *alias = ptr;
    for (size_t i = 0; i < size/4; i++) {
        if (alias[i] != (i ^ 0x5eed1234u)) {
            line(out, "fd.alias=0 offset zero mismatch, write skipped\n");
            goto done;
        }
    }
    if (mprotect(ptr, size, PROT_READ | PROT_WRITE)) {
        line(out, "fd.alias=0 mprotect errno=%d\n", errno);
        goto done;
    }
    for (size_t i = 0; i < size/4; i++) alias[i] = i ^ 0xc0ffee00u;
    for (size_t i = 0; i < size/4; i++) {
        if (src[i] != (i ^ 0xc0ffee00u)) {
            line(out, "fd.alias=0 reverse mismatch\n");
            goto done;
        }
    }
    line(out, "fd.alias=1 bidirectional, non-fixed\n");
done:
    if (ptr != MAP_FAILED) munmap(ptr, size);
    vka_fd_destroy(fn, dev, &m);
}

static void run(Report *out) {
    VkInstance instance = VK_NULL_HANDLE;
    VkDevice dev = VK_NULL_HANDLE;
    VkExtensionProperties *ext = NULL;
    VkQueueFamilyProperties *queues = NULL;
    uint32_t version;
    line(out, "driver.requested=system\npage.bytes=%ld\n", sysconf(_SC_PAGESIZE));
    CHECK(vkEnumerateInstanceVersion(&version));
    line(out, "loader=%u.%u.%u\n", VK_VERSION_MAJOR(version), VK_VERSION_MINOR(version), VK_VERSION_PATCH(version));
    VkApplicationInfo app = {VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName = "Mali Diagnostics",
        .apiVersion = version < VK_API_VERSION_1_3 ? version : VK_API_VERSION_1_3};
    VkInstanceCreateInfo ci = {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app};
    CHECK(vkCreateInstance(&ci, NULL, &instance));
    line(out, "instance=OK\n");
    uint32_t n = 1;
    VkPhysicalDevice pd;
    VkResult found = vkEnumeratePhysicalDevices(instance, &n, &pd);
    if (found < 0 || !n) { line(out, "ERROR no GPU (%d)\n", found); goto done; }
    VkPhysicalDeviceProperties p;
    vkGetPhysicalDeviceProperties(pd, &p);
    line(out, "gpu=%s\nvendor=0x%x device=0x%x\napi=%u.%u.%u\ndriver.version=0x%x\n",
        p.deviceName, p.vendorID, p.deviceID, VK_VERSION_MAJOR(p.apiVersion),
        VK_VERSION_MINOR(p.apiVersion), VK_VERSION_PATCH(p.apiVersion), p.driverVersion);
    if (app.apiVersion < VK_API_VERSION_1_1 || p.apiVersion < VK_API_VERSION_1_1) {
        line(out, "SKIP remaining probes require Vulkan 1.1\n"); goto done;
    }
    CHECK(vkEnumerateDeviceExtensionProperties(pd, NULL, &n, NULL));
    ext = calloc(n + 1, sizeof(*ext));
    if (!ext) { line(out, "ERROR extension allocation\n"); goto done; }
    CHECK(vkEnumerateDeviceExtensionProperties(pd, NULL, &n, ext));
    int map2 = 0, placed = 0, fd = 0, props = 0;
    for (uint32_t i = 0; i < n; i++) {
        const char *name = ext[i].extensionName;
        map2 |= !strcmp(name, VK_KHR_MAP_MEMORY_2_EXTENSION_NAME);
        placed |= !strcmp(name, VK_EXT_MAP_MEMORY_PLACED_EXTENSION_NAME);
        fd |= !strcmp(name, VK_KHR_EXTERNAL_MEMORY_FD_EXTENSION_NAME);
        props |= !strcmp(name, VK_KHR_DRIVER_PROPERTIES_EXTENSION_NAME);
    }
    int core12 = p.apiVersion >= VK_API_VERSION_1_2 && app.apiVersion >= VK_API_VERSION_1_2;
    VkPhysicalDeviceMapMemoryPlacedPropertiesEXT pp = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAP_MEMORY_PLACED_PROPERTIES_EXT};
    VkPhysicalDeviceDriverProperties dp = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES};
    VkPhysicalDeviceProperties2 details = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
    if (placed) details.pNext = &pp;
    if (props || core12) { dp.pNext = details.pNext; details.pNext = &dp; }
    vkGetPhysicalDeviceProperties2(pd, &details);
    line(out, "driver.actual=%s\ndriver.id=%u\ndriver.info=%s\n",
        dp.driverName[0] ? dp.driverName : "unknown", dp.driverID, dp.driverInfo);
    VkPhysicalDeviceMapMemoryPlacedFeaturesEXT pf = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAP_MEMORY_PLACED_FEATURES_EXT};
    VkPhysicalDeviceBufferDeviceAddressFeatures bda = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES};
    VkPhysicalDeviceFeatures2 f = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
    if (placed && map2) f.pNext = &pf;
    if (core12) { bda.pNext = f.pNext; f.pNext = &bda; }
    vkGetPhysicalDeviceFeatures2(pd, &f);
    line(out, "map2=%d placed=%d placedFeature=%u fd=%d\nBDA=%u ClipDistance=%u BC=%u ASTC_LDR=%u\n",
        map2, placed, pf.memoryMapPlaced, fd, bda.bufferDeviceAddress, f.features.shaderClipDistance,
        f.features.textureCompressionBC, f.features.textureCompressionASTC_LDR);
    formats(out, pd);
    vkGetPhysicalDeviceQueueFamilyProperties(pd, &n, NULL);
    queues = calloc(n + 1, sizeof(*queues));
    if (!queues) { line(out, "ERROR queue allocation\n"); goto done; }
    vkGetPhysicalDeviceQueueFamilyProperties(pd, &n, queues);
    uint32_t family = 0;
    while (family < n && !(queues[family].queueFlags & VK_QUEUE_GRAPHICS_BIT)) family++;
    if (family == n) { line(out, "ERROR no graphics queue\n"); goto done; }
    float priority = 1;
    VkDeviceQueueCreateInfo qi = {VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = family, .queueCount = 1, .pQueuePriorities = &priority};
    const char *names[3];
    n = 0;
    if (map2) names[n++] = VK_KHR_MAP_MEMORY_2_EXTENSION_NAME;
    if (map2 && placed) names[n++] = VK_EXT_MAP_MEMORY_PLACED_EXTENSION_NAME;
    if (fd) names[n++] = VK_KHR_EXTERNAL_MEMORY_FD_EXTENSION_NAME;
    VkDeviceCreateInfo di = {VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .pNext = f.pNext,
        .queueCreateInfoCount = 1, .pQueueCreateInfos = &qi, .enabledExtensionCount = n, .ppEnabledExtensionNames = names};
    CHECK(vkCreateDevice(pd, &di, NULL, &dev));
    line(out, "\ndevice=OK graphicsQueue=%u\n", family);
    VkPhysicalDeviceMemoryProperties mp;
    vkGetPhysicalDeviceMemoryProperties(pd, &mp);
    render(out, dev, family, &mp);
#define INIT(fn) .fn = fn,
    vka_fns dispatch = {CORE(INIT)};
    char why[192];
    if (pf.memoryMapPlaced) {
        dispatch.vkMapMemory2KHR = (PFN_vkMapMemory2KHR)vkGetDeviceProcAddr(dev, "vkMapMemory2KHR");
        dispatch.vkUnmapMemory2KHR = (PFN_vkUnmapMemory2KHR)vkGetDeviceProcAddr(dev, "vkUnmapMemory2KHR");
        uint32_t type = memoryType(&mp, ~0u, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        int ok = peanuts_placed_probe(&dispatch, dev, type, bda.bufferDeviceAddress,
                                      pp.minPlacedMemoryMapAlignment, why, sizeof(why));
        line(out, "placed.remap=%d %s\n", ok, why);
    } else line(out, "placed.remap=SKIP missing extension or feature\n");
    if (fd && vka_fd_enabled()) {
        dispatch.vkGetMemoryFdKHR = (PFN_vkGetMemoryFdKHR)vkGetDeviceProcAddr(dev, "vkGetMemoryFdKHR");
        aliasTest(out, &dispatch, pd, dev, &mp, bda.bufferDeviceAddress);
    } else line(out, "fd.alias=SKIP unavailable or disabled\n");
done:
    if (dev) vkDestroyDevice(dev, NULL);
    if (instance) vkDestroyInstance(instance, NULL);
    free(ext);
    free(queues);
}

#ifdef __ANDROID__
#include <jni.h>
JNIEXPORT jbyteArray JNICALL Java_com_p3r_mali_diagnostics_ProbeService_probe(
        JNIEnv *env, jclass cls, jintArray pixels) {
    Report out = {0};
    run(&out);
    if (out.rendered) {
        for (int i = 0; i < PIXELS; i++) {
            uint32_t c = out.rgba[i];
            out.rgba[i] = (c & 0xff00ff00u) | ((c & 255) << 16) | ((c >> 16) & 255);
        }
        (*env)->SetIntArrayRegion(env, pixels, 0, PIXELS, (jint *)out.rgba);
    }
    jsize length = strlen(out.text);
    jbyteArray bytes = (*env)->NewByteArray(env, length);
    if (bytes) (*env)->SetByteArrayRegion(env, bytes, 0, length, (jbyte *)out.text);
    return bytes;
}
#else
int main(void) {
    Report out = {0};
    run(&out);
    puts(out.text);
    return !(out.imageOK && out.bufferOK);
}
#endif
