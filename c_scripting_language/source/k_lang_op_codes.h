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

#if !defined(_K_LANG_OP_CODES_H_)
#define _K_LANG_OP_CODES_H_

#include "k_lang_platform_flags.h"

/*
==================================================================
user language op codes (language feature op codes) for lexing
==================================================================
*/
typedef u8 K_LANG_USER_OP_CODE;
enum {
	K_LANG_USER_OP_CODE_NONE,				// uninitialized
	K_LANG_USER_OP_CODE_ADD,				// +
	K_LANG_USER_OP_CODE_SUB,				// -
	K_LANG_USER_OP_CODE_MUL,				// *
	K_LANG_USER_OP_CODE_DIV,				// /
	K_LANG_USER_OP_CODE_INC,				// ++
	K_LANG_USER_OP_CODE_DEC,				// --
	K_LANG_USER_OP_CODE_MOD,				// %
	K_LANG_USER_OP_CODE_EQ,					// =
	K_LANG_USER_OP_CODE_EQ_EQ,				// ==
	K_LANG_USER_OP_CODE_NOT_EQ,				// !=
	K_LANG_USER_OP_CODE_AND,				// &&
	K_LANG_USER_OP_CODE_OR,					// ||
	K_LANG_USER_OP_CODE_GREATER,			// >
	K_LANG_USER_OP_CODE_LESS,				// <
	K_LANG_USER_OP_CODE_GREATER_EQ,			// >=
	K_LANG_USER_OP_CODE_LESS_EQ,			// <=
	K_LANG_USER_OP_CODE_NOT,				// !
	K_LANG_USER_OP_CODE_ADD_EQ,				// +=
	K_LANG_USER_OP_CODE_SUB_EQ,				// -=
	K_LANG_USER_OP_CODE_MUL_EQ,				// *=
	K_LANG_USER_OP_CODE_DIV_EQ,				// /=
	K_LANG_USER_OP_CODE_LEFT_SHIFT,			// <<
	K_LANG_USER_OP_CODE_RIGHT_SHIFT,		// >>

	K_LANG_USER_OP_CODE_COUNT,			// count
};

/*
==================================================================
language specific op codes, compiled from language and run in vm/interpreter
==================================================================
*/
typedef enum K_LANG_OP_CODE {
	K_LANG_OP_UNKNOWN,
	K_LANG_OP_CONSTANT,
	K_LANG_OP_ADD,
	K_LANG_OP_SUB,
	K_LANG_OP_MUL,
	K_LANG_OP_DIV,
	K_LANG_OP_NEGATIVE,
	K_LANG_OP_TRUE,
	K_LANG_OP_FALSE,
	K_LANG_OP_EQ,
	K_LANG_OP_LESS,
	K_LANG_OP_GREATER,
	K_LANG_OP_PRINT,
	K_LANG_OP_NOT,
	K_LANG_OP_NULL,
	K_LANG_OP_DEFINE_GLOBAL,

	K_LANG_OP_CALL_0,
	K_LANG_OP_CALL_1,
	K_LANG_OP_CALL_2,
	K_LANG_OP_CALL_3,
	K_LANG_OP_CALL_4,
	K_LANG_OP_CALL_5,
	K_LANG_OP_CALL_6,
	K_LANG_OP_CALL_7,
	K_LANG_OP_CALL_8,

	K_LANG_OP_GET_LOCAL,
	K_LANG_OP_SET_LOCAL,

	K_LANG_OP_GET_UPVALUE,
	K_LANG_OP_SET_UPVALUE,

	K_LANG_OP_GET_GLOBAL,
	K_LANG_OP_SET_GLOBAL,

	K_LANG_OP_POP,

	K_LANG_OP_RETURN,
} K_LANG_OP_CODE;

#endif

