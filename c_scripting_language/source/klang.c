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

#include "klang_platform_flags.h"
#include "klang_tokenizer.h"
#include "klang_compiler.h"
#include "klang_compiler_types.h"
#include "klang_virtual_machine.h"

/*
================================================================================================
Platform specific memory allocations
================================================================================================
*/
K_LANG_PLATFORM_FLAG k_lang_get_platform() {
#if defined(K_LANG_WIN32) 
	return K_LANG_PLATFORM_FLAG_IS_WINDOWS;
#elif defined(K_LANG_LINUX)
	return K_LANG_PLATFORM_FLAG_IS_LINUX;
#endif
	return K_LANG_PLATFORM_FLAG_IS_UNKNOWN;
}

void *k_lang_platform_memory_alloc(const int size) {
	if(size <= 0) {
		return NULL;
	}
    
#if defined(K_LANG_WIN32) 
	return VirtualAlloc(0, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
#elif defined(K_LANG_LINUX)
	return malloc(size);
#endif
}

boolean k_lang_platform_memory_free(void *ptr) {
	if(ptr == NULL) {
		return k_false;
	}
    
#if defined(K_LANG_WIN32) 
	return VirtualFree(ptr, 0, MEM_FREE | MEM_RELEASE);
#elif defined(K_LANG_LINUX)
	return free(size);
#endif
}

/*
================================================================================================
Platform agnostic load file
================================================================================================
*/
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static const char *load_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if(f) {
        fseek(f, 0, SEEK_END);
        int x = ftell(f);
        fseek(f, 0, SEEK_SET);
        
        char *ptr = malloc(x + 1);
        char *temp = ptr;
        temp += fread(ptr, sizeof(char), x, f);
        
        // adds EOF to end of source for lexing
        *temp = -1;
        fclose(f);
        return ptr;
    }
    
    return NULL;
}

static void run(const char *p) {
    const char *src = load_file(p);
    if(src != NULL) {
        const k_tokenizer_handle_t *handle = k_tokenizer_init(src);
        const k_lang_array_handle_t *blobs = k_compiler_compile(handle);

        u8 count = k_lang_array_count(blobs);
        for(u32 i = 0; i < count; ++i) {
            k_code_blob_t *blob = k_lang_array_at(blobs, i);
            if(blob->instructions == NULL) {
                __debugbreak(); // bad blob, no instructions
            }
            k_virtual_machine_init_blob(blob);
        }

        k_virtual_machine_start();
    }
}

// static buffer thought
// first 2 bytes hold the size of the rest of the array
// allocator_ptr is the "moving" ptr of where memory can be found
// of the requested size

static unsigned char allocator[65535] = {0};
static unsigned char *allocator_ptr = &allocator[2];
static u16 *header = &allocator[0];

static void *kalloc(u16 size) {
    // if the result of the header size and the request
    // size is greater than the max of u16, oom
    u32 test = *header + size;
    if(test > 65535) {
        __debugbreak(); // oom
    }

    // add to de-reference (value not ptr)
    *header += size;

    // get result
    u8 *ptr = allocator_ptr;

    // add to reference (ptr not value)
    allocator_ptr += size;
    return ptr;
}

static void test() {
    for(int i = 0; i < 30; ++i) {
        unsigned char *test = kalloc(2180);
        for(int j = 0; j < 2180; ++j) {
            test[j] = i;
        }
    }

    printf("");
}

static unsigned char buffer[1024] = {0};

// entry
int main(int argc, char **argv) {
    k_virtual_machine_init();

    run("K:/code/k_lang/content/script/test.klang");
    
    for(;;) {
        char buffer[255] = {0};
        scanf("%s\n\n", buffer);

        if(strcmp(buffer, "quit") == 0) {
            memset(buffer, 0, 255);
            break;
        } else if(strcmp(buffer, "restart") == 0) {
            memset(buffer, 0, 255);
            run("K:/code/k_lang/content/script/test.klang");
            continue;
        }
    }
    return 0;
}