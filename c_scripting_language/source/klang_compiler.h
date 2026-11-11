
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

#ifndef KLANG_COMPILER_H
#define KLANG_COMPILER_H

#include "klang_tokenizer.h"

/*
==================================================================
compiler handles to pass around
==================================================================
*/
typedef void k_compiler_handle_t;
typedef void k_code_blob_handle_t;

/*
==================================================================
initializes a compiler with a populated tokenizer
@tokenizer: filled in token list
return: new compiler handle
==================================================================
*/
extern const k_compiler_handle_t *k_compiler_init(const k_tokenizer_handle_t *tokenizer);


/*
==================================================================
api call to start compilation of a tokenizer/token list
@tokenizer: to compile
return: void
==================================================================
*/
extern const k_code_blob_handle_t *k_compiler_start_compile(const k_compiler_handle_t *compiler);

#endif //KLANG_COMPILER_H

