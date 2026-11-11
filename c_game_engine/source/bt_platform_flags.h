/* date = August 5th 2026 10:20 pm */

#ifndef BT_PLATFORM_FLAGS_H
#define BT_PLATFORM_FLAGS_H

#define BT_PLATFORM_EDITOR 1

#if _WIN32
#pragma message("bt_platform: compiling for win32")
#define BT_WINDOWS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
// for d3d11
#define CGLM_FORCE_DEPTH_ZERO_TO_ONE
#elif __linux__
#pragma message("bt_platform: compiling for linux")
#include <sys/mman.h> // memory
#define BT_LINUX
#elif __ANDROID__
#pragma message("bt_platform: compiling for android")
#define BT_ANDROID
#elif
#pragma message("bt_platform: compiling for unknown?")
#endif

#endif //BT_PLATFORM_FLAGS_H
