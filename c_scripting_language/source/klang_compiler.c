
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

#include "klang_platform_flags.h"
#include "klang_tokenizer.h"
#include "klang_array.h"
#include "klang_opcodes.h"
#include "klang_compiler_types.h"

#include "klang_debug.h"

#include <stdio.h>

/*
==================================================================
how many values can any one compiler have by default
==================================================================
*/
#define K_COMPILER_MAX_COMPILE_VALUES kilobytes(2)

/*
==================================================================
struct that takes tokens and converts them into values, 
to be emitted as byte code instruction
@implements: start of the token link list. also "script name"
@start: start of the token list
@walking: when parsing, where the current token is
@end: last token in the list
@blob: the instruction set and constants for what was compiled
==================================================================
*/
typedef struct k_compiler_t {
    const k_token_t *implements;    
    const k_token_t *start;
    k_token_t *walking;
    const k_token_t *end;
    k_code_blob_t blob;
    u8 current_scope;
} k_compiler_t;

/*
==================================================================
enum for compiler operator type precedence
==================================================================
*/
typedef enum K_COMPILER_PRECEDENCE {
    K_COMPILER_PRECEDENCE_NONE,
    K_COMPILER_PRECEDENCE_ASSIGNMENT,	// =
    K_COMPILER_PRECEDENCE_OR,			// or (||)
    K_COMPILER_PRECEDENCE_AND,          // and (&&)
    K_COMPILER_PRECEDENCE_EQUALITY,     // == or !=
    K_COMPILER_PRECEDENCE_COMPARISON,   // > or < or >= or <=
    K_COMPILER_PRECEDENCE_TERM,		    // + or -
    K_COMPILER_PRECEDENCE_FACTOR,		// * or /
    K_COMPILER_PRECEDENCE_UNARY,		// ! or -, as left side (!valid) or (-100)
    K_COMPILER_PRECEDENCE_CALL,		    // . or () or [] - member or func
    K_COMPILER_PRECEDENCE_PRIMARY,
} K_COMPILER_PRECEDENCE;

/*
==================================================================
function pointer used by the compiler when generating / emitting
instruction
==================================================================
*/
typedef void (*k_compiler_func_parse)(void *compiler, boolean can_be_assigned);

/*
==================================================================
struct representation precendence rule
@token_type: type of token this precedence rule is associated with
@prefix: start of expression 
@infix: binary operator 
@precedence: precedence type
==================================================================
*/
typedef struct k_compiler_precedence_rule_t {
    K_TOKEN_TYPE token_type;
    k_compiler_func_parse prefix;
    k_compiler_func_parse infix;
    K_COMPILER_PRECEDENCE precedence;
} k_compiler_precedence_rule_t;

/*
==================================================================
list of const strings that represent op codes, in same order as
op codes.
==================================================================
*/
static const char *k_compiler_internal_op_codes_str[] = {
    "K_OP_UNKNOWN",
    "K_OP_ADD",
    "K_OP_SUB",
    "K_OP_MUL",
    "K_OP_DIV",
    "K_OP_NEGATIVE",
    "K_OP_TRUE",
    "K_OP_FALSE",
    "K_OP_EQ",
    "K_OP_LESS",
    "K_OP_GREATER",
    "K_OP_PRINT",
    "K_OP_NOT",
    "K_OP_CONSTANT_VALUE",
    "K_OP_DECLARE_VALUE",
    "K_OP_GET_VALUE",
    "K_OP_SET_VALUE",
    "K_OP_POP",
    "K_OP_INCREMENT",
    "K_OP_DECREMENT",
    "K_OP_NUM",
    "K_OP_STRING",
    "K_OP_ARRAY",
    "K_OP_JUMP_IF_FALSE",
    "K_OP_JUMP",
    "K_OP_LOOP",
    "K_OP_CALL_0",
    "K_OP_CALL_1",
    "K_OP_CALL_2",
    "K_OP_CALL_3",
    "K_OP_CALL_4",
    "K_OP_CALL_5",
    "K_OP_CALL_6",
    "K_OP_CALL_7",
    "K_OP_CALL_8",
    "K_OP_FUNCTION",
    "K_OP_RETURN",
    "K_OP_NULL",
};

/*
==================================================================
forward declares
==================================================================
*/
static const k_compiler_precedence_rule_t *k_compiler_get_precedence_rule(K_TOKEN_TYPE type);

static u32 k_compiler_add_constant_value(k_code_blob_t *blob, k_value_t value);
static u32 k_lang_compiler_internal_add_constant(k_code_blob_t *blob, k_value_t value);
static u8 k_compiler_make_variable(k_compiler_t *compiler, k_value_t template);
static void k_compiler_parse_precedence(k_compiler_t *compiler, K_COMPILER_PRECEDENCE precedence);
static void k_compiler_emit_byte(k_compiler_t *compiler, u8 code);
static void k_compiler_emit_bytes(k_compiler_t *compiler, u8 left, u8 right);
static void k_compiler_expression(k_compiler_t *compiler);
static u8 k_compiler_identifier_constant(k_compiler_t *compiler, const k_token_t *token_src);
static boolean k_compiler_match_token_type(k_compiler_t *compiler, K_TOKEN_TYPE type);
static void k_compiler_consume_token(k_compiler_t *compiler, K_TOKEN_TYPE type);
static void k_compiler_named_variable(k_compiler_t *compiler, k_token_t *token, boolean can_be_assigned);
static void k_compiler_declaration(k_compiler_t *compiler);
static void k_compiler_begin_scope(k_compiler_t *compiler);
static void k_compiler_end_scope(k_compiler_t *compiler);
static void k_compiler_block(k_compiler_t *compiler);
static boolean k_compiler_check_token_type(k_compiler_t *compiler, K_TOKEN_TYPE type);

/*
==================================================================
PRECEDENCE FUNCTION POINTERS
==================================================================
*/

static u8 k_compiler_get_arg_count(k_compiler_t *compiler) {
    u8 result = 0;
    if(k_compiler_check_token_type(compiler, K_TOKEN_TYPE_RIGHT_PARENTHESES) == k_false) {
        __debugbreak();
        // args
    }

    k_compiler_consume_token(compiler, K_TOKEN_TYPE_RIGHT_PARENTHESES);
    return result;
}

static void k_compiler_precedence_grouping(k_compiler_t *compiler, boolean can_be_assigned) {
    k_compiler_expression(compiler);
    k_compiler_consume_token(compiler, K_TOKEN_TYPE_RIGHT_PARENTHESES);
}

static void k_compiler_precedence_call(k_compiler_t *compiler, boolean can_be_assigned) {
    k_token_t *current_token = compiler->walking;
    while(current_token != NULL && current_token->type != K_TOKEN_TYPE_FUNC) {
        current_token = current_token->last;
        if(current_token->type == K_TOKEN_TYPE_IMPLEMENT) {
            __debugbreak(); // unknown funciton call
        }
    }

    if(current_token->next->type != K_TOKEN_TYPE_IDENT) {
        __debugbreak(); // func with no name
    }
    current_token = current_token->next;
    
    u8 i = 0;
    for(i = 0; i < k_lang_array_count(compiler->blob.variables); ++i) {
        k_value_t *value = k_lang_array_at(compiler->blob.variables, i);
        if(strcmp(current_token->lexeme.ptr, value->lexeme.ptr) == 0) {
            break;
        }
    }

    if(i >= k_lang_array_count(compiler->blob.variables)) {
        __debugbreak(); // cant find function object (been added?)
    }

    u8 arg_count = k_compiler_get_arg_count(compiler);    
    k_compiler_emit_bytes(compiler, K_OP_CALL_0, arg_count);
    k_compiler_emit_byte(compiler, i);
    k_compiler_emit_byte(compiler, K_OP_RETURN);
}

static void k_compiler_precedence_unary(k_compiler_t *compiler, boolean can_be_assigned) {
    K_OP_CODE op = compiler->walking->last->type;
    k_compiler_parse_precedence(compiler, K_COMPILER_PRECEDENCE_UNARY);

    switch(op) {
        // unary version of '-'. like: -400 
        case K_TOKEN_TYPE_SUB: {
            k_compiler_emit_byte(compiler, K_OP_NEGATIVE);
        } break;
        case K_TOKEN_TYPE_NOT: {
            k_compiler_emit_byte(compiler, K_OP_NOT);
        } break;
        default: {
            __debugbreak(); // invalid unary op
        }
    }           
}

static void k_compiler_precedence_binary(k_compiler_t *compiler, boolean can_be_assigned) {
    K_VALUE_TYPE op = compiler->walking->last->type;
    k_compiler_precedence_rule_t *rule = k_compiler_get_precedence_rule(op);
    k_compiler_parse_precedence(compiler, rule->precedence + 1);

    switch(op) {
        case K_TOKEN_TYPE_ADD: {
            k_compiler_emit_byte(compiler, K_OP_ADD); 
        } break;
        case K_TOKEN_TYPE_SUB: {
            k_compiler_emit_byte(compiler, K_OP_SUB);
        } break;
        case K_TOKEN_TYPE_MUL: {
            k_compiler_emit_byte(compiler, K_OP_MUL);
        } break;
        case K_TOKEN_TYPE_DIV: {
            k_compiler_emit_byte(compiler, K_OP_DIV);
        } break;
        case K_TOKEN_TYPE_NOT_EQ: {
            k_compiler_emit_bytes(compiler, K_OP_EQ, K_OP_NOT);
        } break;
        case K_TOKEN_TYPE_EQ_EQ: {
            k_compiler_emit_byte(compiler, K_OP_EQ);
        } break;
        case K_TOKEN_TYPE_MORE: {
            k_compiler_emit_byte(compiler, K_OP_GREATER);
        } break;
        case K_TOKEN_TYPE_MORE_EQ: {
            k_compiler_emit_bytes(compiler, K_OP_LESS, K_OP_NOT);
        } break; 
        case K_TOKEN_TYPE_LESS: {
            k_compiler_emit_byte(compiler, K_OP_LESS);
        } break;
        case K_TOKEN_TYPE_LESS_EQ: {
            k_compiler_emit_bytes(compiler, K_OP_GREATER, K_OP_NOT);
        } break;
    }
}

static void k_compile_precedence_decrement(k_compiler_t *compiler, boolean can_be_assigned) {

}

static void k_compile_precedence_increment(k_compiler_t *compiler, boolean can_be_assigned) {

}

static void k_compiler_precedence_variable(k_compiler_t *compiler, boolean can_be_assigned) {
    k_compiler_named_variable(compiler, compiler->walking->last, can_be_assigned);
}

static void k_compiler_precedence_string(k_compiler_t *compiler, boolean can_be_assigned) {
    k_value_t new_variable = {.type = K_VALUE_TYPE_STRING, .s_val.ptr = compiler->walking->last->lexeme.ptr};
    k_compiler_emit_constant(compiler, &new_variable);
}

static void k_compiler_precedence_literal(k_compiler_t *compiler, boolean can_be_assigned) {
    switch(compiler->walking->last->type) {
        case K_TOKEN_TYPE_FALSE: {
            k_compiler_emit_byte(compiler, K_OP_FALSE);
        } break;
        case K_TOKEN_TYPE_TRUE: {
            k_compiler_emit_byte(compiler, K_OP_TRUE);
        } break;
        case K_TOKEN_TYPE_NULL: {
            k_compiler_emit_byte(compiler, K_OP_NULL);
        } break;
    }
}

static void k_compiler_precedence_or(k_compiler_t *compiler, boolean can_be_assigned) {

}

static void k_compiler_precedence_and(k_compiler_t *compiler, boolean can_be_assigned) {

}

static void k_compiler_precedence_number(k_compiler_t *compiler, boolean can_be_assigned) {
    k_value_t new_variable = {0};
    if(compiler->walking->last->value_type != K_TOKEN_VALUE_TYPE_NUMBER) {
        __debugbreak(); // not a number
    }
    new_variable.type = K_VALUE_TYPE_NUMBER;
    new_variable.r_val = compiler->walking->last->r_val;
    new_variable.scope = compiler->current_scope;
    k_compiler_emit_constant(compiler, &new_variable);
}

/*
==================================================================
PRECEDENCE TABLE
==================================================================
*/

static const k_compiler_precedence_rule_t k_compiler_internal_precedence_rules[] = {
    {K_TOKEN_TYPE_LEFT_PARENTHESES,             k_compiler_precedence_grouping,             k_compiler_precedence_call,                     K_COMPILER_PRECEDENCE_CALL},
    {K_TOKEN_TYPE_SUB,                          k_compiler_precedence_unary,                k_compiler_precedence_binary,                   K_COMPILER_PRECEDENCE_TERM},
    {K_TOKEN_TYPE_SUB_SUB,                      NULL,                                       k_compile_precedence_decrement,                 K_COMPILER_PRECEDENCE_TERM},
    {K_TOKEN_TYPE_ADD,                          NULL,                                       k_compiler_precedence_binary,                   K_COMPILER_PRECEDENCE_TERM},
    {K_TOKEN_TYPE_ADD_ADD,                      NULL,                                       k_compile_precedence_increment,                 K_COMPILER_PRECEDENCE_TERM},
    {K_TOKEN_TYPE_DIV,                          NULL,                                       k_compiler_precedence_binary,                   K_COMPILER_PRECEDENCE_FACTOR},
    {K_TOKEN_TYPE_MUL,                          NULL,                                       k_compiler_precedence_binary,                   K_COMPILER_PRECEDENCE_FACTOR},
    {K_TOKEN_TYPE_NOT,                          k_compiler_precedence_unary,                NULL,                                           K_COMPILER_PRECEDENCE_NONE},
    {K_TOKEN_TYPE_EQ_EQ,                        NULL,                                       k_compiler_precedence_binary,                   K_COMPILER_PRECEDENCE_EQUALITY},
    {K_TOKEN_TYPE_MORE,                         NULL,                                       k_compiler_precedence_binary,                   K_COMPILER_PRECEDENCE_COMPARISON},
    {K_TOKEN_TYPE_MORE_EQ,                      NULL,                                       k_compiler_precedence_binary,                   K_COMPILER_PRECEDENCE_COMPARISON},
    {K_TOKEN_TYPE_LESS,                         NULL,                                       k_compiler_precedence_binary,                   K_COMPILER_PRECEDENCE_COMPARISON},
    {K_TOKEN_TYPE_LESS_EQ,                      NULL,                                       k_compiler_precedence_binary,                   K_COMPILER_PRECEDENCE_COMPARISON},
    {K_TOKEN_TYPE_IDENT,                        k_compiler_precedence_variable,             NULL,                                           K_COMPILER_PRECEDENCE_NONE},
    {K_TOKEN_TYPE_CALL,                         k_compiler_precedence_variable,             NULL,                                           K_COMPILER_PRECEDENCE_NONE},
    {K_TOKEN_TYPE_STRING,                       k_compiler_precedence_string,               NULL,                                           K_COMPILER_PRECEDENCE_NONE},
    {K_TOKEN_TYPE_NULL,                         k_compiler_precedence_literal,              NULL,                                           K_COMPILER_PRECEDENCE_NONE},
    {K_TOKEN_TYPE_OR,                           NULL,                                       k_compiler_precedence_or,                       K_COMPILER_PRECEDENCE_OR},
    {K_TOKEN_TYPE_AND,                          NULL,                                       k_compiler_precedence_and,                      K_COMPILER_PRECEDENCE_AND},
    {K_TOKEN_TYPE_TRUE,                         k_compiler_precedence_literal,              NULL,                                           K_COMPILER_PRECEDENCE_NONE},
    {K_TOKEN_TYPE_FALSE,                        k_compiler_precedence_literal,              NULL,                                           K_COMPILER_PRECEDENCE_NONE},
    {K_TOKEN_TYPE_NUMBER,                       k_compiler_precedence_number,               NULL,                                           K_COMPILER_PRECEDENCE_NONE},
    
    {K_TOKEN_TYPE_RIGHT_PARENTHESES,            NULL,                                       NULL,                                           K_COMPILER_PRECEDENCE_NONE},
    {K_TOKEN_TYPE_SEMI,                         NULL,                                       NULL,                                           K_COMPILER_PRECEDENCE_NONE},

};

/*
==================================================================
utility function to get the precedence rule set by the toke type
@type: type of token
return: the precedence rule
==================================================================
*/
static const k_compiler_precedence_rule_t *k_compiler_get_precedence_rule(K_TOKEN_TYPE type) {
    for(s32 i = 0; i < sizeof(k_compiler_internal_precedence_rules) / sizeof(k_compiler_internal_precedence_rules[0]); ++i) {
        if(k_compiler_internal_precedence_rules[i].token_type == type) {
            return &k_compiler_internal_precedence_rules[i];
        }
    }

    __debugbreak(); // invalid token type for precedence
    return NULL;
}

/*
==================================================================
how many compilers are held in the array by default
==================================================================
*/
#define K_COMPILER_MAX_COMPILE_OBJECTS kilobytes(1)

/*
==================================================================
compiler objects list
==================================================================
*/
static k_lang_array_handle_t *compiler_objects = NULL;

/*
==================================================================
creates an instance of the instruction to be added to the
compiler instruction list
@compiler:
@inst: instruction to add
return: void
==================================================================
*/
static void k_compiler_write_to_byte_code(k_compiler_t *compiler, u8 inst) {
    k_code_blob_t *blob = &compiler->blob;
    u8 *next = k_lang_array_next(blob->instructions);
    *next = inst;
    k_lang_array_commit(blob->instructions, next);
}

/*
==================================================================
add byte (1) instruction to the compiler
@compiler:
@code: instruction
return: void
==================================================================
*/
static void k_compiler_emit_byte(k_compiler_t *compiler, u8 code) {
    k_compiler_write_to_byte_code(compiler, code);
}

/*
==================================================================
adds bytes (2) instructions to the compiler
@compiler:
@left: left instruction
@right: right instruction
return: void
==================================================================
*/
static void k_compiler_emit_bytes(k_compiler_t *compiler, u8 left, u8 right) {
    k_compiler_emit_byte(compiler, left);
    k_compiler_emit_byte(compiler, right);
}

/*
==================================================================
adds bytes (2) instructions to the compiler as a constant value
@compiler: comp used
@value: new value to add
return: void
==================================================================
*/
static k_compiler_emit_constant(k_compiler_t *compiler, const k_value_t *value) {
    k_compiler_emit_bytes(compiler, K_OP_CONSTANT_VALUE, k_compiler_add_constant_value(&compiler->blob, *value));
}

/*
==================================================================
processes a named variable token
@compiler:
@token:
@can_be_assigned:
return: void
==================================================================
*/
static void k_compiler_named_variable(k_compiler_t *compiler, k_token_t *token, boolean can_be_assigned) {
    if(token->type == K_TOKEN_TYPE_CALL) {
        return;
    }

    K_OP_CODE get_op = K_OP_UNKNOWN;
    K_OP_CODE set_op = K_OP_UNKNOWN;

    u8 arg = k_compiler_identifier_constant(compiler, (const k_token_t*)token);
    get_op = K_OP_GET_VALUE;
    set_op = K_OP_SET_VALUE;

    if (can_be_assigned && k_compiler_match_token_type(compiler, K_TOKEN_TYPE_EQ) == k_true) {
        k_compiler_expression(compiler);
        k_compiler_emit_bytes(compiler, set_op, arg);
    } else {		
        k_compiler_emit_bytes(compiler, get_op, arg);
    }
}

/*
==================================================================
make a constant value for the compiler blob constants list
@compiler: to use
@template: non allocated struct that represents the const value
return: current const count in the blob constants list
==================================================================
*/
static u32 k_compiler_add_constant_value(k_code_blob_t *blob, k_value_t value) {
    k_value_t *next = k_lang_array_next(blob->variables);
    memcpy(next, &value, sizeof(k_value_t));
    k_lang_array_commit(blob->variables, next);
    return k_lang_array_count(blob->variables) - 1;
}

/*
==================================================================
make a constant value for the compiler blob constants list
@compiler: to use
@template: non allocated struct that represents the const value
return: current const count in the blob constants list
==================================================================
*/
static u8 k_compiler_make_variable(k_compiler_t *compiler, k_value_t template) {    
    u8 const_count = k_compiler_add_variable(compiler, &template);
    if(const_count == UINT8_MAX) {
        __debugbreak(); // no more room for constants in this blob
    }
    return const_count;
}

static void k_compiler_debug_disassemble_code_blob(k_code_blob_t *blob, const char *name) {
    printf("== %s ==\n", name);
    for(u32 i = 0; i < k_lang_array_count(blob->instructions);) {
        i = k_compiler_debug_dissassemble_instruction(blob, i);
        if(i == K_OP_UNKNOWN) {
            __debugbreak(); // invalid instruction
        }
    }
}

/*
==================================================================
debug utility to print the type for what value represents
@val: value to debug print
return: void
==================================================================
*/
void k_compiler_debug_print_value(const k_value_t *val) {
    switch(val->type) {
        case K_VALUE_TYPE_NUMBER: {
            printf("%.6f", val->r_val);
        } break;
        case K_VALUE_TYPE_STRING: {
            if(val->s_val.len > 1) {
                printf("%s", val->s_val.ptr);
            } else {
                printf("%c", val->s_val.character);
            }
        } break;
        case K_VALUE_TYPE_BOOLEAN: {
            printf("%s", val->b_val ? "true" : "false");
        } break;
        case K_VALUE_TYPE_NULL: {
            printf("NULL");
        } break;		
        case K_VALUE_TYPE_FUNCTION: {
            printf("TYPE_FUNCTION TODO");
        } break;
        case K_VALUE_TYPE_IDENTIFIER: {
            printf("<identifier: %s>", val->s_val.ptr);
        } break;
    }
}

/*
 =================================================
 call to peek n'th token in tokens list, based on where
 "walking" is. does _NOT_ change the list by one.
 @compiler: compiler with tokens
 return: k_token_t * 
=================================================
*/
static k_token_t *k_compiler_peek_token_num(k_compiler_t *compiler, const u8 count) {
    if(compiler != NULL && compiler->walking + count <= compiler->end) {
        k_token_t *next = compiler->walking + count;
        return next;
    }
    return NULL;
}

/*
 =================================================
 call to get the next token in the token list and
 advance the list by one.
 @compiler: compiler with tokens
 return: k_token_t * 
=================================================
*/
static k_token_t *k_compiler_next_token(k_compiler_t *compiler) {
    if(compiler != NULL && compiler->walking + 1 <= compiler->end) {
        ++compiler->walking;
        k_token_t *next = compiler->walking;
        return next;
    }
    return compiler->walking;
}

/*
=================================================
check type with compiler current token
@compiler: 
@type: to check
return: true if matching
=================================================
*/
static boolean k_compiler_check_token_type(k_compiler_t *compiler, K_TOKEN_TYPE type) {
    return compiler->walking->type == type ? k_true : k_false;
}

/*
=================================================
if the next token matches, advance
@compiler: 
@type: to check
return: true if match succeeded (types match)
=================================================
*/
static boolean k_compiler_match_token_type(k_compiler_t *compiler, K_TOKEN_TYPE type) {
    if(k_compiler_check_token_type(compiler, type) == k_false) {
        return k_false;
    }
    k_compiler_next_token(compiler);
    return k_true;
}

/*
=================================================
checks the type against the current compiler state
and if its condition is valid, increments and
returns the next token
@compiler: compiler 
@type: type to check against
return: void
=================================================
*/
static void k_compiler_consume_token(k_compiler_t *compiler, K_TOKEN_TYPE type) {
    if(type != compiler->walking->type) {
        __debugbreak(); // error consuming token. invalid type
    }
    k_compiler_next_token(compiler);
    return compiler->walking;
}

/*
 =================================================
 call to get the next token in the token list and
 does _NOT_ advance the list by one. based on where
 "walking" is. 
 @compiler: compiler with tokens
 return: k_token_t * 
=================================================
*/
static k_token_t *k_compiler_peek_token(k_compiler_t *compiler) {
    if(compiler != NULL && compiler->walking <= compiler->end) {
        k_token_t *next = compiler->walking;
        return next;
    }
    return compiler->walking;
}

/*
=================================================
=================================================
*/
static void k_compiler_parse_precedence(k_compiler_t *compiler, K_COMPILER_PRECEDENCE precedence) {
    k_compiler_next_token(compiler);
    const k_compiler_precedence_rule_t *prefix_rule = k_compiler_get_precedence_rule(compiler->walking->last->type);
    k_compiler_func_parse prefix_func_ptr = prefix_rule->prefix;

    if(prefix_func_ptr == NULL) {
        __debugbreak(); // cant find precedence
    }

    // we can assign the value associated with prefix as its precedence is lower than assignment
    boolean can_be_assigned = precedence <= K_COMPILER_PRECEDENCE_ASSIGNMENT;
    prefix_func_ptr(compiler, can_be_assigned);


    const k_compiler_precedence_rule_t *infix_rule = k_compiler_get_precedence_rule(compiler->walking->type);
    while(precedence <= k_compiler_get_precedence_rule(compiler->walking->type)->precedence) {
        k_compiler_next_token(compiler);
        infix_rule = k_compiler_get_precedence_rule(compiler->walking->last->type);
        if(!infix_rule) __debugbreak();
        infix_rule->infix(compiler, can_be_assigned);
    }

    if(can_be_assigned && k_compiler_match_token_type(compiler, K_TOKEN_TYPE_EQ) == k_true) {
        __debugbreak(); // invalid assignment target
    }
}

/*
=================================================
=================================================
*/
static void k_compiler_expression(k_compiler_t *compiler) {
    k_compiler_parse_precedence(compiler, K_COMPILER_PRECEDENCE_ASSIGNMENT);
}

/*
=================================================
=================================================
*/
static u8 k_compiler_identifier_constant(k_compiler_t *compiler, const k_token_t *token_src) {
    for(u16 i = 0; i < k_lang_array_count(compiler->blob.variables); ++i) {
        k_value_t *value = k_lang_array_at(compiler->blob.variables, i);
        if(strcmp(token_src->lexeme.ptr, value->lexeme.ptr) == 0) {
            return i;
        }
    }

    k_value_t *new_variable = k_lang_array_next(compiler->blob.variables);

    if(token_src->type == K_TOKEN_TYPE_IDENT) {
        new_variable->type = K_VALUE_TYPE_IDENTIFIER;
        u8 *len = &new_variable->lexeme.len;
        *len = strlen(token_src->lexeme.ptr);
        memcpy(new_variable->lexeme.ptr, token_src->lexeme.ptr, new_variable->lexeme.len);
    }
    
    new_variable->scope = compiler->current_scope;

    k_lang_array_commit(compiler->blob.variables, new_variable);
    return k_lang_array_count(compiler->blob.variables) - 1;
}

/*
=================================================
=================================================
*/
static const u8 k_compiler_parse_variable(k_compiler_t *compiler) {
    k_compiler_consume_token(compiler, K_TOKEN_TYPE_IDENT);
    return k_compiler_identifier_constant(compiler, compiler->walking->last);
}

/*
=================================================
=================================================
*/
static void k_compiler_variable_declartion(k_compiler_t *compiler) {
    u8 idx = k_compiler_parse_variable(compiler);

    if(k_compiler_match_token_type(compiler, K_TOKEN_TYPE_EQ) == k_true) {
        k_compiler_expression(compiler);
    } else {
        k_compiler_emit_byte(compiler, K_OP_NULL);
    }

    k_compiler_consume_token(compiler, K_TOKEN_TYPE_SEMI);
    k_compiler_emit_bytes(compiler, K_OP_DEFINE_VALUE, idx);
}

/*
=================================================
=================================================
*/
static void k_compiler_print_statement(k_compiler_t *compiler) {
    k_compiler_expression(compiler);
    k_compiler_consume_token(compiler, K_TOKEN_TYPE_SEMI);
    k_compiler_emit_byte(compiler, K_OP_PRINT);
}

/*
=================================================
=================================================
*/
static void k_compiler_expression_statement(k_compiler_t *compiler) {
    k_compiler_expression(compiler);
    k_compiler_emit_byte(compiler, K_OP_POP);
    k_compiler_consume_token(compiler, K_TOKEN_TYPE_SEMI);
}

/*
=================================================
=================================================
*/
static void k_compiler_statement(k_compiler_t *compiler) {
     // todo: things like print, if, return, for, ect
    if(k_compiler_match_token_type(compiler, K_TOKEN_TYPE_PRINT) == k_true) {
        k_compiler_print_statement(compiler);
    } else if(k_compiler_match_token_type(compiler, K_TOKEN_TYPE_LEFT_BRACE) == k_true) {
        k_compiler_begin_scope(compiler);
        k_compiler_block(compiler);
        k_compiler_end_scope(compiler);
    } else if(k_compiler_match_token_type(compiler, K_TOKEN_TYPE_RETURN) == k_true) {
        printf("");
    } else {
        k_compiler_expression_statement(compiler);
    }   
}

static void k_compiler_begin_scope(k_compiler_t *compiler) {
    compiler->current_scope++;
}

static void k_compiler_end_scope(k_compiler_t *compiler) {
    compiler->current_scope--;
}

static void k_compiler_block(k_compiler_t *compiler) {
    while(k_compiler_check_token_type(compiler, K_TOKEN_TYPE_RIGHT_BRACE) == k_false && k_compiler_check_token_type(compiler, K_TOKEN_TYPE_EOF) == k_false) {
        k_compiler_declaration(compiler);
    }
    k_compiler_consume_token(compiler, K_TOKEN_TYPE_RIGHT_BRACE);
}

static void k_compiler_function(k_compiler_t *compiler, K_FUNCTION_TYPE type) {
    k_compiler_begin_scope(compiler);

    k_compiler_function_t func = {.type = type};    
    func.blob = &compiler->blob;
    s32 blob_idx = k_lang_array_count(func.blob->instructions) - 1;
    if(blob_idx >= 0) {
        func.blob_start = k_lang_array_at(func.blob->instructions, blob_idx);
    } else {
        func.blob_start = k_lang_array_ptr(func.blob->instructions);
    }

    k_compiler_consume_token(compiler, K_TOKEN_TYPE_IDENT);

    k_compiler_consume_token(compiler, K_TOKEN_TYPE_LEFT_PARENTHESES);
    if(k_compiler_check_token_type(compiler, K_TOKEN_TYPE_RIGHT_PARENTHESES) == k_false) {
        do {           
            u8 constant = k_compiler_parse_variable(compiler);
            k_compiler_emit_bytes(compiler, K_OP_DEFINE_VALUE, constant);
        } while (k_compiler_match_token_type(compiler, K_TOKEN_TYPE_COMMA) == k_true);
    }

    k_compiler_consume_token(compiler, K_TOKEN_TYPE_RIGHT_PARENTHESES);

    if(k_compiler_match_token_type(compiler, K_TOKEN_TYPE_COLON) == k_false) {
        __debugbreak(); // its expected a function has a : betwen the ) and the return type example: func test() : int
    }

    k_value_t type_value = {.type = K_TOKEN_TYPE_RETURN};
    if(k_compiler_match_token_type(compiler, K_TOKEN_TYPE_VOID) == k_true || k_compiler_match_token_type(compiler, K_TOKEN_TYPE_TRUE) == k_true ||
       k_compiler_match_token_type(compiler, K_TOKEN_TYPE_FALSE) == k_true || k_compiler_match_token_type(compiler, K_TOKEN_TYPE_NUMBER) == k_true) {
        type_value.e_val = compiler->walking->last->type;
        u8 *len = &type_value.lexeme.len;
        *len = compiler->walking->last->lexeme.len;
        memcpy(type_value.lexeme.ptr, compiler->walking->last->lexeme.ptr, *len);
    } else {
        __debugbreak(); // invalid return type
    }

    k_compiler_consume_token(compiler, K_TOKEN_TYPE_LEFT_BRACE);

    k_token_t *lookback_func_token = compiler->walking;
    while(lookback_func_token->type != K_TOKEN_TYPE_FUNC) {
        --lookback_func_token;
    }
    ++lookback_func_token;

    k_compiler_emit_byte(compiler, K_OP_DECLARE_FUNCTION);  
    
    k_compiler_block(compiler);           

    k_value_t val = {.type = K_VALUE_TYPE_FUNCTION, .scope = compiler->current_scope };
    u8 *len = &val.lexeme.len;
    *len = lookback_func_token->lexeme.len;
    memcpy(val.lexeme.ptr, lookback_func_token->lexeme.ptr, *len);
    val.f_val.return_type = (K_TOKEN_TYPE)type_value.e_val;

    blob_idx = k_lang_array_count(func.blob->instructions) - 1;
    if(blob_idx >= 0) {
        func.blob_end = k_lang_array_at(func.blob->instructions, blob_idx);
    } else {
        func.blob_end = k_lang_array_ptr(func.blob->instructions);
    } 
    func.blob_walking = func.blob_start;
    val.f_val = func;
        
    val.f_val.blob_start += 1;
    s8 saved_idx = k_compiler_add_constant_value(&compiler->blob, val);
    k_compiler_emit_bytes(compiler, K_OP_DECLARE_FUNCTION_FINISHED, saved_idx);  

    s8 idx = k_lang_array_count(compiler->blob.variables) - 1;
    if(idx != saved_idx) {
        __debugbreak();
    }

    // TODO --------------------------------------------------------------------------------
    // at the point where all the variables are emitted and the function needs to be.
    // fill in this value so the interpreter can get the data needed for this function
    // -------------------------------------------------------------------------------------



    //val.lexeme.ptr = compiler->function->function.name.ptr;
    //val.lexeme.len = compiler->function->function.name.len;

    //u8 new_contant = k_compiler_make_constant(compiler, val);
    //k_compiler_emit_bytes(compiler, K_LANG_OP_CLOSURE, new_contant);

   // for(u8 i = 0; i < local_compiler->function->function.up_value_count; ++i) {
    //    k_lang_compiler_internal_emit_byte(compiler, compiler->up_values.arr[i].is_captured ? 1 : 0);
    //    k_lang_compiler_internal_emit_byte(v, compiler->up_values.arr[i].depth);
    //}

    //return local_compiler;
}

static void k_compiler_function_declaration(k_compiler_t *compiler) {
    k_compiler_function(compiler, K_FUNCTION_TYPE_SCRIPT);
}

/*
=================================================
start of a declaration
@compiler:
return: void
=================================================
*/
static void k_compiler_declaration(k_compiler_t *compiler) {
    if(k_compiler_match_token_type(compiler, K_TOKEN_TYPE_NUMBER) == k_true) {
        k_compiler_variable_declartion(compiler);
    } else if(k_compiler_match_token_type(compiler, K_TOKEN_TYPE_FUNC) == k_true) {
        k_compiler_function_declaration(compiler);               
    } else {
        k_compiler_statement(compiler);
    }
}

/*
==================================================================
API CALLS - see header for info
==================================================================
*/
const k_code_blob_t *k_compiler_start_compile(const k_compiler_t *compiler) {
    if(compiler == NULL || compiler->implements == NULL) {
        __debugbreak(); // bad compiler
    }
    
    k_compiler_t *compiler_local = (k_compiler_t*)compiler;
    
    k_token_t *first_token = k_compiler_next_token(compiler);
    if(first_token->last->type != K_TOKEN_TYPE_IMPLEMENT) {
        __debugbreak(); // invalid script. needs to start with #implement script_name
    }
    
    do {
        k_compiler_declaration(compiler_local);        
    } while(compiler_local->walking->type != K_TOKEN_TYPE_EOF);
    k_compiler_emit_byte(compiler_local, K_OP_RETURN);
    
    k_compiler_dissassemble_code_blob(&compiler_local->blob, compiler_local->implements->lexeme.ptr);
    printf("");
    return &compiler_local->blob;
}

const k_compiler_t *k_compiler_init(const k_token_t *implements_token) {
    if(implements_token == NULL || implements_token->type != K_TOKEN_TYPE_IMPLEMENT) {
        __debugbreak(); // compiler must init with a valid implements token
    }
    
    if(compiler_objects == NULL) {
        compiler_objects = k_lang_array_create(K_COMPILER_MAX_COMPILE_OBJECTS, sizeof(k_compiler_t));
    }
    
    k_compiler_t *next = k_lang_array_next(compiler_objects);
    next->blob.variables = k_lang_array_create(K_COMPILER_MAX_COMPILE_VALUES, sizeof(k_value_t));
    next->blob.instructions = k_lang_array_create(UINT8_MAX, sizeof(u8));

    next->implements = implements_token;
    
    k_token_t *end = (k_token_t*)next->implements;
    while(end->type != K_TOKEN_TYPE_EOF) {
        ++end;
    }
    
    next->start = next->implements;
    next->walking = (k_token_t*)next->implements;
    next->end = (const k_token_t*)end;
    
    k_lang_array_commit(compiler_objects, next);
    return next;
}
