# P3R on Arm Immortalis G925

## Experimental checkpoint — test 8

**Startup UI and intro movie confirmed. Gameplay is unverified.** A default run later crashed inside the stock Mali driver. Frame counters alone do not establish that rendering works.

Based on bdc6cf3. Tested on iQOO Z10 Turbo+ (V2507A), Android 16, 12 GB, 4 KiB pages, stock Arm r49p1, Vulkan 1.3.278. Title 040091C0232EE000 v262144, main build d6c415c3d1ff71490b10784f46ec5c2a. No Turnip or PanVK test. Separate debug application ID com.tdt8102.p3rmali, app-specific external storage, no broad storage grant needed for the test.

## What worked

- The driver exposes map_memory2 but lacks placed maps. OPAQUE_FD export failed. DMA-BUF import from system-uncached passed a bidirectional fixed mapping and protection check, an 8192-word GPU copy and the runtime's 16384-word transfer check. This is experimental. Non-coherent memory still needs a synchronization audit.
- Prepare completed for a standalone update with no DLC. Four readiness tests passed. The game reached Vulkan submission.
- A crash in the system driver from vkCmdPushDescriptorSetKHR was traced to vka_tex_b2t_mirror. The G925 defaults disable the encoder thread and this mirror. Revisit correctness for content depending on mirrored storage.
- CPU BC decoding, typed empty buffer views and an optimized decoder let test 3 progress past frames 43–46. The 30 FPS diagnostic run reached frame 959 with black output. BC volume transfers, readback and sparse paths are incomplete.
- Test 4 kept advertised robust buffer and image access and added optional debug validation. The validation run stopped. Skipping all compute dispatches suppressed GROUP_ERROR_FATAL in one diagnostic run but still produced a black picture. Skipping only the two volume dispatches still logged two fatal errors. Never ship dispatch skips.

## Reproduce

Use the existing Android build with JDK 21, SDK 36, NDK 28.2.13676358 and the matching native packer stage. From android/app run

```sh
./gradlew assembleDebug -PnxApp=peanuts -PnxAppId=p3r -PnxPackage=com.tdt8102.p3rmali -PnxLabel="P3R Mali Test" -PnxGames=040091C0232EE000 -PnxIcon=p3r -PnxVersion=1.1.5 -PnxSolo=true -PnxLsfg=false -PnxPackStage="$STAGE" -PnxValidationDir="$VVL"
adb shell am start -n com.tdt8102.p3rmali/dev.nxnative.android.MainActivity -a dev.nxnative.CHECK_GPU
adb logcat -s NxGpuProbe
```

VVL is the Khronos Android binary directory containing arm64-v8a/libVkLayer_khronos_validation.so (tested 1.4.370.0). Omit the property for regular builds. Set DM_VK_VALIDATE=1 and DM_VK_DISPATCH_LOG=1 in the test app's per-game env file for a validation run. See peanuts-docs/development/android/TESTING.md. Inspect the app's files/logs output. Remove temporary overrides after testing.

## Tests 5–7 on the same phone

- Test 5 capped the descriptor layout at 500000 entries (401376 sampled, 32768 samplers, 65536 storage plus other bindings). The final device module uses a new array length constant to leave shared constants intact. The adapter assigns typed R32 formats to unformatted storage texel buffers. Check actual view compatibility before extending this workaround. The GPU timeline path avoids the pending-event host probe by default.
- Test 6 initialized empty image and sampler slots on G925 without null descriptors (DM_VK_ARM_SEED=0 disables this experiment). This did not resolve the black frame. The vertex storage buffer vp_s0 at set 0 binding 4 still triggered VUID 06341.
- Test 7 recognized legacy Uniform + BufferBlock in addition to StorageBuffer. The adapter adds NonWritable for the targeted vertex binding with no detected writes. This is a limited instruction scan, not a full alias analysis. Ordinary uniform blocks and tested access-chain writes are excluded. The shader library and disk cache are unchanged.
- The ARM64 synthetic module tests in dm/gfx/vk_android/tests/test_g925_spv.c passed on the phone. All four Android readiness tests passed. Gradle assembleDebug and APK signature verification passed.
- The test 7 validation capture confirmed the layer was active and contained no VUID errors. Both validation and default runs showed touch controls over black and repeated Mali GROUP_ERROR_FATAL (sideband 0xc3fc00, statuses including 0xd002c1 and 0x2d002c1). DM_VK_SHUFFLE_LDS=1 also reproduced GPU errors. No playable output confirmed.

## Test 8 — compute descriptor bounds

- On test 7, skipping just the first two suspect keys still produced GROUP_ERROR_FATAL. Running only 1e6f53a885fbc21a or only 5cecbd1ffd725ad8 among the twelve logged compute keys reproduced the error separately. Disabling push descriptors or the UBO storage image rewrite did not clear it.
- The G925 module adapter now checks direct compute access chains for set 1 bindings 0 and 1 with signed 32-bit bitcast indices. It compares indices as unsigned values and selects slot zero on overflow. The translated texture handle permits 20 bits, but the device table has 401376 slots. The translated sampler array has 4096 entries. Other index forms are outside this pass. The exact faulting index has not been measured.
- Leave DM_VK_ARM_POOL_ZERO unset. Diagnostic bits 1 and 2 force texture and sampler indices respectively to zero. The successful run used diagnostic 0, default seeded descriptors and no dispatch skips.
- ARM64 synthetic tests, assembleDebug and signature verification passed. With validation active the device displayed the online features prompt within about a minute. No GROUP_ERROR_FATAL or VUID messages were observed through frame 1924. Initial black frames are still visible. The online prompt was left unanswered.
- Default launch without per-game overrides passed frame 2276 without the previous group error but exited with SIGSEGV reading 0x18 in libGLES_mali.so+0x1f81700 while more pipelines were being built. This is a separate symptom. The validation run was stopped at the prompt before reaching this point.

- With push descriptors and asynchronous PSO/CS creation disabled, the same UI artifacts remained. The movie displayed after the user advanced. Skipping it reproduced the same SIGSEGV after frame 7285. The Android crash stack points to the Mali compiler, called by fp_cgp and full_pipeline (vka_pso.c:666 in test 8). No dispatch skips were active.

## Next debugging steps

1. Isolate the driver crash around the transition from startup UI to the intro movie. Compare pipeline compilation traces, descriptor paths and device logs. Do not infer the faulting pipeline solely from the last logged key.
2. Verify the prompt, intro, menu, audio and an actual scene separately. Check the texture artifacts around the prompt, including BC decoding and image views.
3. Keep dispatch skips diagnostic only. Keep APKs, logs, screenshots, driver binaries and game data out of Git.
