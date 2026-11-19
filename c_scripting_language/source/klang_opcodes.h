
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
#ifndef KLANG_OPCODES_H
#define KLANG_OPCODES_H

/*
==================================================================
language specific op codes, compiled from language 
and run in vm/interpreter
==================================================================
*/
typedef enum K_OP_CODE {
	K_OP_UNKNOWN,
	
	K_OP_ADD,
	K_OP_SUB,
	K_OP_MUL,
	K_OP_DIV,
	K_OP_INCREMENT,
	K_OP_DECREMENT,

	K_OP_NEGATIVE,
	K_OP_EQ,
	K_OP_LESS,
	K_OP_GREATER,
	K_OP_MOD,
	K_OP_NOT,

	K_OP_NUM,
	K_OP_ARRAY,
	K_OP_STRING,
	K_OP_CALL,

	K_OP_IMPLEMENT,

	K_OP_TRUE,
	K_OP_FALSE,
	K_OP_PRINT,

	K_OP_LITERAL, // (4, "test", 1.25, etc) defines literal
	K_OP_DEFINE,  // (x, my_var, etc)		defines ident
	K_OP_GET,     // (= x, = my_var, etc)	gets ident value
	K_OP_SET,     // (x =, my_var =, etc)   sets ident value

	K_OP_DECLARE_FUNCTION,

	K_OP_POP,

	K_OP_JUMP_IF_FALSE,
	K_OP_JUMP,
	K_OP_LOOP,

	K_OP_RETURN_DEFAULT_TRUE,
	K_OP_RETURN_DEFAULT_FALSE,

	K_OP_RETURN,
	K_OP_NULL,

	K_OP_EOF = 254,
} K_OP_CODE;

/*
==================================================================
utility to get string version of any of the op codes
==================================================================
*/
extern const char *k_opcodes_to_str(u8 op);


#endif // KLANG_OPCODES_H