#if !defined(_K_LANG_LEXICAL_TYPES_H_)
#define _K_LANG_LEXICAL_TYPES_H_

#include "k_lang_int.h"
#include "k_lang_op_codes.h"

/*
==================================================================
lexical token types
==================================================================
*/
typedef u8 K_LANG_LEXICAL_TOKEN_TYPE;
enum {
	K_LANG_LEXICAL_TOKEN_TYPE_NONE,         // uninitialized
	K_LANG_LEXICAL_TOKEN_TYPE_KEYWORD,      // keyword (int, enum, struct, if, for, etc)
	K_LANG_LEXICAL_TOKEN_TYPE_OPERATOR,     // operator (*, /, +, -, %, etc)
	K_LANG_LEXICAL_TOKEN_TYPE_INTEGER,      // 0, 11, 2165, 321344, etc
	K_LANG_LEXICAL_TOKEN_TYPE_FLOATING,     // 0.25, 1.234212, 2.01, 3.f, etc
	K_LANG_LEXICAL_TOKEN_TYPE_COMMENT,      // comment (// or /*)
	K_LANG_LEXICAL_TOKEN_TYPE_NEW_LINE,     // new line 
	K_LANG_LEXICAL_TOKEN_TYPE_IDENTIFIER,   // identifier (my_function_name, my_struct_name, etc)
	K_LANG_LEXICAL_TOKEN_TYPE_CONSTANT,     // const value
	K_LANG_LEXICAL_TOKEN_TYPE_STRING,       // string value
	K_LANG_LEXICAL_TOKEN_TYPE_SYMBOL,       // symbol (, ], {, etc
	K_LANG_LEXICAL_TOKEN_TYPE_IMPLEMENT,    // implement keyword, unique to the parser: parser should have 1 and only 1 of these. having 0 is bad and having more than 1 is also bad

	K_LANG_LEXICAL_TOKEN_TYPE_NULL,         // null

	K_LANG_LEXICAL_TOKEN_TYPE_COUNT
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
#define K_LANG_OPERATOR_LEFT_PARENTHESIS	'('
#define K_LANG_OPERATOR_RIGHT_PARENTHESIS	')'
#define K_LANG_OPERATOR_LEFT_BRACKET		'['
#define K_LANG_OPERATOR_RIGHT_BRACKET		']'
#define K_LANG_OPERATOR_LEFT_BRACE			'{'
#define K_LANG_OPERATOR_RIGHT_BRACE			'}'
#define K_LANG_OPERATOR_COMMA				','
#define K_LANG_OPERATOR_QUESTION			'?'

#define K_LANG_SYMBOL_SEMI_COLON            ':'
#define K_LANG_SYMBOL_COLON                 ';'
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
lexical keyword identifiers
==================================================================
*/
#define K_LANG_KEYWORD_FUNCTION		"func"		// function keyword: func add(int x, int y)
#define K_LANG_KEYWORD_INTEGER		"int"		// integer type (unsigned 64 bit)
#define K_LANG_KEYWORD_FLOATING		"float"		// floating point (unsigned 64 bit)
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

#endif