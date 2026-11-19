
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
#ifndef KLANG_LEXICAL_TYPES_H
#define KLANG_LEXICAL_TYPES_H

/*
 =======================================================================================
lenght of each token_string object ptr
=======================================================================================
*/
#define K_TOKEN_STRING_MAX_LENGTH 32

/*
 =======================================================================================
utilty struct to keep lexemes as names or ids
@ptr: buffer that holds the lexeme or id
@len: len of the buffer used
=======================================================================================
*/
typedef struct k_token_string_t {
    char ptr[K_TOKEN_STRING_MAX_LENGTH];
    const u8 len;
    const u64 hash;
} k_token_string_t;

/*
 =======================================================================================
enum for each kind of token that can be generated
=======================================================================================
*/
typedef enum K_TOKEN_TYPE {
    K_TOKEN_TYPE_NONE,
    K_TOKEN_TYPE_ADD,                   // '+'
    K_TOKEN_TYPE_SUB,                   // '-'
    K_TOKEN_TYPE_MUL,                   // '*'
    K_TOKEN_TYPE_DIV,                   // '/'
    K_TOKEN_TYPE_MOD,                   // '%'
    K_TOKEN_TYPE_INC,                   // "++"
    K_TOKEN_TYPE_DEC,                   // "--"
    K_TOKEN_TYPE_IDENT,                 // name of variable, function, etc
    K_TOKEN_TYPE_NUMBER,                // number value
    K_TOKEN_TYPE_OR,                    // or
    K_TOKEN_TYPE_AND,                   // and
    K_TOKEN_TYPE_FOR,                   // for
    K_TOKEN_TYPE_VOID,                  // void
    K_TOKEN_TYPE_IF,                    // if
    K_TOKEN_TYPE_ELSE,                  // else
    K_TOKEN_TYPE_ELSE_IF,               // else if
    K_TOKEN_TYPE_RETURN,                // return
    K_TOKEN_TYPE_IMPLEMENT,             // #implement. used for script names and tracking
    K_TOKEN_TYPE_TRUE,                  // true (1) value
    K_TOKEN_TYPE_FALSE,                 // false (0) value
    K_TOKEN_TYPE_PRINT,                 // print()
    K_TOKEN_TYPE_EQ,                    // '='
    K_TOKEN_TYPE_EQ_EQ,                 // "=="
    K_TOKEN_TYPE_NEQ,                   // "!="
    K_TOKEN_TYPE_LESS,                  // '<'
    K_TOKEN_TYPE_LESS_EQ,               // "<="
    K_TOKEN_TYPE_MORE,                  // '>'
    K_TOKEN_TYPE_MORE_EQ,               // ">="
    K_TOKEN_TYPE_CALL,                  // function_call()
    K_TOKEN_TYPE_BRK,                   // break
    K_TOKEN_TYPE_CNT,                   // continue
    K_TOKEN_TYPE_CNST,                  // const  
    K_TOKEN_TYPE_NOT,                   // '!'
    K_TOKEN_TYPE_EOF,                   // EOF
    K_TOKEN_TYPE_LEFT_PARENTHESES,      // '('
    K_TOKEN_TYPE_RIGHT_PARENTHESES,     // ')'
    K_TOKEN_TYPE_LEFT_BRACKET,          // '{'
    K_TOKEN_TYPE_RIGHT_BRACKET,         // '}'
    K_TOKEN_TYPE_LEFT_BRACE,            // '['
    K_TOKEN_TYPE_RIGHT_BRACE,           // ']'
    K_TOKEN_TYPE_COMMA,                 // ','
    K_TOKEN_TYPE_SEMI,                  // ';'
    K_TOKEN_TYPE_COLON,                 // ':'
    K_TOKEN_TYPE_PERIOD,                // '.'
    K_TOKEN_TYPE_DOUBLE_QUOTE,          // '"'
    K_TOKEN_TYPE_QUOTE,                 // '\''
    K_TOKEN_TYPE_POUND,                 // '#'
    K_TOKEN_TYPE_FUNC,                  // func
    K_TOKEN_TYPE_STRING,                // string
    K_TOKEN_TYPE_ARRAY,                 // array
    K_TOKEN_TYPE_NULL                   // null
} K_TOKEN_TYPE;

/*
 =======================================================================================
enum to identify a type of token value a token has. can and will be none, sometimes
=======================================================================================
*/
typedef enum K_TOKEN_VALUE_TYPE {
    K_TOKEN_VALUE_TYPE_NONE,
    K_TOKEN_VALUE_TYPE_CHARACTER,
    K_TOKEN_VALUE_TYPE_NUMBER,
    K_TOKEN_VALUE_TYPE_BOOLEAN,
    K_TOKEN_VALUE_TYPE_ENUM,
    K_TOKEN_VALUE_TYPE_POINTER,
    K_TOKEN_VALUE_TYPE_ARRAY,
    K_TOKEN_VALUE_TYPE_FUNCTION,
    K_TOKEN_VALUE_TYPE_IDENTIFIER,
    K_TOKEN_VALUE_TYPE_STRING,
    K_TOKEN_VALUE_TYPE_VOID,
    K_TOKEN_VALUE_TYPE_NULL,
} K_TOKEN_VALUE_TYPE;

/*
 =======================================================================================
struct describing a generated token. generated from source code
@type: type of token
@value_type: type of value for token (float, int, bool, none, etc)
@lexeme: the plain text name or id of this token
     union ------------------
@c_val: character value
@r_val: integer value
@r_val: floating point value
@e_val: enum value
@p_val: pointer value
@s_val: string value
------------------------
@last: the last token generated, if any. NULL otherwise
@next: the token generated after this one, if any. NULL otherwise
=======================================================================================
*/
typedef struct k_token_t k_token_t;
struct k_token_t {
    K_TOKEN_TYPE type;
    K_TOKEN_VALUE_TYPE value_type;
    k_token_string_t lexeme; 
    u64 hash;
    
    union {
        char c_val;
        r64 r_val;
        boolean b_val;
        u8 e_val;
        void *p_val;
        const char *s_val;
    };
    
    k_token_t *last;
    k_token_t *next;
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

#define K_LANG_OPERATOR_ADD			 	'+'
#define K_LANG_OPERATOR_SUB			 	'-'
#define K_LANG_OPERATOR_DIV			 	'/'
#define K_LANG_OPERATOR_MUL			 	'*'
#define K_LANG_OPERATOR_GREATER		 	'>'
#define K_LANG_OPERATOR_LESS				'<'
#define K_LANG_OPERATOR_MOD			 	'%'
#define K_LANG_OPERATOR_NOT			 	'!'
#define K_LANG_OPERATOR_EQ				  '='

#define K_LANG_SYMBOL_LEFT_PARENTHESES	  '('
#define K_LANG_SYMBOL_RIGHT_PARENTHESES	 ')'
#define K_LANG_SYMBOL_LEFT_BRACKET		  '['
#define K_LANG_SYMBOL_RIGHT_BRACKET		 ']'
#define K_LANG_SYMBOL_LEFT_BRACE			'{'
#define K_LANG_SYMBOL_RIGHT_BRACE		   '}'
#define K_LANG_SYMBOL_COMMA				 ','
#define K_LANG_SYMBOL_QUESTION			  '?'
#define K_LANG_SYMBOL_SEMI_COLON            ';'
#define K_LANG_SYMBOL_COLON                 ':'
#define K_LANG_SYMBOL_PERIOD				'.'
#define K_LANG_SYMBOL_DOUBLE_QUOTE		  '\"'
#define K_LANG_SYMBOL_QUOTE				 '\''
#define K_LANG_SYMBOL_POUND				 '#'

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
#define K_LANG_CHARACTER_SPACE			  ' ' 

#define K_LANG_CHARACTER_TERMINATOR_0       ' '
#define K_LANG_CHARACTER_TERMINATOR_1       '\0'
#define K_LANG_CHARACTER_TERMINATOR_2       '\n'
#define K_LANG_CHARACTER_TERMINATOR_3       '\r'
#define K_LANG_CHARACTER_TERMINATOR_4       '\t'
#define K_LANG_CHARACTER_TERMINATOR_5       '\v'

#define K_LANG_CHARACTER_EOF                -1

/*
==================================================================
language specific lexical keyword identifiers
==================================================================
*/
#define K_LANG_KEYWORD_NUMBER	    "num"	    // number type (internally this is r64)
#define K_LANG_KEYWORD_BOOLEAN      "boolean"   // bool type : true - false
#define K_LANG_KEYWORD_STRING       "string"	// string type
#define K_LANG_KEYWORD_ARRAY        "arr"	    // general purpose array type
#define K_LANG_KEYWORD_ENUM         "enum"	    // enum constants (array of ints with names)
#define K_LANG_KEYWORD_FOREACH      "foreach"   // for loop, type based: foreach(type in types)
#define K_LANG_KEYWORD_FOR          "for"	    // for loop, conditional based: for(int i = 0; i < c; ++i)
#define K_LANG_KEYWORD_IF           "if"		// condition
#define K_LANG_KEYWORD_ELSE         "else"	    // condition fallback
#define K_LANG_KEYWORD_ELSE_IF      "else if"   // condition
#define K_LANG_KEYWORD_STRUCT       "struct"	// object type for this lang
#define K_LANG_KEYWORD_FUNC         "func"	    // function decl
#define K_LANG_KEYWORD_VOID         "void"	    // none/null return type
#define K_LANG_KEYWORD_RETURN       "return"	// return from current expression stack
#define K_LANG_KEYWORD_BREAK        "break"	    // break from loop
#define K_LANG_KEYWORD_CONTINUE     "continue"  // skip whats left in a loop and continue
#define K_LANG_KEYWORD_LOCAL        "local"	    // scope locking
#define K_LANG_KEYWORD_CONST        "const"	    // const value: there is no cast that can make this not const
#define K_LANG_KEYWORD_NATIVE       "native"	// allows writing plain C in script that will be generated and bound. func can be called in script, even if native. this is like native function binding but inline
#define K_LANG_KEYWORD_GLOBAL       "global"	// if marked as global, the variable/function can be seen and used by any script in the same project
#define K_LANG_KEYWORD_IMPLEMENT    "implement" // identifies a script with a name. this must be at the top of any script file
#define K_LANG_KEYWORD_INSERT       "insert"    // this is like include but will literally insert an instance of this script as an expression array. it also means the insert instance maintains its state based on the script inserting it
#define K_LANG_KEYWORD_STATIC       "static"    // static is only used for functions. if marked static, functions cannot be inserted into any other script. thier instance belongs to the script its defined in and will only have ONE instance.
#define K_LANG_KEYWORD_TRUE         "true"      // boolean true (1) 
#define K_LANG_KEYWORD_FALSE        "false"     // boolean false (0)
#define K_LANG_KEYWORD_PRINT        "print"     // print statement
#define K_LANG_KEYWORD_NULL		    "null"      // null (0) assignment of an object

#endif //KLANG_LEXICAL_TYPES_H
