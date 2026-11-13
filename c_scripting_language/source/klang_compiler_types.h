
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
#ifndef KLANG_COMPILER_TYPES_H
#define KLANG_COMPILER_TYPES_H

#include "klang_array.h"
#include "klang_lexical_types.h"

/*
==================================================================
types of values converted from token or series of tokens
==================================================================
*/
typedef enum K_VALUE_TYPE {
    K_VALUE_TYPE_NONE,
    K_VALUE_TYPE_NUMBER,
    K_VALUE_TYPE_STRING,
    K_VALUE_TYPE_ARRAY,
    K_VALUE_TYPE_FUNCTION,
    K_VALUE_TYPE_BOOLEAN,
    K_VALUE_TYPE_IDENTIFIER,
    K_VALUE_TYPE_NULL
} K_VALUE_TYPE;

/*
==================================================================
compiler value string type
union ------------------
@ptr: ptr to the string
@character: single character type
------------------------
@len: string len
==================================================================
*/
typedef struct k_value_string_t {
    union {
        const char *ptr;
        char character;
    };
    u32 len;
} k_value_string_t;

/*
==================================================================
struct representing a blob of byte instruction and program constants
this is the compiled result of a script
@instructions: byte code instructions for the code blob
@constants: constant value(s) in the program(s)
@instruction_idx: this keeps the instruction state so when blobs are pushed and popped, they know where to start
==================================================================
*/
typedef struct k_code_blob_t {
    const k_lang_array_handle_t *instructions;	// u8 byte code instructions
    const k_lang_array_handle_t *variables;		// k_value_t
    u8 instruction_idx;
} k_code_blob_t;

/*
==================================================================
enum of function types that can be bound/used in script
these are defined in k_lang_compiler_t because compilers run
function at a time. so this is more of a classification of what type
of compiler than what type of function
==================================================================
*/
typedef enum K_FUNCTION_TYPE {
    K_FUNCTION_TYPE_FUNCTION,
    K_FUNCTION_TYPE_SCRIPT,
    K_FUNCTION_TYPE_INITIALIZER,
    K_FUNCTION_TYPE_TOP_LEVEL,
} K_FUNCTION_TYPE;

/*
==================================================================
struct representing a script object for a function
@argument_count: number of arguments/parameters in function
@blob: code blob for this function
@lexeme: the function lexeme, as written in script
==================================================================
*/
typedef struct k_compiler_function_t {
    const u8 *blob_start;
    u8 *blob_walking;
    const u8 *blob_end;

    k_code_blob_t *blob;
    K_FUNCTION_TYPE type;
    K_TOKEN_TYPE return_type;
} k_compiler_function_t ;

/*
==================================================================
value type used for compilation and emitting byte code
@type: type of value
@lexeme: the original identifier (if any) for this value. 
@scope: the scope/depth of this value
union --------------------
@r_val: floating point value
@r_val: integer value
@b_val: boolean value
@s_val: string value
@f_val: function value
-------------------------
@ptr: ptr to the string
@character: single character type
@len: string len
==================================================================
*/
typedef struct k_value_t {
    K_VALUE_TYPE type;
    k_token_string_t lexeme;
    u8 scope;
    union {
        r64 r_val;
        boolean b_val;
        u8 e_val;
        k_value_string_t s_val;
        k_compiler_function_t f_val;
    };
} k_value_t;


#endif // KLANG_COMPILER_TYPES_H
