# CMake cross-compilation toolchain wrapper for Android NDK (arm64-v8a / armeabi-v7a / x86_64)
#
# Example usage:
#   cmake -S . -B build-android-arm64 \
#     -DCMAKE_TOOLCHAIN_FILE=cmake/platform/AndroidNDK.cmake \
#     -DTKGPU_ANDROID_NDK=$ANDROID_NDK_HOME \
#     -DANDROID_ABI=arm64-v8a \
#     -DANDROID_PLATFORM=android-24 \
#     -DCMAKE_BUILD_TYPE=Release

if(NOT DEFINED TKGPU_ANDROID_NDK)
  if(DEFINED ENV{ANDROID_NDK_HOME})
    set(TKGPU_ANDROID_NDK "$ENV{ANDROID_NDK_HOME}")
  elseif(DEFINED ENV{ANDROID_NDK_LATEST_HOME})
    set(TKGPU_ANDROID_NDK "$ENV{ANDROID_NDK_LATEST_HOME}")
  elseif(DEFINED ENV{ANDROID_NDK_ROOT})
    set(TKGPU_ANDROID_NDK "$ENV{ANDROID_NDK_ROOT}")
  endif()
endif()

if(NOT DEFINED ANDROID_ABI)
  set(ANDROID_ABI "arm64-v8a" CACHE STRING "Android target ABI")
endif()
if(NOT DEFINED ANDROID_PLATFORM)
  set(ANDROID_PLATFORM "android-24" CACHE STRING "Android API level")
endif()

set(TKGPU_ANDROID ON CACHE BOOL "Enable Android NDK native window backend" FORCE)
set(TKGPU_NATIVE_TEXT OFF CACHE BOOL "Disable desktop Pango/Cairo on Android NDK" FORCE)

if(EXISTS "${TKGPU_ANDROID_NDK}/build/cmake/android.toolchain.cmake")
  include("${TKGPU_ANDROID_NDK}/build/cmake/android.toolchain.cmake")
else()
  message(FATAL_ERROR "Android NDK not found. Set -DTKGPU_ANDROID_NDK=/path/to/ndk or ANDROID_NDK_HOME.")
endif()
