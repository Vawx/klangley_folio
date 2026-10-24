/* 
==============================================================================================================
written by kyle langley in 2026 as a portfolio piece. 

notible mentions:

this work is a culmination of a few different learning resources / instruction and therefore will resemble 
specific areas of other source material and folder structure.

Creating a C Compiler From Scratch: https://dragonzap.com/course/creating-a-c-compiler-from-scratch
Modern Compiler Implementation in C: https://www.amazon.com/dp/052158390X?psc=1&ref=ppx_pop_dt_b_product_details
Build Your Own Programming Language: A programmer's guide to designing compilers, interpreters, and DSLs for solving modern computing problems:
https://www.amazon.com/dp/1800204809?ref_=ppx_hzsearch_conn_dt_b_fed_asin_title_3

No "AI", "Agent" or other generative large-language models was used in any part of this code base
==============================================================================================================
*/

#include "c_compiler.h"
#include "c_array.h"
#include "c_file_buffer.h"

#define C_COMPILER_PRIMTIIVE_TYPES_TOTAL 7
const char *c_compiler_token_primitive_types[C_COMPILER_PRIMTIIVE_TYPES_TOTAL] = {"void", "char", "short", "s32", "long", "float", "double"};

boolean c_compiler_token_is_identifier(c_compiler_token_t *token) {
	return token && token->type == C_COMPILER_TOKEN_TYPE_IDENTIFIER;
}

boolean c_compiler_token_is_keyword(c_compiler_token_t *token, const char *value) {
	return token && token->type == C_COMPILER_TOKEN_TYPE_KEYWORD && C_COMPILER_STRING_EQUAL(token->s_val, value);
}

boolean c_compiler_token_is_symbol(c_compiler_token_t *token, char c) {
	return token && token->type == C_COMPILER_TOKEN_TYPE_SYMBOL && token->c_val == c;
}

boolean c_compiler_token_is_operator(c_compiler_token_t *token, const char *val) {
	return token && token->type == C_COMPILER_TOKEN_TYPE_OPERATOR && C_COMPILER_STRING_EQUAL(token->s_val, val);
}

boolean c_compiler_is_operator_token(c_compiler_token_t *token) {
	return token && token->type == C_COMPILER_TOKEN_TYPE_OPERATOR;
}

boolean c_compiler_token_is_nl_or_comment_or_newline_seperator(c_compiler_token_t *token) {
	if(!token)
		return c_false;

	return token->type == C_COMPILER_TOKEN_TYPE_NEWLINE || token->type == C_COMPILER_TOKEN_TYPE_COMMENT || c_compiler_token_is_symbol(token, '\\');
}

boolean c_compiler_token_is_primitive_keyword(c_compiler_token_t *token) {
	if(!token) { return c_false; }
	if(token->type != C_COMPILER_TOKEN_TYPE_KEYWORD) { return c_false; }

	for(s32 i = 0; i < C_COMPILER_PRIMTIIVE_TYPES_TOTAL; ++i) {
		if(C_COMPILER_STRING_EQUAL(c_compiler_token_primitive_types[i], token->s_val))
			return c_true;
	}

	return c_false;
}

void c_compiler_tokens_join_buffer_write_token(c_source_file_buffer_t *fmt_buf, c_compiler_token_t *token) {
	switch(token->type) {
		case C_COMPILER_TOKEN_TYPE_IDENTIFIER:
		case C_COMPILER_TOKEN_TYPE_OPERATOR:
		case C_COMPILER_TOKEN_TYPE_KEYWORD: {
			c_source_file_buffer_printf(fmt_buf, "%s", token->s_val);
		} break;
		case C_COMPILER_TOKEN_TYPE_STRING: {
			c_source_file_buffer_printf(fmt_buf, "\"%s\"", token->s_val);
		} break;
		case C_COMPILER_TOKEN_TYPE_NUMBER: {
			c_source_file_buffer_printf(fmt_buf, "%lld", token->ll_num);
		} break;
		case C_COMPILER_TOKEN_TYPE_NEWLINE: {
			c_source_file_buffer_printf(fmt_buf, "\n");
		} break;
		case C_COMPILER_TOKEN_TYPE_SYMBOL: {
			c_source_file_buffer_printf(fmt_buf, "%c", token->c_val);
		} break;
		default: {
			c_assert("invalid token");
		}
	}
}

c_array_t *c_compiler_tokens_join_array(struct compile_process *compiler, c_array_t *token_vec) {
	c_source_file_buffer_t *buf = c_source_file_buffer_create();
	c_array_set_peek_pointer(token_vec, 0);
	c_compiler_token_t *token = c_array_peek(token_vec);
	while(token) {
		c_compiler_tokens_join_buffer_write_token(buf, token);
		token = c_array_peek(token_vec);
	}

	c_compiler_lexical_process_t *lex_process = c_compiler_lexical_tokens_build_for_string(compiler, c_source_file_buffer_ptr(buf));
	c_assert(lex_process);
	return lex_process->tokens;
}