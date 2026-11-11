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

#ifndef KLANG_PLATFORM_FLAGS_H
#define KLANG_PLATFORM_FLAGS_H

#include "klang_int_types.h"

typedef u8 K_LANG_PLATFORM_FLAG;
enum {
	K_LANG_PLATFORM_FLAG_IS_WINDOWS,
	K_LANG_PLATFORM_FLAG_IS_LINUX,
	K_LANG_PLATFORM_FLAG_IS_UNKNOWN,
};


#if _WIN32
#define K_LANG_WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#elif __linux__
#define K_LANG_LINUX
#include <stdlib.h>
#else
#pragma error("invalid platform for klang")
#endif

/*
==================================================================
get current platform by flag
return: current platform flag
==================================================================
*/
extern K_LANG_PLATFORM_FLAG k_lang_get_platform();

/*
==================================================================
platform decl for allocation. this gets memory from the OS
this is not a general purpose allocation function
@size: size of the allocation
return: void * to memory allocated
==================================================================
*/
extern void *k_lang_platform_memory_alloc(const int size);

/*
==================================================================
platform decl for freeing memory. this frees memory from the OS
this is not a general purpose free function
@ptr: ptr to free
return: k_true on success
==================================================================
*/
extern boolean k_lang_platform_memory_free(void *ptr);


#endif //KLANG_PLATFORM_FLAGS_H
