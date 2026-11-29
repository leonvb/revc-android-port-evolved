# Build, configuration and verification

## Build graph

The top-level [CMakeLists.txt](../../CMakeLists.txt) sets project options and
adds vendored [librw](../../vendor/librw/CMakeLists.txt) by default, then
[src/CMakeLists.txt](../../src/CMakeLists.txt). The latter collects source,
generates Git SHA metadata, links dependencies and builds a desktop executable
or, on Android, a shared native library. The platform shell and graphics/audio
backends are selected at compile time; installing an executable alone does not
provide the required proprietary game data.

| Choice | Source of truth / behavior |
|---|---|
| Graphics device | librw CMake selects available GL3, D3D9 or null options for the platform; GL3 also has a windowing selection such as GLFW or SDL2. |
| Android graphics | [AndroidConfig.cmake](../../cmake/android/AndroidConfig.cmake) configures GL3/SDL2; native target links GLESv3 and OpenSLES. |
| Audio | `REVC_AUDIO=OAL` by default; `MSS` is a Windows choice. OpenAL or Miles and mpg123 are resolved via CMake. `REVC_WITH_OPUS` and `REVC_WITH_LIBSNDFILE` are optional. |
| librw | `REVC_VENDORED_LIBRW=ON` by default; otherwise `find_package(librw REQUIRED)`. |
| Debugging | `REVC_WITH_ASAN`, `REVC_WITH_SANITIZERS` and `REVC_DISABLE_WARNINGS` exist; compiler support for selected sanitizer flags varies. |
| Pool sizes | `REVC_LONGNIGHT_POOLS` is off by default and conditionally defines `LONGNIGHT_POOLS` on Android; check actual build variant rather than assuming it is enabled. |

The repository also has [premake5.lua](../../premake5.lua) and a
[Conan recipe](../../conanfile.py); details differ from CMake. Compile-time
feature macros in [config.h](../../src/core/config.h) and runtime settings in
[ModernConfig](../../src/core/ModernConfig.cpp) are different layers. A
feature can compile yet be inactive due to a runtime gate, game state or lack
of assets. The roadmap is not the definitive enabled-feature list.

## Android

[app/build.gradle](../../android/launcher/app/build.gradle) specifies compile
and target SDK 35, minimum SDK 24, NDK `27.2.12479018`, Java source/target 11,
CMake `3.22.1`, and `armeabi-v7a` plus `arm64-v8a`. The Gradle project uses
[app/CMakeLists.txt](../../android/launcher/app/CMakeLists.txt) to include the
root native project and Android dependency configuration. The build syncs
supplemental [gamefiles](../../gamefiles) as generated assets (excluding the
controller database). The app still requires a legally obtained compatible game
installation copied to its selected storage folder.

With the matching SDK, NDK, CMake, JDK and Android licenses already installed:

```sh
cd android/launcher
./gradlew assembleDebug
./gradlew assembleRelease
```

CI uses JDK 17; see [build-android.yml](../../.github/workflows/build-android.yml)
for the authoritative setup, task names and artifacts. The current release build
uses **debug signing** in Gradle: it is not a production signing setup. Native
libraries use legacy JNI packaging as configured in Gradle; the comments
explain its 16 KB-page-device motivation, not a guarantee of compatibility on
all devices.

## Desktop and Switch

Desktop CMake/Conan matrix configuration is documented by the actual workflow
[build-cmake-conan.yml](../../.github/workflows/build-cmake-conan.yml); it
installs platform dependencies, exports recipes, runs `conan install` and
`conan build` with configuration-specific options. Use that workflow as the
reproducible reference rather than mixing an arbitrary local Conan toolchain
with system dependencies. Windows-specific CI uses
[MSVC x64](../../.github/workflows/reVC_msvc_amd64.yml) and
[MSVC x86](../../.github/workflows/reVC_msvc_x86.yml). Switch cross-compilation
uses devkitPro's toolchain in [build-switch.yml](../../.github/workflows/build-switch.yml).
A successful cross-build is not a functional or performance certification.

## Test strategy and limitations

[tests/README.md](../../tests/README.md) documents reproducible standalone
commands and their scope. Examples:

```sh
python3 tests/test_classic_render_contract.py
python3 tests/test_mobile_ui_contract.py
python3 tests/test_scene_load_contract.py
```

Source-contract checks search source for expected patterns; they do not render
or play the game. Standalone C++ tests can exercise real helper logic but often
use stubs or isolate a subsystem from assets and the complete game. CI builds
cover configuration and compilation, not mission completion, device driver
behavior or compatibility with all saves.

For a release-quality change, test at minimum: clean start, game data discovery,
new game and real save/load, interior/scene transitions, missions and
cutscenes, pause/restart, input switching, and multiple frame targets. For
renderer changes add screen captures and GPU/state inspection on actual target
backends, screen sizes and representative hardware. Check thermal/memory
behavior and visual/control accessibility on real mobile devices. The root
[README](../../README.md) records a reported Xclipse/ANGLE graphics-memory
issue and a workaround; it is not a confirmed universal diagnosis.

## Common build/run failures

- **Dependency not found:** compare selected audio/device/windowing options to
  installed dependencies and inspect CMake cache/Conan profile. Desktop,
  Android and Switch do not use identical toolchains.
- **Android native library missing:** inspect APK ABI and device ABI, and
  Gradle native-build logs; the Android target is a shared library.
- **No game data:** check activity permission, chosen storage root, archive
  names/case and game-data compatibility. Bundled additions are not the game.
- **Works in menu but fails in game:** inspect streaming, memory, driver,
  audio/data and scene transitions; a passing compile is insufficient.
- **Different behavior by build:** capture compiler flags, `config.h` guards,
  runtime settings, backend, data version and actual game state first.
