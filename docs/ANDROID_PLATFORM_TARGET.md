# Android platform target — required second application target

Last reviewed: 2026-12-31

> **ANDROID IS THE REQUIRED SECOND TARGET:** Android 5.0 (API 21) and newer; native ARM ABIs `armeabi-v7a` (32-bit) and `arm64-v8a` (64-bit) are both required. Do not silently drop 32-bit ARM.

## Fixed compatibility baseline

| Setting | Project baseline | Meaning |
|---|---|---|
| Minimum OS / `minSdkVersion` | **API 21 — Android 5.0 Lollipop** | Oldest Android version this SDL3 application promises to support |
| Compile SDK | **API 36 or newer** | Selected project baseline: current SDL3 docs specify 36+, and API 36 is needed to target API 36 for Google Play |
| Target SDK | **API 36 as of 2026-12-31** | Current Google Play submission baseline for new apps and updates; re-check the Play policy immediately before release |
| Android NDK | **r28c or newer** | The pinned SDL 3.4.20 Android Gradle template uses NDK revision `28.2.13676358` (r28c) |
| 32-bit ARM ABI | **`armeabi-v7a` — required** | ARMv7; do not confuse with ARMv6 |
| 64-bit ARM ABI | **`arm64-v8a` — required** | 64-bit ARM devices, including 64-bit-only devices |
| x86 ABIs | Optional, not a release blocker | Add `x86` + `x86_64` only if emulator/Intel-device testing or distribution needs justify them |

## Important architecture distinctions

- The original game binary contains iOS ARMv6 and ARMv7 slices. It is a behavioral reference, **not the binary that the Android application runs**. The project rebuilds the portable C++ implementation for Android.
- Current Android NDK `armeabi-v7a` is a 32-bit ARMv7 ABI and is explicitly incompatible with ARMv5/ARMv6 devices. The old generic `armeabi` ABI was removed from the NDK. Therefore Android 2.x/4.x-era ARMv6 phones are not part of this SDL3 target.
- Keep fixed-width game/state/save fields independent of pointer width. Only actual pointers and platform handles should use pointer-sized types.
- For Google Play, every 32-bit native ABI shipped must have its corresponding 64-bit ABI. This project therefore ships the ARM pair `armeabi-v7a` + `arm64-v8a`. If x86 is ever shipped, pair it with `x86_64` as well.
- `minSdkVersion` and `targetSdkVersion` are different settings. Targeting API 36 does **not** mean dropping Android 5.0: the minimum remains API 21, subject to runtime guards for APIs introduced later.

## Why Android 5.0 is the floor

The current SDL3 Android documentation specifies SDK 36+, NDK r28c+, and minimum API 21 (Android 5.0). The repository pins SDL 3.4.20. Its exact upstream Android Gradle template (`android-project/app/build.gradle`) has `minSdkVersion 21`, NDK revision `28.2.13676358` (r28c), and defaults `compileSdkVersion` / `targetSdkVersion` to 35. For this project, raise compile/target SDK to 36 to meet the current Google Play submission rule. The upstream template filters to `arm64-v8a` by default; override that filter so the required `armeabi-v7a` build is not accidentally omitted.

This is a framework/toolchain constraint, not a requirement inherited from the game's original release date. Supporting Android below API 21 would require deliberately replacing or forking the current SDL3 baseline and maintaining an older Android toolchain. Do not pursue that compatibility detour unless the project owner explicitly changes the target.

## Google Play target level

As of 2026-12-31, Google Play requires new apps and app updates to target Android 16 / API 36 or higher (effective 2026-08-31). Re-check the current policy when submitting the release; this setting may advance independently of `minSdkVersion`.

## Validation expected when Android becomes the active platform stage

1. Build the Android app with the pinned SDL3 release, SDK 36+, and NDK r28c+ for both required ARM ABIs.
2. Inspect the APK/AAB contents to confirm both `lib/armeabi-v7a` and `lib/arm64-v8a` native libraries are present.
3. Run at least one API 21+ ARMv7 device/emulator test and one current arm64 device/emulator test.
4. Exercise touch controls, aspect ratios, pause/background/resume, low-memory handling, save/load, and app termination.
5. Keep x86/x86_64 emulator packages optional unless an actual testing or distribution need is established.

## Official references

- [SDL3 Android build requirements and ABI list](https://wiki.libsdl.org/SDL3/README-android)
- [Android NDK ABI guide](https://developer.android.com/ndk/guides/abis)
- [Google Play 64-bit requirement](https://developer.android.com/google/play/requirements/64-bit)
- [Google Play target API level policy](https://developer.android.com/google/play/requirements/target-sdk)
