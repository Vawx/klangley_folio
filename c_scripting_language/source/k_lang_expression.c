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

#include "k_lang_array.h"

/*
==================================================================
a body is any one group or "stack" of expressions
==================================================================
*/
typedef struct k_lang_body_t {
	k_lang_array_handle_t *expression_stack;
} k_lang_body_t;

/*
==================================================================
an expression is any one group of instructions.
// body: top of the expression stack
// 
==================================================================
*/

typedef struct k_lang_expression_t k_lang_expression_t;
struct k_lang_expression_t {

	k_lang_expression_t *next;
	k_lang_expression_t *prev;
}; 