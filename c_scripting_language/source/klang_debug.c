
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
#include "klang_compiler_types.h"
#include "klang_opcodes.h"

#include <stdio.h>

/*
==================================================================
==================================================================
*/
void k_compiler_dissassemble_code_blob(k_code_blob_t *blob, const char *name) {
	
}

/*
==================================================================
==================================================================
*/
void k_debug_print_value(const k_value_t *val) {
    printf("print: ");
	switch(val->type) {
        case K_TOKEN_VALUE_TYPE_NUMBER: {
            printf("%.4f\n", val->r_val);
        } break;
        case K_TOKEN_VALUE_TYPE_STRING: {
            printf("%s\n", val->s_val.ptr);
        } break;
        case K_TOKEN_VALUE_TYPE_ARRAY: {

        } break;
        case K_TOKEN_VALUE_TYPE_FUNCTION: {

        } break;
        case K_TOKEN_VALUE_TYPE_BOOLEAN: {
            printf("%s\n", val->b_val == k_true ? "true" : "false");
        } break;
        case K_TOKEN_VALUE_TYPE_IDENTIFIER: {
            printf("%s\n", val->lexeme.ptr);
        } break;
        case K_TOKEN_VALUE_TYPE_NULL: {
            printf("%s\n", val->lexeme.ptr);
        } break;
	}
}
