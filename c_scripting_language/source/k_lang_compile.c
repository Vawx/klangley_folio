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

/** NOTES:

expression     → literal | unary | binary | grouping ;

literal        → NUMBER | STRING | "true" | "false" | "nil" ;
grouping       → "(" expression ")" ;
unary          → ( "-" | "!" ) expression ;
binary         → expression operator expression ;
operator       → "==" | "!=" | "<" | "<=" | ">" | ">=" | "+"  | "-"  | "*" | "/" ;

associativity:

equality	== !=	    left
comparison	> >= < <=	left
term	    - +	        left
factor	    / *	        left
unary	    ! -	        right

grammars:

expression     → equality ;
equality       → comparison ( ( "!=" | "==" ) comparison )* ;
comparison     → term ( ( ">" | ">=" | "<" | "<=" ) term )* ;
term           → factor ( ( "-" | "+" ) factor )* ;
factor         → unary ( ( "/" | "*" ) unary )* ;
unary          → ( "!" | "-" ) unary | primary ;
primary        → NUMBER | STRING | "true" | "false" | "nil" | "(" expression ")" ;
*/

#include "k_lang_array.h"
#include "k_lang_assert.h"
#include "k_lang_file.h"
#include "k_lang_int.h"
#include "k_lang_op_codes.h"
#include "k_lang_vm_object.h"
#include "k_lang_vm.h"

/*
==================================================================
enum of function types that can be bound/used in script
these are defined in k_lang_compiler_t because compilers run
function at a time. so this is more of a classification of what type
of compiler than what type of function
==================================================================
*/
typedef enum K_LANG_SCRIPT_FUNCTION_TYPE {
	K_LANG_SCRIPT_FUNCTION_TYPE_FUNCTION,
	K_LANG_SCRIPT_FUNCTION_TYPE_INITIALIZER,
	K_LANG_SCRIPT_FUNCTION_TYPE_TOP_LEVEL
} K_LANG_SCRIPT_FUNCTION_TYPE;

/*
==================================================================
fwd declare compiler
==================================================================
*/
typedef struct k_lang_compiler_t k_lang_compiler_t;

/*
==================================================================
function pointer used by the compiler when generating / emitting
instruction
==================================================================
*/
typedef void (*k_lang_compiler_internal_func_parse)(k_lang_compiler_t *compiler, boolean can_be_assigned);
/*
==================================================================
struct representation precendence rule
@token_type: type of token this precedence rule is associated with
@prefix: start of expression 
@infix: binary operator 
@precedence: precedence type
==================================================================
*/
typedef struct k_lang_compiler_precedence_rule_t {
	K_LANG_LEXICAL_TOKEN_TYPE token_type;
	k_lang_compiler_internal_func_parse prefix;
	k_lang_compiler_internal_func_parse infix;
	K_LANG_COMPILER_PRECEDENCE precedence;
} k_lang_compiler_precedence_rule_t;

/*
==================================================================
fwd declares
==================================================================
*/
static void k_lang_compiler_internal_unary(k_lang_compiler_t *compiler, boolean can_be_assigned);
static void k_lang_compiler_internal_binary(k_lang_compiler_t *compiler, boolean can_be_assigned);
static void k_lang_compiler_internal_grouping(k_lang_compiler_t *compiler, boolean can_be_assigned);
static void k_lang_compiler_internal_number(k_lang_compiler_t *compiler, boolean can_be_assigned);
static void k_lang_compiler_internal_literal(k_lang_compiler_t *compiler, boolean can_be_assigned);
static void k_lang_compiler_internal_call(k_lang_compiler_t *compiler, boolean can_be_assigned);
static void k_lang_compiler_internal_variable(k_lang_compiler_t *compiler, boolean can_be_assigned);
static void k_lang_compiler_internal_number_int(k_lang_compiler_t *compiler, boolean can_be_assigned);
static void k_lang_compiler_internal_number_float(k_lang_compiler_t *compiler, boolean can_be_assigned);
static void k_lang_compiler_internal_string(k_lang_compiler_t *compiler, boolean can_be_assigned);
static void k_lang_compiler_internal_declaration(k_lang_compiler_t *compiler);
static void k_lang_compiler_internal_declare_variable(k_lang_compiler_t *compiler);

static void k_lang_compiler_internal_expression(k_lang_compiler_t *compiler);
static void k_lang_compiler_internal_print_statement(k_lang_compiler_t *compiler);
static boolean k_lang_compiler_internal_match_token_type(k_lang_compiler_t *compiler, K_LANG_LEXICAL_TOKEN_TYPE type);
static u8 k_lang_compiler_internal_make_constant(k_lang_compiler_t *compiler, k_lang_value_t value);
static void k_lang_compiler_internal_dissassemble_code_blob(k_lang_code_blob_t *blob, const char *name);

/*
==================================================================
this table drives the parser with precedence rules. each token
has its own rule
==================================================================
*/
static const k_lang_compiler_precedence_rule_t compiler_precedence_rules[] = {
	{K_LANG_LEXICAL_TOKEN_TYPE_LEFT_PARENTHESES,	k_lang_compiler_internal_grouping,		k_lang_compiler_internal_call,		K_LANG_COMPILER_PRECEDENCE_CALL},
	{K_LANG_LEXICAL_TOKEN_TYPE_RIGHT_PARENTHESES,   NULL,									NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_LEFT_BRACE,			NULL,									NULL,								K_LANG_COMPILER_PRECEDENCE_NONE}, 
	{K_LANG_LEXICAL_TOKEN_TYPE_RIGHT_BRACE,			NULL,									NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_COMMA,				NULL,									NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_PERIOD,				NULL,									NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_SUB,					k_lang_compiler_internal_unary,			k_lang_compiler_internal_binary,	K_LANG_COMPILER_PRECEDENCE_TERM},
	{K_LANG_LEXICAL_TOKEN_TYPE_ADD,					NULL,									k_lang_compiler_internal_binary,	K_LANG_COMPILER_PRECEDENCE_TERM},
	{K_LANG_LEXICAL_TOKEN_TYPE_DIV,					NULL,									k_lang_compiler_internal_binary,	K_LANG_COMPILER_PRECEDENCE_FACTOR},
	{K_LANG_LEXICAL_TOKEN_TYPE_MUL,					NULL,									k_lang_compiler_internal_binary,	K_LANG_COMPILER_PRECEDENCE_FACTOR},
	{K_LANG_LEXICAL_TOKEN_TYPE_SEMI_COLON,			NULL,									NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_NOT,					k_lang_compiler_internal_unary,			NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_NOT_EQ,				NULL,									k_lang_compiler_internal_binary,	K_LANG_COMPILER_PRECEDENCE_EQUALITY},
	{K_LANG_LEXICAL_TOKEN_TYPE_EQ,					NULL,									NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_EQ_EQ,				NULL,									k_lang_compiler_internal_binary,	K_LANG_COMPILER_PRECEDENCE_EQUALITY},
	{K_LANG_LEXICAL_TOKEN_TYPE_GREATER,				NULL,									k_lang_compiler_internal_binary,	K_LANG_COMPILER_PRECEDENCE_COMPARISON},
	{K_LANG_LEXICAL_TOKEN_TYPE_GREATER_EQ,			NULL,									k_lang_compiler_internal_binary,	K_LANG_COMPILER_PRECEDENCE_COMPARISON},
	{K_LANG_LEXICAL_TOKEN_TYPE_LESS,				NULL,									k_lang_compiler_internal_binary,	K_LANG_COMPILER_PRECEDENCE_COMPARISON},
	{K_LANG_LEXICAL_TOKEN_TYPE_LESS_EQ,				NULL,									k_lang_compiler_internal_binary,	K_LANG_COMPILER_PRECEDENCE_COMPARISON},
	{K_LANG_LEXICAL_TOKEN_TYPE_IDENT,				k_lang_compiler_internal_variable,		NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_STRING,				k_lang_compiler_internal_string,		NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_FLOAT,				k_lang_compiler_internal_number_float,	NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_INTEGER,				k_lang_compiler_internal_number_int,	NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_AND,					NULL,									NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_ELSE,				NULL,									NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_FALSE,				NULL,									NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_FOR,					NULL,									NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_FUNCTION,			NULL,									NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_IF,					NULL,									NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_NULL,				k_lang_compiler_internal_literal,		NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_OR,					NULL,									NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_RETURN,				NULL,									NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_TRUE,				NULL,									NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_VARIABLE,			NULL,									NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_ERROR,				NULL,									NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_EOF,					NULL,									NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_TRUE,				k_lang_compiler_internal_literal,		NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
	{K_LANG_LEXICAL_TOKEN_TYPE_FALSE,				k_lang_compiler_internal_literal,		NULL,								K_LANG_COMPILER_PRECEDENCE_NONE},
};

/*
==================================================================
struct representation of a compiler local value
@is_up_value: is this value captured as an up_value by a function
union:
	struct:
		@token: token associated to this local value
		@depth: scope depth for this local value
	struct:
		@idx: index of the "up value" this is representing
		@is_local: is this up value local
==================================================================
*/
typedef struct k_lang_compiler_local_value_t {
	boolean is_up_value;
	union {
		struct {
			k_lang_token_t token;
			s8 depth;
		};
		struct {
			u8 idx;
			boolean is_local;
		};
	};
} k_lang_compiler_local_value_t;


/*
==================================================================
max number of local variables for any one function
==================================================================
*/
#define K_LANG_COMPILER_LOCAL_VARIABLE_COUNT_MAX 32

/*
==================================================================
struct representation of a compiler value array. can be local or captured
"up value"
@arr: 32 element array of local value
@idx: cached index or "where in the array is current"
==================================================================
*/
typedef struct k_lang_compiler_static_value_array_t {
	k_lang_compiler_local_value_t arr[K_LANG_COMPILER_LOCAL_VARIABLE_COUNT_MAX];
	u8 idx;
} k_lang_compiler_static_value_array_t;

/*
==================================================================
struct representation of a compiler object
@enclosing_compiler: compiler to include in this parse. functions have their own 
					 code blob, which gives a unique compiler-> this is a link
					 list that can walk up or down from any depth of function (127 [INT8_MAX] is the actual scope limit)
@previous: previous compiler in this list
@next: next compiler in this list
@current_blob: current instruction blob
@start_token: where the tokens for this compiler start, in memory
@current_token: where between start and end. used for parsing tokens
@end_token: the last token in the tokens array (expected this is EOF)
@locals: array of local values
@up_values: array of captured up values
@function: this is the function  being compiled
@scop_depth: current level of scope depth. 0 is global.
==================================================================
*/
struct k_lang_compiler_t {
	k_lang_compiler_t *enclosing_compiler;
	k_lang_compiler_t *previous;
	k_lang_compiler_t *next;
	k_lang_code_blob_t *current_blob;
	k_lang_token_t *start_token;
	k_lang_token_t *current_token;
	k_lang_token_t *end_token;
	k_lang_compiler_static_value_array_t locals;
	k_lang_compiler_static_value_array_t up_values;
	k_lang_script_object_t *function;
	u8 scope_depth;
	K_LANG_SCRIPT_FUNCTION_TYPE function_type;
};

/*
==================================================================
compilation starts with a root "this" compiler
==================================================================
*/
static k_lang_compiler_t *root_compiler = NULL;

/*
==================================================================
array holding the compilers that can be handed out
==================================================================
*/
static k_lang_array_handle_t *internal_compiler_handle = NULL;

static k_lang_compiler_t *k_lang_compiler_internal_new(k_lang_compiler_t *last, u8 depth, K_LANG_SCRIPT_FUNCTION_TYPE func_type) {
	if(internal_compiler_handle == NULL) {
		internal_compiler_handle = k_lang_array_create(kilobytes(1), sizeof(k_lang_compiler_t));
	}

	u64 s = UINT8_MAX;

	k_lang_compiler_t *compiler = k_lang_array_next(internal_compiler_handle);
	if(compiler == NULL) {
		LOG_PANIC("out of compiler objects");
		return NULL;
	}

	compiler->enclosing_compiler = last;
	compiler->scope_depth = depth;
	compiler->locals.idx = 0;
	compiler->function_type = func_type;
	compiler->function = k_lang_script_object_create(K_LANG_SCRIPT_OBJECT_TYPE_FUNCTION);
	compiler->function = k_lang_script_object_init_function(compiler->function);
	compiler->previous = last;
	if(last != NULL) {
		last->next = compiler;
	}

	k_lang_compiler_local_value_t *local = &compiler->locals.arr[compiler->locals.idx++];
	local->depth = compiler->scope_depth;
	local->is_up_value = k_false;

	if(func_type != K_LANG_SCRIPT_FUNCTION_TYPE_FUNCTION) {
		local->token.s_val = "this";
		local->token.lexeme.is_long = k_true;
		local->token.lexeme.ptr = "this";
	} else {
		local->token.lexeme.is_long = k_false;
		local->token.lexeme.ptr = NULL;
		char *single = (char*)&local->token.lexeme.single;
		*single = '\0';
	}

	k_lang_array_commit(internal_compiler_handle, compiler);

	return compiler;
}

static void k_lang_compiler_internal_advance_token(k_lang_compiler_t * compiler) {
	printf("%s\n", K_LANG_LEXICAL_TOKEN_TYPE_STR[compiler->current_token->type]);
	compiler->current_token++;
	if(compiler->current_token > compiler->end_token) {
		LOG_PANIC("cannot advance tokens any further.");
		return;
	}	
}

static const k_lang_compiler_precedence_rule_t *k_lang_compiler_internal_get_precedence_rule(K_LANG_LEXICAL_TOKEN_TYPE type) {
	for(s32 i = 0; i < sizeof(compiler_precedence_rules) / sizeof(compiler_precedence_rules[0]); ++i) {
		if(compiler_precedence_rules[i].token_type == type) {
			return &compiler_precedence_rules[i];
		}
	}

	LOG_PANIC("invalid token type for precedence");
	return NULL;
}

static void k_lang_compiler_internal_precedence(k_lang_compiler_t *compiler, K_LANG_COMPILER_PRECEDENCE precedence) {
	k_lang_compiler_internal_advance_token(compiler);
	const k_lang_compiler_precedence_rule_t *prefix_rule = k_lang_compiler_internal_get_precedence_rule(compiler->current_token->last->type);
	k_lang_compiler_internal_func_parse prefix_func = prefix_rule->prefix;

	if(prefix_func == NULL) {
		LOG_PANIC("invalid prefix rule");
		return;
	}
	
	k_lang_compiler_precedence_rule_t *infix_rule = (k_lang_compiler_precedence_rule_t*)k_lang_compiler_internal_get_precedence_rule(compiler->current_token->type);
	//LOG_TELL("%d %s", infix_rule->precedence, K_LANG_LEXICAL_TOKEN_TYPE_STR[compiler->current_token->type]);

	boolean can_be_assigned = precedence <= K_LANG_COMPILER_PRECEDENCE_ASSIGNMENT;
	prefix_func(compiler, can_be_assigned);

	// not a big fan of how this while loop is written however:
	// accessing precedence rules is static const data so if there is a failure here, its a logic fault. not a memory issue.
	// its ok 
	while(precedence <= ((k_lang_compiler_precedence_rule_t*)k_lang_compiler_internal_get_precedence_rule(compiler->current_token->type))->precedence) {
		k_lang_compiler_internal_advance_token(compiler);
		infix_rule = (k_lang_compiler_precedence_rule_t*)k_lang_compiler_internal_get_precedence_rule(compiler->current_token->last->type);
		k_lang_compiler_internal_func_parse infix_func = infix_rule->infix;		
		if(!infix_func) __debugbreak();
		infix_rule->infix(compiler, can_be_assigned);
	}	

	if(can_be_assigned && k_lang_compiler_internal_match_token_type(compiler, K_LANG_LEXICAL_TOKEN_TYPE_EQ) == k_true) {
		LOG_PANIC("invalid assignment target");
	}
}

static boolean k_lang_compiler_internal_check_token_type(k_lang_compiler_t *compiler, K_LANG_LEXICAL_TOKEN_TYPE type) {
   	return compiler->current_token->type == type ? k_true : k_false;
}

static boolean k_lang_compiler_internal_match_token_type(k_lang_compiler_t *compiler, K_LANG_LEXICAL_TOKEN_TYPE type) {
	if(k_lang_compiler_internal_check_token_type(compiler, type) == k_false) {
		return k_false;
	}
	k_lang_compiler_internal_advance_token(compiler);
	return k_true;
}

static void k_lang_compiler_internal_consume_token_type(k_lang_compiler_t *compiler, K_LANG_LEXICAL_TOKEN_TYPE type, const char *message) {
	if(compiler->current_token->type == type) {
		k_lang_compiler_internal_advance_token(compiler);
		if(compiler->current_token > compiler->end_token) {
			LOG_YELL("compiler token ptrs are out of range from each other");
			__debugbreak();
		}
		return;
	}
	LOG_YELL("error consuming token in compiler: %s: ", message);
}

static u8 k_lang_compiler_internal_simple_instruction(const char *name, u32 offset) {
	printf("%s\n", name);
	return offset + 1;
}

static u8 k_lang_compiler_internal_simple_instruction_n(const char *name, s32 n, u32 offset) {
	printf("%s_%d\n", name, n);
	return offset + 1;
}

static u32 k_lang_compiler_internal_constant_instruction(const char *name, k_lang_code_blob_t *blob, u32 offset) {
	const u8 *constant = k_lang_array_at(blob->instructions, offset + 1);
	const k_lang_value_t *constant_val = k_lang_array_at(blob->constants, *constant);

	printf("%-16s %4d '", name, constant);
	k_lang_virtual_machine_print_value(constant_val);

	const k_lang_value_t *val = k_lang_array_at(blob->constants, *constant);
	if(val->type == K_LANG_VALUE_TYPE_INT) {
		("%d\n", val->i_val);
	}
	printf("'\n");
	return offset + 2;
}

static u32 k_lang_compiler_internal_byte_instruction(const char *name, k_lang_code_blob_t *blob, u32 offset) {
	u8 *slot = k_lang_array_at(blob->instructions, offset + 1);
	printf("%-16s %4d\n", name, *slot);
	return offset + 2;
}

u32 k_lang_compiler_dissassemble_instruction(k_lang_code_blob_t *blob, u32 offset) {

	const u8 *instruction = k_lang_array_at(blob->instructions, offset);
	switch(*instruction) {
		case K_LANG_OP_RETURN:			{ return k_lang_compiler_internal_simple_instruction("OP_RETURN", offset); };
		case K_LANG_OP_CONSTANT:		{ return k_lang_compiler_internal_constant_instruction("OP_CONSTANT", blob, offset); };
		case K_LANG_OP_NEGATIVE:		{ return k_lang_compiler_internal_simple_instruction("OP_NEGATIVE", offset); };
		case K_LANG_OP_ADD:				{ return k_lang_compiler_internal_simple_instruction("OP_ADD", offset); };
		case K_LANG_OP_SUB:				{ return k_lang_compiler_internal_simple_instruction("OP_SUB", offset); };
		case K_LANG_OP_MUL:				{ return k_lang_compiler_internal_simple_instruction("OP_MUL", offset); };
		case K_LANG_OP_DIV:				{ return k_lang_compiler_internal_simple_instruction("OP_DIV", offset); };
		case K_LANG_OP_TRUE:			{ return k_lang_compiler_internal_simple_instruction("OP_TRUE", offset); };
		case K_LANG_OP_FALSE:			{ return k_lang_compiler_internal_simple_instruction("OP_FALSE", offset); };
		case K_LANG_OP_PRINT:			{ return k_lang_compiler_internal_simple_instruction("OP_PRINT", offset); };
		case K_LANG_OP_NULL:			{ return k_lang_compiler_internal_simple_instruction("OP_NULL", offset); };
		case K_LANG_OP_NOT:				{ return k_lang_compiler_internal_simple_instruction("OP_NOT", offset); };
		case K_LANG_OP_DEFINE_GLOBAL:	{ return k_lang_compiler_internal_constant_instruction("OP_DEFINE_GLOBAL", blob, offset); };
		case K_LANG_OP_GET_GLOBAL:		{ return k_lang_compiler_internal_constant_instruction("OP_GET_GLOBAL", blob, offset); };
		case K_LANG_OP_SET_GLOBAL:		{ return k_lang_compiler_internal_constant_instruction("OP_SET_GLOBAL", blob, offset); };
		case K_LANG_OP_GET_LOCAL:		{ return k_lang_compiler_internal_byte_instruction("OP_GET_LOCAL", blob, offset); }
		case K_LANG_OP_SET_LOCAL:		{ return k_lang_compiler_internal_byte_instruction("OP_SET_LOCAL", blob, offset); }
		case K_LANG_OP_POP:				{ return k_lang_compiler_internal_simple_instruction("OP_POP", offset); };
		case K_LANG_OP_EQ:				{ return k_lang_compiler_internal_simple_instruction("OP_EQ_EQ", offset); };
		case K_LANG_OP_GREATER:			{ return k_lang_compiler_internal_simple_instruction("OP_GREATER", offset); };
		case K_LANG_OP_LESS:			{ return k_lang_compiler_internal_simple_instruction("OP_LESS", offset); };
		case K_LANG_OP_CALL_0:
		case K_LANG_OP_CALL_1:
		case K_LANG_OP_CALL_2:
		case K_LANG_OP_CALL_3:
		case K_LANG_OP_CALL_4:
		case K_LANG_OP_CALL_5:
		case K_LANG_OP_CALL_6:
		case K_LANG_OP_CALL_7:
		case K_LANG_OP_CALL_8:			{ return k_lang_compiler_internal_simple_instruction_n("OP_CALL", *instruction - K_LANG_OP_CALL_0, offset); };
		default: {
			LOG_YELL("uknown op %d", *instruction);
			return offset + 1;	
		}
	}
	return K_LANG_OP_UNKNOWN;
}

static u8 k_lang_compiler_internal_identifier_constant(k_lang_compiler_t *compiler, const k_lang_token_t *token) {
	k_lang_value_t val = {0};
	if(token->lexeme.is_long == k_true) {
		val.s_val.ptr = token->lexeme.ptr;
		val.s_val.len = (u32)strlen(token->lexeme.ptr);

		val.name.ptr = token->lexeme.ptr;
		val.name.len = val.s_val.len;

	} else {
		val.s_val.character = token->lexeme.single;
		val.name.character = token->lexeme.single;
	}


	val.type = K_LANG_VALUE_TYPE_INDENTIFIER;
	return k_lang_compiler_internal_make_constant(compiler, val);
}

static u8 k_lang_compiler_internal_parse_variable(k_lang_compiler_t *compiler, const char *err) {
	k_lang_compiler_internal_consume_token_type(compiler, K_LANG_LEXICAL_TOKEN_TYPE_IDENT, err);

	k_lang_compiler_internal_declare_variable(compiler);
	if(compiler->scope_depth > 0) {
		return 0;
	}
	return k_lang_compiler_internal_identifier_constant(compiler, compiler->current_token->last);
}

static void k_lang_compiler_internal_dissassemble_code_blob(k_lang_code_blob_t *blob, const char *name) {
	for(u32 i = 0; i < k_lang_array_count(blob->instructions);) {
		i = k_lang_compiler_dissassemble_instruction(blob, i);
		if(i == K_LANG_OP_UNKNOWN) {
			__debugbreak(); // invalid instruction
		}
	}
}

static void k_lang_compiler_internal_write_instruction_to_code_blob(k_lang_code_blob_t *blob, u8 byte) {
	u8 *next = k_lang_array_next(blob->instructions);
	*next = byte;
	//LOG_TELL("instruction :%d", *next);
	k_lang_array_commit(blob->instructions, next);
}

static void k_lang_compiler_internal_emit_byte(k_lang_compiler_t *compiler, const u8 byte) {
	k_lang_compiler_internal_write_instruction_to_code_blob(compiler->current_blob, byte);
}

static void k_lang_compiler_internal_emit_bytes(k_lang_compiler_t *compiler, const u8 left, const u8 right) {
	k_lang_compiler_internal_emit_byte(compiler, left);
	k_lang_compiler_internal_emit_byte(compiler, right);
}

static void k_lang_compiler_internal_emit_return(k_lang_compiler_t *compiler) {
	if(compiler->function_type == K_LANG_SCRIPT_FUNCTION_TYPE_INITIALIZER) {
		k_lang_compiler_internal_emit_bytes(compiler, K_LANG_OP_GET_LOCAL, 0);
	} else {
		k_lang_compiler_internal_emit_byte(compiler, K_LANG_OP_NULL);
	}
	k_lang_compiler_internal_emit_byte(compiler, K_LANG_OP_RETURN);
}

static u32 k_lang_compiler_internal_add_constant(k_lang_code_blob_t *blob, k_lang_value_t value) {
	k_lang_value_t *next = k_lang_array_next(blob->constants);
	memcpy(next, &value, sizeof(k_lang_value_t));
	k_lang_array_commit(blob->constants, next);
	return k_lang_array_count(blob->constants) - 1;
}

static u8 k_lang_compiler_internal_make_constant(k_lang_compiler_t *compiler, k_lang_value_t value) {
	u16 constant = k_lang_compiler_internal_add_constant(compiler->current_blob, value);
	if(constant > UINT8_MAX) {
		LOG_YELL("too many constants in one code blob");
		return K_LANG_OP_UNKNOWN;
	}
	return (u8)constant;
}

static k_lang_compiler_internal_emit_constant(k_lang_compiler_t *compiler, k_lang_value_t value) {
	k_lang_compiler_internal_emit_bytes(compiler, K_LANG_OP_CONSTANT, k_lang_compiler_internal_make_constant(compiler, value));
}

static void k_lang_compiler_internal_print_statement(k_lang_compiler_t *compiler) {
	k_lang_compiler_internal_expression(compiler);
	k_lang_compiler_internal_consume_token_type(compiler, K_LANG_LEXICAL_TOKEN_TYPE_SEMI_COLON, "expect ; after value.");
	k_lang_compiler_internal_emit_byte(compiler, K_LANG_OP_PRINT);
}

static boolean k_lang_compiler_internal_identifiers_equal(const k_lang_token_t *left, const k_lang_token_t *right) {
	// left right dont match as long 
	if(left->lexeme.is_long != right->lexeme.is_long) {
		return k_false;
	}

	// they match is long
	if(left->lexeme.is_long) {
		if(strcmp(left->lexeme.ptr, right->lexeme.ptr) == 0) {
			return k_true;
		}
	} else {
		// or they match as single
		if(left->lexeme.single == right->lexeme.single) {
			return k_true;
		}
	}

	return k_false;
}

static s8 k_lang_compiler_internal_resolve_local_value(const k_lang_compiler_t *in_compiler, const k_lang_token_t *token, boolean is_in_function) {
	for(s8 i = in_compiler->locals.idx - 1; i >= 0; --i) {
		k_lang_compiler_local_value_t *local = (k_lang_compiler_local_value_t*)&in_compiler->locals.arr[i];
		if(k_lang_compiler_internal_identifiers_equal(token, &local->token)) {
			if(is_in_function == k_false && local->depth == -1) {
				LOG_PANIC("trying to read local variables from its own initializer");
				return 0;
			}
			return i;
		}
	}
	return -1;
}

static s8 k_lang_compiler_internal_add_up_value(k_lang_compiler_t *in_compiler, const u8 local, boolean is_local) {
	//for(s32 i = 0; i < in_compiler->func)
	return -1;
}

static s8 k_lang_compiler_internal_resolve_up_value(k_lang_compiler_t *in_compiler, const k_lang_token_t *token) {
	// already at global scope
	if(in_compiler->enclosing_compiler == NULL) {
		return -1;
	}

	s8 local = k_lang_compiler_internal_resolve_local_value(in_compiler, token, k_true);
	if(local != -1) {
		in_compiler->enclosing_compiler->locals.arr[local].is_up_value = k_true;
		return k_lang_compiler_internal_add_up_value(in_compiler, (u8)local, k_true);
	}
	return -1;
}

static void k_lang_compiler_internal_named_variable(k_lang_compiler_t *compiler, k_lang_token_t *token, boolean can_be_assigned) {
	K_LANG_OP_CODE get_op = K_LANG_OP_UNKNOWN;
	K_LANG_OP_CODE set_op = K_LANG_OP_UNKNOWN;
	s8 arg = k_lang_compiler_internal_resolve_local_value(compiler, token, k_false);
	if (arg != -1) {
		get_op = K_LANG_OP_GET_LOCAL;
		set_op = K_LANG_OP_SET_LOCAL;
	} else if ((arg = k_lang_compiler_internal_resolve_up_value(compiler, token)) != -1) {
		get_op = K_LANG_OP_GET_UPVALUE;
		set_op = K_LANG_OP_SET_UPVALUE;
	} else {
		arg = k_lang_compiler_internal_identifier_constant(compiler, (const k_lang_token_t*)token);
		get_op = K_LANG_OP_GET_GLOBAL;
		set_op = K_LANG_OP_SET_GLOBAL;
	}

	if (can_be_assigned && k_lang_compiler_internal_match_token_type(compiler, K_LANG_LEXICAL_TOKEN_TYPE_EQ) == k_true) {
		k_lang_compiler_internal_expression(compiler);
		k_lang_compiler_internal_emit_bytes(compiler, set_op, arg);
	} else {		
		k_lang_compiler_internal_emit_bytes(compiler, get_op, arg);
	}
}

static void k_lang_compiler_internal_string(k_lang_compiler_t *compiler, boolean can_be_assigned) {
	k_lang_value_t new_val = {.type = K_LANG_VALUE_TYPE_STRING};
	k_lang_token_t *last = compiler->current_token->last;
	if(last->type != K_LANG_LEXICAL_TOKEN_TYPE_STRING) {
		LOG_PANIC("invalid token for string");
	}

	new_val.s_val.len = strlen(last->s_val);
	if(new_val.s_val.len > 1) {
		new_val.s_val.ptr = last->s_val;
	} else {
		new_val.s_val.character = *last->s_val;
	}

	k_lang_compiler_internal_emit_constant(compiler, new_val);
}

static void k_lang_compiler_internal_variable(k_lang_compiler_t *compiler, boolean can_be_assigned) {
	k_lang_compiler_internal_named_variable(compiler, compiler->current_token->last, can_be_assigned);
}

static void k_lang_compiler_internal_number_int(k_lang_compiler_t *compiler, boolean can_be_assigned) {
	k_lang_value_t value = {.i_val = compiler->current_token->last->i_val, .type = K_LANG_VALUE_TYPE_INT};
	k_lang_compiler_internal_emit_constant(compiler, value);
}

static void k_lang_compiler_internal_number_float(k_lang_compiler_t *compiler, boolean can_be_assigned) {
	k_lang_value_t value = {.r_val = compiler->current_token->last->f_val, .type = K_LANG_VALUE_TYPE_FLOAT};
	k_lang_compiler_internal_emit_constant(compiler, value);
}

static void k_lang_compiler_internal_literal(k_lang_compiler_t *compiler, boolean can_be_assigned) {
	switch(compiler->current_token->last->type) {
		case K_LANG_LEXICAL_TOKEN_TYPE_FALSE: {
			k_lang_compiler_internal_emit_byte(compiler, K_LANG_OP_FALSE);
		} break;
		case K_LANG_LEXICAL_TOKEN_TYPE_TRUE: {
			k_lang_compiler_internal_emit_byte(compiler, K_LANG_OP_TRUE);
		} break;
		case K_LANG_LEXICAL_TOKEN_TYPE_NULL: {
			k_lang_compiler_internal_emit_byte(compiler, K_LANG_OP_NULL);
		} break;
	}
}

static void k_lang_compiler_internal_expression(k_lang_compiler_t *compiler) {
	k_lang_compiler_internal_precedence(compiler, K_LANG_COMPILER_PRECEDENCE_ASSIGNMENT);
}

static void k_lang_compiler_internal_expression_statement(k_lang_compiler_t *compiler) {
	k_lang_compiler_internal_expression(compiler);
	k_lang_compiler_internal_emit_byte(compiler,  K_LANG_OP_POP);
	k_lang_compiler_internal_consume_token_type(compiler, K_LANG_LEXICAL_TOKEN_TYPE_SEMI_COLON, "expect ; after value.");
}

static void k_lang_compiler_internal_unary(k_lang_compiler_t *compiler, boolean can_be_assigned) {
	K_LANG_LEXICAL_TOKEN_TYPE op_type = compiler->current_token->last->type;
	k_lang_compiler_internal_precedence(compiler, K_LANG_COMPILER_PRECEDENCE_UNARY);

	switch (op_type) {
		case K_LANG_LEXICAL_TOKEN_TYPE_SUB: {
			k_lang_compiler_internal_emit_byte(compiler, K_LANG_OP_NEGATIVE);
		} break;
		case K_LANG_LEXICAL_TOKEN_TYPE_NOT: {
			k_lang_compiler_internal_emit_byte(compiler, K_LANG_OP_NOT);
		} break;
		default: {
			LOG_YELL("invalid operation type for unary");
			return;
		}
	}
}

static u8 k_lang_compiler_internal_arguments(k_lang_compiler_t *compiler, boolean can_be_assigned) {
	u8 num_args = 0;
	if (!k_lang_compiler_internal_check_token_type(compiler, K_LANG_LEXICAL_TOKEN_TYPE_RIGHT_PARENTHESES)) {
		do {
			k_lang_compiler_internal_expression(compiler);
			num_args++;

			// this is the number of args supported within "op codes" see k_lang_op_codes.h
			// maybe add an u8 range for calls and invokes? todo
			if (num_args > 8) {
				LOG_PANIC("cant have more than 8 arguments");
			}
		} while (k_lang_compiler_internal_check_token_type(compiler, K_LANG_LEXICAL_TOKEN_TYPE_COMMA));
	}

	k_lang_compiler_internal_consume_token_type(compiler, K_LANG_LEXICAL_TOKEN_TYPE_RIGHT_PARENTHESES, "expect ) after args");
	return num_args;
}

static void k_lang_compiler_internal_call(k_lang_compiler_t *compiler, boolean can_be_assigned) {
	u8 num_args = k_lang_compiler_internal_arguments(compiler, can_be_assigned );
	k_lang_compiler_internal_emit_byte(compiler, K_LANG_OP_CALL_0 + num_args);
}

static void k_lang_compiler_internal_binary(k_lang_compiler_t *compiler, boolean can_be_assigned) {
	K_LANG_LEXICAL_TOKEN_TYPE op_type = compiler->current_token->last->type;
	k_lang_compiler_precedence_rule_t *rule = (k_lang_compiler_precedence_rule_t*)k_lang_compiler_internal_get_precedence_rule(op_type);
	k_lang_compiler_internal_precedence(compiler, rule->precedence + 1);

	switch(op_type) {
		case K_LANG_LEXICAL_TOKEN_TYPE_ADD: {
			k_lang_compiler_internal_emit_byte(compiler, K_LANG_OP_ADD);
		} break;
		case K_LANG_LEXICAL_TOKEN_TYPE_SUB: {
			k_lang_compiler_internal_emit_byte(compiler, K_LANG_OP_SUB);
		} break;
		case K_LANG_LEXICAL_TOKEN_TYPE_MUL: {
			k_lang_compiler_internal_emit_byte(compiler, K_LANG_OP_MUL);
		} break;
		case K_LANG_LEXICAL_TOKEN_TYPE_DIV: {
			k_lang_compiler_internal_emit_byte(compiler, K_LANG_OP_DIV);
		} break;
		case K_LANG_LEXICAL_TOKEN_TYPE_NOT_EQ: {
			k_lang_compiler_internal_emit_bytes(compiler, K_LANG_OP_EQ, K_LANG_OP_NOT);
		} break;
		case K_LANG_LEXICAL_TOKEN_TYPE_EQ_EQ: {
			k_lang_compiler_internal_emit_byte(compiler, K_LANG_OP_EQ);
		} break;
		case K_LANG_LEXICAL_TOKEN_TYPE_GREATER: {
			k_lang_compiler_internal_emit_byte(compiler, K_LANG_OP_GREATER);
		} break;
		case K_LANG_LEXICAL_TOKEN_TYPE_GREATER_EQ: {
			k_lang_compiler_internal_emit_bytes(compiler, K_LANG_OP_LESS, K_LANG_OP_NOT);
		} break; 
		case K_LANG_LEXICAL_TOKEN_TYPE_LESS: {
			k_lang_compiler_internal_emit_byte(compiler, K_LANG_OP_LESS);
		} break;
		case K_LANG_LEXICAL_TOKEN_TYPE_LESS_EQ: {
			k_lang_compiler_internal_emit_bytes(compiler, K_LANG_OP_GREATER, K_LANG_OP_NOT);
		} break;
	}
}

static void k_lang_compiler_internal_begin_scope(k_lang_compiler_t *compiler) {
	++compiler->scope_depth;
}

static void k_lang_compiler_internal_end_scope(k_lang_compiler_t *compiler) {
	--compiler->scope_depth;

	while(compiler->locals.idx > 0 && compiler->locals.arr[compiler->locals.idx - 1].depth > compiler->scope_depth) {
		k_lang_compiler_internal_emit_byte(compiler, K_LANG_OP_POP);
		--compiler->locals.idx;
	}
}

static void k_lang_compiler_internal_block(k_lang_compiler_t *compiler) {
	while(k_lang_compiler_internal_check_token_type(compiler, K_LANG_LEXICAL_TOKEN_TYPE_RIGHT_BRACE) == k_true && k_lang_compiler_internal_check_token_type(compiler, K_LANG_LEXICAL_TOKEN_TYPE_EOF) == k_false) {
		k_lang_compiler_internal_declaration(compiler);
	}
	k_lang_compiler_internal_consume_token_type(compiler, K_LANG_LEXICAL_TOKEN_TYPE_RIGHT_BRACE, "expect } after block");
}

static void k_lang_compiler_internal_grouping(k_lang_compiler_t *compiler, boolean can_be_assigned) {
	k_lang_compiler_internal_expression(compiler);
	k_lang_compiler_internal_consume_token_type(compiler, K_LANG_LEXICAL_TOKEN_TYPE_RIGHT_PARENTHESES, "expect ')' after expression");
}

static void k_lang_compiler_internal_statement(k_lang_compiler_t *compiler) {
	if(k_lang_compiler_internal_match_token_type(compiler, K_LANG_LEXICAL_TOKEN_TYPE_PRINT) == k_true) {
		k_lang_compiler_internal_print_statement(compiler);
	} else if(k_lang_compiler_internal_match_token_type(compiler, K_LANG_LEXICAL_TOKEN_TYPE_LEFT_BRACE) == k_true) {
		k_lang_compiler_internal_begin_scope(compiler);
		k_lang_compiler_internal_block(compiler);
		k_lang_compiler_internal_end_scope(compiler);
	} else if(k_lang_compiler_internal_match_token_type(compiler, K_LANG_LEXICAL_TOKEN_TYPE_RETURN) == k_true) {
		__debugbreak();
	} else if(k_lang_compiler_internal_match_token_type(compiler, K_LANG_LEXICAL_TOKEN_TYPE_IF) == k_true) {
		__debugbreak();
	} else {
		k_lang_compiler_internal_expression_statement(compiler);
	}
}

static void k_lang_compiler_internal_mark_local_initialized(k_lang_compiler_t *compiler) {
	compiler->locals.arr[compiler->locals.idx - 1].depth = compiler->scope_depth;
}

static void k_lang_compiler_internal_define_variable(k_lang_compiler_t *compiler, const u8 val) {
	if(compiler->scope_depth > 0) {
		k_lang_compiler_internal_mark_local_initialized(compiler);
		return;
	}
	k_lang_compiler_internal_emit_bytes(compiler, K_LANG_OP_DEFINE_GLOBAL, val);
}

static void k_lang_compiler_internal_add_local(k_lang_compiler_t *compiler, k_lang_token_t *local_token) {
	if(compiler->locals.arr->idx >= K_LANG_COMPILER_LOCAL_VARIABLE_COUNT_MAX) {
		LOG_PANIC("too many local variables in ffunction. limit is %d", K_LANG_COMPILER_LOCAL_VARIABLE_COUNT_MAX);
	}

	k_lang_compiler_local_value_t *local = &compiler->locals.arr[compiler->locals.arr->idx++];
	memcpy(local, local_token, sizeof(k_lang_token_t));
	local->depth = -1;
}

// this is an already defined variable declaration
static void k_lang_compiler_internal_variable_declaration(k_lang_compiler_t *compiler) {
	u8 global = k_lang_compiler_internal_parse_variable(compiler, "expected variable name");

	if(k_lang_compiler_internal_match_token_type(compiler, K_LANG_LEXICAL_TOKEN_TYPE_EQ) == k_true) {
		k_lang_compiler_internal_expression(compiler);
	} else {
		k_lang_compiler_internal_emit_byte(compiler, K_LANG_OP_NULL);
	}

	k_lang_compiler_internal_consume_token_type(compiler, K_LANG_LEXICAL_TOKEN_TYPE_SEMI_COLON, "expect ; after declaration");
	k_lang_compiler_internal_define_variable(compiler, global);
}

// this is declaring a new variable
static void k_lang_compiler_internal_declare_variable(k_lang_compiler_t *compiler) {
	if(compiler->scope_depth == 0) {
		return;
	}

	k_lang_token_t *name = compiler->current_token->last;
	for(u32 i = compiler->locals.idx - 1; i >= 0; i--) {
		k_lang_compiler_local_value_t *local = &compiler->locals.arr[i];
		if(local->depth != -1 && local->depth < compiler->scope_depth) {
			break;
		}
		if(k_lang_compiler_internal_identifiers_equal(name, &local->token) == k_true) {
			LOG_PANIC("already defined variable with name %s", name->lexeme.is_long ? name->lexeme.ptr : &name->lexeme.single);
		}
	}
	k_lang_compiler_internal_add_local(compiler, name);
}

static void k_lang_compiler_internal_declaration(k_lang_compiler_t *compiler) {
	if(k_lang_compiler_internal_match_token_type(compiler, K_LANG_LEXICAL_TOKEN_TYPE_VARIABLE) == k_true ||
	   k_lang_compiler_internal_match_token_type(compiler, K_LANG_LEXICAL_TOKEN_TYPE_INTEGER) == k_true ||
	   k_lang_compiler_internal_match_token_type(compiler, K_LANG_LEXICAL_TOKEN_TYPE_FLOAT) == k_true) {
		k_lang_compiler_internal_variable_declaration(compiler);
	} else {
		k_lang_compiler_internal_statement(compiler);
	}
}

static k_lang_script_object_t *k_lang_compiler_internal_end_compile(k_lang_compiler_t *compiler) {
	k_lang_compiler_internal_emit_return(compiler);
	k_lang_script_object_t *func = compiler->function;

	compiler = compiler->enclosing_compiler;

	return func;
}

k_lang_script_object_t *k_lang_compiler_begin_compile(const k_lang_array_handle_t *tokens_handle) {
	if(tokens_handle == NULL) {
		LOG_YELL("compiler failed to begin compile. invalid tokens array.");
		return NULL;
	}

	root_compiler = k_lang_compiler_internal_new(NULL, 0, K_LANG_SCRIPT_FUNCTION_TYPE_TOP_LEVEL);

	// this passes in the last object and creates a new one
	k_lang_compiler_t *compiler = k_lang_compiler_internal_new(root_compiler, 0, K_LANG_SCRIPT_FUNCTION_TYPE_TOP_LEVEL);
	
	const u32 count = k_lang_array_count(tokens_handle);
	compiler->start_token = (k_lang_token_t*)k_lang_array_ptr(tokens_handle);
	compiler->end_token = (k_lang_token_t*)k_lang_array_at(tokens_handle, count);

	// check the tokens for errors
	while(compiler->start_token != compiler->end_token) {
		if(compiler->start_token->type == K_LANG_LEXICAL_TOKEN_TYPE_ERROR) {
			LOG_PANIC("invalid token %g", *compiler->start_token);
			return k_false;
		}
		compiler->start_token++;
	}
	

	// reset compiler 
	compiler->start_token = (k_lang_token_t*)k_lang_array_ptr(tokens_handle);
	compiler->current_token = compiler->start_token;

	switch(compiler->function_type) {
		case K_LANG_SCRIPT_FUNCTION_TYPE_FUNCTION: {

		} break;
		case K_LANG_SCRIPT_FUNCTION_TYPE_INITIALIZER: {

		} break;
		case K_LANG_SCRIPT_FUNCTION_TYPE_TOP_LEVEL: {

		} break;
	}

	compiler->current_blob = k_lang_array_create(1, sizeof(k_lang_code_blob_t));

	// each blob is limited to 255 constants
	compiler->current_blob->constants = k_lang_array_create(UINT8_MAX, sizeof(k_lang_value_t));
	compiler->current_blob->instructions = k_lang_array_create(kilobytes(1), sizeof(u8));

	do {
		k_lang_compiler_internal_declaration(compiler);
	} while(compiler->current_token->type != K_LANG_LEXICAL_TOKEN_TYPE_EOF);
	
	k_lang_compiler_internal_dissassemble_code_blob(compiler->current_blob, "initt");

	compiler->current_token = compiler->start_token;

	k_lang_script_object_t *function_obj = k_lang_compiler_internal_end_compile(compiler);
	function_obj->function.blob = compiler->current_blob;
	return function_obj;	
}