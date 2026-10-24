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
#include "c_assert.h"

#include <string.h>
#include <ctype.h>
#include <stdlib.h>

#define C_COMPILER_LEXICAL_GETC_IF(buffer, c, exp)                              \
    for (c = c_compiler_lexical_peekc(); exp; c = c_compiler_lexical_peekc())	\
    {																			\
        c_source_file_buffer_write(buffer, c);								    \
        c_compiler_lexical_nextc();												\
    }

c_compiler_token_t *c_compiler_lexical_read_next_token();
boolean c_compiler_lexical_is_in_expression();

static c_compiler_lexical_process_t *lexical_process = NULL;
static c_compiler_token_t tmp_token = {0};

char c_compiler_lexical_lex_get_escaped_char(char c);

static char c_compiler_lexical_peekc() {
	return lexical_process->functions->peek_char(lexical_process);
}

static char c_compiler_lexical_nextc() {
	char c = lexical_process->functions->next_char(lexical_process);
	if(c_compiler_lexical_is_in_expression()) {
		c_source_file_buffer_write(lexical_process->parentheses, c);
		if(lexical_process->arguments) {
			c_source_file_buffer_write(lexical_process->arguments, c);
		}
	}
	lexical_process->pos.col += 1;
	if(c == '\n') {
		lexical_process->pos.line += 1;
		lexical_process->pos.col = 1;
	}
	return c;
}

static void c_compiler_lexical_pushc(char c) {
	lexical_process->functions->push_char(lexical_process, c);
}

static char c_compiler_lexical_assert_next_char(char c) {
	char next_c = c_compiler_lexical_nextc();
	c_assert(c == next_c);
	return next_c;
}

static c_compiler_file_position_t c_compiler_lexical_file_position() {
	return lexical_process->pos;
}

c_compiler_token_t *c_compiler_lexical_token_create(c_compiler_token_t *token) {
	memcpy(&tmp_token, token, sizeof(c_compiler_token_t));
	tmp_token.pos = c_compiler_lexical_file_position();
	if(c_compiler_lexical_is_in_expression()) {
		c_assert(lexical_process->parentheses != NULL);
		tmp_token.between_brackets = c_source_file_buffer_ptr(lexical_process->parentheses);
		if(lexical_process->arguments) {
			tmp_token.between_arguments = c_source_file_buffer_ptr(lexical_process->arguments);
		}
	}
	return &tmp_token;
}

static c_compiler_token_t *c_compiler_lexical_last_token() {
	return c_array_back_or_null(lexical_process->tokens);
}

static c_compiler_token_t *c_compiler_lexical_handle_whitespace() {
	c_compiler_token_t *last_token = c_compiler_lexical_last_token();
	if(last_token) {
		last_token->whitespace = c_true;
	}

	c_compiler_lexical_nextc();
	return c_compiler_lexical_read_next_token();
}

const char *c_compiler_lexical_read_number_str() {
	const char *num = NULL;
	c_source_file_buffer_t *buffer = c_source_file_buffer_create();
	char c = c_compiler_lexical_peekc();
	C_COMPILER_LEXICAL_GETC_IF(buffer, c, (c >= '0' && c <= '9'));
	c_source_file_buffer_write(buffer, 0x00);
	return c_source_file_buffer_ptr(buffer);
}

u32 c_compiler_lexical_read_number() {
	const char *s = c_compiler_lexical_read_number_str();
	return atoll(s);
}

s32 c_compiler_lexical_number_type(char c) {
	s32 res = C_COMPILER_NUMBER_TYPE_NORMAL;
	if(c == 'L') {
		res = C_COMPILER_NUMBER_TYPE_LONG;
	} else if(c == 'f') {
		res = C_COMPILER_NUMBER_TYPE_FLOAT;
	}
	return res;
}

c_compiler_token_t *c_compiler_lexical_token_make_number_for_value(u32 number) {
	s32 number_type = c_compiler_lexical_number_type(c_compiler_lexical_peekc());
	if(number_type != C_COMPILER_NUMBER_TYPE_NORMAL) {
		c_compiler_lexical_nextc();
	}
	return c_compiler_lexical_token_create(&(c_compiler_token_t) { .type = C_COMPILER_TOKEN_TYPE_NUMBER, .ll_num = number, .num.type = number_type });
}

c_compiler_token_t *c_compiler_lexical_token_make_number() {
	return c_compiler_lexical_token_make_number_for_value(c_compiler_lexical_read_number());
}

static void c_compiler_lexical_handle_escape_number(c_source_file_buffer_t *buf) {
	s32 number = c_compiler_lexical_read_number();
	if(number > 255) {
		c_compiler_error(lexical_process->compiler, "characters must be 0-255 wide\n");
	}
	c_source_file_buffer_write(buf, number);
}

static char c_compiler_lexical_get_escaped_char(char c) {
	char co = 0;
	switch(c) {
		case 'n': {
			co = '\n';
		} break;
		case '\\': {
			co = '\\';
		} break;
		case 't': {
			co = '\t';
		} break;
		case '\'': {
			co = '\'';
		} break;
	}
	return co;
}

static void c_compiler_lexical_handle_escape(c_source_file_buffer_t *buf) {
	char c = c_compiler_lexical_peekc();
	if(isdigit(c)) {
		c_compiler_lexical_handle_escape_number(buf);
		return;
	}

	char co = c_compiler_lexical_get_escaped_char(c);
	c_source_file_buffer_write(buf, co);
	c_compiler_lexical_nextc();
}

static c_compiler_token_t *c_compiler_lexical_token_make_string(char start_delim, char end_delim) {
	c_source_file_buffer_t *buf = c_source_file_buffer_create();
	c_assert(c_compiler_lexical_nextc() == start_delim);
	char c = c_compiler_lexical_nextc();
	for(; c != end_delim && c != EOF; c = c_compiler_lexical_nextc()) {
		if(c == '\\') {
			// handle esc char
			c_compiler_lexical_handle_escape(buf);
			continue;
		}
		c_source_file_buffer_write(buf, c);
	}

	c_source_file_buffer_write(buf, 0x00);
	return c_compiler_lexical_token_create(&(c_compiler_token_t) { .type = C_COMPILER_TOKEN_TYPE_STRING, .s_val = c_source_file_buffer_ptr(buf) });
}

static boolean c_compiler_lexical_op_treated_as_one(char op) {
	return op == '(' || op == '[' || op == ',' || op == '.' || op == '*' || op == '?';
}

static boolean c_compiler_lexical_is_single_operator(char op) {
	return  op == '+' ||
		op == '-' ||
		op == '/' ||
		op == '*' ||
		op == '=' ||
		op == '>' ||
		op == '<' ||
		op == '|' ||
		op == '&' ||
		op == '^' ||
		op == '%' ||
		op == '!' ||
		op == '(' ||
		op == '[' ||
		op == ',' ||
		op == '.' ||
		op == '~' ||
		op == '?';
}

boolean c_compiler_lexical_op_valid(const char *op) {
	return C_COMPILER_STRING_EQUAL(op, "+") ||
		C_COMPILER_STRING_EQUAL(op, "-") ||
		C_COMPILER_STRING_EQUAL(op, "*") ||
		C_COMPILER_STRING_EQUAL(op, "/") ||
		C_COMPILER_STRING_EQUAL(op, "!") ||
		C_COMPILER_STRING_EQUAL(op, "^") ||
		C_COMPILER_STRING_EQUAL(op, "+=") ||
		C_COMPILER_STRING_EQUAL(op, "-=") ||
		C_COMPILER_STRING_EQUAL(op, "*=") ||
		C_COMPILER_STRING_EQUAL(op, "/=") ||
		C_COMPILER_STRING_EQUAL(op, ">>=") ||
		C_COMPILER_STRING_EQUAL(op, "<<=") ||
		C_COMPILER_STRING_EQUAL(op, ">>") ||
		C_COMPILER_STRING_EQUAL(op, "<<") ||
		C_COMPILER_STRING_EQUAL(op, ">=") ||
		C_COMPILER_STRING_EQUAL(op, "<=") ||
		C_COMPILER_STRING_EQUAL(op, ">") ||
		C_COMPILER_STRING_EQUAL(op, "<") ||
		C_COMPILER_STRING_EQUAL(op, "||") ||
		C_COMPILER_STRING_EQUAL(op, "&&") ||
		C_COMPILER_STRING_EQUAL(op, "|") ||
		C_COMPILER_STRING_EQUAL(op, "&") ||
		C_COMPILER_STRING_EQUAL(op, "++") ||
		C_COMPILER_STRING_EQUAL(op, "--") ||
		C_COMPILER_STRING_EQUAL(op, "=") ||
		C_COMPILER_STRING_EQUAL(op, "!=") ||
		C_COMPILER_STRING_EQUAL(op, "==") ||
		C_COMPILER_STRING_EQUAL(op, "->") ||
		C_COMPILER_STRING_EQUAL(op, "(") ||
		C_COMPILER_STRING_EQUAL(op, "[") ||
		C_COMPILER_STRING_EQUAL(op, ",") ||
		C_COMPILER_STRING_EQUAL(op, ".") ||
		C_COMPILER_STRING_EQUAL(op, "...") ||
		C_COMPILER_STRING_EQUAL(op, "~") ||
		C_COMPILER_STRING_EQUAL(op, "?") ||
		C_COMPILER_STRING_EQUAL(op, "%");
}

void c_compiler_lexical_read_op_flush_back_keep_first(c_source_file_buffer_t *buffer) {
	const char *data = c_source_file_buffer_ptr(buffer);
	s32 len = buffer->len;
	for(s32 i = len - 1; i >= 1; i--) {
		if(data[i] == 0x00) {
			continue;
		}
		c_compiler_lexical_pushc(data[i]);
	}
}

const char *c_compiler_lexical_read_op() {
	boolean single_operator = c_true;
	char op = c_compiler_lexical_nextc();
	c_source_file_buffer_t *buffer = c_source_file_buffer_create();
	c_source_file_buffer_write(buffer, op);
	if(op == '*' && c_compiler_lexical_peekc() == '=') {
		// *= so it  may be that * is a single operator but we will give it a special use case.
		c_source_file_buffer_write(buffer, c_compiler_lexical_peekc());
		// Skip "=" as we just peeked at it.
		c_compiler_lexical_nextc();
		single_operator = c_false;
	} else if(!c_compiler_lexical_op_treated_as_one(op)) {
		for(s32 i = 0; i < 2; ++i) {
			op = c_compiler_lexical_peekc();
			if(c_compiler_lexical_is_single_operator(op)) {
				c_source_file_buffer_write(buffer, op);
				c_compiler_lexical_nextc();
				single_operator = c_false;
			}
		}
	}

	// NULL terminator
	c_source_file_buffer_write(buffer, 0x00);
	char *ptr = c_source_file_buffer_ptr(buffer);
	if(!single_operator) {
		if(!c_compiler_lexical_op_valid(ptr)) {
			c_compiler_lexical_read_op_flush_back_keep_first(buffer);
			ptr[1] = 0x00;
		}
	} else if(!c_compiler_lexical_op_valid(ptr)) {
		c_compiler_error(lexical_process->compiler, "operator %s is not valid\n", ptr);
	}
	return ptr;
}

static void c_compiler_lexical_new_expression() {
	++lexical_process->expression_count;
	if(lexical_process->expression_count == 1) {
		lexical_process->parentheses = c_source_file_buffer_create();
	}

	c_compiler_token_t *last_token = c_compiler_lexical_last_token();
	if(last_token && (last_token->type == C_COMPILER_TOKEN_TYPE_IDENTIFIER || c_compiler_token_is_operator(last_token, ","))) {
		lexical_process->arguments = c_source_file_buffer_create();
	}
}

static void c_compiler_lexical_finish_expression() {
	--lexical_process->expression_count;
	if(lexical_process->expression_count < 0) {
		c_compiler_error(lexical_process->compiler, "trying to close an expression that was never open\n");
	}
}

boolean c_compiler_lexical_is_in_expression() {
	return lexical_process->expression_count > 0;
}

boolean c_compiler_lexical_keyword_is_datatype(const char *str) {
	return C_COMPILER_STRING_EQUAL(str, "void") ||
		C_COMPILER_STRING_EQUAL(str, "char") ||
		C_COMPILER_STRING_EQUAL(str, "s32") ||
		C_COMPILER_STRING_EQUAL(str, "short") ||
		C_COMPILER_STRING_EQUAL(str, "float") ||
		C_COMPILER_STRING_EQUAL(str, "double") ||
		C_COMPILER_STRING_EQUAL(str, "long") ||
		C_COMPILER_STRING_EQUAL(str, "struct") ||
		C_COMPILER_STRING_EQUAL(str, "union");
}

boolean c_compiler_lexical_is_keyword(const char *str) {
	return C_COMPILER_STRING_EQUAL(str, "unsigned") ||
		C_COMPILER_STRING_EQUAL(str, "signed") ||
		C_COMPILER_STRING_EQUAL(str, "char") ||
		C_COMPILER_STRING_EQUAL(str, "short") ||
		C_COMPILER_STRING_EQUAL(str, "s32") ||
		C_COMPILER_STRING_EQUAL(str, "long") ||
		C_COMPILER_STRING_EQUAL(str, "float") ||
		C_COMPILER_STRING_EQUAL(str, "double") ||
		C_COMPILER_STRING_EQUAL(str, "void") ||
		C_COMPILER_STRING_EQUAL(str, "struct") ||
		C_COMPILER_STRING_EQUAL(str, "union") ||
		C_COMPILER_STRING_EQUAL(str, "static") ||
		C_COMPILER_STRING_EQUAL(str, "__ignore_typecheck") ||
		C_COMPILER_STRING_EQUAL(str, "return") ||
		C_COMPILER_STRING_EQUAL(str, "include") ||
		C_COMPILER_STRING_EQUAL(str, "sizeof") ||
		C_COMPILER_STRING_EQUAL(str, "if") ||
		C_COMPILER_STRING_EQUAL(str, "else") ||
		C_COMPILER_STRING_EQUAL(str, "while") ||
		C_COMPILER_STRING_EQUAL(str, "for") ||
		C_COMPILER_STRING_EQUAL(str, "do") ||
		C_COMPILER_STRING_EQUAL(str, "break") ||
		C_COMPILER_STRING_EQUAL(str, "continue") ||
		C_COMPILER_STRING_EQUAL(str, "switch") ||
		C_COMPILER_STRING_EQUAL(str, "case") ||
		C_COMPILER_STRING_EQUAL(str, "default") ||
		C_COMPILER_STRING_EQUAL(str, "goto") ||
		C_COMPILER_STRING_EQUAL(str, "typedef") ||
		C_COMPILER_STRING_EQUAL(str, "const") ||
		C_COMPILER_STRING_EQUAL(str, "extern") ||
		C_COMPILER_STRING_EQUAL(str, "restrict");
}

static c_compiler_token_t *c_compiler_lexical_token_make_operator_or_string() {
	char op = c_compiler_lexical_peekc();
	if(op == '<') {
		c_compiler_token_t *last_token = c_compiler_lexical_last_token();
		if(c_compiler_token_is_keyword(last_token, "include")) {
			return c_compiler_lexical_token_make_string('<', '>');
		}
	}
	c_compiler_token_t *token = c_compiler_lexical_token_create(&(c_compiler_token_t) { .type = C_COMPILER_TOKEN_TYPE_OPERATOR, .s_val = c_compiler_lexical_read_op() });
	if(op == '(') {
		c_compiler_lexical_new_expression();
	}
	return token;
}

c_compiler_token_t *c_compiler_lexical_token_make_one_line_comment() {
	c_source_file_buffer_t *buffer = c_source_file_buffer_create();
	char c = 0;
	C_COMPILER_LEXICAL_GETC_IF(buffer, c, c != '\n' && c != EOF);
	return c_compiler_lexical_token_create(&(c_compiler_token_t) { .type = C_COMPILER_TOKEN_TYPE_COMMENT, .s_val = c_source_file_buffer_ptr(buffer) });
}

c_compiler_token_t *c_compiler_lexical_token_make_multiline_comment() {
	c_source_file_buffer_t *buffer = c_source_file_buffer_create();
	char c = 0;
	for(;;) {
		C_COMPILER_LEXICAL_GETC_IF(buffer, c, c != '*' && c != EOF);
		if(c == EOF) {
			c_compiler_error(lexical_process->compiler, "multiline comment not closed\n");
		} else if(c == '*') {
			// skip '*'
			c_compiler_lexical_nextc();

			if(c_compiler_lexical_peekc() == '/') {
				c_compiler_lexical_nextc();
				break;
			}
		}
	}
	return c_compiler_lexical_token_create(&(c_compiler_token_t) { .type = C_COMPILER_TOKEN_TYPE_COMMENT, .s_val = c_source_file_buffer_ptr(buffer) });
}

c_compiler_token_t *c_compiler_lexical_handle_comment() {
	char c = c_compiler_lexical_peekc();
	if(c == '/') {
		c_compiler_lexical_nextc();
		if(c_compiler_lexical_peekc() == '/') {
			c_compiler_lexical_nextc();
			return c_compiler_lexical_token_make_one_line_comment();
		} else if(c_compiler_lexical_peekc() == '*') {
			c_compiler_lexical_nextc();
			return c_compiler_lexical_token_make_multiline_comment();
		}
		c_compiler_lexical_pushc('/');
		return c_compiler_lexical_token_make_operator_or_string();
	}
	return NULL;
}

static c_compiler_token_t *c_compiler_lexical_token_make_symbol() {
	char c = c_compiler_lexical_peekc();
	if(c == ')') {
		c_compiler_lexical_finish_expression();
	}

	c_compiler_lexical_nextc();
	c_compiler_token_t *token = c_compiler_lexical_token_create(&(c_compiler_token_t) { .type = C_COMPILER_TOKEN_TYPE_SYMBOL, .c_val = c });
	return token;
}

static c_compiler_token_t *c_compiler_lexical_token_make_identifier_or_keyword() {
	c_source_file_buffer_t *buffer = c_source_file_buffer_create();
	char c = 0;
	C_COMPILER_LEXICAL_GETC_IF(buffer, c, (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_');

	// null terminator
	c_source_file_buffer_write(buffer, 0x00);

	// if is a keyword
	if(c_compiler_lexical_is_keyword(c_source_file_buffer_ptr(buffer))) {
		return c_compiler_lexical_token_create(&(c_compiler_token_t) { .type = C_COMPILER_TOKEN_TYPE_KEYWORD, .s_val = c_source_file_buffer_ptr(buffer) });
	}
	return c_compiler_lexical_token_create(&(c_compiler_token_t) { .type = C_COMPILER_TOKEN_TYPE_IDENTIFIER, .s_val = c_source_file_buffer_ptr(buffer) });
}

c_compiler_token_t *c_compiler_lexical_read_special_token() {
	char c = c_compiler_lexical_peekc();
	if(isalpha(c) || c == '_') {
		return c_compiler_lexical_token_make_identifier_or_keyword();
	}
	return NULL;
}

c_compiler_token_t *c_compiler_lexical_token_make_newline() {
	c_compiler_lexical_nextc();
	return c_compiler_lexical_token_create(&(c_compiler_token_t) { .type = C_COMPILER_TOKEN_TYPE_NEWLINE });
}

void c_compiler_lexical_pop_token() {
	c_array_pop(lexical_process->tokens);
}

boolean c_compiler_lexical_is_hex_char(char c) {
	c = tolower(c);
	return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
}

const char *c_compiler_lexical_read_hex_number_str() {
	c_source_file_buffer_t *buffer = c_source_file_buffer_create();
	char c = c_compiler_lexical_peekc();
	C_COMPILER_LEXICAL_GETC_IF(buffer, c, c_compiler_lexical_is_hex_char(c));
	// write null terminator
	c_source_file_buffer_write(buffer, 0x00);
	return c_source_file_buffer_ptr(buffer);
}

c_compiler_token_t *c_compiler_lexical_token_make_special_number_hexadecimal() {
	// skip "x"
	c_compiler_lexical_nextc();
	u32 number = 0;
	const char *number_str = c_compiler_lexical_read_hex_number_str();
	number = strtol(number_str, 0, 16);
	return c_compiler_lexical_token_make_number_for_value(number);
}

void c_compiler_lexical_validate_binary_string(const char *str) {
	s32 len = strlen(str);
	for(s32 i = 0; i < len; ++i) {
		if(str[i] != '0' && str[i] != '1') {
			c_compiler_error(lexical_process->compiler, "This is not a valid binary number\n");
		}
	}
}

c_compiler_token_t *c_compiler_lexical_token_make_special_number_binary() {
	// skip "b"
	c_compiler_lexical_nextc();
	u32 number = 0;
	const char *number_str = c_compiler_lexical_read_number_str();
	c_compiler_lexical_validate_binary_string(number_str);
	number = strtol(number_str, 0, 2);
	return c_compiler_lexical_token_make_number_for_value(number);
}

c_compiler_token_t *c_compiler_lexical_token_make_special_number() {
	c_compiler_token_t *token = NULL;
	c_compiler_token_t *last_token = c_compiler_lexical_last_token();
	if(!last_token || !(last_token->type == C_COMPILER_TOKEN_TYPE_NUMBER && last_token->ll_num == 0)) {
		return c_compiler_lexical_token_make_identifier_or_keyword();
	}

	c_compiler_lexical_pop_token();

	char c = c_compiler_lexical_peekc();
	if(c == 'x') {
		token = c_compiler_lexical_token_make_special_number_hexadecimal();
	} else if(c == 'b') {
		token = c_compiler_lexical_token_make_special_number_binary();
	}
	return token;
}

c_compiler_token_t *c_compiler_lexical_token_make_quote() {
	c_compiler_lexical_assert_next_char('\'');
	char c = c_compiler_lexical_nextc();
	if(c == '\\') {
		c = c_compiler_lexical_nextc();
		c = c_compiler_lexical_get_escaped_char(c);
	}
	if(c_compiler_lexical_nextc() != '\'') {
		c_compiler_error(lexical_process->compiler, "opened quote ' didnt close");
	}
	return c_compiler_lexical_token_create(&(c_compiler_token_t) { .type = C_COMPILER_TOKEN_TYPE_NUMBER, .c_val = c });
}

c_compiler_token_t *c_compiler_lexical_read_next_token() {
	c_compiler_token_t *token = NULL;
	char c = c_compiler_lexical_peekc();
	token = c_compiler_lexical_handle_comment();
	if(token) {
		return token;
	}

	switch(c) {
	C_COMPILER_NUMERIC_CASE: {
		token = c_compiler_lexical_token_make_number();
	} break;
	C_COMPILER_OPERATOR_CASE_EXCLUDING_DIVISION: {
	token = c_compiler_lexical_token_make_operator_or_string();
} break;
C_COMPILER_SYMBOL_CASE: {
token = c_compiler_lexical_token_make_symbol();
} break;
		case 'b':
		case 'x': {
			token = c_compiler_lexical_token_make_special_number();
		} break;
		case '"': {
			token = c_compiler_lexical_token_make_string('"', '"');
		} break;
		case '\'': {
			token = c_compiler_lexical_token_make_quote();
		} break;
				 // ignore white space(s)
		case ' ':
		case '\t': {
			token = c_compiler_lexical_handle_whitespace();
		} break;

		case '\n': {
			token = c_compiler_lexical_token_make_newline();
		}break;
		case EOF: {
			// finished lexical analysis
		} break;

		default: {
			token = c_compiler_lexical_read_special_token();
			if(!token) {
				c_compiler_error(lexical_process->compiler, "unexpected token\n");
			}
		}
	}
	return token;
}

s32 c_compiler_lexical(c_compiler_lexical_process_t *process) {
	process->expression_count = 0;
	process->parentheses = NULL;
	process->arguments = NULL;
	lexical_process = process;
	process->pos.file_name = process->compiler->c_file.abs_path;

	c_compiler_token_t *token = c_compiler_lexical_read_next_token();
	while(token) {
		c_array_push(process->tokens, token);
		token = c_compiler_lexical_read_next_token();
	}
	return C_COMPILER_LEXICAL_ANALYSIS_OK;
}

char c_compiler_lexical_string_buffer_next_char(c_compiler_lexical_process_t *process) {
	c_source_file_buffer_t *buf = c_compiler_lexical_process_private(process);
	return c_source_file_buffer_read(buf);
}

char c_compiler_lexical_string_buffer_peek_char(c_compiler_lexical_process_t *process) {
	c_source_file_buffer_t *buf = c_compiler_lexical_process_private(process);
	return c_source_file_buffer_peek(buf);
}

void c_compiler_lexical_string_buffer_push_char(c_compiler_lexical_process_t *process, char c) {
	c_source_file_buffer_t *buf = c_compiler_lexical_process_private(process);
	c_source_file_buffer_write(buf, c);
}

c_compiler_lexical_process_functions_t c_lexical_string_buffer_functions = {
	.next_char = c_compiler_lexical_string_buffer_next_char,
	.peek_char = c_compiler_lexical_string_buffer_peek_char,
	.push_char = c_compiler_lexical_string_buffer_push_char
};

c_compiler_lexical_process_t *c_compiler_lexical_tokens_build_for_string(c_compiler_process_t *compiler, const char *str) {
	c_source_file_buffer_t *buffer = c_source_file_buffer_create();
	c_source_file_buffer_printf(buffer, str);
	c_compiler_lexical_process_t *lexical_process = c_compiler_lexical_process_create(compiler, &c_lexical_string_buffer_functions, buffer);
	if(!lexical_process) {
		return NULL;
	}
	if(c_compiler_lexical(lexical_process) != C_COMPILER_LEXICAL_ANALYSIS_OK) {
		return NULL;
	}

	return lexical_process;
}

