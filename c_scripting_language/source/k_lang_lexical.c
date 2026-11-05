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

/* 
a note on grammars:
	any one alphabetical character:		token
	group of characters (string):		expression

	and for expressions:
		literal:	 number, string, boolean, array, or void
		unary:		 ! as a logical 'not' and '-' to negate number
		binary:		 arithmetic (+, -, *, etc) and logical operators (==, !=, etc)
		parentheses: a pair of one left and one right parentheses with an expression in the middle: (x + 4)
		brackets:	 a pair of one left and one right backet with literals between them: [x, y, z] : [1, 2.25, 3] : [true, true, false] : ["yes", "no"] : etc
*/

#include "k_lang_lexical_types.h"
#include "k_lang_file.h"
#include "k_lang_array.h"

#include <stdio.h>
#include <string.h>

#define K_LANG_EOF -1

/*
==================================================================
enum for precedence order(ing)
==================================================================
*/
typedef u8 K_LANG_PRECIDENCE_ORDER;
enum {
	K_LANG_PRECEDENCE_ORDER_LOWEST = 1,
	K_LANG_PRECEDENCE_ORDER_ASSIGN, 
	K_LANG_PRECEDENCE_ORDER_LOGICAL_OR,
	K_LANG_PRECEDENCE_ORDER_LOGICAL_AND,
	K_LANG_PRECEDENCE_ORDER_EQUALS,
	K_LANG_PRECEDENCE_ORDER_LESS_GREATER,
	K_LANG_PRECEDENCE_ORDER_SUM,
	K_LANG_PRECEDENCE_ORDER_PRODUCT,
	K_LANG_PRECEDENCE_ORDER_PREFIX,
	K_LANG_PRECEDENCE_ORDER_CALL,
	K_LANG_PRECEDENCE_ORDER_INDEX,
	K_LANG_PRECEDENCE_ORDER_REMETER,
	K_LANG_PRECEDENCE_ORDER_PLUS_MINUS_ASSIGN,
} ;

/*
==================================================================
marco helper for parsing/lexing alphabetical characters
==================================================================
*/
#define K_LANG_ALPHABET_CASES \
case K_LANG_CHARACTER_A:	\
case K_LANG_CHARACTER_B:	\
case K_LANG_CHARACTER_C:	\
case K_LANG_CHARACTER_D:	\
case K_LANG_CHARACTER_E:	\
case K_LANG_CHARACTER_F:	\
case K_LANG_CHARACTER_G:	\
case K_LANG_CHARACTER_H:	\
case K_LANG_CHARACTER_I:	\
case K_LANG_CHARACTER_J:	\
case K_LANG_CHARACTER_K:	\
case K_LANG_CHARACTER_L:	\
case K_LANG_CHARACTER_M:	\
case K_LANG_CHARACTER_N:	\
case K_LANG_CHARACTER_O:	\
case K_LANG_CHARACTER_P:	\
case K_LANG_CHARACTER_Q:	\
case K_LANG_CHARACTER_R:	\
case K_LANG_CHARACTER_S:	\
case K_LANG_CHARACTER_T:	\
case K_LANG_CHARACTER_U:	\
case K_LANG_CHARACTER_V:	\
case K_LANG_CHARACTER_W:	\
case K_LANG_CHARACTER_X:	\
case K_LANG_CHARACTER_Y:	\
case K_LANG_CHARACTER_Z:    \
case K_LANG_CHARACTER_UNDER_SCORE // impoortant that this last case doenst have a ':'. allows for inline case(es) like: K_LANG_ALPHABET_CASES: {

/*
==================================================================
pairs a keyword with its token type
==================================================================
*/
typedef struct k_lang_lexical_internal_keyword_pair_t {
	const char *ptr;
	const K_LANG_LEXICAL_TOKEN_TYPE type;
} k_lang_lexical_internal_keyword_pair_t;

/*
==================================================================
array of keywords to look for. if this is updated, update K_LANG_LEXICAL_KEYWORD_COUNT
==================================================================
*/
#define K_LANG_LEXICAL_KEYWORD_COUNT 28
static const k_lang_lexical_internal_keyword_pair_t k_lang_lexical_internal_keywords[K_LANG_LEXICAL_KEYWORD_COUNT] = {
	{K_LANG_KEYWORD_FUNCTION, K_LANG_LEXICAL_TOKEN_TYPE_FUNCTION},
	{K_LANG_KEYWORD_INTEGER, K_LANG_LEXICAL_TOKEN_TYPE_INTEGER},
	{K_LANG_KEYWORD_FLOATING, K_LANG_LEXICAL_TOKEN_TYPE_FLOAT},
	{K_LANG_KEYWORD_STRING, K_LANG_LEXICAL_TOKEN_TYPE_STRING},
	{K_LANG_KEYWORD_ARRAY, K_LANG_LEXICAL_TOKEN_TYPE_ARRAY},
	{K_LANG_KEYWORD_ENUM, K_LANG_LEXICAL_TOKEN_TYPE_ENUM},
	{K_LANG_KEYWORD_FOREACH, K_LANG_LEXICAL_TOKEN_TYPE_FOREACH},
	{K_LANG_KEYWORD_FOR, K_LANG_LEXICAL_TOKEN_TYPE_FOR},
	{K_LANG_KEYWORD_IF, K_LANG_LEXICAL_TOKEN_TYPE_IF},
	{K_LANG_KEYWORD_ELSE, K_LANG_LEXICAL_TOKEN_TYPE_ELSE},
	{K_LANG_KEYWORD_ELSE_IF, K_LANG_LEXICAL_TOKEN_TYPE_ELSE_IF},
	{K_LANG_KEYWORD_STRUCT, K_LANG_LEXICAL_TOKEN_TYPE_STRUCT},
	{K_LANG_KEYWORD_VOID, K_LANG_LEXICAL_TOKEN_TYPE_VOID},
	{K_LANG_KEYWORD_RETURN, K_LANG_LEXICAL_TOKEN_TYPE_RETURN},
	{K_LANG_KEYWORD_BREAK, K_LANG_LEXICAL_TOKEN_TYPE_BREAK},
	{K_LANG_KEYWORD_CONTINUE, K_LANG_LEXICAL_TOKEN_TYPE_CONTINUE},
	{K_LANG_KEYWORD_LOCAL, K_LANG_LEXICAL_TOKEN_TYPE_LOCAL},
	{K_LANG_KEYWORD_CONST, K_LANG_LEXICAL_TOKEN_TYPE_CONST},
	{K_LANG_KEYWORD_NATIVE, K_LANG_LEXICAL_TOKEN_TYPE_NATIVE},
	{K_LANG_KEYWORD_GLOBAL, K_LANG_LEXICAL_TOKEN_TYPE_GLOBAL},
	{K_LANG_KEYWORD_IMPLEMENT, K_LANG_LEXICAL_TOKEN_TYPE_IMPLEMENT},
	{K_LANG_KEYWORD_INSERT, K_LANG_LEXICAL_TOKEN_TYPE_INSERT},
	{K_LANG_KEYWORD_STATIC, K_LANG_LEXICAL_TOKEN_TYPE_STATIC},
	{K_LANG_KEYWORD_TRUE, K_LANG_LEXICAL_TOKEN_TYPE_TRUE},
	{K_LANG_KEYWORD_FALSE, K_LANG_LEXICAL_TOKEN_TYPE_FALSE},
	{K_LANG_KEYWORD_PRINT, K_LANG_LEXICAL_TOKEN_TYPE_PRINT},
	{K_LANG_KEYWORD_VARIABLE, K_LANG_LEXICAL_TOKEN_TYPE_VARIABLE},
	{K_LANG_KEYWORD_NULL, K_LANG_LEXICAL_TOKEN_TYPE_NULL},
};

/*
==================================================================
this represents 32 [arbitrary] 'active' parsers at once. since parsers are transient
these can and _might_ be reused if more than 32 script objects are 
parsed in the same lexical process.
==================================================================
*/
#define K_LANG_LEXICAL_INTERNAL_MAX_PARSER_OBJECTS 32

/*
==================================================================
this represents 32 [arbitrary] 'active' parsers at once. since parsers are transient
these can and are reused if more than 32 script objects are 
parsed in the same lexical process.
==================================================================
*/
static k_lang_parser_t k_lang_lexical_internal_parser_objects[K_LANG_LEXICAL_INTERNAL_MAX_PARSER_OBJECTS];

static k_lang_parser_t *k_lang_lexical_internal_new_parser() {
	static u8 current_parser_object_idx = 0;
	static k_lang_parser_t *result = NULL;
	result = &k_lang_lexical_internal_parser_objects[current_parser_object_idx];
	if(++current_parser_object_idx >= K_LANG_LEXICAL_INTERNAL_MAX_PARSER_OBJECTS) {
		__debugbreak(); // add reuse for object overflow. manage "active" parsers
	}
	return result;
}

static boolean k_lang_lexical_internal_is_digit(const char c) {
	if(c >= '0' && c <= '9') {
		return k_true;
	}
	return k_false;
}

static boolean k_lang_lexical_internal_is_upper_case_character(const char c) {
	return (c >= 'A' && c <= 'Z') ? k_true : k_false;
}

static boolean k_lang_lexical_internal_is_lower_case_character(const char c) {
	return (c >= 'a' && c <= 'z') ? k_true : k_false;
}

static boolean k_lang_lexical_internal_is_keyword_or_symbol_letter(char c) {
	return (k_lang_lexical_internal_is_upper_case_character(c) || k_lang_lexical_internal_is_lower_case_character(c)) || c == '_';
}

static boolean k_lang_lexical_internal_is_character_terminator(char c) {
	return c == '\n' || c == '\r' || c == '\t' || c == '\v';
}

static const char k_lang_lexical_internal_next_character(k_lang_parser_t *parser) {
	if(parser->src_current > parser->src_end) {
		return K_LANG_EOF;
	}
	const char r = (const char)*parser->src_current;
	++parser->src_current;
	return r;
}

static const k_lang_token_t *k_lang_lexical_next_token(k_lang_parser_t *parser) {
	if(parser->tok_current > parser->tok_end) {
		// end of tokens
		return NULL;
	}
	
	const k_lang_token_t *result = parser->tok_current;
	++parser->tok_current;
	return result;
}

static r64 k_lang_lexical_string_to_float(const char *str, u32 len) {
	r64 result = 0.f;
	r64 factor = 1;
	if (*str == '-') {
		++str;
		factor = -1;
	};

	for (s32 point_seen = 0; *str; ++str) {
		if (*str == '.') {
			point_seen = 1; 
			continue;
		};
		s32 rem = *str - '0';
		if (rem>= 0 && rem <= 9){
			if (point_seen) factor /= 10.f;
			result = result * 10.f + (r32)rem;
		};
	};
	return result * factor;
};

boolean k_lang_lexical_expected_token(const k_lang_token_lexeme_t *tok_lexeme, const k_lang_token_lexeme_t *expected_lexeme) {
	if(tok_lexeme->is_long == k_true && expected_lexeme->is_long == k_true) {
		return strcmp(tok_lexeme->ptr, expected_lexeme->ptr) == 0 ? k_true : k_false;
	}

	if(tok_lexeme->is_long == k_false && expected_lexeme->is_long == k_false) {
		return tok_lexeme->single == expected_lexeme->single ? k_true : k_false;
	}
	return k_false;
}

static k_lang_token_t *k_lang_lexical_internal_token_op(k_lang_token_t *token, k_lang_parser_t *parser, const char op) {

	// is the next character is '=' or matching the same op '++' '--' '<<' etc
	const boolean operator_lexeme_is_long = (*parser->src_current == K_LANG_OPERATOR_EQ || parser->src_current == op);

	switch(op) {
		case K_LANG_OPERATOR_ADD: {
			token->type = operator_lexeme_is_long ? K_LANG_LEXICAL_TOKEN_TYPE_ADD_EQ : K_LANG_LEXICAL_TOKEN_TYPE_ADD;
		} break;
		case K_LANG_OPERATOR_SUB: {
			token->type = operator_lexeme_is_long ? K_LANG_LEXICAL_TOKEN_TYPE_SUB_EQ : K_LANG_LEXICAL_TOKEN_TYPE_SUB;
		} break;
		case K_LANG_OPERATOR_DIV: {
			token->type = operator_lexeme_is_long ? K_LANG_LEXICAL_TOKEN_TYPE_DIV_EQ : K_LANG_LEXICAL_TOKEN_TYPE_DIV;
		} break;
		case K_LANG_OPERATOR_MUL: {
			token->type = operator_lexeme_is_long ? K_LANG_LEXICAL_TOKEN_TYPE_MUL_EQ : K_LANG_LEXICAL_TOKEN_TYPE_MUL;
		} break;
		case K_LANG_OPERATOR_GREATER: {
			token->type = operator_lexeme_is_long ? K_LANG_LEXICAL_TOKEN_TYPE_GREATER_EQ : K_LANG_LEXICAL_TOKEN_TYPE_GREATER;
		} break;
		case K_LANG_OPERATOR_LESS: {
			token->type = operator_lexeme_is_long ? K_LANG_LEXICAL_TOKEN_TYPE_LESS_EQ : K_LANG_LEXICAL_TOKEN_TYPE_LESS;
		} break;
		case K_LANG_OPERATOR_NOT: {
			token->type = operator_lexeme_is_long ? K_LANG_LEXICAL_TOKEN_TYPE_NOT_EQ : K_LANG_LEXICAL_TOKEN_TYPE_NOT;
		} break;
		case K_LANG_OPERATOR_EQ: {
			token->type = operator_lexeme_is_long ? K_LANG_LEXICAL_TOKEN_TYPE_EQ_EQ : K_LANG_LEXICAL_TOKEN_TYPE_EQ;
		} break;
	}

	if(operator_lexeme_is_long) {
		// advance extra as this lexeme op is > 1 characters
		++parser->src_current;
		token->lexeme.ptr = parser->src_current - 2;
	} else {
		char *single_lexeme_ptr = &token->lexeme.single;
		*single_lexeme_ptr = *(parser->src_current - 1);
	}

	k_lang_array_commit(parser->tokens, token);	
	return token;
}

static k_lang_token_t *k_lang_lexical_internal_token_single_lexeme(k_lang_token_t *token, k_lang_parser_t *parser, const char lexeme) {
	char *single_lexeme_ptr = &token->lexeme.single;
	*single_lexeme_ptr = *(parser->src_current - 1);
	token->c_val = lexeme;

	switch(lexeme) {
		case K_LANG_SYMBOL_LEFT_PARENTHESES: {
			token->type = K_LANG_LEXICAL_TOKEN_TYPE_LEFT_PARENTHESES;
		} break;
		case K_LANG_SYMBOL_RIGHT_PARENTHESES: {
			token->type = K_LANG_LEXICAL_TOKEN_TYPE_RIGHT_PARENTHESES;
		} break;
		case K_LANG_SYMBOL_LEFT_BRACKET: {
			token->type = K_LANG_LEXICAL_TOKEN_TYPE_LEFT_BRACKET;
		} break;
		case K_LANG_SYMBOL_RIGHT_BRACKET: {
			token->type = K_LANG_LEXICAL_TOKEN_TYPE_RIGHT_BRACKET;
		} break;
		case K_LANG_SYMBOL_LEFT_BRACE: {
			token->type = K_LANG_LEXICAL_TOKEN_TYPE_LEFT_BRACE;
		} break;
		case K_LANG_SYMBOL_RIGHT_BRACE:  {
			token->type = K_LANG_LEXICAL_TOKEN_TYPE_RIGHT_BRACE;
		} break;
		case K_LANG_SYMBOL_COMMA:  {
			token->type = K_LANG_LEXICAL_TOKEN_TYPE_COMMA;
		} break;
		case K_LANG_SYMBOL_SEMI_COLON: {
			token->type = K_LANG_LEXICAL_TOKEN_TYPE_SEMI_COLON;
			*(parser->src_current - 1) = '\0';
		} break;
		case K_LANG_SYMBOL_COLON: {
			token->type = K_LANG_LEXICAL_TOKEN_TYPE_COLON;
		} break;
	}

	k_lang_array_commit(parser->tokens, token);	
	return token;
}

static k_lang_token_t *k_lang_lexical_internal_token_alphabet(k_lang_token_t *token, k_lang_parser_t *parser, const char lexeme) {
	char *start_char_ptr = parser->src_current - 1;
	char *end_char_ptr = start_char_ptr;
	while(k_lang_lexical_internal_is_keyword_or_symbol_letter(*end_char_ptr) == k_true) {
		++end_char_ptr;
	}

	char t = *end_char_ptr;
	*end_char_ptr = '\0';
	if(end_char_ptr == start_char_ptr || end_char_ptr < start_char_ptr) {
		__debugbreak(); // either this string is 1 character or the end character is broke
	}

	const u16 char_ptr_len = end_char_ptr - start_char_ptr;
	
	// set default type as ident
	token->type = K_LANG_LEXICAL_TOKEN_TYPE_IDENT;

	boolean found_keyword = k_false;
	for(u8 i = 0; i < K_LANG_LEXICAL_KEYWORD_COUNT; ++i) {
		if(strcmp(start_char_ptr, k_lang_lexical_internal_keywords[i].ptr) == 0) {
			// found matching keyword, no longer ident.
			token->type = k_lang_lexical_internal_keywords[i].type;
			token->lexeme.ptr = k_lang_lexical_internal_keywords[i].ptr;
			token->lexeme.is_long = k_true;
			token->s_val = start_char_ptr;
			found_keyword = k_true;
			break;
		}
	}

	*end_char_ptr = t;

	if(found_keyword == k_false) {
		if(char_ptr_len == 1) {
			char *single_lexeme_ptr = &token->lexeme.single;
			*single_lexeme_ptr = *start_char_ptr;
		} else {
			token->lexeme.ptr = start_char_ptr;
			token->lexeme.is_long = k_true;
		}
	}

	// move src up to char ptr len 
	parser->src_current += char_ptr_len - 1;
	if(k_lang_lexical_internal_is_character_terminator(*parser->src_current) == k_true) {
		// if the next character is a terminator character, zero it		
		*parser->src_current++ = '\0';
	}


	k_lang_array_commit(parser->tokens, token);	

	return token;
}

static k_lang_token_t *k_lang_lexical_internal_token_eof(k_lang_token_t *token) {
	token->type = K_LANG_LEXICAL_TOKEN_TYPE_EOF;
	token->c_val = 0;
	return token;
}

static k_lang_token_t *k_lang_lexical_internal_token_number(k_lang_token_t *token, k_lang_parser_t *parser, const char lexeme) {
	char *num_start_ptr = parser->src_current - 1;
	char *num_ptr = num_start_ptr;
	boolean expected_floating_point = k_false;
	while(k_lang_lexical_internal_is_digit(*num_ptr) == k_true || *num_ptr == K_LANG_SYMBOL_PERIOD) {
		expected_floating_point = expected_floating_point == k_false ? *num_ptr == K_LANG_SYMBOL_PERIOD : expected_floating_point;
		++num_ptr;
	}
	
	if(k_lang_lexical_internal_is_keyword_or_symbol_letter(*num_ptr) == k_true) {
		__debugbreak(); // unknown character in floating point number
	}

	if(expected_floating_point == k_true) {
		token->type = K_LANG_LEXICAL_TOKEN_TYPE_FLOAT;
		token->f_val = k_lang_lexical_string_to_float(num_start_ptr, num_ptr - num_start_ptr);
		parser->src_current += (num_ptr - num_start_ptr) - 1;
	} else {
		token->type = K_LANG_LEXICAL_TOKEN_TYPE_INTEGER;
		token->i_val = lexeme - '0';

		char nc = k_lang_lexical_internal_next_character(parser);
		while(k_lang_lexical_internal_is_digit(nc) == k_true) {
			token->i_val *= 10;
			token->i_val += nc - '0';
			nc = k_lang_lexical_internal_next_character(parser);
		}

		--parser->src_current;
	}

	token->lexeme.is_long = expected_floating_point == k_true || token->i_val > 9;
	if(token->lexeme.is_long == k_true) {
		token->lexeme.ptr = num_start_ptr;
	} else {
		char *single_lexeme_ptr = &token->lexeme.single;
		*single_lexeme_ptr = *(num_start_ptr);
	}

	k_lang_array_commit(parser->tokens, token);
	return token;
}

static k_lang_token_t *k_lang_lexical_internal_token_string_const(k_lang_token_t *token, k_lang_parser_t *parser, const char lexeme) {
	char *string_start_ptr = parser->src_current;
	char *string_end_ptr = string_start_ptr;
	while(*string_end_ptr != K_LANG_SYMBOL_DOUBLE_QUOTE) {
		if(*string_end_ptr == '\n' || *string_end_ptr == '\r' || *string_end_ptr == '\t' || *string_end_ptr == '\v') {
			__debugbreak(); // string isnt closed
		}
		++string_end_ptr;
	}

	if(string_end_ptr == string_start_ptr) {
		__debugbreak(); // empty string not supported
	}

	// ignoring the quotes and relying on the type
	*string_end_ptr = '\0';

	token->type = K_LANG_LEXICAL_TOKEN_TYPE_STRING;
	token->s_val = string_start_ptr;

	const u32 string_len = string_end_ptr - string_start_ptr;
	if(string_len == 1) {
		char *single_lexeme_ptr = &token->lexeme.single;
		*single_lexeme_ptr = *(string_start_ptr);
	} else {
		token->lexeme.ptr = string_start_ptr;
	}

	k_lang_array_commit(parser->tokens, token);
	parser->src_current += string_len + 1;

	return token;
}

static k_lang_token_t *k_lang_lexical_internal_parser_implement(k_lang_token_t *token, k_lang_parser_t *parser, const char lexeme) {
	char *string_start_ptr = parser->src_current;
	char *string_end_ptr = string_start_ptr;
	while(*string_end_ptr != K_LANG_CHARACTER_SPACE) {
		if(k_lang_lexical_internal_is_character_terminator(*string_end_ptr) == k_true) {
			__debugbreak(); // implement has no name. it requires one that is at least 2 characters
		}
		++string_end_ptr;
	}
	
	u32 string_len = string_end_ptr - string_start_ptr;
	if(strncmp(string_start_ptr, K_LANG_KEYWORD_IMPLEMENT, string_len) != 0) {
		__debugbreak(); // all scripts must start with #implements script_name
	}

	// quit the loop at K_LANG_CHARACTER_SPACE, continue past it
	++string_end_ptr;

	token->type = K_LANG_LEXICAL_TOKEN_TYPE_IMPLEMENT;
	token->lexeme.ptr = string_start_ptr;

	// got the implement, get name
	string_start_ptr = string_end_ptr;
	while(k_lang_lexical_internal_is_character_terminator(*string_end_ptr) == k_false) {
		++string_end_ptr;
	}

	string_len = string_end_ptr - string_start_ptr;
	if(string_len <= 1) {
		__debugbreak(); // scripts implement must be at least 2 characters
	}

	// implements name
	token->s_val = string_start_ptr;
	
	// walk to the end of the name
	while(k_lang_lexical_internal_is_character_terminator(*parser->src_current) == k_false) {
		*parser->src_current++;
	}
	
	k_lang_array_commit(parser->tokens, token);
	return token;
}

static k_lang_token_t *k_lang_lexical_internal_link_tokens(k_lang_token_t *token, k_lang_token_t *last_token) {
	if(last_token == NULL) {
		last_token = token;
	} else {
		token->last = last_token;
		last_token->next = token;
		last_token = token;
	}
	return last_token;
}

const char *k_lang_lexical_keyword_str_from_token(const k_lang_token_t *token) {
	for(u8 i = 0; i < K_LANG_LEXICAL_KEYWORD_COUNT; ++i) {
		if(strcmp(token->lexeme.ptr, k_lang_lexical_internal_keywords[i].ptr) == 0) {
			return k_lang_lexical_internal_keywords[i].ptr;
		}
	}	
	__debugbreak(); // token must be of type keyword to get keyword from
	return NULL;
}

k_lang_parser_t *k_lang_lexical_begin(const k_lang_file_handle_t *src_file) {
	static k_lang_parser_t *parser = NULL;
	
	parser = k_lang_lexical_internal_new_parser();

	// the source code, plain text
	parser->source = k_lang_file_source_as_arr(src_file);
	parser->src_start = k_lang_array_ptr(parser->source);
	parser->src_current = parser->src_start;

	const u32 parser_src_len = k_lang_array_size_total(parser->source);
	parser->src_end = parser->src_start + (parser_src_len - 1);

	// tokens generated by the plain text. todo: figure out how to size this better
	parser->tokens = k_lang_array_create(kilobytes(8), sizeof(k_lang_token_t));
	
	// expressions generated by tokens. todo: figure out how to size this better
	parser->expressions = k_lang_array_create(kilobytes(8), sizeof(k_lang_expression_t));

	// start, current, and end for tokens is used _after_ text parsing and 
	// when tokens are being handled by the AST
	parser->tok_start = k_lang_array_ptr(parser->tokens);
	parser->tok_current = parser->tok_start;
	parser->tok_end = parser->tok_start + k_lang_array_size_total(parser->tokens);

	for(;;) {
		static k_lang_token_t *last_token = NULL;
		k_lang_token_t *token = k_lang_array_next(parser->tokens);
		if(token == NULL) {
			__debugbreak(); // out of tokens?
		}

		begin_loop:
		const char c = k_lang_lexical_internal_next_character(parser);
		switch(c) {
			case K_LANG_EOF: { 
				token = k_lang_lexical_internal_token_eof(token);
				return parser;
			} break;
			case ' ':
			case '\0':
			case '\n':
			case '\r':
			case '\t':
			case '\v': {
				// just continue if the character is anyone of these
				// re-starts with next cahracter in parser
				char *curr_char = parser->src_current - 1;
				if(*curr_char == c) {
					// the parser source is a _copy_ of the orignal loaded
					// file. because of this, knock out any lexemes that dont matter
					// so the tokens can use the same source pointers for thier lexeme
					// assignment: parser tokens point back into the parser source
					*curr_char = '\0';
				}
				goto begin_loop;
			} break;
			case K_LANG_NUMERIC_0:
			case K_LANG_NUMERIC_1:
			case K_LANG_NUMERIC_2:
			case K_LANG_NUMERIC_3:
			case K_LANG_NUMERIC_4:
			case K_LANG_NUMERIC_5:
			case K_LANG_NUMERIC_6:
			case K_LANG_NUMERIC_7:
			case K_LANG_NUMERIC_8:
			case K_LANG_NUMERIC_9: {
				token = k_lang_lexical_internal_token_number(token, parser, c);
			} break;
			case K_LANG_OPERATOR_ADD: 
			case K_LANG_OPERATOR_SUB: 
			case K_LANG_OPERATOR_DIV:
			case K_LANG_OPERATOR_MUL:
			case K_LANG_OPERATOR_GREATER:
			case K_LANG_OPERATOR_LESS: 
			case K_LANG_OPERATOR_NOT: 
			case K_LANG_OPERATOR_EQ: 
			case K_LANG_OPERATOR_MOD: {
				token = k_lang_lexical_internal_token_op(token, parser, c);
			} break;
			case K_LANG_SYMBOL_LEFT_PARENTHESES:
			case K_LANG_SYMBOL_RIGHT_PARENTHESES:
			case K_LANG_SYMBOL_LEFT_BRACKET:
			case K_LANG_SYMBOL_RIGHT_BRACKET:
			case K_LANG_SYMBOL_LEFT_BRACE:
			case K_LANG_SYMBOL_RIGHT_BRACE: 
			case K_LANG_SYMBOL_COMMA: 
			case K_LANG_SYMBOL_SEMI_COLON:
			case K_LANG_SYMBOL_COLON: {
				token = k_lang_lexical_internal_token_single_lexeme(token, parser, c);				
			} break;
			case K_LANG_SYMBOL_DOUBLE_QUOTE: {
				token = k_lang_lexical_internal_token_string_const(token, parser, c);
			} break;
			case K_LANG_SYMBOL_QUESTION: {
				// todo: lang feature for if
				// script_object?
				// return true if valid, false otherwise
				// if(script_object?) 
				// with no pointers, this is acceptable. i believe
			} break;		
			case K_LANG_SYMBOL_POUND: {
				token = k_lang_lexical_internal_parser_implement(token, parser, c);
			} break;
			K_LANG_ALPHABET_CASES: {				
				token = k_lang_lexical_internal_token_alphabet(token, parser, c);
			} break;
			default: {
				__debugbreak(); // unsupported character
			}
		}

		last_token = k_lang_lexical_internal_link_tokens(token, last_token);
	}

	return NULL;
}

k_lang_array_handle_t *k_lang_lexical_get_token_array_for(const k_lang_parser_t *parser) {
	if(parser != NULL && k_lang_array_ptr(parser->tokens) != NULL) {
		return parser->tokens;
	}
	return NULL;
}
