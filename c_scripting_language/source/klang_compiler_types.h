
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
fwd declare
==================================================================
*/
typedef struct k_code_blob_t k_code_blob_t;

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
    K_TOKEN_VALUE_TYPE type;
    k_token_string_t lexeme;
    u8 scope;
    union {
        r64 r_val;
        boolean b_val;
        u8 e_val;
        k_value_string_t s_val;
        const void *p_val;
    };
} k_value_t;

/*
==================================================================
describes a usable range of pointers for instructions (u8) byte ops
these pointers dont really matter to any sort of operation and
they _can_ get updated recursively. 

as an example, for instructions

a blob is pushed, has a start and end. at first blob doesnt care about end
blob is active in compiler until next push or pop is called. when that happens,
depending on the link between the blobs, end could be updated. i cant
think of a reason (as of writing thing) that start would need to change

in the case of something like, the blobs push/pop would look like:

script:
push ->
x = 0
y = 0
z = 0;
push--------->
func a() {
print "hi";
}
<--------- pop
func()
<---- pop

so as the func a() compilation ends, the global scope of this script
continues from that point. the call ends up being its own blob, that 
can execute in its own.

@start: start of usable memory
@end: end of usable memory
==================================================================
*/
typedef struct k_compiler_instruction_range_t {
    const u8 *start;
    const u8 *end;
} k_compiler_instruction_range_t;

/*
==================================================================
[EXAMPLE ABOVE]
describes a usable range of pointers for values (like variables)
@start: start of usable memory
@end: end of usable memory
==================================================================
*/
typedef struct k_compiler_value_range_t {
    const k_value_t *start;
    const k_value_t *end;
} k_compiler_value_range_t;

/*
==================================================================
[EXAMPLE ABOVE]
describes a usable range of pointers for tokens, from parsing
@start: start of usable memory
@end: end of usable memory
==================================================================
*/
typedef struct k_compiler_token_range_t {
    const k_token_t *start;
    const k_token_t *end;
} k_compiler_token_range_t;

/*
==================================================================
a range of instructions and values that can be executed on
this object is the bridge between data compiled and data executed on
(compiler -> interpreter)
@instructions: arr of instructions this blob has access to
@values: arr of values this blob has access to
@implements: string of the script name of this blobs origin
@last: last code blob, used for keeping track of scope
==================================================================
*/
struct k_code_blob_t {
    k_lang_array_handle_t *instructions; // u8*
    k_lang_array_handle_t *values;       // k_value_t

    k_token_string_t ident;
};

/*
==================================================================
used to pair and store / alter variables being interpreted
@ident: name of variable
@value: value/type of varaible
==================================================================
*/
typedef struct k_ident_value_t {
    k_token_string_t ident;
    k_value_t value;
} k_ident_value_t;

#endif // KLANG_COMPILER_TYPES_H
