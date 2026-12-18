# OfflineTides 1.0.4 for Android ARM64

This companion source builds from the desktop v1.0.4.0 tree. The Android target copies the shared sources into the build directory and applies the wxQt changes there. Desktop targets keep their existing sources. The plugin uses OpenCPN's plugin data directory and file picker. Its dialog owns the Qt event handlers and unregisters them before the host unloads the library.

## Requirements

Use Linux with CMake, Ninja, GNU patch, Python 3.10 or later and Android NDK 26.1.10909125. Provide these three build inputs.

- SUPPORT points to an extracted [OpenCPN Android support tree](https://github.com/bdbcat/OCPNAndroidCoreBuildSupport/releases/tag/v1.2) with wxQt 3.1 and Qt 5 ARM64.
- CORE points to the ARM64 libgorp.so from an OpenCPN 5.14-compatible Android build. It supplies link symbols only. The running OpenCPN app provides the library.
- DEPS points to an Android API 21 ARM64 prefix containing the headers and static libraries for jsoncpp 1.9.6, libsodium 1.0.22 and zstd 1.5.7. The release used the [ARM64 release triplet and libsodium overlay](https://github.com/pob220/xgrib_pi/tree/df912e3504c1b18727e86cc440b1541d0cf04645/ci/android-generator) with vcpkg revision 319504a5326aa870edde46438c5455fa76305a56.

## Build from the repository root

```sh
git submodule update --init
cmake -G Ninja -S android -B build-android \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-21 \
  -DANDROID_STL=c++_static -DCMAKE_BUILD_TYPE=Release \
  -DSUPPORT="$SUPPORT" -DCORE="$CORE" -DDEPS="$DEPS"
cmake --build build-android
python3 android/package.py build-android /usr/share/zoneinfo
python3 android/verify.py build-android/offlinetides_pi-*-android-arm64.tar.gz
```

The release uses the compiled IANA 2026f time-zone database. The package includes time zones and dependency notices. Tide data is a separate download. Import the plugin archive using OpenCPN, enable OfflineTides, extract the global data archive and select its .xtdt file from the forecast dialog.

For device verification, confirm that the dataset authenticates, open and dismiss the forecast with Back, reopen it, exit OpenCPN, restart and repeat. Check for a normal exit and retained settings. An ELF alignment pass alone does not establish operation on a 16 KiB device.
