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


/**
#implement test_script

int x = 4;
float y = 12.44f;

func test_add(int x, int y) : int {
	return x + y;
}

*/

#include "k_lang_platform_flags.h"
#include "k_lang_file.h"
#include "k_lang_lexical.h"
#include "k_lang_compiler.h"
#include "k_lang_assert.h"
#include "k_lang_vm.h"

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


int main(int argc, char **argv) {
	k_lang_file_set_root_directory(argv[0], (u8)strlen(argv[0]));
	k_lang_logger_init();

	k_lang_file_handle_t *file_handle = k_lang_file_for("test.lang");
	k_lang_parser_t *parser = k_lang_lexical_begin(file_handle);
	k_lang_script_object_t *script_obj = k_lang_compiler_begin_compile(parser->tokens);
	if(script_obj == NULL) {
		LOG_PANIC("failed to compile script");
	}

	k_lang_virtual_machine_interpret_start(script_obj);

	return 0;
}
