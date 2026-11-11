/*
====================================================================================================================================
written in 2026 by kyle langley as a portfolio piece, exploring language design, interpreters, and compilers

Copyright <2026> <KYLE LANGLEY>
Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files
(the “Software”), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge,
publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so,
subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED,
INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.
====================================================================================================================================
*/


#ifndef KLANG_INT_TYPES_H
#define KLANG_INT_TYPES_H

#include <stdint.h>

/*
==================================================================
typedefs which respect number type sizing
==================================================================
*/
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

typedef int8_t  s8;
typedef int16_t s16;
typedef int32_t s32;
typedef int64_t s64;

typedef float r32;
typedef double r64;

/*
==================================================================
bool type
==================================================================
*/
typedef u8 boolean;
enum {
	k_false = 0,
	k_true = 1,
};

/*
==================================================================
size macros
==================================================================
*/
#define kilobytes(n)  (((u64)(n)) << 10)
#define megabytes(n)  (((u64)(n)) << 20)
#define gigabytes(n)  (((u64)(n)) << 30)
#define terabytes(n)  (((u64)(n)) << 40)

/*
==================================================================
generic result type
==================================================================
*/
typedef enum K_LANG_RESULT {
	K_LANG_RESULT_OK,
	K_LANG_RESULT_WARNING,
	K_LANG_RESULT_ERROR,
	K_LANG_RESULT_COMPILER_ERROR,
	K_LANG_RESULT_RUNTIME_ERROR,
} K_LANG_RESULT;

#endif //KLANG_INT_TYPES_H
