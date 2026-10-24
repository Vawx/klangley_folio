/* 
============================================================================================================
c_compiler_int.h - general purpose sized int and float types
written by kyle langley in 2026 as a portfolio piece, seeking employement
No "AI", "Agent" or other generative large-language models was used in any part of this code base
============================================================================================================ 
*/
#if !defined(_C_COMPILER_INT_H_)
#define _C_COMPILER_INT_H_

#include <stdint.h>

// this compiler only supports 32 bit types
// as single registers are also 32 bits.
// supporting 64 bit requires multiple registers
// per 64 bit type.

// typedef uint64_t u32;
// typedef int64_t s32;
// typedef double r32;

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;

typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;

typedef float r32;

enum {
	c_false = 0,
	c_true = 1,
};

typedef u8 boolean;

#if _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define C_COMPILER_ALLOC(count, size) VirtualAlloc(0, count * size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
#define C_COMPILER_FREE(ptr) VirtualFree(ptr, 0, MEM_RELEASE);
#else
#define C_COMPILER_ALLOC(count, size)
#define C_COMPILER_FREE(ptr)
#endif

#endif
