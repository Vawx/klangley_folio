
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

void k_debug_print_value(const k_value_t *val);

static u8 k_compiler_simple_instruction(const char *name, k_code_blob_t *blob, u32 offset) {
	u8 *instruction = k_lang_array_at(blob->instructions, offset);
	printf("<op:%s>\n", name);
	return offset + 1;
}

static u8 k_compiler_function_declare(const char *name, k_code_blob_t *blob, u32 offset) {
	u8 *instruction = k_lang_array_at(blob->instructions, offset);
	printf("<op:%s>\n", name);
	return offset + 2;
}

static u8 k_compiler_return_type_instruction(const char *name, k_code_blob_t *blob, u32 offset) {
	u8 *return_type = k_lang_array_at(blob->instructions, offset + 1);
	u8 *value_idx = k_lang_array_at(blob->instructions, offset + 2);

	k_value_t *value = k_lang_array_at(blob->variables, *return_type);

	printf("<op:%s> <id:%d> <value %d>\n", name, *return_type, value->type);
	return offset + 2;
}

static u8 k_compiler_define_function_instruction(const char *name, k_code_blob_t *blob, u32 offset) {
	u8 *instruction = k_lang_array_at(blob->instructions, offset + 1);
	const k_value_t *constant_val = k_lang_array_at(blob->variables, *instruction);
	printf("<op:%s> <lexeme:%s> <id:%d> <value '", name, constant_val->lexeme.ptr, *instruction, constant_val->f_val.type);
	k_debug_print_value(constant_val);
	printf(">'\n");

	instruction = k_lang_array_at(blob->instructions, offset + 2);
	return offset + 5;
}

static u8 k_compiler_function_type_instruction(const char *name, k_code_blob_t *blob, u32 offset) {
	u8 *instruction = k_lang_array_at(blob->instructions, offset + 1);
	const k_value_t *constant_val = k_lang_array_at(blob->variables, *instruction);
	printf("<op:%s> <lexeme:%s> <id:%d> <value '", name, constant_val->lexeme.ptr, *instruction);
	k_debug_print_value(constant_val);
	printf(">'\n");
	return offset + 2;
}

static u8 k_compiler_jump_instruction(const char *name, s32 sign, k_code_blob_t *blob, u32 offset) {
	u8 *instruction = k_lang_array_at(blob->instructions, offset + 1);
	u8 *instruction_next = k_lang_array_at(blob->instructions, offset + 2);

	u16 jump = (u16)*instruction << 8;
	jump |= *instruction_next;
	printf("%s %d -> %d\n", name, offset, offset + 3 + sign * jump);
	return offset + 3;
}

static u8 k_compiler_simple_instruction_n(const char *name, s32 n, u32 offset) {
	printf("<op: %s n: %d>\n", name, n);
	return offset + 1;
}

static u32 k_compiler_constant_instruction(const char *name, k_code_blob_t *blob, u32 offset) {
	const u8 *constant = k_lang_array_at(blob->instructions, offset + 1);
	const k_value_t *constant_val = k_lang_array_at(blob->variables, *constant);
	const k_value_t *last = constant_val - 1;

	printf("<op:%s> <lexeme:%s> <id:%d> <value '", name, last->lexeme.ptr, *constant);
	k_debug_print_value(constant_val);
	printf(">'\n");
	return offset + 2;
}

static u32 k_compiler_byte_instruction(const char *name, k_code_blob_t *blob, u32 offset) {
	u8 *slot = k_lang_array_at(blob->instructions, offset + 1);
	printf("%s %d\n", name, *slot);
	return offset + 2;
}

u32 k_compiler_dissassemble_instruction(k_code_blob_t *blob, u32 offset) {
	const u8 *instruction = k_lang_array_at(blob->instructions, offset);
	switch(*instruction) {
		case K_OP_RETURN:			{ return k_compiler_simple_instruction("OP_RETURN", blob, offset); };
		case K_OP_CONSTANT_VALUE:	{ return k_compiler_constant_instruction("OP_CONSTANT", blob, offset); };
		case K_OP_NEGATIVE:			{ return k_compiler_simple_instruction("OP_NEGATIVE", blob, offset); };
		case K_OP_ADD:				{ return k_compiler_simple_instruction("OP_ADD", blob, offset); };
		case K_OP_SUB:				{ return k_compiler_simple_instruction("OP_SUB", blob, offset); };
		case K_OP_MUL:				{ return k_compiler_simple_instruction("OP_MUL", blob, offset); };
		case K_OP_DIV:				{ return k_compiler_simple_instruction("OP_DIV", blob, offset); };
		case K_OP_TRUE:				{ return k_compiler_simple_instruction("OP_TRUE", blob, offset); };
		case K_OP_FALSE:			{ return k_compiler_simple_instruction("OP_FALSE", blob, offset); };
		case K_OP_PRINT:			{ return k_compiler_simple_instruction("OP_PRINT", blob, offset); };
		case K_OP_NULL:				{ return k_compiler_simple_instruction("OP_NULL", blob, offset); };
		case K_OP_NOT:				{ return k_compiler_simple_instruction("OP_NOT", blob, offset); };
		case K_OP_DEFINE_VALUE:		{ return k_compiler_constant_instruction("OP_DEFINE_VALUE", blob, offset); };
		case K_OP_GET_VALUE:		{ return k_compiler_constant_instruction("OP_GET_GLOBAL", blob, offset); };
		case K_OP_SET_VALUE:		{ return k_compiler_constant_instruction("OP_SET_GLOBAL", blob, offset); };
		case K_OP_POP:				{ return k_compiler_simple_instruction("OP_POP", blob, offset); };
		case K_OP_EQ:				{ return k_compiler_simple_instruction("OP_EQ_EQ", blob, offset); };
		case K_OP_GREATER:			{ return k_compiler_simple_instruction("OP_GREATER", blob, offset); };
		case K_OP_LESS:				{ return k_compiler_simple_instruction("OP_LESS", blob, offset); };
		case K_OP_JUMP_IF_FALSE:	{ return k_compiler_jump_instruction("OP_JUMP_IF_FALSE", 1, blob, offset); };
		case K_OP_JUMP:				{ return k_compiler_jump_instruction("OP_JUMP", 1, blob, offset); };
		case K_OP_INCREMENT:		{ return k_compiler_simple_instruction("OP_INCREMENT", blob, offset); };
		case K_OP_DECREMENT:		{ return k_compiler_simple_instruction("OP_DECREMENT", blob, offset); };
		case K_OP_LOOP:				{ return k_compiler_jump_instruction("OP_LOOP", -1, blob, offset); }
		case K_OP_SET_RETURN_TYPE:  { return k_compiler_return_type_instruction("OP_SET_RETURN_TYPE", blob, offset); };
		case K_OP_FUNCTION:			{ return k_compiler_function_type_instruction("OP_FUNCTION", blob, offset); };
		case K_OP_DECLARE_FUNCTION_FINISHED:	{ return k_compiler_define_function_instruction("OP_DECLARE_FUNCTION_FINISHED", blob, offset); }
		case K_OP_DECLARE_FUNCTION:	{ return k_compiler_function_declare("OP_DECLARE_FUNCTION", blob, offset); }
		case K_OP_CALL_0:			{
		case K_OP_CALL_1:
		case K_OP_CALL_2:
		case K_OP_CALL_3:
		case K_OP_CALL_4:
		case K_OP_CALL_5:
		case K_OP_CALL_6:
		case K_OP_CALL_7:
		case K_OP_CALL_8:			 return k_compiler_byte_instruction("OP_CALL",blob, offset); };
		default: {
			
			return offset + 1;	
		}
	}
	return K_OP_UNKNOWN;
}

void k_compiler_dissassemble_code_blob(k_code_blob_t *blob, const char *name) {
	printf("== %s ==\n", name);
	for(u32 i = 0; i < k_lang_array_count(blob->instructions);) {
		i = k_compiler_dissassemble_instruction(blob, i);
		if(i == K_OP_UNKNOWN) {
			__debugbreak(); // invalid instruction
		}
	}
}

void k_debug_print_value(const k_value_t *val) {
	switch(val->type) {
		case K_VALUE_TYPE_NUMBER: {
			printf("%.6f", val->r_val);
		} break;
		case K_VALUE_TYPE_STRING: {
			printf("%s", val->s_val.ptr);
		} break;
		case K_VALUE_TYPE_ARRAY: {
			printf("this is where arrays should be printed\n");
		} break;
		case K_VALUE_TYPE_BOOLEAN: {
			printf("%s", val->b_val ? "true" : "false");
		} break;
		case K_VALUE_TYPE_NULL: {
			printf("NULL");
		} break;		
		case K_VALUE_TYPE_FUNCTION: {
		} break;
		case K_VALUE_TYPE_IDENTIFIER: {
			printf("%s", val->lexeme.ptr);
		} break;
	}
}
