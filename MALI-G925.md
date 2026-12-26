# P3R on Arm Immortalis G925

## Status, 2026-12-26 (read this first)

Phone: iQOO V2507A (Mali-G925), PanVK faux123 v2.0.0, 3D resolution 50 %, lowest Unreal presets. Branch `mali-g925-30fps`. The goal is a steady 30 fps with
less heat. The game is playable: title, dorm, school, Tartarus floors, fights and saving work. All numbers below are from this phone and this driver only.

### Done

| What | Switch | Result |
|---|---|---|
| A new buffer texture no longer ends the open pass | `DM_VK_TBUF_INPASS` | Tartarus entrance 15.9 to 20.4 fps, GPU 57.7 to 44.0 ms (25 Dec) |
| Cube shadows without PanVK's emulated geometry shaders | `DM_VK_GS_VS` | with the two rows around it, fights went from 12-15 to about 19-30 fps (25 Dec, different fights) |
| Short-lived buffer textures read over one copy a submission | `DM_VK_TBUF_SHADOW`, `DM_VK_TBUF_HEAD` | see above; not measured apart |
| Passes go on at the same targets and at lights that sample depth | `DM_VK_RT_SERIAL`, `DM_VK_DS_ASPECT` | entrance: about 93 to 60 passes a frame, GPU p50 28.3 to 27.6 ms |
| No 1 MiB image for a short-lived buffer texture read through the pool | `DM_VK_POOL_FB_AGE` | floor 11 standing: 26.4 to 30.1 fps, recording 37.2 to 23.8 ms |
| One-frame white flashes of the 3D view | `DM_VK_GS_VS=1` leaves the volume writes on the geometry shader | written for 11 flashes in 125 s seen before it; no recording was made after it |

- Exploring now mostly holds 29 to 30 fps, at Android thermal status 0 to 1.
- The full shader library (32,254 of 32,285 shaders) replaces the 1,914 of the first pack: no draw is skipped for a missing shader.
- Add-on content, a romfs translation mod and a save from a Switch load. A save goes into another slot when the slot name inside it is changed to the new file name
  of the same length. Put it in with the game closed: a running game writes its working copy over the folder.
- The renderer changes write nothing new to storage.

### Not done

- **Fights still drop to 21-28 fps.** The GPU is the limit: p50 34 to 37 ms, p90 about 68 ms. This is the next target.
- **Single frames of 100 to 300 ms around scene changes.** Cause not looked for yet.
- **The GPU hang is worked around, not fixed.** `DM_VK_ARM_POOL_ZERO=3` in the per-game env file makes compute shaders read texture and sampler slot 0. Suspect, from
  reading the code only: `mtl_tex_release` in `vka_tex.c` frees an image without rewriting its pool slot, which `img_evict_locked` does.
- **The phone's env file also skips the point-light cube shadows** (`DM_VK_SKIP_FS`, `DM_VK_DRAW_SKIP_KEY`), so those shadows are missing. Whether they can come back
  now that their geometry shaders are not emulated is not measured. The two settings are not defaults of the code.
- **Heat.** At thermal status 2 a still scene fell from about 19 to 12.8 fps (25 Dec). Not measured with the current build, nor is a session of an hour or more.
- **RAM in long sessions.** Images grew from 1.6 to 1.8 GB in about six minutes of play; whether that levels off is not known.
- **Below 50 % 3D resolution** the picture gets a white haze in Tartarus. Cause unknown.
- **Translation mod:** two dialog lines nearly touch, and a speaker's first and last name have no space between them. This is in the mod's font and text.
- **Not run:** the stock Mali driver, other phones, and the Android readiness tests on this branch.

## Handoff, 2026-12-22 (history: the state before the workaround)

**State.** With PanVK faux123 the game now boots, renders and reaches gameplay loading. Every normal run then ends in a GPU hang (translation fault) 62–77 s after start; with all compute dispatches dropped it does not. So a compute dispatch is the suspect. Gameplay with correct graphics is still unverified.

**On the phone now.**
- Test package com.tdt8102.p3rmali.probe (debug, signed with the build machine's debug key) holds the .nup, the pack, the game entry and the PanVK faux123 driver. All runs since test 13 used it.
- Its files/env-040091C0232EE000.txt holds the round 2 switches (DM_VK_BISECT=5:10:0 and DM_VK_DISPATCH_LOG=1). Round 2 has **not run**: the last run started with round 1's 5:0:0. Delete the file when the bisect is over.
- The older package com.tdt8102.p3rmali is still installed, with its logs, saves and pack; its .nup was deleted on the owner's request (the owner has a backup off the phone). It is signed with a different key, which this checkout cannot reproduce, so do not uninstall it without asking.

**Do next.**
1. Force-close the game, have the owner play to the hang point, read the new log: the [nxlaunch] env lines must show the round 2 switches.
2. Hang: the culprit's key has bit 0x10 set. No hang (well past frame 4045): the bit is clear. Narrow with more bits (for example 5:30:10), using the dispatched keys from the dispatch log, until one key is left.
3. Read that compute shader's bindings and find the address or index that leaves mapped memory.

**Not checked.** The vka_tex.c change was built and run only with PanVK faux123: not with the stock driver, not with the Mesa 27 PanVK build, and neither the Android readiness tests nor test_g925_spv were run after it. The hang was not symbolicated. "No hang" without compute rests on one run.

## Experimental checkpoint — test 12

**Startup UI and intro movie confirmed. Gameplay is unverified.** The stock Mali driver crashes when building the first vertex-only pipeline after skipping the intro. Corrupt rectangles remain around the network prompt. Frame counters alone do not establish that rendering works.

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

## Tests 9–12 — intro transition

- Test 9 traced full graphics pipeline calls. Requesting disabled optimization did not help. Immediately after movie stop, the call for vertex key 412926ba4ed72e81 with no fragment stage did not return. The same driver PC and 0x18 read fault recurred. DM_VK_ARM_NO_OPT is off again in test 10.
- Test 10 supplies an empty fragment shader when building a vertex-only full graphics pipeline on G925. The temporary create info retains depth/stencil state, masks color writes and counts both stages in creation feedback. The embedded shader passed Android NDK spirv-val for Vulkan 1.3. It still crashed on vertex key 9c1b390dfc48b569. The empty fragment experiment was removed in test 11.
- Test 11 removes unused dm_pad outputs from the base vertex module only for vertex-only full graphics pipelines on G925. Both affected shader keys contained eight such outputs. The original module is kept for other draws. DM_VK_ARM_DEPTH_TRIM=0 disables this path. Synthetic ARM64 tests include a rejected unexpected reference and preservation of other outputs.
- Test 11 reproduced the crash with both dynamic and static vertex input state. Neither failing call logged a trimmed base module. Test 12 also handles integer vertex input variants by replaying their input conversion after trimming. Its trace records the input masks and whether trimming actually ran.
- Test settings for the cutscene comparison were DM_VK_ARM_TRACE=1, DM_VK_PSO_ASYNC=0, DM_VK_CS_ASYNC=0 and DM_VK_PUSH_DESC=0. No compute dispatches were deliberately omitted.

- Test 12 reproduced SIGSEGV at libGLES_mali.so+0x1f81700 reading address 0x18 just after movie Stop. The trace for 412926ba4ed72e81 was stages=1 vin=2/0 trimmed=1. The change was exercised and did not resolve the compiler fault. No GROUP_ERROR_FATAL occurred in this capture. The APK was installed and the temporary override file removed after testing.

## Test 13 — PanVK faux123 v2.0.0 (parallel debug package com.tdt8102.p3rmali.probe)

Same phone, same title and main build d6c415c3d1ff7149. Built with the fake packer (-PnxPackEngine=fake) and the local debug key, so the pack was copied from the first package's prepared one. No All files access. Only PanVK faux123 was tried in this run; the stock driver was not.

- **Fixed: PanVK crashed in vk-prewarm.** Two earlier PanVK runs (faux123 v2.0.0 and a Mesa 27 build) logged "G925: insufficient descriptor budget 65535" and then died with SIGSEGV on a NULL read (0x90 / 0x98) inside libvulkan_panfrost.so about 5 seconds in. The cause: PanVK reports maxPerSetDescriptors = UINT16_MAX (Mesa panvk_vX_physical_device.c), less than the sampler (32768) and storage image (65536) tables alone. The G925 block in vka_tex.c returned early, so no bindless set layout was made, pipeline layouts held set 0 only, and the shaders' set 1 reads hit a NULL set layout in PanVK's descriptor lowering (set_layouts[set] is not checked there). The stack was not symbolicated, so this is the best fit to the logs and the Mesa source, not a confirmed symbol.
- **Change:** when the budget is smaller than the full tables, the sampler and storage image tables are cut to 4096 each and the sampled table takes the rest (57023 slots at a budget of 65535). The stock driver (budget 500000) is unaffected. A new log line prints maxPerSetDescriptors, maxPerStageUpdateAfterBindResources (5242889 here) and the split.
- **Result:** no crash, 185 graphics and 13 compute pipelines made with 0 failed, and a real picture (New Game difficulty screen). 44–46 FPS on the overlay, 48.8 and 58.9 fps in the pacing log. Gameplay is not verified.
- **Open: GPU hang at frame about 3479, roughly 69 s in.** GPU done stayed at submission 7082 while 7083–7086 were queued. The host exited through "GPU hang: graceful exit". No tombstone. The driver has no VK_EXT_device_fault, so there are no fault details. Cause unknown.
- **Open: storage image ID 4107 beyond the table.** The 4096 cap is too small for at least this ID. Not shown to be related to the hang.
- **Second run, into gameplay (frame 4045): same GPU hang, the host exits.** Not a SIGSEGV and no tombstone. vkWaitSemaphores returned -4 (device lost) with the timeline stuck at submission 8215 while 8216–8219 were queued. Both hung frames held 367 draws and 22 clears or copies (the first hang had 428 and 29). Memory was not the cause by itself (footprint about 3.3 GiB, but the system did kill other apps for low memory 55 s earlier). fps fell 60 → 54 → 38 over the scene load before the hang.
- **What the driver says about the hang.** Mesa's kbase layer logs "CSF group 0 fatal error: status 0x2ad002c3 / 0x26d002c3 (exception 0xc3)". In the Linux panthor header 0xc3 is TRANSLATION_FAULT_3 (0xc1, seen on the stock driver in tests 7–8, is TRANSLATION_FAULT_1): the GPU touched a virtual address with no mapping. The sideband value looks like the faulting address (not confirmed): 0x5fdf653b00 in the first run, 0x5fdebfeb00 in the second, about 10 MB apart, so a fixed region and not noise. It is outside the guest address space (0x4000000000 plus 0x1028000000, heap at 0x5020000000), so it is memory the driver owns, not guest memory. Best guess, not shown: a descriptor slot still pointing at an image or buffer whose memory was freed during the scene load (thousands of images are retired there). The retirement code is fence-based, and reading it did not show a bug. Next: run the same scene with the image retirement and the pool table writes changed one at a time (env switches or a probe log of the freed memory addresses) to see which one moves the fault.
- **Fix applied (not verified): storage image table 4096 → 16384 on PanVK.** "texture ID 4101 beyond the table" (second run) and 4107 (first run) were storage image IDs above the 4096 cap, so a shader indexing them read past the end of the array. The sampled table drops to about 44700 slots. Whether this affects the hang is not known.
- **Third run (image table 16384): the beyond-the-table line is gone, the GPU hang is not.** Tables were 44735 sampled, 4096 samplers and 16384 images. The hang came earlier, at frame 2745 (about 69 s in, before reaching the map), with 428 draws in each hung frame and the same vkWaitSemaphores -4. So the larger image table is a correct fix for its own symptom and is not the cause of the hang. No kbase fatal line reached logcat this time, so the fault address of this run is unknown.
- **Is it a RAM overflow? Not the game's own memory.** The game process footprint was 2.6–2.8 GiB (lower than the 3.3 GiB of the second run), MemAvailable stayed at 5.4–5.8 GiB inside the game, and the game was not killed by the system: it left by its own GPU hang exit. But the system did kill other apps for low memory in every run (43 in the first minute of run 1, 5 in run 2, 8 in run 3, 8 s before the hang), so there is memory pressure that this log does not measure: GPU and driver memory is not in the footprint. The kills come 23–62 s after the start and the hang 69–77 s after it, so the timing alone does not show a link. To test: sample /proc/meminfo and the process's graphics memory every 2 s during a run, and rerun after closing all apps.
- **Fourth run, with a memory sampler (every 2 s): the hang is not a RAM overflow.** The game started at 09:03:44 and hung at frame 3121, 62 s later (same vkWaitSemaphores -4, no tombstone, no kbase line in logcat this time). MemAvailable fell from 5.6 GiB to 2.6 GiB in the first 7 s of loading and then stayed flat at 2.5–2.8 GiB with no cliff before the hang (minimum 2.48 GiB). The game's RSS rose from 0.2 to 2.7 GiB in that load and crept to 3.05 GiB; its swap use stayed under 0.3 GiB. Android's graphics figures for the process (EGL plus GL mtrack) reached 3.25 GiB at the last sample. The system killed about 40 other apps for low memory, in bursts at the load and at 09:04:11, which is the vendor's policy reacting to the load and not to the hang.
- **What the four hangs share: the scene, not the memory.** Hung submissions held 428 draws with 22 or 23 clears or copies (frames 2744, 3121, 3478) and 367 draws with 22 (frame 4045). The frame numbers differ by 1300 while the draw counts agree, so the fault follows a particular draw list. Next: find the shader with DM_VK_BISECT=<stage>:<mask>:<value> (halving the shader keys, one try per run, no rebuild; set in files/env-<title ID>.txt) or DM_VK_DRAW_SKIP_KEY. Dropping draws is a diagnostic only, never to ship.
- **Bisect round 1 (DM_VK_BISECT=5:0:0, every compute dispatch dropped): no hang.** The game ran past frame 9700 (the hangs came at 2745–4045) with no GPU hang, no crash and no [RED] line, at about 28–30 fps. So the hang comes from a compute dispatch. The picture is wrong in this run, which is expected: the dispatches it needs are not run. Never ship dispatch skips.
- **Bisect round 2 (next):** DM_VK_BISECT=5:10:0 (drops compute shaders whose key has bit 0x10 clear) with DM_VK_DISPATCH_LOG=1 to list the dispatched keys. Known keys so far: 1e6f53a885fbc21a, 5cecbd1ffd725ad8, 64ecb40cfb67079c, b706bd720274d9c6, b9363f8b98d7e3ca. Bit 0 cannot split them (all end in an even digit).
- **Open: the probe package installed Turnip on first launch.** This branch lacks the "skip automatic Turnip setup" change from mali/development, and the default driver became Turnip_v27.0.0-R4. Do not ship this branch's launcher without it.

## Debugging methods (tests 13 on)

Set ANDROID_SERIAL when more than one device is connected. Keep APKs, logs, screenshots, sample data and .nup backups outside the repository. Ask the owner before installing, deleting or changing anything on the phone, naming the package and size.

### Build the test package on Linux

Needs JDK 21 and an SDK with platforms android-36, build-tools 35.0.0, cmake 3.22.1 and NDK 28.2.13676358; set JAVA_HOME and ANDROID_HOME. The real on-device packer stage is not built on Linux, so the fake packer is used: the app runs a pack prepared earlier but cannot Prepare one.

```sh
cd android/app
./gradlew --max-workers=2 assembleDebug -PnxApp=peanuts -PnxAppId=p3r -PnxPackage=com.tdt8102.p3rmali.probe '-PnxLabel=P3R Mali Probe' -PnxGames=040091C0232EE000 -PnxIcon=p3r -PnxVersion=1.1.5 -PnxSolo=true -PnxLsfg=false -PnxPackEngine=fake
adb install -r build/outputs/apk/debug/nxnative-debug.apk
```

A build from another machine has another debug key and will not install over the package. Do not uninstall to get around that: it deletes the game data.

To check one C file without a build, take its command from android/app/.cxx/Debug/*/arm64-v8a/compile_commands.json and add -fsyntax-only.

### Set up a second package beside the first (once)

`A` is the source package and `B` the new one; `F=/sdcard/Android/data`.

1. `adb shell mkdir -p $F/B/files`, copy `$F/A/files/packs` (then `chmod -R 777`) and the .nup (`chmod 666`) with `adb shell cp`, and compare SHA-256 of the copies.
2. Game entry: read `shared_prefs/games.xml` with `adb shell run-as A cat`, replace the package name in its paths, write it with `run-as B`. Stop the app first.
3. Driver folder: `adb exec-out "run-as A tar -c -C files/gpu_drivers <name>" > d.tar`, then `adb shell "run-as B tar -x -C files/gpu_drivers" < d.tar`.
4. In B's `shared_prefs/launcher.xml` set `gpu_driver` to empty and `gpu_driver@040091C0232EE000` to the driver folder's name. On this branch a fresh install picks Turnip by itself.

### Read the evidence

- `$F/<package>/files/logs/*.log` and `*.digest.txt`; `run-as <package> cat files/last-exit.txt`; `/data/tombstones` for native crashes.
- A GPU hang leaves no tombstone. Look for `GPU hang:` in the game log (draw and clear counts per submission) and `kbase: CSF group 0 fatal error` in `adb logcat -b all` (PanVK only).
- Exception codes (Linux panthor_device.h): 0xc0–0xc4 translation fault, 0xc8–0xcb permission fault.
- Driver limits can be read from Mesa's src/panfrost/vulkan (panvk_vX_physical_device.c, panvk_descriptor_set_layout.h) when the log does not print them.

### Sample memory during a run

`sh scripts/mali-memsample.sh <out dir>`, then play; stop with Ctrl+C.

### Find the shader behind a hang

Switches go in `$F/<package>/files/env-040091C0232EE000.txt` (`chmod 666`), read when the game starts: force-close between runs, no rebuild.

- `DM_VK_BISECT=<stage>:<mask hex>:<value hex>` drops the draws or dispatches whose shader has `key & mask == value` (stage 0 vertex, 1 pixel, 2 geometry, 3 and 4 tessellation, 5 compute; mask 0 drops the whole stage).
- `DM_VK_DISPATCH_LOG=1` logs each dispatch with its key; `DM_VK_DISPATCH_SKIP_KEY=<key,...>` drops named compute shaders.
- Start with a whole stage, then halve. One run per step. Keys' lowest bit does not split them, so use higher bits.
- Skips are diagnostic only and are never shipped.

## Next debugging steps (stock driver)

1. Reproduce the failure in a small offscreen Vulkan test with synthetic vertex-only SPIR-V. Compare integer vertex input conversion, the unused built-in outputs and specialization constants. The empty fragment, static vertex input, disabled optimization and padding tests did not fix the crash. No depth passes should be silently dropped.
2. Verify the prompt, intro, menu, audio and an actual scene separately. Check the texture artifacts around the prompt, including BC decoding and image views.
3. Keep dispatch skips diagnostic only. Keep APKs, logs, screenshots, driver binaries and game data out of Git.
