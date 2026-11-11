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
#ifndef KLANG_TOKENIZER_H
#define KLANG_TOKENIZER_H

#include "klang_lexical_types.h"

/*
 =================================================
api tokenizer type thats given by the tokenizer 
and used by the compiler.
=================================================
*/
typedef void k_tokenizer_handle_t;

/*
 =================================================
api call to tokenize a source code file
@source: source code text
return: tokenizer handle ptr
=================================================
*/
extern const k_tokenizer_handle_t *k_tokenizer_init(const char *source);

/*
 =================================================
api call to print the value of the passed in token
@token: to print
return: void
=================================================
*/
extern void k_tokenizer_print_token_value(const k_token_t *token);

#endif //KLANG_TOKENIZER_H
