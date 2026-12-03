# CMake cross-compilation toolchain for Apple iOS (arm64 device & iphonesimulator)
#
# Example usage (iOS Simulator on Apple Silicon Mac):
#   cmake -S . -B build-ios-sim \
#     -DCMAKE_TOOLCHAIN_FILE=cmake/platform/iOS.cmake \
#     -DTKGPU_IOS_SDK=iphonesimulator \
#     -DCMAKE_BUILD_TYPE=Release
#
# Example usage (iOS Device arm64):
#   cmake -S . -B build-ios-arm64 \
#     -DCMAKE_TOOLCHAIN_FILE=cmake/platform/iOS.cmake \
#     -DTKGPU_IOS_SDK=iphoneos \
#     -DCMAKE_BUILD_TYPE=Release

set(CMAKE_SYSTEM_NAME iOS)
if(NOT DEFINED TKGPU_IOS_SDK)
  set(TKGPU_IOS_SDK "iphonesimulator" CACHE STRING "iOS SDK: iphoneos or iphonesimulator")
endif()
if(NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "14.0" CACHE STRING "Minimum iOS deployment target")
endif()
set(CMAKE_OSX_SYSROOT "${TKGPU_IOS_SDK}" CACHE STRING "iOS sysroot" FORCE)
if(NOT DEFINED CMAKE_OSX_ARCHITECTURES)
  set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "iOS architecture")
endif()

set(TKGPU_IOS ON CACHE BOOL "Enable iOS UIKit backend" FORCE)
set(TKGPU_COCOA OFF CACHE BOOL "Disable macOS Cocoa backend when targeting iOS" FORCE)
set(CMAKE_XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED NO)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
