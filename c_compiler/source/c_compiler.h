/*
================================================================================================================================================================================================
c_compiler.h - core compiler source header
written by kyle langley in 2026 as a portfolio piece, seeking employement

notible mentions:

this work is a culmination of a few different learning resources / instruction and therefore will resemble
specific areas of other source material.

Creating a C Compiler From Scratch: https://dragonzap.com/course/creating-a-c-compiler-from-scratch
Modern Compiler Implementation in C: https://www.amazon.com/dp/052158390X?psc=1&ref=ppx_pop_dt_b_product_details
Build Your Own Programming Language: A programmer's guide to designing compilers, interpreters, and DSLs for solving modern computing problems:
https://www.amazon.com/dp/1800204809?ref_=ppx_hzsearch_conn_dt_b_fed_asin_title_3

No "AI", "Agent" or other generative large-language models was used in any part of this code base
================================================================================================================================================================================================
*/

#if !defined(_C_COMPILER_H_)
#define _C_COMPILER_H_

// external
#include <stdio.h>
#include <stdbool.h>
#include <string.h>

// internal
#include "c_compiler_int.h"
#include "c_assert.h"
#include "c_array.h"
#include "c_file_buffer.h"

// macro helpers

#define C_COMPILER_FAIL_ERROR(message) c_assert(0 == 1 && message)

#define C_COMPILER_STRING_EQUAL(str, str2) \
    (str && str2 && (strcmp(str, str2) == 0))

#define C_COMPILER_STACK_ALIGNMENT 16
#define C_COMPILER_STACK_PUSH_SIZE 4
#define C_COMPILER_ALIGN(size) (size % C_COMPILER_STACK_ALIGNMENT) ? size + (C_COMPILER_STACK_ALIGNMENT - (size % C_COMPILER_STACK_ALIGNMENT)) : size

#define C_COMPILER_NUMERIC_CASE \
    case '0':        \
    case '1':        \
    case '2':        \
    case '3':        \
    case '4':        \
    case '5':        \
    case '6':        \
    case '7':        \
    case '8':        \
    case '9'

#define C_COMPILER_OPERATOR_CASE_EXCLUDING_DIVISION \
    case '+':                            \
    case '-':                            \
    case '*':                            \
    case '>':                            \
    case '<':                            \
    case '^':                            \
    case '%':                            \
    case '!':                            \
    case '=':                            \
    case '~':                            \
    case '|':                            \
    case '&':                            \
    case '(':                            \
    case '[':                            \
    case ',':                            \
    case '.':                            \
    case '?'

#define C_COMPILER_SYMBOL_CASE \
    case '{':       \
    case '}':       \
    case ':':       \
    case ';':       \
    case '#':       \
    case '\\':      \
    case ')':       \
    case ']'

/*
========================================================
enum
lexical analysis return.
=========================================================
*/
enum {
	C_COMPILER_LEXICAL_ANALYSIS_OK,
	C_COMPILER_LEXICAL_ANALYSIS_ERROR,
};

/*
========================================================
enum
types of tokens parsed and processed.
=========================================================
*/
enum {
	C_COMPILER_TOKEN_TYPE_IDENTIFIER,
	C_COMPILER_TOKEN_TYPE_KEYWORD,
	C_COMPILER_TOKEN_TYPE_OPERATOR,
	C_COMPILER_TOKEN_TYPE_SYMBOL,
	C_COMPILER_TOKEN_TYPE_NUMBER,
	C_COMPILER_TOKEN_TYPE_STRING,
	C_COMPILER_TOKEN_TYPE_COMMENT,
	C_COMPILER_TOKEN_TYPE_NEWLINE
};

/*
========================================================
enum
number types used in tokens.
=========================================================
*/
enum {
	C_COMPILER_NUMBER_TYPE_NORMAL,
	C_COMPILER_NUMBER_TYPE_LONG,
	C_COMPILER_NUMBER_TYPE_FLOAT,
	C_COMPILER_NUMBER_TYPE_DOUBLE
};

/*
========================================================
enum
flag for custom operator.
=========================================================
*/
enum {
	C_COMPILER_TOKEN_FLAG_IS_CUSTOM_OPERATOR = 0b00000001
};

/*
========================================================
c_compiler file position
@line: line in file
@col: column in line, of file
@file_name: directory of the file
=========================================================
*/
typedef struct c_compiler_file_position_t {
	s32 line;
	s32 col;
	const char *file_name;
} c_compiler_file_position_t;

/*
========================================================
c_compiler token
@type: type of token (char, string, int, float, ptr, etc)
@flags: token flgas
@pos: file position (where is this token, relative to the source)
@union:
	c_val: character value
	s_val: string value
	i_num: 16 bit integer
	l_num: 32 bit integer
	ll_num: 64 bit integer
	r_num: 32 bit floating point
	rl_num: 64 bit float point
	any: void * of any other token type
@struct: token_number
	type: wtf is this for
@whitespace: is there whitespace between this token and next token
@between_brackets: is this token between brackets: ()
@between_arguments: is this token between function call arguments
=========================================================
*/
typedef struct c_compiler_token_t {
	s32 type;
	s32 flags;
	c_compiler_file_position_t pos;
	union {
		char c_val;
		const char *s_val;
		s16 i_num;
		s32 l_num;
		s32 ll_num;
		r32 r_num;
		r32 rl_num;
		void *any;
	};

	struct token_number {
		s32 type;
	} num;

	boolean whitespace;
	const char *between_brackets;
	const char *between_arguments;
} c_compiler_token_t;

/*
========================================================
forward typedef for lex process
=========================================================
*/
typedef struct c_compiler_lexical_process_t c_compiler_lexical_process_t;

/*
========================================================
function pointer for lexical to process next character
@process: lexical process being used
return: next character in the lexical analysis
=========================================================
*/
typedef char (*C_COMPILER_LEXICAL_PROCESS_NEXT_CHAR)(c_compiler_lexical_process_t *process);

/*
========================================================
function pointer for lexical to peek next character
@process: lexical process being used
return: peek next character in the lexical analysis
=========================================================
*/
typedef char (*C_COMPILER_LEXICAL_PROCESS_PEEK_CHAR)(c_compiler_lexical_process_t *process);

/*
========================================================
function pointer for lexical to push character into process
@process: lexical process being used
@c: character to push
return: void
=========================================================
*/
typedef void (*C_COMPILER_LEXICAL_PROCESS_PUSH_CHAR)(c_compiler_lexical_process_t *process, char c);

/*
========================================================
struct holding funciton pointers used by lexical process
@next_char: retrieve and increment process to get next char
@peek_char: look at what the next char is but dont increment
@push_char: push character into the lexical process
=========================================================
*/
typedef struct c_compiler_lexical_process_functions_t {
	C_COMPILER_LEXICAL_PROCESS_NEXT_CHAR next_char;
	C_COMPILER_LEXICAL_PROCESS_PEEK_CHAR peek_char;
	C_COMPILER_LEXICAL_PROCESS_PUSH_CHAR push_char;
} c_compiler_lexical_process_functions_t;

/*
========================================================
forward typedef of compiler process
=========================================================
*/
typedef struct c_compiler_process_t c_compiler_process_t;

/*
========================================================
struct for lexical processing.
@pos: file position tracking
@tokens: array of tokens
@compiler: pointer to compilation processing object
@expression_count: current expression count
@parentheses: buffer to keep track of parentheses in source file
@arguments: buffer to keep track of arguements
@functions: functions used by the lexcial process when processinging source file
@user_data: internal data, specific to this program (programmer data)
=========================================================
*/
typedef struct c_compiler_lexical_process_t {
	c_compiler_file_position_t pos;
	c_array_t *tokens;
	c_compiler_process_t *compiler;

	s32 expression_count;

	c_source_file_buffer_t *parentheses;
	c_source_file_buffer_t *arguments;

	c_compiler_lexical_process_functions_t *functions;

	void *user_data;
} c_compiler_lexical_process_t;

/*
========================================================
enum
compiler file processing returns for success or fail.
=========================================================
*/
enum {
	C_COMPILER_FILE_COMPILED_OK,
	C_COMPILER_FAILED_WITH_ERRORS
};

/*
========================================================
enum
compiler flags for how to process the source material: exe or obj.
=========================================================
*/
enum {
	C_COMPILER_PROCESS_EXECUTE_NASM = 0b00000001,
	C_COMPILER_PROCESS_EXPORT_AS_OBJECT = 0b00000010,
};

/*
========================================================
struct used to keep track of scope
@flags: flags for this scope
@entities: chunks within the scope
@size: size of the scope
@parent: parent of this scope (scope of scope)

forward define so struct can have matching typed parent
=========================================================
*/
typedef struct c_compiler_scope_t c_compiler_scope_t;
struct c_compiler_scope_t {
	s32 flags;
	c_array_t *entities;
	u32 size;
	c_compiler_scope_t *parent;
};

/*
========================================================
enum
compiler symbol types.
=========================================================
*/
enum {
	C_COMPILER_SYMBOL_TYPE_NODE,
	C_COMPILER_SYMBOL_TYPE_NATIVE_FUNCTION,
	C_COMPILER_SYMBOL_TYPE_UNKNOWN
};

/*
========================================================
struct used to store a source symbol
@name: name of the symbol
@type: type of this symbol
@data: pointer to the data for this symbol
=========================================================
*/
typedef struct c_compiler_symbol_t {
	const char *name;
	s32 type;
	void *data;
} c_compiler_symbol_t;

/*
========================================================
enum describing code generation entry or exit points.
=========================================================
*/
enum {
	C_COMPILER_CODE_GEN_POINT_NONE,
	C_COMPILER_CODE_GEN_POINT_ENTRY,
	C_COMPILER_CODE_GEN_POINT_EXIT,
};

/*
========================================================
struct used to keep track of code generation
@type: type of this code gen point (entry, exit)
@id: id of this point
=========================================================
*/
typedef struct c_compiler_code_gen_point_t {
	u8 type;
	s32 id;
} c_compiler_code_gen_point_t;

/*
========================================================
define to limit the character length ASM labels used in string table
=========================================================
*/
#define C_COMPILER_STRING_TABLE_ASM_LABEL_LENGTH 64

/*
========================================================
struct used to manage string table elements and their mapping to assembly labels
@str: string that this element is releated to
@label: the assembly label that points to the memory where the string is found
=========================================================
*/
typedef struct c_compiler_string_table_element_t {
	const char *str;
	const char label[C_COMPILER_STRING_TABLE_ASM_LABEL_LENGTH];
} c_compiler_string_table_element_t;

/*
========================================================
struct used to manage switch statements in the code gen process
@current_id: current switch id
@switches: array of switch ids (s32) - stored current_id's
=========================================================
*/
typedef struct c_compiler_code_gen_switch_statement_t {
	s32 current_id;
	c_array_t *switches;
} c_compiler_code_gen_switch_statement_t;

/*
========================================================
struct used during the code generation process
@switch_stmt: held switch statements and their current id
@string_table: array of strings
@entry_points: array of code gen points, entry
@exit_points: array of code gen points, exit
@custom_data: const char * that will go into data section
@responses: array of responses
=========================================================
*/
typedef struct c_compiler_code_generator_t {
	c_compiler_code_gen_switch_statement_t switch_stmt;
	c_array_t *string_table;
	c_array_t *entry_points;
	c_array_t *exit_points;
	c_array_t *custom_data_section;
	c_array_t *responses;
} c_compiler_code_generator_t;

/*
========================================================
declaring structs to resolve function/struct circular dependancies
=========================================================
*/
typedef struct c_compiler_resolver_process_t            c_compiler_resolver_process_t;
typedef struct c_compiler_native_function_t             c_compiler_native_function_t;
typedef struct c_compiler_resolver_entity_t             c_compiler_resolver_entity_t;
typedef struct c_compiler_generator_t                   c_compiler_generator_t;
typedef struct c_compiler_node_t                        c_compiler_node_t;
typedef struct c_compiler_data_type_t                   c_compiler_data_type_t;

/*
========================================================
struct used during code generation by storing entity address(es)
and related data
@is_stack: is local stack
@offset: memory offset of entity
@address: mem address of entity
@base_address: root/base address to work from
=========================================================
*/
typedef struct c_compiler_generator_entity_address_t {
	boolean is_stack;
	u32 offset;
	const char *address;
	const char *base_address;
} c_compiler_generator_entity_address_t;

// helpers
#define C_COMPILER_GENERATOR_BEGIN_EXPRESSION(gen)
#define C_COMPILER_GENERATOR_END_EXPRESSION(gen) gen->end_exp(gen)

/*
========================================================
function pointer used to push asm prototype
=========================================================
*/
typedef void(*C_COMPILER_ASM_PUSH_PROTOTYPE)(const char *ins, ...);

/*
========================================================
function pointer used handle native function calls
=========================================================
*/
typedef void (*C_COMPILER_NATIVE_FUNCTION_CALL)(c_compiler_generator_t *generator, c_compiler_native_function_t *native_func, c_array_t *arguments);

/*
========================================================
function pointer used by the generator to generate expressions
=========================================================
*/
typedef void(*C_COMPILER_GENERATOR_GENERATE_EXPRESSION)(c_compiler_generator_t *generator, c_compiler_node_t *node, s32 flags);

/*
========================================================
function pointer used by the generator to manage entity address(es)
=========================================================
*/
typedef void (*C_COMPILER_GENERATOR_ENTITY_ADDRESS)(c_compiler_generator_t *generator, c_compiler_resolver_entity_t *entity, c_compiler_generator_entity_address_t *address_out);

/*
========================================================
function pointer used by the generator to end an expression
=========================================================
*/
typedef void(*C_COMPILER_GENERATOR_END_EXPRESSION)(c_compiler_generator_t *generator);

/*
========================================================
function pointer used by the generator for function return
=========================================================
*/
typedef void(*C_COMPILER_GENERATOR_FUNCTION_RETURN)(c_compiler_data_type_t *data_type, const char *fmt, ...);

/*
========================================================
[typedef declared above]
struct used as the compiler generates code
@asm_push: function ptr to push assembly
@gen_exp: function ptr to generate expression
@end_exp: function ptr for end expression
@entity_address: function ptr to get an entity address
@compiler: compiler used in this generation
@user_data: programmer data ptr
=========================================================
*/
struct c_compiler_generator_t {
	C_COMPILER_ASM_PUSH_PROTOTYPE asm_push;
	C_COMPILER_GENERATOR_GENERATE_EXPRESSION gen_exp;
	C_COMPILER_GENERATOR_END_EXPRESSION end_exp;
	C_COMPILER_GENERATOR_ENTITY_ADDRESS entity_address;
	C_COMPILER_GENERATOR_FUNCTION_RETURN ret;
	c_compiler_process_t *compiler;
	void *user_data;
};

/*
========================================================
[typedef declared above]
struct used as the compiler handles native functions
@name: name of the function
@callback: function ptr to the function
=========================================================
*/
struct c_compiler_native_function_t {
	const char *name;
	C_COMPILER_NATIVE_FUNCTION_CALL callback;
};

/*
========================================================
create native function for compiler
@compiler: compiler to u se
@name: name of function
@callback: function ptr of the native function
return: function addr/symbol of native function
=========================================================
*/
c_compiler_symbol_t *c_compiler_native_create_function(c_compiler_process_t *compiler, const char *name, c_compiler_native_function_t *callback);

/*
========================================================
get native function for compiler
@compiler: compiler to use
@name: name of function
return: native function found or NULL
=========================================================
*/
c_compiler_native_function_t *c_compiler_native_function_get(c_compiler_process_t *compiler, const char *name);

/*
========================================================
typedef declare for dependancies
=========================================================
*/
typedef struct c_compiler_preprocessor_function_argument_t      c_compiler_preprocessor_function_argument_t;
typedef struct c_compiler_preprocessor_included_file_t          c_compiler_preprocessor_included_file_t;
typedef struct c_compiler_preprocessor_definition_t             c_compiler_preprocessor_definition_t;
typedef struct c_compiler_preprocessor_t                        c_compiler_preprocessor_t;
typedef struct c_compiler_preprocessor_expression_t             c_compiler_preprocessor_expression_t;
typedef struct c_compiler_resolver_result_t                     c_compiler_resolver_result_t;
typedef struct c_compiler_resolver_scope_t                      c_compiler_resolver_scope_t;

/*
========================================================
function pointer used when dealing with static includes
=========================================================
*/
typedef void (*PREPROCESSOR_STATIC_INCLUDE_HANDLER_POST_CREATION)(c_compiler_preprocessor_t *preprocessor, c_compiler_preprocessor_included_file_t *included_file);

/*
========================================================
enum to define preprocessor definition types.
=========================================================
*/
enum {
	C_COMPILER_PREPROCESSOR_DEFINITION_STANDARD,
	C_COMPILER_PREPROCESSOR_DEFINITION_MACRO_FUNCTION,
	C_COMPILER_PREPROCESSOR_DEFINITION_NATIVE_CALLBACK,
	C_COMPILER_PREPROCESSOR_DEFINITION_TYPEDEF
};

/*
========================================================
struct to hold array of tokens, as a function arguement
@tokens: c_compiler_token_t typed array
=========================================================
*/
typedef struct c_compiler_preprocessor_function_argument_t {
	c_array_t *tokens;
} c_compiler_preprocessor_function_argument_t;

/*
========================================================
struct to hold array of function arguements, as c_compiler_preprocessor_function_argument_t
@arguments: c_compiler_preprocessor_function_argument_t typed array
=========================================================
*/
typedef struct c_compiler_preprocessor_function_arguments_t {
	c_array_t *arguments;
} c_compiler_preprocessor_function_arguments_t;

/*
========================================================
fucntion pointer to evaluate native function call definition
@definition: preprocessor definition to eval
@arguements: arguments to eval
return: s32 evaluation value : see c_preprocessor.c -> c_preprocessor_definition_evaluated_value_for_native
=========================================================
*/
typedef s32(*C_COMPILER_PREPROCESSOR_DEFINITION_NATIVE_CALL_EVALUATE)(c_compiler_preprocessor_definition_t *definition, c_compiler_preprocessor_function_arguments_t *arguments);

/*
========================================================
function pointer used by preprocessor to get native function call value
@definition: preprocessor definition to get call value from
@arguements: and the arguements of the native func
return: array of preprocessor defs
=========================================================
*/
typedef c_array_t *(*C_COMPILER_PREPROCESSOR_DEFINITION_NATIVE_CALL_VALUE)(c_compiler_preprocessor_definition_t *definition, c_compiler_preprocessor_function_arguments_t *arguments);

/*
========================================================
struct representing preprocessor definition
@type: type of definition
@name: name of the definition
@union:
		struct: _standard_preprocessor_definition_
			@value: array of value tokens
			@arguements: array of arguements
		@standard: standard preprocessor defintion
		struct: _typedef_preprocessor_definition_
			@values: array of value tokens. values can be multiple lines
		@type_definition: a typedef
		struct: _native_callback_preprocessor_definition_
			@evalute: function pointer to evaluate this definition
			@value: function pointer to the value of this definition
		@native: function pointers to eval this def
@preprocessor:
=========================================================
*/
struct c_compiler_preprocessor_definition_t {
	s32 type;
	const char *name;
	union {

		struct _standard_preprocessor_definition_ {
			c_array_t *value;
			c_array_t *arguments;
		} standard;

		struct _typedef_preprocessor_definition_ {
			c_array_t *value;
		} type_definition;

		struct _native_callback_preprocessor_definition_ {
			C_COMPILER_PREPROCESSOR_DEFINITION_NATIVE_CALL_EVALUATE evaluate;
			C_COMPILER_PREPROCESSOR_DEFINITION_NATIVE_CALL_VALUE value;
		} native;
	};
	c_compiler_preprocessor_t *preprocessor;
};

/*
========================================================
the max length of a filename, when preprocessor is finding included
files

note: this is an enforcement of the "standard" between win32 and linux for
individual file names
=========================================================
*/
#define C_COMPILER_PREPROCESSOR_INCLUDE_FILE_NAME_MAX_LENGTH 255

/*
========================================================
struct to keep track of an included file, by its name
@filename: buffer that keeps string of the included file path
=========================================================
*/
typedef struct c_compiler_preprocessor_included_file_t {
	char filename[C_COMPILER_PREPROCESSOR_INCLUDE_FILE_NAME_MAX_LENGTH];
} c_compiler_preprocessor_included_file_t ;

/*
========================================================
function pointer to handle preprocessor includes
=========================================================
*/
typedef void(*C_COMPILER_PREPROCESSOR_STATIC_INCLUDE_HANDLER_POST_CREATION)(c_compiler_preprocessor_t *preprocessor, c_compiler_preprocessor_included_file_t *included_file);

/*
========================================================
get the function pointer for filename, specific to preprocessor static includes
=========================================================
*/
C_COMPILER_PREPROCESSOR_STATIC_INCLUDE_HANDLER_POST_CREATION c_compiler_preprocessor_static_include_handler_for(const char *filename);

/*
========================================================
[typedef declared above]
struct representing a preprocessor pass, used by the 'compiler'
@definitions: array of c_compiler_preprocessor_definitions
@expressionable: preprocess expressions
@compiler: compiler process
@includes: array of c_compiler_preprocessor_included_file_t *
=========================================================
*/
struct c_compiler_preprocessor_t {
	c_array_t *definitions;
	c_compiler_preprocessor_expression_t *expressionable;
	c_compiler_process_t *compiler;
	c_array_t *includes;
};

/*
========================================================
creates a compiler preprocess
@compiler: compiler process to run preprocessor for
return: preprocessor object
=========================================================
*/
c_compiler_preprocessor_t *c_compiler_preprocessor_create(c_compiler_process_t *compiler);

/*
========================================================
run the compile process preprocessor
@compiler: compiler to run
return: void
=========================================================
*/
void c_compiler_preprocessor_run(c_compiler_process_t *compiler);

/*
========================================================
struct representing a compiler process
@flags: compiler flags: how should this process (file) be compiled
@pos: current file position
	struct: compiler_process_input_file
		@fp: file pointer to source code
		@abs_path: absolute path to the source code file
@c_file: code input file
@o_file: code output file
@token_original: original token array, withh definitions and source code tokens, as well as preprocessor
@tokens: array of tokens from lexcial analysis
@nodes: array of nodes
@node_tree: array of array of nodes (nodes * ptr)
	struct:
		@root: scope root
		@current: current scope
@scope: current scope
	struct:
		@table: array of active symbols as a 'table': c_compiler_symbol_t
		@tables: array of arrays of tables:
@symbols: current function symbol(s) table(s)
@generator: code generator
@resolver: code resolution
@include_dirs: strings to include directories
@preprocessor: preprocess
=========================================================
*/
struct c_compiler_process_t {
	s32 flags;
	c_compiler_file_position_t pos;

	struct _compile_process_input_file_ {
		FILE *fp;
		const char *abs_path;
	} c_file;

	FILE *o_file;

	c_array_t *token_original;
	c_array_t *tokens;
	c_array_t *nodes;
	c_array_t *node_tree;

	struct {
		c_compiler_scope_t *root;
		c_compiler_scope_t *current;
	} scope;

	struct {
		c_array_t *table;
		c_array_t *tables;
	} symbols;

	c_compiler_code_generator_t *generator;
	c_compiler_resolver_process_t *resolver;
	c_array_t *include_dirs;
	c_compiler_preprocessor_t *preprocessor;
};

/*
=========================================================
enum for parsing success or failure.
=========================================================
*/
enum {
	C_COMPILER_PARSE_OK,
	C_COMPILER_PARSE_GENERAL_ERROR
};

/*
=========================================================
enum for validation success or failure.
=========================================================
*/
enum {
	C_COMPILER_VALIDATION_OK,
	C_COMPILER_VALIDATION_GENERAL_ERROR
};

/*
=========================================================
enum for code-gen success or failure.
=========================================================
*/
enum {
	C_COMPILER_CODEGEN_OK,
	C_COMPILER_CODEGEN_GENERAL_ERROR
};

/*
=========================================================
enum for node types. ;
=========================================================
*/
enum {
	C_COMPILER_NODE_TYPE_EXPRESSION,
	C_COMPILER_NODE_TYPE_EXPRESSION_PARENTHESES,
	C_COMPILER_NODE_TYPE_NUMBER,
	C_COMPILER_NODE_TYPE_IDENTIFIER,
	C_COMPILER_NODE_TYPE_STRING,
	C_COMPILER_NODE_TYPE_VARIABLE,
	C_COMPILER_NODE_TYPE_VARIABLE_LIST,
	C_COMPILER_NODE_TYPE_FUNCTION,
	C_COMPILER_NODE_TYPE_BODY,
	C_COMPILER_NODE_TYPE_STATEMENT_RETURN,
	C_COMPILER_NODE_TYPE_STATEMENT_IF,
	C_COMPILER_NODE_TYPE_STATEMENT_ELSE,
	C_COMPILER_NODE_TYPE_STATEMENT_WHILE,
	C_COMPILER_NODE_TYPE_STATEMENT_DO_WHILE,
	C_COMPILER_NODE_TYPE_STATEMENT_FOR,
	C_COMPILER_NODE_TYPE_STATEMENT_BREAK,
	C_COMPILER_NODE_TYPE_STATEMENT_CONTINUE,
	C_COMPILER_NODE_TYPE_STATEMENT_SWITCH,
	C_COMPILER_NODE_TYPE_STATEMENT_CASE,
	C_COMPILER_NODE_TYPE_STATEMENT_DEFAULT,
	C_COMPILER_NODE_TYPE_STATEMENT_GOTO,
	C_COMPILER_NODE_TYPE_UNARY,
	C_COMPILER_NODE_TYPE_TENARY,
	C_COMPILER_NODE_TYPE_LABEL,
	C_COMPILER_NODE_TYPE_STRUCT,
	C_COMPILER_NODE_TYPE_UNION,
	C_COMPILER_NODE_TYPE_BRACKET,
	C_COMPILER_NODE_TYPE_CAST,
	C_COMPILER_NODE_TYPE_BLANK
};

/*
=========================================================
enum for node flags. ;
=========================================================
*/
enum {
	C_COMPILER_NODE_FLAG_INSIDE_EXPRESSION = 0b00000001,
	C_COMPILER_NODE_FLAG_IS_FORWARD_DECLARATION = 0b00000010,
	C_COMPILER_NODE_FLAG_HAS_VARIABLE_COMBINED = 0b00000100
};

/*
=========================================================
struct holding array of brackets
@brackets: array of brackets (c_compiler_node_t)
=========================================================
*/
typedef struct c_compiler_array_brackets_t {
	c_array_t *brackets;
} c_compiler_array_brackets_t;

/*
=========================================================
struct holding description of a data-type
@flags: data_type flags
@type: type of data_type (int, float, long, etc)
@secondary:
@type_str: type string
@type_size: sizeof the data type
@pointer_depth: depth of pointer, incremented and decremented during resolving. see c_compiler_resolver
	union:
		@struct_node: datatype as c_compiler_node_t
		@union_node: datatype as union node
	struct:
		@brackets: pointer to an array of brackets
		@size: total array size (data_type_size * number_of_index)
@array: data_type array of brackets
=========================================================
*/
struct c_compiler_data_type_t {
	s32 flags;
	s32 type;

	c_compiler_data_type_t *secondary;

	const char *type_str;
	u16 type_size;
	s32 pointer_depth;

	union {
		c_compiler_node_t *struct_node;
		c_compiler_node_t *union_node;
	};

	struct {
		c_compiler_array_brackets_t *brackets;
		s16 size;
	} array;
};

/*
=========================================================
struct representing a switch case
@index: index to the switch case
=========================================================
*/
typedef struct c_compiler_parsed_switch_case_t {
	s32 index;
} c_compiler_parsed_switch_case_t;

/*
=========================================================
struct representing a stack frame data
@data_type: data type pushed to the stack
=========================================================
*/
typedef struct c_compiler_stack_frame_data_t {
	c_compiler_data_type_t data_type;
} c_compiler_stack_frame_data_t;

/*
=========================================================
max stack push size for frame stack
=========================================================
*/
#define C_COMPILER_FRAME_STACK_PUSH_SIZE 4

/*
=========================================================
enum for frame element types.
=========================================================
*/
enum {
	C_COMPILER_STACK_FRAME_ELEMENT_TYPE_LOCAL_VARIABLE,
	C_COMPILER_STACK_FRAME_ELEMENT_TYPE_SAVED_REGISTER,
	C_COMPILER_STACK_FRAME_ELEMENT_TYPE_SAVED_BP,
	C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE,
	C_COMPILER_STACK_FRAME_ELEMENT_TYPE_UNKNOWN,
};

/*
=========================================================
enum for frame element flags.
=========================================================
*/
enum {
	C_COMPILER_STACK_FRAME_ELEMENT_FLAG_IS_PUSHED_ADDRESS = 0b00000001,
	C_COMPILER_STACK_FRAME_ELEMENT_FLAG_ELEMENT_NOT_FOUND = 0b00000010,
	C_COMPILER_STACK_FRAME_ELEMENT_FLAG_IS_NUMERICAL = 0b00000100,
	C_COMPILER_STACK_FRAME_ELEMENT_FLAG_HAS_DATATYPE = 0b00001000,
};

/*
=========================================================
struct representing a stack frame element
@flags: flags for this element
@type: type of frame element
@name: name of element
@offset_from_base_ptr: offset from the base pointer
@data: frame stack data
=========================================================
*/
typedef struct c_compiler_stack_frame_element_t {
	s32 flags;
	s32 type;
	const char *name;
	u32 offset_from_base_ptr;
	c_compiler_stack_frame_data_t data;
} c_compiler_stack_frame_element_t;

/*
=========================================================
pop stack from
@func_node: node
return: void
=========================================================
*/
void c_compiler_stackframe_pop(c_compiler_node_t *func_node);

/*
=========================================================
back element of stack frame
@func_node: node
return: stack frame element: back
=========================================================
*/
c_compiler_stack_frame_element_t *c_compiler_stackframe_back(c_compiler_node_t *func_node);

/*
=========================================================
check and expect the back to be of a name and type
@func_node: node
@expecting_type: type expected
@expecting_name: name expected
return: stack frame element, from back
=========================================================
*/
c_compiler_stack_frame_element_t *c_compiler_stackframe_back_expect(c_compiler_node_t *func_node, s32 expecting_type, const char *expecting_name);

/*
=========================================================
pop and check the back to be expecting name and type
@func_node: node
@expecting_type: type expected
@expecting_name: name expected
return: void
=========================================================
*/
void c_compiler_stackframe_pop_expecting(c_compiler_node_t *func_node, s32 expecting_type, const char *expecting_name);

/*
=========================================================
peek start of node
@func_node: node to peek start
return: void
=========================================================
*/
void c_compiler_stackframe_peek_start(c_compiler_node_t *func_node);

/*
=========================================================
peek node
@func_node: node to peek
return: stack frame element peeked at
=========================================================
*/
c_compiler_stack_frame_element_t *c_compiler_stackframe_peek(c_compiler_node_t *func_node);

/*
=========================================================
push element to node
@func_node: node
@element: element to push
return: void
=========================================================
*/
void c_compiler_stackframe_push(c_compiler_node_t *func_node, c_compiler_stack_frame_element_t *element);

/*
=========================================================
sub node with type and name, of amoutn
@func_node: node
@type: type of
@amount: amount of
return: void
=========================================================
*/
void c_compiler_stackframe_sub(c_compiler_node_t *func_node, s32 type, const char *name, s16 amount);

/*
=========================================================
add node with type and name, of amoutn
@func_node: node
@type: type of
@amount: amount of
return: void
=========================================================
*/
void c_compiler_stackframe_add(c_compiler_node_t *func_node, s32 type, const char *name, s16 amount);

/*
=========================================================
assert empty of func node stack
@func_node: node
return: void
=========================================================
*/
void c_compiler_stackframe_assert_empty(c_compiler_node_t *func_node);

/*
=========================================================
enum unary flag for left operand
=========================================================
*/
enum {
	C_COMPILER_UNARY_FLAG_IS_LEFT_OPERANDED_UNARY = 0b00000001,
};

/*
=========================================================
struct describing a compiler "unary operator" ++ / --
@flags: flags for unary
@op: operation
@operand: operand
	union:
		struct: indirection
		@depth: pointer depth
@indirection: indirection tracking
=========================================================
*/
typedef struct c_compiler_unary_t {
	s32 flags;
	const char *op;
	c_compiler_node_t *operand;
	union {
		struct indirection {
			s32 depth;
		} indirection;
	};
} c_compiler_unary_t;

/*
=========================================================
struct describing a struct or union
@name: name of the struct or union
@body_n: body node of struct or union
@var: variable node of the struct or union
=========================================================
*/
typedef struct c_compiler_struct_or_union_t {
	const char *name;
	c_compiler_node_t *body_n;
	c_compiler_node_t *var;
} c_compiler_struct_or_union_t;

/*
=========================================================
struct describing a for statemenmt
@init_node: int x = 0;
@cond_node: x < CAP
@loop_node:
@body_node:
=========================================================
*/
typedef struct c_compiler_for_stmt_t {
	c_compiler_node_t *init_node;
	c_compiler_node_t *cond_node;
	c_compiler_node_t *loop_node;
	c_compiler_node_t *body_node;
} c_compiler_for_stmt_t;

/*
=========================================================
struct describing a stack frame
@elements: stack frame elements
=========================================================
*/
typedef struct c_compiler_stack_frame_t {
	c_array_t *elements;
} c_compiler_stack_frame_t;


/*
=========================================================
struct representing a code body
@statements: array of c_compiler_statement_t
@size: size of the combined variables in this body
@padded: true if the variable size had to be increased cause padding in body
@largest_var_node: a pointer to the largest varibale node in statement array
=========================================================
*/
typedef struct c_compiler_body_t {
	c_array_t *statements;
	s16 size;
	boolean padded;
	c_compiler_node_t *largest_var_node;
} c_compiler_body_t;

/*
=========================================================
struct describing function arguements
@vars: array of variabls: expected to be C_COMPILER_NODE_TYPE_VARIABLE
@stack_addition: how much to add to (EBP - extended base pointer) to find first arguement
=========================================================
*/
typedef struct c_compiler_function_arguments_t {
	c_array_t *vector;
	s16 stack_addition;
} c_compiler_function_arguments_t;

/*
=========================================================
[typedef declared above]
struct describing a "node", which is a general union struct
to keep track of different compiler types, operations, and expectations.
@type: type of node
@flags: node flags
@pos: file position (c_compiler_file_position_t)
	struct: _node_binded_
		@owner: pointer to body node
		@function: pointer to the function this node is in
@binded: node bindings
	union: [node possible types]
		struct: _exp_
			@left: left value
			@right: right value
			@op: operation
	@exp: left <-> right value expression
		struct: _parenthesis_
			@exp: expression inside parenthesis node
	@parenthesis: parenthesis node tracking
		struct: _var_
			@type: data type of var
			@padding: data type padding
			@a_offset: the aligned offset
			@name: name of the var
			@val: value of the var
	@var: variable node tracking
		struct: _node_ternary_
			@true_node: node when ternary resolution is true
			@false_node: node when ternary resolution is false
	@ternary: variable for ternary tracking (? :)
		struct: _varlist_
			@list: array of node variables (c_compiler_node_t)
	@var: variable tracking
		struct: _bracket_
			@inner: is the C_COMPILER_NODE_TYPE_NUMBER of the bracket. [5] == 5
	@bracket: bracket node tracking
		struct: _struct_
			@name: name of the struct
			@body_n: body node
			@var: variable node
	@struct_or_union: representation of struct or union. dependent on type
	@body: representation of a code body
		struct: _function_
			@flags: special flags
			@r_type: return type of function
			@name: function name
			@args: function argument tracking
			@body_n: func pointer to body node or NULL if the function is a prototype
				struct: __stack_frame__
					@elements: array of c_compiler_stack_frame_element_t
			@frame: stack_frame_element tracking
	@stack_size: the stack size for all variables in this function
		struct: _statement_
			struct: __return_stmt__
				@exp: c_compiler_node_t *expression of the return
			@return_stmt: statement of the return
			struct: __if_stmt__
				@cond_node: c_compiler_node_t
				@body_node: c_compiler_node_t
				@next_node: c_compiler_node_t -> (if(condition) {} else {}) (else)
			@if_stmt: if statement
			struct: __else_stmt__
				@body_node: body node for else
			@else_stmt: else statement
			struct: __for_stmt__
				@init_node: init for loop
				@cond_node: condition for 'for loop'
				@loop_node: loop for 'for loop'
				@body_node: body for 'for loop'
			@for_stmt: for statement (loop with init, condition, and body)
			struct: __while_stmt__
				@exp_node: expression node
				@body_node: body node
			@while_stmt: while statement (loop with condition and body)
			struct: __switch_stmt__
				@exp: expression
				@body: code body
				@cases: array of switch cases
				@has_default_case: does this switch contain a "default" statement
			@switch_stmt: switch statement
			struct: __case_stmt__
				@exp: case expression
			@case_stmt: case
			struct: __goto_stmt__
				@label: goto node, by label
			@goto_stmt: goto
		struct: _node_label_
			@name: node label/name, as node
		@label: label
		struct: _cast_
			@data_type: data type of cast
			@operand: operand for cast
		@cast: casting
		@unary: unary op
	union:
		@cval: char value
		@sval: string value
		@inum: int (16 bit)
		@lnum: long (32 bit)
		@llnum: long long (64 bit)
		@fnum: floating point (32bit)
		@rnum: real
=========================================================
*/
struct c_compiler_node_t {
	s32 type;
	s32 flags;

	c_compiler_file_position_t pos;

	struct _node_binded_ {
		c_compiler_node_t *owner;
		c_compiler_node_t *function;
	} binded;

	union {
		struct _exp_ {
			c_compiler_node_t *left;
			c_compiler_node_t *right;
			const char *op;
		} exp;

		struct _parenthesis_ {
			c_compiler_node_t *exp;
		} parenthesis;

		struct _var_ {
			c_compiler_data_type_t type;
			s32 padding;
			s32 a_offset;
			const char *name;
			c_compiler_node_t *val;
		} var;

		struct _node_tenary_ {
			c_compiler_node_t *true_node;
			c_compiler_node_t *false_node;
		} tenary;

		struct _varlist_ {
			c_array_t *list;
		} var_list;

		struct _bracket_ {
			c_compiler_node_t *inner;
		} bracket;

		c_compiler_struct_or_union_t struct_or_union;

		c_compiler_body_t body;

		struct _function_ {
			s32 flags;
			c_compiler_data_type_t r_type;
			const char *name;

			c_compiler_function_arguments_t args;

			c_compiler_node_t *body_n;

			struct __stack_frame__ {
				c_array_t *elements;
			} frame;

			s16 stack_size;
		} func;

		struct _statement_ {
			struct __return_stmt__ {
				c_compiler_node_t *exp;
			} return_stmt;

			struct __if_stmt__ {
				c_compiler_node_t *cond_node;
				c_compiler_node_t *body_node;
				c_compiler_node_t *next;
			} if_stmt;

			struct __else_stmt__ {
				c_compiler_node_t *body_node;
			} else_stmt;

			c_compiler_for_stmt_t for_stmt;

			struct __while_stmt__ {
				c_compiler_node_t *exp_node;
				c_compiler_node_t *body_node;
			} while_stmt;

			struct __do_while_stmt__ {
				c_compiler_node_t *exp_node;
				c_compiler_node_t *body_node;
			} do_while_stmt;

			struct __switch_stmt__ {
				c_compiler_node_t *exp;
				c_compiler_node_t *body;
				c_array_t *cases;
				boolean has_default_case;
			} switch_stmt;

			struct __case_stmt__ {
				c_compiler_node_t *exp;
			} case_stmt;

			struct __goto_stmt__ {
				c_compiler_node_t *label;
			} goto_stmt;
		} stmt;

		struct _node_label_ {
			c_compiler_node_t *name;
		} label;

		struct _cast_ {
			c_compiler_data_type_t data_type;
			c_compiler_node_t *operand;
		} cast;

		c_compiler_unary_t unary;
	};

	union {
		const char *s_val;
		char c_val;
		u32 i_num;
		s32 l_num;
		s32 ll_num;
		u32 ul_num;
		u32 ull_num;
		r32 f_num;
		r32 r_num;
	};
};

/*
=========================================================
enum for compiler entity flags.
=========================================================
*/
enum {
	C_COMPILER_RESOLVER_ENTITY_FLAG_IS_STACK = 0b00000001,
	C_COMPILER_RESOLVER_ENTITY_FLAG_NO_MERGE_WITH_NEXT_ENTITY = 0b00000010,
	C_COMPILER_RESOLVER_ENTITY_FLAG_NO_MERGE_WITH_LEFT_ENTITY = 0b00000100,
	C_COMPILER_RESOLVER_ENTITY_FLAG_DO_INDIRECTION = 0b00001000,
	C_COMPILER_RESOLVER_ENTITY_FLAG_JUST_USE_OFFSET = 0b00010000,
	C_COMPILER_RESOLVER_ENTITY_FLAG_IS_POINTER_ARRAY_ENTITY = 0b00100000,
	C_COMPILER_RESOLVER_ENTITY_FLAG_WAS_CASTED = 0b01000000,
	C_COMPILER_RESOLVER_ENTITY_FLAG_USES_ARRAY_BRACKETS = 0b10000000
};

/*
=========================================================
enum for compiler entity types.
=========================================================
*/
enum {
	C_COMPILER_RESOLVER_ENTITY_TYPE_VARIABLE,
	C_COMPILER_RESOLVER_ENTITY_TYPE_FUNCTION,
	C_COMPILER_RESOLVER_ENTITY_TYPE_NATIVE_FUNCTION,
	C_COMPILER_RESOLVER_ENTITY_TYPE_STRUCTURE,
	C_COMPILER_RESOLVER_ENTITY_TYPE_FUNCTION_CALL,
	C_COMPILER_RESOLVER_ENTITY_TYPE_ARRAY_BRACKET,
	C_COMPILER_RESOLVER_ENTITY_TYPE_RULE,
	C_COMPILER_RESOLVER_ENTITY_TYPE_GENERAL,
	C_COMPILER_RESOLVER_ENTITY_TYPE_UNARY_GET_ADDRESS,
	C_COMPILER_RESOLVER_ENTITY_TYPE_UNARY_INDIRECTION,
	C_COMPILER_RESOLVER_ENTITY_TYPE_UNSUPPORTED,
	C_COMPILER_RESOLVER_ENTITY_TYPE_CAST
};

/*
=========================================================
enum for resolver scope flag.
=========================================================
*/
enum {
	C_COMPILER_RESOLVER_SCOPE_FLAG_IS_STACK = 0b00000001
};

/*
=========================================================
function pointer for resolver for new array bracket entity
@result: resolver result
@array_entity_node: arrqay entity nodes
return: void
=========================================================
*/
typedef void *(*C_COMPILER_RESOLVER_NEW_ARRAY_BRACKET_ENTITY)(c_compiler_resolver_result_t *result, c_compiler_node_t *array_entity_node);

/*
=========================================================
function pointer for resolver to delte scope
@scope: scope to delete
return: void
=========================================================
*/
typedef void (*C_COMPILER_RESOLVER_DELETE_SCOPE)(c_compiler_resolver_scope_t *scope);

/*
=========================================================
function pointer for resolver to delete entity
@entity: entity to delete
return: void
=========================================================
*/
typedef void (*C_COMPILER_RESOLVER_DELETE_ENTITY)(c_compiler_resolver_entity_t *entity);

/*
=========================================================
function pointer for resolver to merge entities
@process: resolver process
@result: resolver result
@left_entity: left entity to merge
@right_entity: right entity to merge
return: merged entity object
=========================================================
*/
typedef c_compiler_resolver_entity_t *(*C_COMPILER_RESOLVER_MERGE_ENTITIES)(c_compiler_resolver_process_t *process, c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *left_entity, c_compiler_resolver_entity_t *right_entity);

/*
=========================================================
function pointer to make a private entity pointer. this is private data for the programmer
@entity: resolve entity
@node: node
@offset: offset from base poitert
@scope: scope object
return: void * of the new private entity
=========================================================
*/
typedef void *(*C_COMPILER_RESOLVER_MAKE_PRIVATE)(c_compiler_resolver_entity_t *entity, c_compiler_node_t *node, s32 offset, c_compiler_resolver_scope_t *scope);

/*
=========================================================
function pointer for resolver to set result base
@result: resolver result
@base_entity: base entity object
return: void
=========================================================
*/
typedef void (*C_COMPILER_RESOLVER_SET_RESULT_BASE)(c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *base_entity);

/*
=========================================================
struct type containing function pointers for resolver to use
@new_array_entity:
@delete_scope:
@delete_entity:
@merge_entities:
@make_private:
@set_result_base:
=========================================================
*/
typedef struct c_compiler_resolver_callbacks_t {
	C_COMPILER_RESOLVER_NEW_ARRAY_BRACKET_ENTITY new_array_entity;
	C_COMPILER_RESOLVER_DELETE_SCOPE delete_scope;
	C_COMPILER_RESOLVER_DELETE_ENTITY delete_entity;
	C_COMPILER_RESOLVER_MERGE_ENTITIES merge_entities;
	C_COMPILER_RESOLVER_MAKE_PRIVATE make_private;
	C_COMPILER_RESOLVER_SET_RESULT_BASE set_result_base;
} c_compiler_resolver_callbacks_t;

/*
=========================================================
compiler resolver process: used to resolve scopews
	struct: _resolver_scopes_
		@root: root scope
		@current: current scope
@scope: scope object
@compiler: compiler process
@callbacks: callback function pointers used by this process
=========================================================
*/
typedef struct c_compiler_resolver_process_t {
	struct _resolver_scopes_ {
		c_compiler_resolver_scope_t *root;
		c_compiler_resolver_scope_t *current;
	} scope;

	c_compiler_process_t *compiler;
	c_compiler_resolver_callbacks_t callbacks;
} c_compiler_resolver_process_t;

/*
=========================================================
compiler resolver data, holds an array of c_compiler_resolver_entity_t
@entities: entities array
=========================================================
*/
typedef struct c_compiler_resolver_data_t {
	c_array_t *entities;
} c_compiler_resolver_data_t;

/*
=========================================================
resolver entity scope type.
=========================================================
*/
enum {
	C_COMPILER_RESOLVER_DEFAULT_ENTITY_TYPE_STACK,
	C_COMPILER_RESOLVER_DEFAULT_ENTITY_TYPE_SYMBOL
};

/*
=========================================================
resolver entity flag.
=========================================================
*/
enum {
	C_COMPILER_RESOLVER_DEFAULT_ENTITY_FLAG_IS_LOCAL_STACK = 0b00000001
};

/*
=========================================================
resolver entity data types.
=========================================================
*/
enum {
	C_COMPILER_RESOLVER_DEFAULT_ENTITY_DATA_TYPE_VARIABLE,
	C_COMPILER_RESOLVER_DEFAULT_ENTITY_DATA_TYPE_FUNCTION,
	C_COMPILER_RESOLVER_DEFAULT_ENTITY_DATA_TYPE_ARRAY_BRACKET,
};

/*
=========================================================
char buffer size for default entity address buffers
=========================================================
*/
#define C_COMPILER_RESOLVE_DEFAULT_ENTITY_ADDRESS_LENGTH 64

/*
=========================================================
resovler struct representing default entity data
@type: variable, function, struct, etc
@address: this is the address. example: [ebp-4], [var_name+4]
@base_address: example: ebp, var_name
@offset: offset within address and base
@flags: entity data flags
=========================================================
*/
typedef struct c_compiler_resolver_default_entity_data_t {
	s32 type;
	char address[C_COMPILER_RESOLVE_DEFAULT_ENTITY_ADDRESS_LENGTH];
	char base_address[C_COMPILER_RESOLVE_DEFAULT_ENTITY_ADDRESS_LENGTH];
	s32 offset;
	s32 flags;
} c_compiler_resolver_default_entity_data_t;

/*
=========================================================
 resolver default scope data type.
=========================================================
*/
typedef s32 c_compiler_resolver_default_scope_data_t;

/*
=========================================================
resolver result flags.
=========================================================
*/
enum {
	C_COMPILER_RESOLVER_RESULT_FLAG_FAILED = 0b00000001,
	C_COMPILER_RESOLVER_RESULT_FLAG_RUNTIME_NEEDED_TO_FINISH_PATH = 0b00000010,
	C_COMPILER_RESOLVER_RESULT_FLAG_PROCESSING_ARRAY_ENTITIES = 0b00000100,
	C_COMPILER_RESOLVER_RESULT_FLAG_HAS_POINTER_ARRAY_ACCESS = 0b00001000,
	C_COMPILER_RESOLVER_RESULT_FLAG_FIRST_ENTITY_LOAD_TO_EBX = 0b00010000,
	C_COMPILER_RESOLVER_RESULT_FLAG_FIRST_ENTITY_PUSH_VALUE = 0b00100000,
	C_COMPILER_RESOLVER_RESULT_FLAG_FINAL_INDIRECTION_REQUIRED_FOR_VALUE = 0b01000000,
	C_COMPILER_RESOLVER_RESULT_FLAG_DOES_GET_ADDRESS = 0b10000000
};

/*
=========================================================
struct type to represent a resolver result
@first_entity: first entity in the result
@identifier: is the variable at the start of this expression
@last_struct_or_union_entity: last struct or union entity discovered
@data: resolver data. holds entities array
@entity: the resolver entity root
@last_entity: the last resolver entity
@flags: resolver flags;
@count: number of entities
	struct: _resolver_result_base_
		@address: result address
		@base_address: the base address of the result
@base: result base address tracking and offset
=========================================================
*/
typedef struct c_compiler_resolver_result_t {
	c_compiler_resolver_entity_t *first_entity_const;
	c_compiler_resolver_entity_t *identifier;
	c_compiler_resolver_entity_t *last_struct_union_entity;
	c_compiler_resolver_data_t data;
	c_compiler_resolver_entity_t *entity;
	c_compiler_resolver_entity_t *last_entity;
	s32 flags;
	s16 count;

	struct _resolver_result_base_ {
		char address[C_COMPILER_RESOLVE_DEFAULT_ENTITY_ADDRESS_LENGTH];
		char base_address[C_COMPILER_RESOLVE_DEFAULT_ENTITY_ADDRESS_LENGTH];
		s32 offset;
	} base;
} c_compiler_resolver_result_t;

/*
=========================================================
[typedef declared above]
struct representing resolver scope
@flags: resolver scope flags
@entities: array of entities
@next: next scope
@prev: previous scope
@user_data: private user data
=========================================================
*/
struct c_compiler_resolver_scope_t {
	s32 flags;
	c_array_t *entities;
	c_compiler_resolver_scope_t *next;
	c_compiler_resolver_scope_t *prev;
	void *user_data;
};

/*
=========================================================
struct describing compiler resolver entity rule
	struct: _resolver_entity_rule_left_
		@flags: left rule flags
		@left: left flags;
	@left: left side rule
	struct: _resolver_entity_rule_right_
		@flags: right rule flags
		@right: right flags
	@right: right side rule
=========================================================
*/
typedef struct c_compiler_resolver_entity_rule_t {
	struct _resolver_entity_rule_left_ {
		s32 flags;
	} left;

	struct _resolver_entity_rule_right_ {
		s32 flags;
	} right;
} c_compiler_resolver_entity_rule_t;

/*
=========================================================
[typedef declared above]
struct representing resolver entity
@type: type of entity
@flags: flags for entity
@name: name of the resolve entity: function name, variable name, etc.
@offset: offset from the stack: EBP + (offset) [EBP is the "extended base pointer", which is a stack frame pointer to manage function calls, local variables, and parameters]
@node: compiler node the entity is related to
	union: (possible resolver entity types)
		struct: __resolver_entity_var_data__
			@data_type: the data type used in/for this reesolver entity
				struct: ___resolver_array_runtime___
					@data_type: runtime data type
					@index_node: index node, represented as compiler node
				@array_runtime: runtime array of nodes and associated data types
		@var_data: entity variable data
		struct: __resolver_array__
			@data_type: resolver array data type
			@index_node: compiler node that is of the index in this array
		@array: resolver array
		struct: __resolver_entity_function_call_data__
			@arguments: array of function arguments
			@stack_size: total bytes used by the function call
		@func_call_data: function call data
		@rule: entity left <-> right rules
		struct: __resolver_indirection__
			@depth: depth of the indirection
		@indirection: indirection depth
		struct: __resolver_native_function__
			@symbol: function symbol
		@native_func: native function object
	struct: _entity_last_resolve_
		@referencing_node: last resolve node from entity
	@last_resolve: last resolve of the entity
	@data_type: data type of this resolve entity
	@scope: scope this entity belongs to
	@result: result of the resolver
	@resolver: resolver process
	@user_data: private user data
	@next: next entity
	@prev: previous entity
=========================================================
*/
struct c_compiler_resolver_entity_t {
	s32 type;
	s32 flags;
	const char *name;
	s32 offset;
	c_compiler_node_t *node;

	union {
		struct __resolver_entity_var_data__ {
			c_compiler_data_type_t data_type;
			struct ___resolver_array_runtime___ {
				c_compiler_data_type_t data_type;
				c_compiler_node_t *index_node;
			} array_runtime;
		} var_data;

		struct __resolver_array__ {
			c_compiler_data_type_t data_type;
			c_compiler_node_t *array_index_node;
			s32 index;
		} array;

		struct __resolver_entity_function_call_data__ {
			c_array_t *arguments;
			s16 stack_size;
		} func_call_data;

		c_compiler_resolver_entity_rule_t rule;

		struct __resolver_indirection__ {
			s32 depth;
		} indirection;

		struct __resolver_native_function__ {
			c_compiler_symbol_t *symbol;
		} native_func;
	};

	struct _entity_last_resolve_ {
		c_compiler_node_t *referencing_node;
	} last_resolve;

	c_compiler_data_type_t data_type;
	c_compiler_resolver_scope_t *scope;
	c_compiler_resolver_result_t *result;
	c_compiler_resolver_process_t *resolver;
	c_compiler_resolver_entity_t *next;
	c_compiler_resolver_entity_t *prev;

	void *user_data;
};

/*
=========================================================
enum for compiler data type flags.
=========================================================
*/
enum {
	C_COMPILER_DATATYPE_FLAG_IS_SIGNED = 0b00000001,
	C_COMPILER_DATATYPE_FLAG_IS_STATIC = 0b00000010,
	C_COMPILER_DATATYPE_FLAG_IS_CONST = 0b00000100,
	C_COMPILER_DATATYPE_FLAG_IS_POINTER = 0b00001000,
	C_COMPILER_DATATYPE_FLAG_IS_ARRAY = 0b00010000,
	C_COMPILER_DATATYPE_FLAG_IS_EXTERN = 0b00100000,
	C_COMPILER_DATATYPE_FLAG_IS_RESTRICT = 0b01000000,
	C_COMPILER_DATATYPE_FLAG_IGNORE_TYPE_CHECKING = 0b10000000,
	C_COMPILER_DATATYPE_FLAG_IS_SECONDARY = 0b100000000,
	C_COMPILER_DATATYPE_FLAG_STRUCT_UNION_NO_NAME = 0b1000000000,
	C_COMPILER_DATATYPE_FLAG_IS_LITERAL = 0b10000000000,
};

/*
=========================================================
enum for compiler data types.
=========================================================
*/
enum {
	C_COMPILER_DATA_TYPE_VOID,
	C_COMPILER_DATA_TYPE_CHAR,
	C_COMPILER_DATA_TYPE_SHORT,
	C_COMPILER_DATA_TYPE_INTEGER,
	C_COMPILER_DATA_TYPE_LONG,
	C_COMPILER_DATA_TYPE_FLOAT,
	C_COMPILER_DATA_TYPE_DOUBLE,
	C_COMPILER_DATA_TYPE_STRUCT,
	C_COMPILER_DATA_TYPE_UNION,
	C_COMPILER_DATA_TYPE_UNKNOWN
};

/*
=========================================================
enum for compiler data type expectations.
=========================================================
*/
enum {
	C_COMPILER_DATA_TYPE_EXPECT_PRIMITIVE,
	C_COMPILER_DATA_TYPE_EXPECT_UNION,
	C_COMPILER_DATA_TYPE_EXPECT_STRUCT
};


/*
=========================================================
enum for compiler data sizes
=========================================================
*/
enum {
	C_COMPILER_DATA_SIZE_ZERO = 0,
	C_COMPILER_DATA_SIZE_BYTE = 1,
	C_COMPILER_DATA_SIZE_WORD = 2,
	C_COMPILER_DATA_SIZE_DWORD = 4,
	C_COMPILER_DATA_SIZE_DDWORD = 8
};

/*
=========================================================
enum for compiler expression flags.
=========================================================
*/
enum {
	C_COMPILER_EXPRESSION_FLAG_RIGHT_NODE = 0b0000000000000001,
	C_COMPILER_EXPRESSION_IN_FUNCTION_CALL_ARGUMENTS = 0b0000000000000010,
	C_COMPILER_EXPRESSION_IN_FUNCTION_CALL_LEFT_OPERAND = 0b0000000000000100,
	C_COMPILER_EXPRESSION_IS_ADDITION = 0b0000000000001000,
	C_COMPILER_EXPRESSION_IS_SUBTRACTION = 0b0000000000010000,
	C_COMPILER_EXPRESSION_IS_MULTIPLICATION = 0b0000000000100000,
	C_COMPILER_EXPRESSION_IS_DIVISION = 0b0000000001000000,
	C_COMPILER_EXPRESSION_IS_FUNCTION_CALL = 0b0000000010000000,
	C_COMPILER_EXPRESSION_INDIRECTION = 0b0000000100000000,
	C_COMPILER_EXPRESSION_GET_ADDRESS = 0b0000001000000000,
	C_COMPILER_EXPRESSION_IS_ABOVE = 0b0000010000000000,
	C_COMPILER_EXPRESSION_IS_ABOVE_OR_EQUAL = 0b0000100000000000,
	C_COMPILER_EXPRESSION_IS_BELOW = 0b0001000000000000,
	C_COMPILER_EXPRESSION_IS_BELOW_OR_EQUAL = 0b0010000000000000,
	C_COMPILER_EXPRESSION_IS_EQUAL = 0b0100000000000000,
	C_COMPILER_EXPRESSION_IS_NOT_EQUAL = 0b1000000000000000,
	C_COMPILER_EXPRESSION_LOGICAL_AND = 0b10000000000000000,
	C_COMPILER_EXPRESSION_LOGICAL_OR = 0b100000000000000000,
	C_COMPILER_EXPRESSION_IN_LOGICAL_EXPRESSION = 0b1000000000000000000,
	C_COMPILER_EXPRESSION_IS_BITSHIFT_LEFT = 0b10000000000000000000,
	C_COMPILER_EXPRESSION_IS_BITSHIFT_RIGHT = 0b100000000000000000000,
	C_COMPILER_EXPRESSION_IS_BITWISE_OR = 0b1000000000000000000000,
	C_COMPILER_EXPRESSION_IS_BITWISE_AND = 0b10000000000000000000000,
	C_COMPILER_EXPRESSION_IS_BITWISE_XOR = 0b100000000000000000000000,
	C_COMPILER_EXPRESSION_IS_NOT_ROOT_NODE = 0b1000000000000000000000000,
	C_COMPILER_EXPRESSION_IS_ASSIGNMENT = 0b10000000000000000000000000,
	C_COMPILER_IS_ALONE_STATEMENT = 0b100000000000000000000000000,
	C_COMPILER_EXPRESSION_IS_UNARY = 0b1000000000000000000000000000,
	C_COMPILER_IS_STATEMENT_RETURN = 0b10000000000000000000000000000,
	C_COMPILER_IS_RIGHT_OPERAND_OF_ASSIGNMENT = 0b100000000000000000000000000000,
	C_COMPILER_IS_LEFT_OPERAND_OF_ASSIGNMENT = 0b1000000000000000000000000000000,
	C_COMPILER_EXPRESSION_IS_MODULAS = 0b10000000000000000000000000000000,
};

/*
=========================================================
macro helper for expression generation, specific to "math" types
=========================================================
*/
#define C_COMPILER_EXPRESSION_GEN_MATHABLE (       \
    C_COMPILER_EXPRESSION_IS_ADDITION |           \
    C_COMPILER_EXPRESSION_IS_SUBTRACTION |        \
    C_COMPILER_EXPRESSION_IS_MULTIPLICATION |     \
    C_COMPILER_EXPRESSION_IS_DIVISION |           \
    C_COMPILER_EXPRESSION_IS_MODULAS |            \
    C_COMPILER_EXPRESSION_IS_FUNCTION_CALL |      \
    C_COMPILER_EXPRESSION_INDIRECTION |           \
    C_COMPILER_EXPRESSION_GET_ADDRESS |           \
    C_COMPILER_EXPRESSION_IS_ABOVE |              \
    C_COMPILER_EXPRESSION_IS_ABOVE_OR_EQUAL |     \
    C_COMPILER_EXPRESSION_IS_BELOW |              \
    C_COMPILER_EXPRESSION_IS_BELOW_OR_EQUAL |     \
    C_COMPILER_EXPRESSION_IS_EQUAL |              \
    C_COMPILER_EXPRESSION_IS_NOT_EQUAL |          \
    C_COMPILER_EXPRESSION_LOGICAL_AND |           \
    C_COMPILER_EXPRESSION_LOGICAL_OR |            \
    C_COMPILER_EXPRESSION_IN_LOGICAL_EXPRESSION | \
    C_COMPILER_EXPRESSION_IS_BITSHIFT_LEFT |      \
    C_COMPILER_EXPRESSION_IS_BITSHIFT_RIGHT |     \
    C_COMPILER_EXPRESSION_IS_BITWISE_OR |         \
    C_COMPILER_EXPRESSION_IS_BITWISE_AND |        \
    C_COMPILER_EXPRESSION_IS_BITWISE_XOR)


/*
=========================================================
macro helper for expression uninheritable flags
=========================================================
*/
#define C_COMPILER_EXPRESSION_UNINHERITABLE_FLAGS (            \
      C_COMPILER_EXPRESSION_FLAG_RIGHT_NODE | C_COMPILER_EXPRESSION_IN_FUNCTION_CALL_ARGUMENTS | \
      C_COMPILER_EXPRESSION_IS_ADDITION | C_COMPILER_EXPRESSION_IS_MODULAS | C_COMPILER_EXPRESSION_IS_SUBTRACTION | C_COMPILER_EXPRESSION_IS_MULTIPLICATION | \
      C_COMPILER_EXPRESSION_IS_DIVISION | C_COMPILER_EXPRESSION_IS_ABOVE | C_COMPILER_EXPRESSION_IS_ABOVE_OR_EQUAL | \
      C_COMPILER_EXPRESSION_IS_BELOW | C_COMPILER_EXPRESSION_IS_BELOW_OR_EQUAL | C_COMPILER_EXPRESSION_IS_EQUAL |    \
      C_COMPILER_EXPRESSION_IS_NOT_EQUAL | C_COMPILER_EXPRESSION_LOGICAL_AND | \
      C_COMPILER_EXPRESSION_IS_BITSHIFT_LEFT | C_COMPILER_EXPRESSION_IS_BITSHIFT_RIGHT | \
      C_COMPILER_EXPRESSION_IS_BITWISE_OR | C_COMPILER_EXPRESSION_IS_BITWISE_AND | C_COMPILER_EXPRESSION_IS_BITWISE_XOR | C_COMPILER_EXPRESSION_IS_ASSIGNMENT | C_COMPILER_IS_ALONE_STATEMENT)

/*
=========================================================
enum compiler struct rules.
=========================================================
*/
enum {
	C_COMPILER_STRUCT_ACCESS_BACKWARDS = 0b00000001,
	C_COMPILER_STRUCT_STOP_AT_POINTER_ACCESS = 0b00000010
};

/*
=========================================================
enum compiler native flag. set for native functions
=========================================================
*/
enum {
	FUNCTION_NODE_FLAG_IS_NATIVE = 0b00000001,
};

/*
=========================================================
compile file include
@file_name: name of the file
@parent_process: process
return: c_compiler_process_t instance or NULL
=========================================================
*/
c_compiler_process_t *c_compiler_compile_include(const char *file_name, c_compiler_process_t *parent_process);

/*
=========================================================
compile file of filename, giving back out_filename
@file_name: name of the file
@out_file_name: name of the file outted? i dont know the right word for that. the pointer to the filename of "out"
@flags: compile flags
=========================================================
*/
s32 c_compiler_compile_file(const char *file_name, const char *out_file_name, s32 flags);

/*
=========================================================
create compilation process
@file_name: filename to create process with/for
@out_file_name: filename to set for "out". can be NULL
@flags: process flags
@parent_process: parent to this process. can be NULL
=========================================================
*/
c_compiler_process_t *c_compiler_process_create(const char *filename, const char *filename_out, s32 flags, c_compiler_process_t *parent_process);

/*
=========================================================
function to begin include dir process
@process: process to handle
return: const char *
=========================================================
*/
const char *c_compiler_include_dir_begin(c_compiler_process_t *process);

/*
=========================================================
function to continue include dir process
@process: process to handle
return const char *
=========================================================
*/
const char *c_compiler_include_dir_next(c_compiler_process_t *process);

/*
=========================================================
function to handle includes for process
@file_name: name fo file
@parent_process: parent process
return: new process or NULL
=========================================================
*/
c_compiler_process_t *c_compile_include(const char *filename, c_compiler_process_t *parent_process);

/*
=========================================================
fucntion to setup default include dirs
@includes: array of includes as string
return: void
=========================================================
*/
void c_compiler_setup_default_include_directories(c_array_t *includes);

/*
=========================================================
function to get next char in lex process
@lexical_process: lex processor
return: next character
=========================================================
*/
char c_compile_process_next_char(c_compiler_lexical_process_t *lexical_process);

/*
=========================================================
function to peek next char in lex process
@lexical_process: lex processor
return: next character peeked
=========================================================
*/
char c_compile_process_peek_char(c_compiler_lexical_process_t *lexical_process);

/*
=========================================================
function to push char to lex process
@lexical_process: lex processor
@c: character to push
return: void
=========================================================
*/
void c_compile_process_push_char(c_compiler_lexical_process_t *lexical_process, char c);

/*
=========================================================
function to report node error
@node: node that has error
@msg: msg format
@...: variadics
return: void
=========================================================
*/
void c_compiler_node_error(c_compiler_node_t *node, const char *msg, ...);

/*
=========================================================
function to report compiler error
@compiler: compiler that has error
@msg: msg format
@...: variadics
return: void
=========================================================
*/
void c_compiler_error(c_compiler_process_t *compiler, const char *msg, ...);

/*
=========================================================
function to report compiler warning
@compiler: compiler that has warning
@msg: msg format
@...: variadics
return: void
=========================================================
*/
void c_compiler_warning(c_compiler_process_t *compiler, const char *msg, ...);

/*
=========================================================
functionn that creates a lexical process
@compiler: compiler thats requesting the lex process
@functions: function pointers for lexical process to use
@user_data: private user data
return: new lexical process
=========================================================
*/
c_compiler_lexical_process_t *c_compiler_lexical_process_create(c_compiler_process_t *compiler, c_compiler_lexical_process_functions_t *functions, void *user_data);

/*
=========================================================
function to free lexical process
@process: to free
return: void
=========================================================
*/
void c_compiler_lexical_process_free(c_compiler_lexical_process_t *process);

/*
=========================================================
function to get process private user data
@process: process to get from
return: void * to the private user data
=========================================================
*/
void *c_compiler_lexical_process_private(c_compiler_lexical_process_t *process);

/*
=========================================================
function to process lexical tokens
@process: to use
return: array of tokens (c_compiler_token_t)
=========================================================
*/
c_array_t *c_compiler_lexical_process_tokens(c_compiler_lexical_process_t *process);

/*
=========================================================
function to kick-off lexical process
@process: process to start
return : C_COMPILER_LEXICAL_ANALYSIS_OK or C_COMPILER_LEXICAL_ANALYSIS_ALL_ERROR
=========================================================
*/
s32 c_compiler_lexical(c_compiler_lexical_process_t *process);

/*
=========================================================
function to kick-off parsing process
@process: to use
return : C_COMPILER_PARSE_OK or C_COMPILER_PARSE_GENERAL_ERROR
=========================================================
*/
s32 c_compiler_parser(c_compiler_process_t *process);

/*
=========================================================
function to kick-off parsing process
@process: to use
return : C_COMPILER_CODEGEN_OK or C_COMPILER_CODEGEN_GENERAL_ERROR
=========================================================
*/
s32 c_compiler_codegen(c_compiler_process_t *process);

/*
=========================================================
function to create new code generator
@process: process to use
return: new c_compiler_code_generator_t
=========================================================
*/
c_compiler_code_generator_t *c_compiler_code_generator_new(c_compiler_process_t *process);

/*
=========================================================
function validate compiler process
@process: process to use
return: C_COMPILER_VALIDATION_OK or C_COMPILER_VALIDATION_GENERAL_ERROR
=========================================================
*/
s32 c_compiler_validate(c_compiler_process_t *process);

/*
=========================================================
function that builds tokens for input string
@compiler: compiler in use
@str: string to tokenize
return: new c_compiler_lexical_process_t
=========================================================
*/
c_compiler_lexical_process_t *c_compiler_lexical_tokens_build_for_string(c_compiler_process_t *compiler, const char *str);

/*
=========================================================
fucntion to check if token is keyword
@token: to check
@value: value
return : true - false is keyword
=========================================================
*/
boolean c_compiler_token_is_keyword(c_compiler_token_t *token, const char *value);

/*
=========================================================
function to check if token is identifier
@token: to check
return : true - false is keyword
=========================================================
*/
boolean c_compiler_token_is_identifier(c_compiler_token_t *token);

/*
=========================================================
function to check if token is symbol
@token: to check
@c: char
return : true - false is symbol
=========================================================
*/
boolean c_compiler_token_is_symbol(c_compiler_token_t *token, char c);

/*
=========================================================
function to join token arrays
@compiler: compiler in use
@tokens: tokens array
return : tokens array, joined
=========================================================
*/
c_array_t *c_compiler_tokens_join_array(c_compiler_process_t *compiler, c_array_t *tokens);

/*
=========================================================
function to check token against new line, comment, or new line seperator
@tokens: token to check
return : true is false isnt
=========================================================
*/
boolean c_compiler_token_is_nl_or_comment_or_newline_seperator(c_compiler_token_t *token);

/*
=========================================================
function to check keyword is a datatype
@str: keyword to check
return : true if is data type
=========================================================
*/
boolean c_compiler_lexical_keyword_is_datatype(const char *str);

/*
=========================================================
function to check keyword is a primitive keyword
@token: token to check
return : true if is primitive
=========================================================
*/
boolean c_compiler_token_is_primitive_keyword(c_compiler_token_t *token);

/*
=========================================================
function to check if data type is no void ptr
@data_type: data type to check
return : true if is no void ptr
=========================================================
*/
boolean c_compiler_datatype_is_void_no_ptr(c_compiler_data_type_t *data_type);

/*
=========================================================
function to check if data type is a void ptr
@data_type: data type to check
return : true if is void
=========================================================
*/
void c_compiler_datatype_set_void(c_compiler_data_type_t *data_type);

/*
=========================================================
function to check if data type is struct or union
@name: name of the struct or union to look for
return : true if is struct or union
=========================================================
*/
boolean c_compiler_datatype_is_struct_or_union_for_name(const char *name);

/*
=========================================================
function to check data type for size, for array access
@data_type: data type to check
return : size of the data type
=========================================================
*/
s16 c_compiler_datatype_size_for_array_access(c_compiler_data_type_t *data_type);

/*
=========================================================
function to check data type element size
@data_type: data type to check
return : data type element size
=========================================================
*/
s16 c_compiler_datatype_element_size(c_compiler_data_type_t *data_type);

/*
=========================================================
function to check data type element size
@data_type: data type to check
return : data type element size
=========================================================
*/
s16 c_compiler_datatype_size_no_ptr(c_compiler_data_type_t *data_type);

/*
=========================================================
function to check data type element size
@data_type: data type to check
return : sizeof() data type
=========================================================
*/
s16 c_compiler_datatype_size(c_compiler_data_type_t *data_type);

/*
=========================================================
function to check data type is primitive
@data_type: data type to check
return : true if is primitive
=========================================================
*/
boolean c_compiler_datatype_is_primitive(c_compiler_data_type_t *data_type);

/*
=========================================================
function to check data type is struct or union, non pointer
@data_type: data type to check
return : true if is
=========================================================
*/
boolean c_compiler_datatype_is_struct_or_union_non_pointer(c_compiler_data_type_t *data_type);

/*
=========================================================
function to make data type for numeric value
return: new data type for numeric
=========================================================
*/
c_compiler_data_type_t c_compiler_datatype_for_numeric();

/*
=========================================================
function to make data type for string value
return: new data type for string
=========================================================
*/
c_compiler_data_type_t c_compiler_datatype_for_string();

/*
=========================================================
get the data type that is a pointer. will choose left before right. or d1 before d2, if d1 is a pointer, even if d2 is too
@d1: pointer left
@d2: pointer right
return: first pointer that is valid or NULL
=========================================================
*/
c_compiler_data_type_t *c_compiler_datatype_thats_a_pointer(c_compiler_data_type_t *d1, c_compiler_data_type_t *d2);

/*
=========================================================
makes a new data_type and moves the data type pointer by some amount
@data_type: original data_type
@by: amount to move by, in bytes
return: copied original data type into new data_type with the pointer reduced
=========================================================
*/
c_compiler_data_type_t *c_compiler_datatype_pointer_reduce(c_compiler_data_type_t *datatype, s32 by);

/*
=========================================================
function to check data type is logical op
@data_type: data type to check
return : true if is logical op
=========================================================
*/
boolean c_compiler_is_logical_operator(const char *op);

/*
=========================================================
function to check data type is logical node
@data_type: data type to check
return : true if is node
=========================================================
*/
boolean c_compiler_is_logical_node(c_compiler_node_t *node);

/*
=========================================================
function to check data type is operator
@data_type: data type to check
@val: value
return : true if is operator
=========================================================
*/
boolean c_compiler_token_is_operator(c_compiler_token_t *token, const char *val);

/*
=========================================================
function to check data type is operator
@data_type: data type to check
@val: value
return : true if is operator
=========================================================
*/
boolean c_compiler_is_operator_token(c_compiler_token_t *token);

/*
=========================================================
create a compiler node
@in_node: node template
return: new pointer to node
=========================================================
*/
c_compiler_node_t *c_compiler_node_create(c_compiler_node_t *in_node);

/*
=========================================================
create a compiler node from symbol
@sym: in symbol
return: new pointer to node
=========================================================
*/
c_compiler_node_t *c_compiler_node_from_sym(c_compiler_symbol_t *sym);

/*
=========================================================
create a compiler node from symbol
@current_process: in process
@name: symbol name
return: new pointer to node
=========================================================
*/
c_compiler_node_t *c_compiler_node_from_symbol(c_compiler_process_t *current_process, const char *name);

/*
=========================================================
is node expression or parenthesis
@node: to check
return: true is expression or parenthesis
=========================================================
*/
boolean c_compiler_node_is_expression_or_parentheses(c_compiler_node_t *node);

/*
=========================================================
is node a value type
@node: to check
return : true is value type
=========================================================
*/
boolean c_compiler_node_is_value_type(c_compiler_node_t *node);

/*
=========================================================
is node a value type
@node: to check
@op: operation str
return : true is expression
=========================================================
*/
boolean c_compiler_node_is_expression(c_compiler_node_t *node, const char *op);

/*
=========================================================
is node a struct or union
@node: to check
return : true is struct or union
=========================================================
*/
boolean c_compiler_node_is_struct_or_union(c_compiler_node_t *node);

/*
=========================================================
is node an array
@node: to check
return : true is array
=========================================================
*/
boolean c_compiler_is_array_node(c_compiler_node_t *node);

/*
=========================================================
is node a assignement
@node: to check
return : true is assignement
=========================================================
*/
boolean c_compiler_is_node_assignment(c_compiler_node_t *node);

/*
=========================================================
is node a unary
@node: to check
return : true is unary
=========================================================
*/
boolean c_compiler_is_unary_operator(const char *op);

/*
=========================================================
is op indirection
@op: to check
return : true is indirection
=========================================================
*/
boolean c_compiler_op_is_indirection(const char *op);

/*
=========================================================
is op address
@op: to check
return : true is address
=========================================================
*/
boolean c_compiler_op_is_address(const char *op);

/*
=========================================================
use the name to get struct node, from symbol. name is symbol
@current_process: process
@name: name of the symbol to make node of
return : new node
=========================================================
*/
c_compiler_node_t *c_compiler_struct_node_for_name(c_compiler_process_t *current_process, const char *name);

/*
=========================================================
use the name to get union node, from symbol. name is symbol
@current_process: process
@name: name of the symbol to make node of
return : new node
=========================================================
*/
c_compiler_node_t *c_compiler_union_node_for_name(c_compiler_process_t *current_process, const char *name);

/*
=========================================================
makes a node from ternary true : false nodes
@true_node: node when ternary is true
@false_node: node when ternary is false
return : void
=========================================================
*/
void c_compiler_make_tenary_node(c_compiler_node_t *true_node, c_compiler_node_t *false_node);

/*
=========================================================
make a default node with type of: C_COMPILER_NODE_TYPE_STATEMENT_DEFAULT
return: void
=========================================================
*/
void c_compiler_make_default_node();

/*
=========================================================
make node of C_COMPILER_NODE_TYPE_STATEMENT_CASE
@exp_node: expression node
return: void
=========================================================
*/
void c_compiler_make_case_node(c_compiler_node_t *exp_node);

/*
=========================================================
make node of C_COMPILER_NODE_TYPE_STATEMENT_GOTO
@label_node: label node
return : void
=========================================================
*/
void c_compiler_make_goto_node(c_compiler_node_t *label_node);

/*
=========================================================
make node of C_COMPILER_NODE_TYPE_LABEL
@name_node: named node
return : void
=========================================================
*/
void c_compiler_make_label_node(c_compiler_node_t *name_node);

/*
=========================================================
make node of C_COMPILER_NODE_TYPE_LABEL
return : void
=========================================================
*/
void c_compiler_make_continue_node();

/*
=========================================================
make node of C_COMPILER_NODE_TYPE_STATEMENT_BREAK
return : void
=========================================================
*/
void c_compiler_make_break_node();

/*
=========================================================
make node of C_COMPILER_NODE_TYPE_CAST
@data_type: data type of cast node
@operand_node: operand of cast node
return : void
=========================================================
*/
void c_compiler_make_cast_node(c_compiler_data_type_t *data_type, c_compiler_node_t *operand_node);

/*
=========================================================
make node of C_COMPILER_NODE_TYPE_EXPRESSION
@left_node: left expression
@right_node: right expression
@op: operation
return : void
=========================================================
*/
void c_compiler_make_exp_node(c_compiler_node_t *left_node, c_compiler_node_t *right_node, const char *op);

/*
=========================================================
make node of C_COMPILER_NODE_TYPE_EXPRESSION_PARENTHESES
@exp_node: expression node
return : void
=========================================================
*/
void c_compiler_make_exp_parentheses_node(c_compiler_node_t *exp_node);

/*
=========================================================
make node of C_COMPILER_NODE_TYPE_BRACKET
@node: bracket node
return : void
=========================================================
*/
void c_compiler_make_bracket_node(c_compiler_node_t *node);

/*
=========================================================
make node of C_COMPILER_NODE_TYPE_BODY
=========================================================
*/
void c_compiler_make_body_node(c_array_t *body_vec, s16 size, boolean padded, c_compiler_node_t *largest_var_node);

/*
=========================================================
make node of C_COMPILER_NODE_TYPE_STRUCT
@name: name of struct
@body_node: code body of struct
return : void
=========================================================
*/
void c_compiler_make_struct_node(const char *name, c_compiler_node_t *body_node);

/*
=========================================================
make node of C_COMPILER_NODE_TYPE_UNION
@name: name of union
@body_node: code body of union
return : void
=========================================================
*/
void c_compiler_make_union_node(const char *name, c_compiler_node_t *body_node);

/*
=========================================================
make node of C_COMPILER_NODE_TYPE_STATEMENT_SWITCH
@exp_node: expression node
@body_node: code body
@cases: array of cases
@has_default_case: if switch node has default case
return : void
=========================================================
*/
void c_compiler_make_switch_node(c_compiler_node_t *exp_node, c_compiler_node_t *body_node, c_array_t *cases, boolean has_default_case);

/*
=========================================================
make node of C_COMPILER_NODE_TYPE_STATEMENT_FUNCTION
@ret_type: return type
@name: function name
@arguements: function arguments
@body_node: code body
return : void
=========================================================
*/
void c_compiler_make_function_node(c_compiler_data_type_t *ret_type, const char *name, c_array_t *arguments, c_compiler_node_t *body_node);

/*
=========================================================
make node of C_COMPILER_NODE_TYPE_STATEMENT_WHILE
@exp_node: expression node
@body_node: code body node
return : void
=========================================================
*/
void c_compiler_make_while_node(c_compiler_node_t *exp_node, c_compiler_node_t *body_node);

/*
=========================================================
make node of C_COMPILER_NODE_TYPE_STATEMENT_DO_WHILE
@body_node: code body
@exp_node: expression node
=========================================================
*/
void c_compiler_make_do_while_node(c_compiler_node_t *body_node, c_compiler_node_t *exp_node);

/*
=========================================================
make node of C_COMPILER_NODE_TYPE_STATEMENT_FOR
@init_node: initialize node
@cond_node: condition node
@loop_node: loop node
@body_node: code body
return : void
=========================================================
*/
void c_compiler_make_for_node(c_compiler_node_t *init_node, c_compiler_node_t *cond_node, c_compiler_node_t *loop_node, c_compiler_node_t *body_node);

/*
=========================================================
make node of C_COMPILER_NODE_TYPE_STATEMENT_RETURN
@exp_node: expression node
return : void
=========================================================
*/
void c_compiler_make_return_node(c_compiler_node_t *exp_node);

/*
=========================================================
make node of C_COMPILER_NODE_TYPE_STATEMENT_IF
@cond_node: condition node
@body_node: code body node
@next_node: if true node
return : void
=========================================================
*/
void c_compiler_make_if_node(c_compiler_node_t *cond_node, c_compiler_node_t *body_node, c_compiler_node_t *next_node);

/*
=========================================================
make node of C_COMPILER_NODE_TYPE_STATEMENT_ELSE
@body_node: code body node
return : void
=========================================================
*/
void c_compiler_make_else_node(c_compiler_node_t *body_node);

/*
=========================================================
make node of C_COMPILER_NODE_TYPE_UNARY
@op: operation
@operand_node: operand node
@flags: unary flags
return : void
=========================================================
*/
void c_compiler_make_unary_node(const char *op, c_compiler_node_t *operand_node, s32 flags);

/*
=========================================================
check if left operand is unary
@op: to check
reteurn : true is unary
=========================================================
*/
boolean c_compiler_is_left_operanded_unary_operator(const char *op);

/*
=========================================================
check if op is parenthesis
@op: to check
return : true is parenthesis
=========================================================
*/
boolean c_compiler_is_parentheses(const char *op);

/*
=========================================================
is unary operand compatabile with token
@token: to check
return : true is compatible
=========================================================
*/
boolean c_compiler_unary_operand_compatible(c_compiler_token_t *token);

/*
=========================================================
pop a compiler node
return : compiler node pointer
=========================================================
*/
c_compiler_node_t *c_compiler_node_pop();

/*
=========================================================
peek a complier node
return : peeked node pointer
=========================================================
*/
c_compiler_node_t *c_compiler_node_peek();

/*
=========================================================
try peek compiler node. can be NULL
return: compiler node peeked or null
=========================================================
*/
c_compiler_node_t *c_compiler_node_peek_or_null();

/*
=========================================================
push node to compiler
@node: to push
return : void
=========================================================
*/
void c_compiler_node_push(c_compiler_node_t *node);

/*
=========================================================
set node array
@arr: left arr
@root_arr: root arr
return : void
=========================================================
*/
void c_compiler_node_set_array(c_array_t *arr, c_array_t *root_arr);

/*
=========================================================
check if op is access operator
@op: to check
return: true is access operatro
=========================================================
*/
boolean c_compiler_is_access_operator(const char *op);

/*
=========================================================
check if node is access node
@node: to check
return : true is access node
=========================================================
*/
boolean c_compiler_is_access_node(c_compiler_node_t *node);

/*
=========================================================
check if op is array operator
@op: to check
return : true is array operator
=========================================================
*/
boolean c_compiler_is_array_operator(const char *op);

/*
=========================================================
check if node is array node
@node: to check
return : node is array node
=========================================================
*/
boolean c_compiler_is_array_node(c_compiler_node_t *node);

/*
=========================================================
check if op is parentheses operator
@op: to check
return : true is parentheses operator
=========================================================
*/
boolean c_compiler_is_parentheses_operator(const char *op);

/*
=========================================================
check if node is parentheses
@node: to check
return: true node is parentheses
=========================================================
*/
boolean c_compiler_is_parentheses_node(c_compiler_node_t *node);

/*
=========================================================
is access node with op
@node: to check
@op: to checik
return : true is access node with op
=========================================================
*/
boolean c_compiler_is_access_node_with_op(c_compiler_node_t *node, const char *op);

/*
=========================================================
is op arguement operator
@op: to check
return : true op is arguement
=========================================================
*/
boolean c_compiler_is_argument_operator(const char *op);

/*
=========================================================
check if node is arguement node
@node: to check
return : true if arguement node
=========================================================
*/
boolean c_compiler_is_argument_node(c_compiler_node_t *node);

/*
=========================================================
decrements data type pointer
@data_type: to decrement
return : void
=========================================================
*/
void c_compiler_datatype_decrement_pointer(c_compiler_data_type_t *data_type);

/*
=========================================================
get count of array brackets for data_type
@data_type: to look at
return : brackets count (s32)
=========================================================
*/
s32 c_compiler_array_brackets_count(c_compiler_data_type_t *data_type);

/*
=========================================================
check if node is expression/expressionable
@node: to check
return : true is expressinoable
=========================================================
*/
boolean c_compiler_node_is_expressionable(c_compiler_node_t *node);

/*
=========================================================
check if node is valid
@node: to check
return : true is valid
=========================================================
*/
boolean c_compiler_node_valid(c_compiler_node_t *node);

/*
=========================================================
peek node expressionable or NULL
return: compiler node or NULL, peekd
=========================================================
*/
c_compiler_node_t *c_compiler_node_peek_expressionable_or_null();

/*
=========================================================
check if node is struct or union variable
@node: to check
return: true if struct or union variable
=========================================================
*/
boolean c_compiler_node_is_struct_or_union_variable(c_compiler_node_t *node);

/*
=========================================================
make a new array brackets type
return: new array brackets ptr (c_compiler_array_brackets_t)
=========================================================
*/
c_compiler_array_brackets_t *c_compiler_array_brackets_new();

/*
=========================================================
frees array brackets
@brackets: array brackets object
return: void
=========================================================
*/
void c_compiler_array_brackets_free(c_compiler_array_brackets_t *brackets);

/*
=========================================================
add brackets to node
@brackets: to add
@bracket_node: to add to
return : void
=========================================================
*/
void c_compiler_array_brackets_add(c_compiler_array_brackets_t *brackets, c_compiler_node_t *bracket_node);

/*
=========================================================
get c_array of array brackets, which are (c_compiler_node_t)
@brackets: to get from
return: array of compiler nodes, from/as array_brackets
=========================================================
*/
c_array_t *c_compiler_array_brackets_node_array(c_compiler_array_brackets_t *brackets);

/*
=========================================================
calculates bracket size from the index
@data_type: data_type to check
@brackets: calculated on
@index: index to be calcualted from
return: brackts size (s32)
=========================================================
*/
u32 c_compiler_array_brackets_calculate_size_from_index(c_compiler_data_type_t *data_type, c_compiler_array_brackets_t *brackets, u32 index);

/*
=========================================================
get array brackets size
@data_type: data type to act on
@brackets: to calculate from
return: brackets size (s32)
=========================================================
*/
s32 c_compiler_array_brackets_calculate_size(c_compiler_data_type_t *data_type, c_compiler_array_brackets_t *brackets);

/*
=========================================================
get total array indexes, summed
@data_type: to check on
return: total number of indexes (s32)
=========================================================
*/
s32 c_compiler_array_total_indexes(c_compiler_data_type_t *data_type);

/*
=========================================================
is datatype stuct or union
@data_type: to check
return : true is struct or union
=========================================================
*/
boolean c_compiler_datatype_is_struct_or_union(c_compiler_data_type_t *data_type);

/*
=========================================================
try get struct or union node from arguement node
@node: to check
return: will be valid if node is of union or struct. NULL otherwise
=========================================================
*/
c_compiler_node_t *c_compiler_variable_struct_or_union_body_node(c_compiler_node_t *node);

/*
=========================================================
try get variable node or list from arguement node
@node: to look at
return: will be valid if variable or variable list. NULL otherwise
=========================================================
*/
c_compiler_node_t *c_compiler_variable_node_or_list(c_compiler_node_t *node);

/*
=========================================================
node multiplication operation(s)
@data_type: data type to u se
@index: to start at
@index_value: value of index
return : sum (s32)
=========================================================
*/
s32 c_compiler_array_multiplier(c_compiler_data_type_t *data_type, s32 index, s32 index_value);

/*
=========================================================
get the array offset for data type
@data_type: type to use
@index: to start from
@index_value: value of index
return : offset (s32)
=========================================================
*/
s32 c_compiler_array_offset(c_compiler_data_type_t *data_type, s32 index, s32 index_value);

/*
=========================================================
get struct offset
@compile_proc: compile process
@struct_name: name of struct
@var_name: name of var in struct
@var_node_out: ptrptr of node to fill
@last_pos: last position
@flags: offset flags
return : offset (s32)
=========================================================
*/
s32 c_compiler_struct_offset(c_compiler_process_t *compile_proc, const char *struct_name, const char *var_name, c_compiler_node_t **var_node_out, s32 last_pos, s32 flags);

/*
=========================================================
gets the largest value of any one varibale in a struct or union
@var_node: variable node to get largest from
return: node of the variable with the largest size
=========================================================
*/
c_compiler_node_t *c_compiler_variable_struct_or_union_largest_variable_node(c_compiler_node_t *var_node);

/*
=========================================================
get largest variable node from body
@body_node: to look at
return: compiler node of the largest variable in the body
=========================================================
*/
c_compiler_node_t *c_compiler_body_largest_variable_node(c_compiler_node_t *body_node);

/*
=========================================================
resolver to make new entity
@process: resolver_entity process
@result: resolver result
@custom_data_type: custom data type
@node: node of the resolver
@guided_entity: entity of the resolver
@scope: scope of the resolver
return: initialized resolver entity
=========================================================
*/
c_compiler_resolver_entity_t *c_compiler_resolver_make_entity(c_compiler_resolver_entity_t *process, c_compiler_resolver_result_t *result, c_compiler_data_type_t *custom_data_type, c_compiler_node_t *node, c_compiler_resolver_entity_t *guided_entity, c_compiler_resolver_scope_t *scope);

/*
=========================================================
new rsolver process
@compiler: compiler process
@callbacks: function pointer callbacks, to be used with resolver
return: c_compiler_resolver_process_t
=========================================================
*/
c_compiler_resolver_process_t *c_compiler_resolver_new_process(c_compiler_process_t *compiler, c_compiler_resolver_callbacks_t *callbacks);

/*
=========================================================
new entity for variable node
@processs: resolver process
@var_node: variable node
@user_data: private user data
@offset: mem offset
return: initialized resolver entity
=========================================================
*/
c_compiler_resolver_entity_t *c_compiler_resolver_new_entity_for_var_node(c_compiler_resolver_entity_t *process, c_compiler_node_t *var_node, void *user_data, s32 offset);

/*
=========================================================
register function in resolver
@process: resovler process
@func_node: function node
@user_data: private user data
return: registered resolver entity
=========================================================
*/
c_compiler_resolver_entity_t *c_compiler_resolver_register_function(c_compiler_resolver_entity_t *process, c_compiler_node_t *func_node, void *user_data);

/*
=========================================================
new scope for resolver
@resolver: to use
@user_data: private user data
@flags: scope flags
return: initialized scope resolver object
=========================================================
*/
c_compiler_resolver_scope_t *c_compiler_resolver_new_scope(c_compiler_resolver_entity_t *resolver, void *user_data, s32 flags);

/*
=========================================================
get a variable in local scope to resolver entity
@resolver: to look at
@var_name: name to look for
return: initialized resolver entity variable in resolver scope
=========================================================
*/
c_compiler_resolver_entity_t *c_compiler_resolver_get_variable_from_local_scope(c_compiler_resolver_entity_t *resolver, const char *var_name);

/*
=========================================================
finish scope for resolver
@resolver: to finish
return: void
=========================================================
*/
void c_compiler_resolver_finish_scope(c_compiler_resolver_entity_t *resolver);

/*
=========================================================
generates a resolver result
@resolver: to check
@node:
return: resolver result
=========================================================
*/
c_compiler_resolver_result_t *c_compiler_resolver_follow(c_compiler_resolver_process_t *resolver, c_compiler_node_t *node);

/*
=========================================================
resolver result check
@result: to check
return: true is OK
=========================================================
*/
boolean c_compiler_resolver_result_ok(c_compiler_resolver_result_t *result);

/*
=========================================================
get resolver entity for result root
@result: to get from
return: resolver entity
=========================================================
*/
c_compiler_resolver_entity_t *c_compiler_resolver_result_entity_root(c_compiler_resolver_result_t *result);

/*
=========================================================
get resolver result next entity
@result: to get from
return: resolver entity
=========================================================
*/
c_compiler_resolver_entity_t *c_compiler_resolver_result_entity_next(c_compiler_resolver_entity_t *entity);

/*
=========================================================
get resolver result entity
@result: to get from
return: resolver entity
=========================================================
*/
c_compiler_resolver_entity_t *c_compiler_resolver_result_entity(c_compiler_resolver_result_t *result);

/*
=========================================================
is node function prototype
@node: to check
return: true is proto
=========================================================
*/
boolean c_compiler_function_node_is_prototype(c_compiler_node_t *node);

/*
=========================================================
get node stack size
@node: to check
return: stack size
=========================================================
*/
s16 c_compiler_function_node_stack_size(c_compiler_node_t *node);

/*
=========================================================
gen array of node arguements
@node: to use
return: c_array of node function arguements (c_compiler_node_t)
=========================================================
*/
c_array_t *c_compiler_function_node_argument_array(c_compiler_node_t *node);

/*
=========================================================
get private user data from enitty
@entity: to get from
return: entity_data ptr
=========================================================
*/
c_compiler_resolver_default_entity_data_t *c_compiler_resolver_default_entity_private(c_compiler_resolver_entity_t *entity);

/*
=========================================================
resolver scope private
@scope:
return: default scope data
=========================================================
*/
c_compiler_resolver_default_scope_data_t *c_compiler_resolver_default_scope_private(c_compiler_resolver_scope_t *scope);

/*
=========================================================
default stack asm address
@stack_offset: offset in bytes
@out: char * out
return: char *
=========================================================
*/
char *c_compiler_resolver_default_stack_asm_address(s32 stack_offset, char *out);

/*
=========================================================
resolver new entity data
return: instance of c_compiler_resolver_default_entity_data_t
=========================================================
*/
c_compiler_resolver_default_entity_data_t *c_compiler_resolver_default_new_entity_data();

/*
=========================================================
resolver for global asm addr
@name: name of
@offset: in bytes
@address_out: addr
return: void
=========================================================
*/
void c_compiler_resolver_default_global_asm_address(const char *name, s32 offset, char *address_out);

/*
=========================================================
resolver ste entity data address
@entity_data: data
@var_node: node
@offset: in bytes
@flags: entity data flags
return: void
=========================================================
*/
void c_compiler_resolver_default_entity_data_set_address(c_compiler_resolver_default_entity_data_t *entity_data, c_compiler_node_t *var_node, s32 offset, s32 flags);

/*
=========================================================
resolver make private
@entity:
@node:
@offset:
@scope
return: void * to new resolver default private
=========================================================
*/
void *c_compiler_resolver_default_make_private(c_compiler_resolver_entity_t *entity, c_compiler_node_t *node, s32 offset, c_compiler_resolver_scope_t *scope);

/*
=========================================================
set resolver base
@result: set
@base_entity: base entity to set
return: void
=========================================================
*/
void c_compiler_resolver_default_set_result_base(c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *base_entity);

/*
=========================================================
resolver new default entity data for var
@var_node: variable
@offset: in bytes
@flags: entity_data flags
return: c_compiler_resolver_default_entity_data_t instance
=========================================================
*/
c_compiler_resolver_default_entity_data_t *c_compiler_resolver_default_new_entity_data_for_var_node(c_compiler_node_t *var_node, s32 offset, s32 flags);

/*
=========================================================
resolver new entity data for arary bracket
@bracket_node: node
return: instance of c_compiler_resolver_default_entity_data_t
=========================================================
*/
c_compiler_resolver_default_entity_data_t *c_compiler_resolver_default_new_entity_data_for_array_bracket(c_compiler_node_t *bracket_node);

/*
=========================================================
resolver new entity data for function
@func_node: node function
@flags: entity_data flags
return: instance of c_compiler_resolver_default_entity_data_t
=========================================================
*/
c_compiler_resolver_default_entity_data_t *c_compiler_resolver_default_new_entity_data_for_function(c_compiler_node_t *func_node, s32 flags);

/*
=========================================================
resolver default scope new entity
@resolver: to use
@var_node: variable
@offset: in bytes
@flags: entity flags
return: instance of c_compiler_resolver_entity_t
=========================================================
*/
c_compiler_resolver_entity_t *c_compiler_resolver_default_new_scope_entity(c_compiler_resolver_process_t *resolver, c_compiler_node_t *var_node, s32 offset, s32 flags);

/*
=========================================================
resolver default register func
@resolver: to use
@func_node: function
@flags: entity flags
return: c_compiler_resolver_entity_t
=========================================================
*/
c_compiler_resolver_entity_t *c_compiler_resolver_default_register_function(c_compiler_resolver_process_t *resolver, c_compiler_node_t *func_node, s32 flags);

/*
=========================================================
resolver new scope
@resolver: to use
@flags: to set
return: void
=========================================================
*/
void c_compiler_resolver_default_new_scope(c_compiler_resolver_process_t *resolver, s32 flags);

/*
=========================================================
finish resolver scope
@resolver: to finish
return: void
=========================================================
*/
void c_compiler_resolver_default_finish_scope(c_compiler_resolver_process_t *resolver);

/*
=========================================================
resolver new entity for array
@result: resolver result
@array_entity_node: array entities
return: void
=========================================================
*/
void *c_compiler_resolver_default_new_array_entity(c_compiler_resolver_result_t *result, c_compiler_node_t *array_entity_node);

/*
=========================================================
resolver delete entity
@entity: to delete
return: void
=========================================================
*/
void c_compiler_resolver_default_delete_entity(c_compiler_resolver_entity_t *entity);

/*
=========================================================
resolver delete scope
@scope: to delete
return: void
=========================================================
*/
void c_compiler_resolver_default_delete_scope(c_compiler_resolver_scope_t *scope);

/*
=========================================================
resolver util to merge entity arrays
@process: resolver entity process
@result: resolver result
@left_entity: left side to merge
@right_entity: right side to merge
return: c_compiler_entity_t of merged entity arrays
=========================================================
*/
c_compiler_resolver_entity_t *c_compiler_resolver_default_merge_entities(c_compiler_resolver_entity_t *process, c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *left_entity, c_compiler_resolver_entity_t *right_entity);

/*
=========================================================
resolver new process
@compiler: instigating compiler process
return: instance of c_compiler_resolver_process_t
=========================================================
*/
c_compiler_resolver_process_t *c_compiler_resolver_default_new_process(c_compiler_process_t *compiler);

/*
=========================================================
function to get the variable size from the given variable node
@var_node: varibale node
return : size of the variable
=========================================================
*/
s16 c_compiler_variable_size(c_compiler_node_t *var_node);

/*
=========================================================
function to get the variable size from the given variable node
@var_list_node: list node
return : sum of all the variable node sizes in the list
=========================================================
*/
s16 c_compiler_variable_size_for_list(c_compiler_node_t *var_list_node);

/*
=========================================================
get C_COMPILER_NODE_TYPE_VARIABLE node out of pass in node
@node: to use
return: compiler node for variable in node. could be itself, struct, or union
=========================================================
*/
c_compiler_node_t *c_compiler_variable_node(c_compiler_node_t *node);

/*
=========================================================
is node primitive
@node: to check
return: true is primitive
=========================================================
*/
boolean c_compiler_variable_node_is_primitive(c_compiler_node_t *node);

/*
=========================================================
util to get padding from val
@val:
@to:
return: padding
=========================================================
*/
s32 c_compiler_padding(s32 val, s32 to);

/*
=========================================================
util to align val
@val:
@to:
return: aligned vlue
=========================================================
*/
s32 c_compiler_align_value(s32 val, s32 to);

/*
=========================================================
util to align value, treated as positive value
@val:
@to:
return: alignment
=========================================================
*/
s32 c_compiler_align_value_treat_positive(s32 val, s32 to);

/*
=========================================================
computes sum padding from arr
@arr: to check
return: sum padding
=========================================================
*/
s32 c_compiler_compute_sum_padding(c_array_t *arr);

/*
=========================================================
create preprocessor definition
@preprocessor: to use
return: void
=========================================================
*/
void c_compiler_preprocessor_create_definitions(c_compiler_preprocessor_t *preprocessor);

/*
=========================================================
get preprocessor prev token
@compiler: compilier process
return: previous token in complier process
=========================================================
*/
c_compiler_token_t *c_compiler_preprocessor_previous_token(c_compiler_process_t *compiler);

/*
=========================================================
builds value array for int
@value:
return: array built
=========================================================
*/
c_array_t *c_compiler_preprocessor_build_value_array_for_integer(s32 value);

/*
=========================================================
creates native function / symbl
@name: name of native function
@evaluate: evlaution func pointers
@value: native call value
@preprocessor: preprocessor object
return: initialized preprocessor def
=========================================================
*/
c_compiler_preprocessor_definition_t *c_compiler_preprocessor_definition_create_native(const char *name, C_COMPILER_PREPROCESSOR_DEFINITION_NATIVE_CALL_EVALUATE evaluate, C_COMPILER_PREPROCESSOR_DEFINITION_NATIVE_CALL_VALUE value, c_compiler_preprocessor_t *preprocessor);

/*
=========================================================
creates a new scope from process with flags
@process:
@flags:
return: initialized scope object
=========================================================
*/
c_compiler_scope_t *c_compiler_scope_new(c_compiler_process_t *process, s32 flags);

/*
=========================================================
creates a new scope as "root"
@process: process needing the new scope
return: initialized root scope object
=========================================================
*/
c_compiler_scope_t *c_compiler_scope_create_root(c_compiler_process_t *process);

/*
=========================================================
frees scope root
@process: from
return: void
=========================================================
*/
void c_compiler_scope_free_root(c_compiler_process_t *process);

/*
=========================================================
starts the iteration for scope counting
@scope:
return: void
=========================================================
*/
void c_compiler_scope_iteration_start(c_compiler_scope_t *scope);

/*
=========================================================
ends the iteration for scope counting
@scope:
return: void
=========================================================
*/
void c_compiler_scope_iteration_end(c_compiler_scope_t *scope);

/*
=========================================================
iterate backwards in the scope
@scope:
return: void * to last scope
=========================================================
*/
void *c_compiler_scope_iterate_back(c_compiler_scope_t *scope);

/*
=========================================================
get the last entity in scope
@scope:
return: void * to last entity in scope
=========================================================
*/
void *c_compiler_scope_last_entity_at_scope(c_compiler_scope_t *scope);

/*
=========================================================
get the last entity from the range of scope->stop_scope
@scope:
@stop_scope:
return : void * to the last entity in the scope range
=========================================================
*/
void *c_compiler_scope_last_entity_from_scope_stop_at(c_compiler_scope_t *scope, c_compiler_scope_t *stop_scope);

/*
=========================================================
get the last entity from the start of scope to the stop scope
@process: compiler process (holds scope)
@stop_scope: to end at
return: void * to the last entity in scope range
=========================================================
*/
void *c_compiler_scope_last_entity_stop_at(c_compiler_process_t *process, c_compiler_scope_t *stop_scope);

/*
=========================================================
get last entity in process scope
@process:
return: void * to the last entity in process scope
=========================================================
*/
void *c_compiler_scope_last_entity(c_compiler_process_t *process);

/*
=========================================================
push pointer to scope
@process: compiler process
@ptr: to push
@elem_size: sizeof each element in ptr
return: void
=========================================================
*/
void c_compiler_scope_push(c_compiler_process_t *process, void *ptr, s16 elem_size);

/*
=========================================================
finish scope for process
@process:
return : void
=========================================================
*/
void c_compiler_scope_finish(c_compiler_process_t *process);

/*
=========================================================
get current scope for process
@process:
return: current scope object for process
=========================================================
*/
c_compiler_scope_t *c_compiler_scope_current(c_compiler_process_t *process);

/*
=========================================================
initiliaze symbol resolver for process
@process:
return: void
=========================================================
*/
void c_compiler_symresolver_initialize(c_compiler_process_t *process);

/*
=========================================================
initilize new symbol resolver table for process
@process:
return: void
=========================================================
*/
void c_compiler_symresolver_new_table(c_compiler_process_t *process);

/*
=========================================================
end the symbol resolver table, for process
@process:
return: void
=========================================================
*/
void c_compiler_symresolver_end_table(c_compiler_process_t *process);

/*
=========================================================
build symbol resolver from node, for process
@process:
@node
return: void
=========================================================
*/
void c_compiler_symresolver_build_for_node(c_compiler_process_t *process, c_compiler_node_t *node);

/*
=========================================================
register symbol with symbol resolver
@process: compiler process
@sym_name: name of symbol
@type: type of symbol
@data: private user data
=========================================================
*/
c_compiler_symbol_t *c_compiler_symresolver_register_symbol(c_compiler_process_t *process, const char *sym_name, s32 type, void *data);

/*
=========================================================
get a symbol by name, from process
@process:
@name:
return: compiler symbol pointer for process, of name
=========================================================
*/
c_compiler_symbol_t *c_compiler_symresolver_get_symbol(c_compiler_process_t *process, const char *name);

/*
=========================================================
gets a native function symbol from process, by name
@process:
@name:
return: compiler symbol pointer for process, ofn ame
=========================================================
*/
c_compiler_symbol_t *c_compiler_symresolver_get_symbol_for_native_function(c_compiler_process_t *process, const char *name);

/*
=========================================================
forward typedef declars to avoid dependancy issues
=========================================================
*/
typedef struct c_compiler_expressionable_t              c_compiler_expressionable_t;
typedef struct c_compiler_expressionable_callbacks_t    c_compiler_expressionable_callbacks_t;
typedef struct c_compiler_expressionable_config_t       c_compiler_expressionable_config_t;

/*
=========================================================
get callbacks fro expressionable
@expressionable:
return: function pointers in object for expressionable
=========================================================
*/
c_compiler_expressionable_callbacks_t *c_compiler_expressionable_callbacks(c_compiler_expressionable_t *expressionable);

/*
=========================================================
pop node from expressionable
@expressionable:
return: void * of what was popped
=========================================================
*/
void *c_compiler_expressionable_node_pop(c_compiler_expressionable_t *expressionable);

/*
=========================================================
next token in expressionable
@expressionable:
return: next token * in expressionable
=========================================================
*/
c_compiler_token_t *c_compiler_expressionable_token_next(c_compiler_expressionable_t *expressionable);

/*
=========================================================
push node to expressionable
@expressionable:
@node_ptr:
return: void
=========================================================
*/
void c_compiler_expressionable_node_push(c_compiler_expressionable_t *expressionable, void *node_ptr);

/*
=========================================================
peek next node or get NULL
@expressionable:
return: void * or NULL to node
=========================================================
*/
void *c_compiler_expressionable_node_peek_or_null(c_compiler_expressionable_t *expressionable);

/*
=========================================================
skips the next line in next_token
@expressionable:
@next_token:
return: void
=========================================================
*/
void c_compiler_expressionable_ignore_nl(c_compiler_expressionable_t *expressionable, c_compiler_token_t *next_token);

/*
=========================================================
peek next expressinable token
@expressionable:
return: token peeked or NULL
=========================================================
*/
c_compiler_token_t *c_compiler_expressionable_peek_next(c_compiler_expressionable_t *expressionable);

/*
=========================================================
is next token in expressionable of operator
@expressionable:
@op:
return: true is of operator
=========================================================
*/
boolean c_compiler_expressionable_token_next_is_operator(c_compiler_expressionable_t *expressionable, const char *op);

/*
=========================================================
initialize expressionable
@expressionable:
@tokens: tokens
@nodes: nodes
@config: configuration
@flags: expressionable flags
return: void
=========================================================
*/
void c_compiler_expressionable_init(c_compiler_expressionable_t *expressionable, c_array_t *tokens, c_array_t *nodes, c_compiler_expressionable_config_t *config, s32 flags);

/*
=========================================================
create expressionable
@config: to use
@tokens: tokens to add
@nodes: nodes to add
=========================================================
*/
c_compiler_expressionable_t *c_compiler_expressionable_create(c_compiler_expressionable_config_t *config, c_array_t *tokens, c_array_t *nodes, s32 flags);

/*
=========================================================
parse number in expression
@expressionable:
return: parsed number (s32)
=========================================================
*/
s32 c_compiler_expressionable_parse_number(c_compiler_expressionable_t *expressionable);

/*
=========================================================
parse identifire in expression
@expressionable:
return: -1 invalid. zero or greater is valid
=========================================================
*/
s32 c_compiler_expressionable_parse_identifier(c_compiler_expressionable_t *expressionable);

/*
=========================================================
check of left op currently has priority over right op
@op_left:
@op_right:
return: true is left has priority
=========================================================
*/
boolean c_compiler_expressionable_parser_left_op_has_priority(const char *op_left, const char *op_right);

/*
=========================================================
shifts the node childen "left" in expressionable
@expressionable:
@node:
return: void
=========================================================
*/
void c_compiler_expressionable_parser_node_shift_children_left(c_compiler_expressionable_t *expressionable, void *node);

/*
=========================================================
reorders expression object
@expressionable:
@node_out: ptrptr of compiler_nodes reordered
=========================================================
*/
void c_compiler_expressionable_parser_reorder_expression(c_compiler_expressionable_t *expressionable, void **node_out);

/*
=========================================================
is type any of:
C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_NUMBER
C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_IDENTIFIER
C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_UNARY
C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_PARENTHESES
C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_EXPRESSION
@type:
return: true is of one of those types
=========================================================
*/
boolean c_compiler_expressionable_generic_type_is_value_expressionable(s32 type);

/*
=========================================================
expect expressionable to have next op.
@expressionable:
@op
return: void (logs error on failure)
=========================================================
*/
void c_compiler_expressionable_expect_op(c_compiler_expressionable_t *expressionable, const char *op);

/*
=========================================================
expressionable expects the next symbol
@expressionable:
@c:
return: void (logs error on failure)
=========================================================
*/
void c_compiler_expressionable_expect_sym(c_compiler_expressionable_t *expressionable, char c);

/*
=========================================================
deals with expression as additional expression
@expressionable:
return: void
=========================================================
*/
void c_compiler_expressionable_deal_with_additional_expression(c_compiler_expressionable_t *expressionable);

/*
=========================================================
parses parentheses in expressionable
@expressionable:
return: void
=========================================================
*/
void c_compiler_expressionable_parse_parentheses(c_compiler_expressionable_t *expressionable);

/*
=========================================================
returns pointer depth of expressionable
@expressionable:
return: depth amount (s32)
=========================================================
*/
s32 c_compiler_expressionable_get_pointer_depth(c_compiler_expressionable_t *expressionable);

/*
=========================================================
parse expression for indirection unary (*)
@expressionable:
return: void
=========================================================
*/
void c_compiler_expressionable_parse_for_indirection_unary(c_compiler_expressionable_t *expressionable);

/*
=========================================================
parse expression for "normal" unary
@expressionable:
return: void
=========================================================
*/
void c_compiler_expressionable_parse_for_normal_unary(c_compiler_expressionable_t *expressionable);

/*
=========================================================
parse expression for unary
@expressionable:
return: void
=========================================================
*/
void c_compiler_expressionable_parse_unary(c_compiler_expressionable_t *expressionable);

/*
=========================================================
parse expression for operator
@expressionable:
return: void
=========================================================
*/
void c_compiler_expressionable_parse_for_operator(c_compiler_expressionable_t *expressionable);

/*
=========================================================
parse expression for tenary
@expressionable:
return: void
=========================================================
*/
void c_compiler_expressionable_parse_tenary(c_compiler_expressionable_t *expressionable);

/*
=========================================================
parse expression for expression
@expressionable:
@token:
return: 0 invalid
=========================================================
*/
s16 c_compiler_expressionable_parse_exp(c_compiler_expressionable_t *expressionable, c_compiler_token_t *token);

/*
=========================================================
parse expression for token
@expressionable:
@token:
@flags:
return: -1 on failure. zero or more on success
=========================================================
*/
s32 c_compiler_expressionable_parse_token(c_compiler_expressionable_t *expressionable, c_compiler_token_t *token, s32 flags);

/*
=========================================================
parses single expressionable with flags
@expressionable:
@flags:
return: -1 on failure. zero or more on success
=========================================================
*/
s32 c_compiler_expressionable_parse_single_with_flags(c_compiler_expressionable_t *expressionable, s32 flags);

/*
=========================================================
parses single expression (c_compiler_expressionable_parse_single_with_flags() with 0 flags)
@expressionable:
return: -1 on failure. zero or more on success
=========================================================
*/
s32 c_compiler_expressionable_parse_single(c_compiler_expressionable_t *expressionable);

/*
=========================================================
parse expressionable
@expressionable:
return: void
=========================================================
*/
void c_compiler_expressionable_parse(c_compiler_expressionable_t *expressionable);

/*
=========================================================
get node argument stack addition
@node:
return: stack_addition of node (s16)
=========================================================
*/
s16 c_compiler_function_node_argument_stack_addition(c_compiler_node_t *node);

/*
=========================================================
compiler arithmetic
@compiler: to use
@left_operand: id of left operand
@right_operand: id of right operand
@op: operation
@success: if successful
return: result of the arithmetic,
=========================================================
*/
u32 c_compiler_arithmetic(c_compiler_process_t *compiler, u32 left_operand, u32 right_operand, const char *op, boolean *success);

/*
=========================================================
max operator groups
=========================================================
*/
#define C_COMPILER_TOTAL_OPERATOR_GROUPS 16

/*
=========================================================
max operators in group
=========================================================
*/
#define C_COMPILER_MAX_OPERATORS_IN_GROUP 12

/*
=========================================================
enum for associativity order
=========================================================
*/
enum {
	C_COMPILER_ASSOCIATIVITY_LEFT_TO_RIGHT,
	C_COMPILER_ASSOCIATIVITY_RIGHT_TO_LEFT
};

/*
=========================================================
struct for holding operators in precedence
=========================================================
*/
typedef struct c_compiler_expressionable_op_precedence_group_t {
	char *operators[C_COMPILER_MAX_OPERATORS_IN_GROUP];
	s32 associtivity;
} c_compiler_expressionable_op_precedence_group_t;

/*
=========================================================
generic expressionable types
=========================================================
*/
enum {
	C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_NUMBER,
	C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_IDENTIFIER,
	C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_UNARY,
	C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_PARENTHESES,
	C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_EXPRESSION,
	C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_NON_GENERIC
};

/*
=========================================================
expressionable type
=========================================================
*/
enum {
	C_COMPILER_EXPRESSIONABLE_IS_SINGLE,
	C_COMPILER_EXPRESSIONABLE_IS_PARENTHESES
};

/*
=========================================================
=========================================================
*/
typedef void *(*C_COMPILER_EXPRESSIONABLE_HANDLE_NUMBER)(c_compiler_expressionable_t *expressionable);

/*
=========================================================
=========================================================
*/
typedef void *(*C_COMPILER_EXPRESSIONABLE_HANDLE_IDENTIFIER)(c_compiler_expressionable_t *expressionable);

/*
=========================================================
=========================================================
*/
typedef void (*C_COMPILER_EXPRESSIONABLE_MAKE_EXPRESSION_NODE)(c_compiler_expressionable_t *expressionable, void *left_node_ptr, void *right_node_ptr, const char *op);

/*
=========================================================
=========================================================
*/
typedef void (*C_COMPILER_EXPRESSIONABLE_MAKE_TENARY_NODE)(c_compiler_expressionable_t *expressionable, void *true_result_node, void *false_result_node);

/*
=========================================================
=========================================================
*/
typedef void (*C_COMPILER_EXPRESSIONABLE_MAKE_PARENTHESES_NODE)(c_compiler_expressionable_t *expressionable, void *node_ptr);

/*
=========================================================
=========================================================
*/
typedef void (*C_COMPILER_EXPRESSIONABLE_MAKE_UNARY_NODE)(c_compiler_expressionable_t *expressionable, const char *op, void *right_operand_node_ptr);

/*
=========================================================
=========================================================
*/
typedef void (*C_COMPILER_EXPRESSIONABLE_MAKE_UNARY_INDIRECTION_NODE)(c_compiler_expressionable_t *expressionable, s32 ptr_depth, void *right_operand_node_ptr);

/*
=========================================================
=========================================================
*/
typedef s32(*C_COMPILER_EXPRESSIONABLE_GET_NODE_TYPE)(c_compiler_expressionable_t *expressionable, void *node);

/*
=========================================================
=========================================================
*/
typedef void *(*C_COMPILER_EXPRESSIONABLE_GET_LEFT_NODE)(c_compiler_expressionable_t *expressionable, void *target_node);

/*
=========================================================
=========================================================
*/
typedef void *(*C_COMPILER_EXPRESSIONABLE_GET_RIGHT_NODE)(c_compiler_expressionable_t *expressionable, void *target_node);

/*
=========================================================
=========================================================
*/
typedef const char *(*C_COMPILER_EXPRESSIONABLE_GET_NODE_OPERATOR)(c_compiler_expressionable_t *expressionable, void *target_node);

/*
=========================================================
=========================================================
*/
typedef void **(*C_COMPILER_EXPRESSIONABLE_GET_NODE_ADDRESS)(c_compiler_expressionable_t *expressionable, void *target_node);

/*
=========================================================
=========================================================
*/
typedef void (*C_COMPILER_EXPRESSIONABLE_SET_EXPRESSION_NODE)(c_compiler_expressionable_t *expressionable, void *node, void *left_node, void *right_node, const char *op);

/*
=========================================================
=========================================================
*/
typedef boolean(*C_COMPILER_EXPRESSIONABLE_SHOULD_JOIN_NODES)(c_compiler_expressionable_t *expressionable, void *previous_node, void *node);

/*
=========================================================
=========================================================
*/
typedef void *(*C_COMPILER_EXPRESSIONABLE_JOIN_NODES)(c_compiler_expressionable_t *expressionable, void *previous_node, void *node);

/*
=========================================================
=========================================================
*/
typedef boolean(*C_COMPILER_EXPRESSIONABLE_EXPECTING_ADDITIONAL_NODE)(c_compiler_expressionable_t *expressionable, void *node);

/*
=========================================================
=========================================================
*/
typedef boolean(*C_COMPILER_EXPRESSIONABLE_IS_CUSTOM_OPERATOR)(c_compiler_expressionable_t *expressionable, c_compiler_token_t *token);

/*
=========================================================
struct of function pointesrs for expressionable
@handle_number_callback:
@handle_identifier_callback:
@make_expression_node:
@make_parentheses_node:
@make_unary_node:
@make_unary_indirection_node:
@make_tenary_node:
@get_node_type:
@get_left_node:
@get_right_node:
@get_node_operator:
@get_left_node_address:
@get_right_node_address:
@set_exp_node:
@should_join_nodes:
@join_nodes:
@expecting_additional_node:
@is_custom_operator:
=========================================================
*/
typedef struct c_compiler_expressionable_callbacks_t {
	C_COMPILER_EXPRESSIONABLE_HANDLE_NUMBER handle_number_callback;
	C_COMPILER_EXPRESSIONABLE_HANDLE_IDENTIFIER handle_identifier_callback;
	C_COMPILER_EXPRESSIONABLE_MAKE_EXPRESSION_NODE make_expression_node;
	C_COMPILER_EXPRESSIONABLE_MAKE_PARENTHESES_NODE make_parentheses_node;
	C_COMPILER_EXPRESSIONABLE_MAKE_UNARY_NODE make_unary_node;
	C_COMPILER_EXPRESSIONABLE_MAKE_UNARY_INDIRECTION_NODE make_unary_indirection_node;
	C_COMPILER_EXPRESSIONABLE_MAKE_TENARY_NODE make_tenary_node;
	C_COMPILER_EXPRESSIONABLE_GET_NODE_TYPE get_node_type;
	C_COMPILER_EXPRESSIONABLE_GET_LEFT_NODE get_left_node;
	C_COMPILER_EXPRESSIONABLE_GET_RIGHT_NODE get_right_node;
	C_COMPILER_EXPRESSIONABLE_GET_NODE_OPERATOR get_node_operator;
	C_COMPILER_EXPRESSIONABLE_GET_NODE_ADDRESS get_left_node_address;
	C_COMPILER_EXPRESSIONABLE_GET_NODE_ADDRESS get_right_node_address;
	C_COMPILER_EXPRESSIONABLE_SET_EXPRESSION_NODE set_exp_node;
	C_COMPILER_EXPRESSIONABLE_SHOULD_JOIN_NODES should_join_nodes;
	C_COMPILER_EXPRESSIONABLE_JOIN_NODES join_nodes;
	C_COMPILER_EXPRESSIONABLE_EXPECTING_ADDITIONAL_NODE expecting_additional_node;
	C_COMPILER_EXPRESSIONABLE_IS_CUSTOM_OPERATOR is_custom_operator;
} c_compiler_expressionable_callbacks_t;

/*
=========================================================
stuct to represent what kind of config an expressionable can use
=========================================================
*/
struct c_compiler_expressionable_config_t {
	c_compiler_expressionable_callbacks_t callbacks;
};

/*
=========================================================
flag for preprocessor flag in expression
=========================================================
*/
enum {
	C_COMPILER_EXPRESSIONABLE_FLAG_IS_PREPROCESSOR_EXPRESSION = 0b00000001,
};

/*
=========================================================
expressionable object
@flags: object flags
@config: config to use for expressionable
@tokens: tokens array
@nodes: nodes array
=========================================================
*/
struct c_compiler_expressionable_t {
	s32 flags;
	c_compiler_expressionable_config_t config;
	c_array_t *tokens;
	c_array_t *nodes;
};

/*
=========================================================
forward typedef to avoid dependency issues
=========================================================
*/
typedef struct c_compiler_fixup_t c_compiler_fixup_t;


/*
=========================================================
func pointer to run to fixup the fixup object (run the fixup)
@fixup: the object to execute on
return: true if successful
=========================================================
*/
typedef boolean(*C_COMPILER_FIXUP_FIX)(c_compiler_fixup_t *fixup);
/**
* @brief Signifies the fixup has been removed from memory.
* The implementor of this function pointer should free any memory related
* to the fixup.
*/
/*
=========================================================
the fixup has been removed from memory
@fixup: fixup object
return: void
=========================================================
*/
typedef void (*C_COMPILER_FIXUP_END)(c_compiler_fixup_t *fixup);

/*
=========================================================
@fix: fixup object func ptr
@end: end fixup func ptr for fixup object
@user_data: programmer data
=========================================================
*/
typedef struct c_compiler_fixup_config_t {
	C_COMPILER_FIXUP_FIX fix;
	C_COMPILER_FIXUP_END end;
	void *user_data;
} c_compiler_fixup_config_t;

/*
=========================================================
struct of an array of fixup objects
=========================================================
*/
typedef struct c_compiler_fixup_system_t {
	c_array_t *fixups;
} c_compiler_fixup_system_t;

/*
=========================================================
fixup flag for resolved
=========================================================
*/
enum {
	C_COMPILER_FIXUP_FLAG_RESOLVED = 0b00000001
};

/*
=========================================================
fixup object
@flags: fixup flags
@system: fixup system
@config: fixup config
=========================================================
*/
struct c_compiler_fixup_t {
	s32 flags;
	c_compiler_fixup_system_t *system;
	c_compiler_fixup_config_t config;
};

/*
=========================================================
new fixup system
return: ptr to fixup system
=========================================================
*/
c_compiler_fixup_system_t *c_compiler_fixup_sys_new();

/*
=========================================================
new config for fixup system
@fixup:
return: ptr to fixup config object
=========================================================
*/
c_compiler_fixup_config_t *c_compiler_fixup_config(c_compiler_fixup_t *fixup);

/*
=========================================================
free fixup object
return: void
=========================================================
*/
void c_compiler_fixup_free(c_compiler_fixup_t *fixup);

/*
=========================================================
start fixup system iteration
@system:
return: void
=========================================================
*/
void c_compiler_fixup_start_iteration(c_compiler_fixup_system_t *system);

/*
=========================================================
calls next for fixup system
@system:
return: fixup object ptr, next in queue of system
=========================================================
*/
c_compiler_fixup_t *c_compiler_fixup_next(c_compiler_fixup_system_t *system);

/*
=========================================================
free fixups in system
@system:
return: void
=========================================================
*/
void c_compiler_fixup_sys_fixups_free(c_compiler_fixup_system_t *system);

/*
=========================================================
free fixup system
@system:
return: void
=========================================================
*/
void c_compiler_fixup_sys_free(c_compiler_fixup_system_t *system);

/*
=========================================================
get unresolved fixups count for system
@system:
return: number of fixups needing resolving
=========================================================
*/
s32 c_compiler_fixup_sys_unresolved_fixups_count(c_compiler_fixup_system_t *system);

/*
=========================================================
register fixup
@system:
@config:
return: fixup object ptr
=========================================================
*/
c_compiler_fixup_t *c_compiler_fixup_register(c_compiler_fixup_system_t *system, c_compiler_fixup_config_t *config);

/*
=========================================================
resolves the fixup object
@fixup:
return: true if successfully resolved
=========================================================
*/
boolean c_compiler_fixup_resolve(c_compiler_fixup_t *fixup);

/*
=========================================================
fixup private data
@fixup:
return: void * to fixup user data
=========================================================
*/
void *c_compiler_fixup_private(c_compiler_fixup_t *fixup);

/*
=========================================================
resolve fixup system
@system: to fixup
return: true fixup success
=========================================================
*/
boolean c_compiler_fixups_resolve(c_compiler_fixup_system_t *system);

/*
=========================================================
check if file exist
@filename: name of file to check
return : true exists
=========================================================
*/
boolean c_compiler_file_exists(const char *filename);

/*
=========================================================
resolver for left->right operations
@resolver: resovler
@node: node to resolve
@result: resolver_result
return: void
=========================================================
*/
void c_compiler_resolver_follow_part(c_compiler_resolver_process_t *resolver, c_compiler_node_t *node, c_compiler_resolver_result_t *result);

/*
=========================================================
resolver for expressions
@resolver: resovler
@node: node to resolve
@result: resolver_result
return: resolver entity (c_compiler_resolver_entity_t)
=========================================================
*/
c_compiler_resolver_entity_t *c_compiler_resolver_follow_exp(c_compiler_resolver_process_t *resolver, c_compiler_node_t *node, c_compiler_resolver_result_t *result);

/*
=========================================================
resolver
@resolver: resovler
@node: node to resolve
return: resolver entity (c_compiler_resolver_entity_t)
=========================================================
*/
c_compiler_resolver_entity_t *c_compiler_resolver_follow_array_bracket(c_compiler_resolver_process_t *resolver, c_compiler_node_t *node, c_compiler_resolver_result_t *result);

/*
=========================================================
get resolver entity from node and its type
@resolver: resovler
@node: node to resolve
return: resolver entity (c_compiler_resolver_entity_t)
=========================================================
*/
c_compiler_resolver_entity_t *c_compiler_resolver_follow_part_return_entity(c_compiler_resolver_process_t *resolver, c_compiler_node_t *node, c_compiler_resolver_result_t *result);

#endif

