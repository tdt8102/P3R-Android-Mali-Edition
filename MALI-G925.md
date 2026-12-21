# P3R on Arm Immortalis G925

## Experimental checkpoint — test 4

**The game is not playable yet.** The Android overlay appears over a black surface. Frame counters alone do not establish that rendering works.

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

## Next debugging steps

1. Fix 09582 and 07991. The combined layout requests 597984 descriptors against a per-set limit of 500000. Set 1 binding 0 declares 1048576 shader entries against 499680 actual slots. Match the layout and shader declarations and guard indexing.
2. Investigate 07029 for unformatted storage texel buffer writes to R32_SFLOAT at set 0 binding 6. Check actual shader format and bound view before changing either.
3. Avoid the timeline host-event probe on this driver (01158 and 09543). The device returned immediately for the fence query.
4. Compare validation and normal runs. Inspect game output, audio and GPU logs beyond the intro before declaring success. Keep APKs, device logs, driver binaries and all game-derived files out of Git.
