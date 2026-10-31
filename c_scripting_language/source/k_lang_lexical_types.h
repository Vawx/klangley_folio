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

#if !defined(_K_LANG_LEXICAL_TYPES_H_)
#define _K_LANG_LEXICAL_TYPES_H_

#include "k_lang_int.h"
#include "k_lang_op_codes.h"
#include "k_lang_array.h"

/*
==================================================================
lexical token types
==================================================================
*/
typedef enum K_LANG_LEXICAL_TOKEN_TYPE {
	K_LANG_LEXICAL_TOKEN_TYPE_NONE,
	K_LANG_LEXICAL_TOKEN_TYPE_KEYWORD,
	K_LANG_LEXICAL_TOKEN_TYPE_LEFT_PARENTHESES,
	K_LANG_LEXICAL_TOKEN_TYPE_RIGHT_PARENTHESES,
	K_LANG_LEXICAL_TOKEN_TYPE_LEFT_BRACE,
	K_LANG_LEXICAL_TOKEN_TYPE_RIGHT_BRACE,
	K_LANG_LEXICAL_TOKEN_TYPE_LEFT_BRACKET,
	K_LANG_LEXICAL_TOKEN_TYPE_RIGHT_BRACKET,
	K_LANG_LEXICAL_TOKEN_TYPE_COMMA,
	K_LANG_LEXICAL_TOKEN_TYPE_PERIOD,
	K_LANG_LEXICAL_TOKEN_TYPE_SUB,
	K_LANG_LEXICAL_TOKEN_TYPE_ADD,
	K_LANG_LEXICAL_TOKEN_TYPE_DIV,
	K_LANG_LEXICAL_TOKEN_TYPE_MUL,
	K_LANG_LEXICAL_TOKEN_TYPE_SUB_EQ,
	K_LANG_LEXICAL_TOKEN_TYPE_ADD_EQ,
	K_LANG_LEXICAL_TOKEN_TYPE_DIV_EQ,
	K_LANG_LEXICAL_TOKEN_TYPE_MUL_EQ,
	K_LANG_LEXICAL_TOKEN_TYPE_SEMI_COLON,
	K_LANG_LEXICAL_TOKEN_TYPE_COLON,
	K_LANG_LEXICAL_TOKEN_TYPE_NOT,
	K_LANG_LEXICAL_TOKEN_TYPE_NOT_EQ,
	K_LANG_LEXICAL_TOKEN_TYPE_EQ,
	K_LANG_LEXICAL_TOKEN_TYPE_EQ_EQ,
	K_LANG_LEXICAL_TOKEN_TYPE_GREATER,
	K_LANG_LEXICAL_TOKEN_TYPE_GREATER_EQ,
	K_LANG_LEXICAL_TOKEN_TYPE_LESS,
	K_LANG_LEXICAL_TOKEN_TYPE_LESS_EQ,
	K_LANG_LEXICAL_TOKEN_TYPE_IDENT,
	K_LANG_LEXICAL_TOKEN_TYPE_STRING, 
	K_LANG_LEXICAL_TOKEN_TYPE_AND,
	K_LANG_LEXICAL_TOKEN_TYPE_ELSE,
	K_LANG_LEXICAL_TOKEN_TYPE_FALSE,
	K_LANG_LEXICAL_TOKEN_TYPE_TRUE,
	K_LANG_LEXICAL_TOKEN_TYPE_FOR, 
	K_LANG_LEXICAL_TOKEN_TYPE_FUNCTION,
	K_LANG_LEXICAL_TOKEN_TYPE_IF,
	K_LANG_LEXICAL_TOKEN_TYPE_OR,
	K_LANG_LEXICAL_TOKEN_TYPE_RETURN,
	K_LANG_LEXICAL_TOKEN_TYPE_VARIABLE,
	K_LANG_LEXICAL_TOKEN_TYPE_INTEGER,
	K_LANG_LEXICAL_TOKEN_TYPE_FLOAT,
	K_LANG_LEXICAL_TOKEN_TYPE_ARRAY,
	K_LANG_LEXICAL_TOKEN_TYPE_ENUM,
	K_LANG_LEXICAL_TOKEN_TYPE_FOREACH,
	K_LANG_LEXICAL_TOKEN_TYPE_ELSE_IF,
	K_LANG_LEXICAL_TOKEN_TYPE_STRUCT,
	K_LANG_LEXICAL_TOKEN_TYPE_VOID,
	K_LANG_LEXICAL_TOKEN_TYPE_BREAK,
	K_LANG_LEXICAL_TOKEN_TYPE_CONTINUE,
	K_LANG_LEXICAL_TOKEN_TYPE_LOCAL,
	K_LANG_LEXICAL_TOKEN_TYPE_CONST,
	K_LANG_LEXICAL_TOKEN_TYPE_NATIVE,
	K_LANG_LEXICAL_TOKEN_TYPE_GLOBAL,
	K_LANG_LEXICAL_TOKEN_TYPE_IMPLEMENT,
	K_LANG_LEXICAL_TOKEN_TYPE_INSERT,
	K_LANG_LEXICAL_TOKEN_TYPE_STATIC,
	K_LANG_LEXICAL_TOKEN_TYPE_PRINT,
	K_LANG_LEXICAL_TOKEN_TYPE_ERROR,
	K_LANG_LEXICAL_TOKEN_TYPE_EOF,

	K_LANG_LEXICAL_TOKEN_TYPE_NULL,         // null

	K_LANG_LEXICAL_TOKEN_TYPE_COUNT
} K_LANG_LEXICAL_TOKEN_TYPE;

/*
==================================================================
lexical token types as strings
==================================================================
*/
static const char *K_LANG_LEXICAL_TOKEN_TYPE_STR[K_LANG_LEXICAL_TOKEN_TYPE_COUNT] = {
	"K_LANG_LEXICAL_TOKEN_TYPE_NONE",
	"K_LANG_LEXICAL_TOKEN_TYPE_KEYWORD",
	"K_LANG_LEXICAL_TOKEN_TYPE_LEFT_PARENTHESES",
	"K_LANG_LEXICAL_TOKEN_TYPE_RIGHT_PARENTHESES",
	"K_LANG_LEXICAL_TOKEN_TYPE_LEFT_BRACE",
	"K_LANG_LEXICAL_TOKEN_TYPE_RIGHT_BRACE",
	"K_LANG_LEXICAL_TOKEN_TYPE_LEFT_BRACKET",
	"K_LANG_LEXICAL_TOKEN_TYPE_RIGHT_BRACKET",
	"K_LANG_LEXICAL_TOKEN_TYPE_COMMA",
	"K_LANG_LEXICAL_TOKEN_TYPE_PERIOD",
	"K_LANG_LEXICAL_TOKEN_TYPE_SUB",
	"K_LANG_LEXICAL_TOKEN_TYPE_ADD",
	"K_LANG_LEXICAL_TOKEN_TYPE_DIV",
	"K_LANG_LEXICAL_TOKEN_TYPE_MUL",
	"K_LANG_LEXICAL_TOKEN_TYPE_SUB_EQ",
	"K_LANG_LEXICAL_TOKEN_TYPE_ADD_EQ",
	"K_LANG_LEXICAL_TOKEN_TYPE_DIV_EQ",
	"K_LANG_LEXICAL_TOKEN_TYPE_MUL_EQ",
	"K_LANG_LEXICAL_TOKEN_TYPE_SEMI_COLON",
	"K_LANG_LEXICAL_TOKEN_TYPE_COLON",
	"K_LANG_LEXICAL_TOKEN_TYPE_NOT",
	"K_LANG_LEXICAL_TOKEN_TYPE_NOT_EQ",
	"K_LANG_LEXICAL_TOKEN_TYPE_EQ",
	"K_LANG_LEXICAL_TOKEN_TYPE_EQ_EQ",
	"K_LANG_LEXICAL_TOKEN_TYPE_GREATER",
	"K_LANG_LEXICAL_TOKEN_TYPE_GREATER_EQ",
	"K_LANG_LEXICAL_TOKEN_TYPE_LESS",
	"K_LANG_LEXICAL_TOKEN_TYPE_LESS_EQ",
	"K_LANG_LEXICAL_TOKEN_TYPE_IDENT",
	"K_LANG_LEXICAL_TOKEN_TYPE_STRING,",
	"K_LANG_LEXICAL_TOKEN_TYPE_AND",
	"K_LANG_LEXICAL_TOKEN_TYPE_ELSE",
	"K_LANG_LEXICAL_TOKEN_TYPE_FALSE",
	"K_LANG_LEXICAL_TOKEN_TYPE_TRUE",
	"K_LANG_LEXICAL_TOKEN_TYPE_FOR,",
	"K_LANG_LEXICAL_TOKEN_TYPE_FUNCTION",
	"K_LANG_LEXICAL_TOKEN_TYPE_IF",
	"K_LANG_LEXICAL_TOKEN_TYPE_OR",
	"K_LANG_LEXICAL_TOKEN_TYPE_RETURN",
	"K_LANG_LEXICAL_TOKEN_TYPE_VARIABLE",
	"K_LANG_LEXICAL_TOKEN_TYPE_INTEGER",
	"K_LANG_LEXICAL_TOKEN_TYPE_FLOAT",
	"K_LANG_LEXICAL_TOKEN_TYPE_ARRAY",
	"K_LANG_LEXICAL_TOKEN_TYPE_ENUM",
	"K_LANG_LEXICAL_TOKEN_TYPE_FOREACH",
	"K_LANG_LEXICAL_TOKEN_TYPE_ELSE_IF",
	"K_LANG_LEXICAL_TOKEN_TYPE_STRUCT",
	"K_LANG_LEXICAL_TOKEN_TYPE_VOID",
	"K_LANG_LEXICAL_TOKEN_TYPE_BREAK",
	"K_LANG_LEXICAL_TOKEN_TYPE_CONTINUE",
	"K_LANG_LEXICAL_TOKEN_TYPE_LOCAL",
	"K_LANG_LEXICAL_TOKEN_TYPE_CONST",
	"K_LANG_LEXICAL_TOKEN_TYPE_NATIVE",
	"K_LANG_LEXICAL_TOKEN_TYPE_GLOBAL",
	"K_LANG_LEXICAL_TOKEN_TYPE_IMPLEMENT",
	"K_LANG_LEXICAL_TOKEN_TYPE_INSERT",
	"K_LANG_LEXICAL_TOKEN_TYPE_STATIC",
	"K_LANG_LEXICAL_TOKEN_TYPE_PRINT",
	"K_LANG_LEXICAL_TOKEN_TYPE_ERROR",
	"K_LANG_LEXICAL_TOKEN_TYPE_EOF",
	"K_LANG_LEXICAL_TOKEN_TYPE_NUL,"
};

/*
==================================================================
lexical character identifiers
==================================================================
*/
#define K_LANG_NUMERIC_0					'0'
#define K_LANG_NUMERIC_1					'1'
#define K_LANG_NUMERIC_2					'2'
#define K_LANG_NUMERIC_3					'3'
#define K_LANG_NUMERIC_4					'4'
#define K_LANG_NUMERIC_5					'5'
#define K_LANG_NUMERIC_6					'6'
#define K_LANG_NUMERIC_7					'7'
#define K_LANG_NUMERIC_8					'8'
#define K_LANG_NUMERIC_9					'9'

#define K_LANG_OPERATOR_ADD					'+'
#define K_LANG_OPERATOR_SUB					'-'
#define K_LANG_OPERATOR_DIV					'/'
#define K_LANG_OPERATOR_MUL					'*'
#define K_LANG_OPERATOR_GREATER				'>'
#define K_LANG_OPERATOR_LESS				'<'
#define K_LANG_OPERATOR_MOD					'%'
#define K_LANG_OPERATOR_NOT					'!'
#define K_LANG_OPERATOR_EQ					'='

#define K_LANG_SYMBOL_LEFT_PARENTHESES		'('
#define K_LANG_SYMBOL_RIGHT_PARENTHESES		')'
#define K_LANG_SYMBOL_LEFT_BRACKET			'['
#define K_LANG_SYMBOL_RIGHT_BRACKET			']'
#define K_LANG_SYMBOL_LEFT_BRACE			'{'
#define K_LANG_SYMBOL_RIGHT_BRACE			'}'
#define K_LANG_SYMBOL_COMMA					','
#define K_LANG_SYMBOL_QUESTION				'?'
#define K_LANG_SYMBOL_SEMI_COLON            ';'
#define K_LANG_SYMBOL_COLON                 ':'
#define K_LANG_SYMBOL_PERIOD				'.'
#define K_LANG_SYMBOL_DOUBLE_QUOTE			'\"'
#define K_LANG_SYMBOL_QUOTE					'\''
#define K_LANG_SYMBOL_POUND					'#'

#define K_LANG_CHARACTER_A                  'a'
#define K_LANG_CHARACTER_B                  'b'
#define K_LANG_CHARACTER_C                  'c'
#define K_LANG_CHARACTER_D                  'd'
#define K_LANG_CHARACTER_E                  'e'
#define K_LANG_CHARACTER_F                  'f'
#define K_LANG_CHARACTER_G                  'g'
#define K_LANG_CHARACTER_H                  'h'
#define K_LANG_CHARACTER_I                  'i'
#define K_LANG_CHARACTER_J                  'j'
#define K_LANG_CHARACTER_K                  'k'
#define K_LANG_CHARACTER_L                  'l'
#define K_LANG_CHARACTER_M                  'm'
#define K_LANG_CHARACTER_N                  'n'
#define K_LANG_CHARACTER_O                  'o'
#define K_LANG_CHARACTER_P                  'p'
#define K_LANG_CHARACTER_Q                  'q'
#define K_LANG_CHARACTER_R                  'r'
#define K_LANG_CHARACTER_S                  's'
#define K_LANG_CHARACTER_T                  't'
#define K_LANG_CHARACTER_U                  'u'
#define K_LANG_CHARACTER_V                  'v'
#define K_LANG_CHARACTER_W                  'w'
#define K_LANG_CHARACTER_X                  'x'
#define K_LANG_CHARACTER_Y                  'y'
#define K_LANG_CHARACTER_Z                  'z'
#define K_LANG_CHARACTER_UNDER_SCORE        '_'
#define K_LANG_CHARACTER_SPACE				' '

/*
==================================================================
language specific lexical keyword identifiers
==================================================================
*/
#define K_LANG_KEYWORD_FUNCTION		"func"		// function keyword: func add(int x, int y)
#define K_LANG_KEYWORD_INTEGER		"int"		// integer type (unsigned 64 bit)
#define K_LANG_KEYWORD_FLOATING		"float"		// floating point (unsigned 64 bit)
#define K_LANG_KEYWORD_BOOLEAN      "boolean"   // bool type : true - false
#define K_LANG_KEYWORD_STRING       "string"	// string type
#define K_LANG_KEYWORD_ARRAY        "arr"		// general purpose array type
#define K_LANG_KEYWORD_ENUM         "enum"		// enum constants (array of ints with names)
#define K_LANG_KEYWORD_FOREACH      "foreach"	// for loop, type based: foreach(type in types)
#define K_LANG_KEYWORD_FOR          "for"		// for loop, conditional based: for(int i = 0; i < c; ++i)
#define K_LANG_KEYWORD_IF           "if"		// condition
#define K_LANG_KEYWORD_ELSE         "else"		// condition fallback
#define K_LANG_KEYWORD_ELSE_IF      "else if"	// condition
#define K_LANG_KEYWORD_STRUCT       "struct"	// object type for this lang
#define K_LANG_KEYWORD_VOID         "void"		// none/null return type
#define K_LANG_KEYWORD_RETURN       "return"	// return from current expression stack
#define K_LANG_KEYWORD_BREAK        "break"		// break from loop
#define K_LANG_KEYWORD_CONTINUE     "continue"	// skip whats left in a loop and continue
#define K_LANG_KEYWORD_LOCAL        "local"		// scope locking
#define K_LANG_KEYWORD_CONST        "const"		// const value: there is no cast that can make this not const
#define K_LANG_KEYWORD_NATIVE       "native"	// allows writing plain C in script that will be generated and bound. func can be called in script, even if native. this is like native function binding but inline
#define K_LANG_KEYWORD_GLOBAL       "global"	// if marked as global, the variable/function can be seen and used by any script in the same project
#define K_LANG_KEYWORD_IMPLEMENT    "implement"	// identifies a script with a name. this must be at the top of any script file
#define K_LANG_KEYWORD_INSERT       "insert"    // this is like include but will literally insert an instance of this script as an expression array. it also means the insert instance maintains its state based on the script inserting it
#define K_LANG_KEYWORD_STATIC       "static"    // static is only used for functions. if marked static, functions cannot be inserted into any other script. thier instance belongs to the script its defined in and will only have ONE instance.
#define K_LANG_KEYWORD_TRUE         "true"      // boolean true (1) 
#define K_LANG_KEYWORD_FALSE        "false"     // boolean false (0)
#define K_LANG_KEYWORD_PRINT        "print"     // print statement
#define K_LANG_KEYWORD_VARIABLE     "var"		// dynamically typed variable
#define K_LANG_KEYWORD_NULL		    "null"		// null (0) assignment of an object

/*
==================================================================
struct for storing single and multiple length lexems
@is_long: is this lexeme long
@lexeme_long: ptr to the lexeme
@lexeme_sing: single char lexeme
==================================================================
*/
typedef struct k_lang_token_lexeme_t {
	u8 is_long;
	union {
		const char *ptr;
		const char single;
	};
} k_lang_token_lexeme_t;

/*
==================================================================
struct that represents an individual identifier. first step in the
lexical process. can be any one of the types in the union, but only one.
@type: type of token
@lexeme: struct to the blob of characters associated to this token (++, !=, <<, "my_func", etc) or a single lexeme (+, *, etc)
union:
@c_val: character value (char)
@s_val: string value    (character array)
@i_val: integer value   (signed 64 bit)
@f_val: floating value  (signed 64 bit)
@b_val: boolean value (k_true / k_false)
@p_val: object pointer
@last: last token in tokens arr (one back from this token in the array)
@next: next token in tokens arr (one forward from this token in the array)
==================================================================
*/
typedef struct k_lang_token_t k_lang_token_t;
struct k_lang_token_t {
	K_LANG_LEXICAL_TOKEN_TYPE type;
	k_lang_token_lexeme_t lexeme;

	union {
		char c_val;
		const char *s_val;
		s64 i_val;
		r64 f_val;
		boolean b_val;
		u8 e_val;
		void *p_val;
	};
	k_lang_token_t *last;
	k_lang_token_t *next;
};

/*
==================================================================
struct representing an expression
==================================================================
*/
typedef struct k_lang_expression_t {
	boolean not_implemented;
} k_lang_expression_t;

/*
==================================================================
parser object for any one source file
@source: array handle to the source code
@src_start: src_start of the source char array
@src_current: the "walking" or "current" position in the source arr. like: arr[current]
@src_end: end of the source char array
@tokens: tokens generated by this parser
@tok_start: tok_start of the tokens array
@tok_current: the "walking" or "current" position in the tokens arr. like: arr[current]
@tok_end: end of the tokens array
@expression: array of expression associated to this source
@current_number: used for parsing expressions, terms, and factors
==================================================================
*/
typedef struct k_lang_parser_t {
	k_lang_array_handle_t *source;

	// src tracking, when parsing
	u8 *src_start;
	u8 *src_current;
	u8 *src_end;

	// tokens generated
	k_lang_array_handle_t *tokens;

	// token tracking, when parsing
	k_lang_token_t *tok_start;
	k_lang_token_t *tok_current;
	k_lang_token_t *tok_end;

	// expressions generated
	k_lang_array_handle_t *expressions;


	r64 current;
} k_lang_parser_t;


#endif

