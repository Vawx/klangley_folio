/* 
============================================================================================================
c_assert.h - general asserts
written by kyle langley in 2026 as a portfolio piece, seeking employement
No "AI", "Agent" or other generative large-language models was used in any part of this code base
============================================================================================================ 
*/

#if !defined(_C_PREPROCESSOR_H_)
#define _C_PREPROCESSOR_H_

#include "c_array.h"

/*
=========================================================
enum: compiler typedef types
=========================================================
*/
enum {
    C_COMPILER_TYPEDEF_STANDARD,
    C_COMPILER_TYPEDEF_STRUCTURE
};

/*
=========================================================
struct representing typedef
@type: type of typedef
@definition_name: name
@value: value ptr
    struct: _typedef_structure_t
        @sname: name of structure
@structure: typedef structure
=========================================================
*/
typedef struct c_compiler_typedef_type_t {
    s32 type;
    const char *definiton_name;
    c_array_t *value;
    struct _typedef_structure_ {
        const char *sname;
    } structure;
} c_compiler_typedef_type_t;

/*
=========================================================
enum: compiler preprocessor eval flag
=========================================================
*/
enum {
    C_COMPILER_PREPROCESSOR_FLAG_EVALUATE_NODE = 0b00000001
};

/*
=========================================================
enum: compiler preprocessor types
=========================================================
*/
enum {
    C_COMPILER_PREPROCESSOR_NUMBER_NODE,
    C_COMPILER_PREPROCESSOR_IDENTIFIER_NODE,
    C_COMPILER_PREPROCESSOR_KEYWORD_NODE,
    C_COMPILER_PREPROCESSOR_UNARY_NODE,
    C_COMPILER_PREPROCESSOR_EXPRESSION_NODE,
    C_COMPILER_PREPROCESSOR_PARENTHESES_NODE,
    C_COMPILER_PREPROCESSOR_JOINED_NODE,
    C_COMPILER_PREPROCESSOR_TENARY_NODE
};

/*
=========================================================
struct describing a preprocess node
@type: type of node
    struct: _preprocessor_const_val_
        union: type values
            @s_val: string
            @c_val: char
            @i_num: s16 int
            @l_num: s32 int
            @ul_num: u32 int 
            @ull_num: u32 int
            @f_num: r32 int
            @r_num: r32 int
@const_val: const value
    union:
        struct: _preprocessor_exp_node_
            @left: left side expression
            @right: right side expression
            @op: op of expression
    @exp: expression
        struct: _preprocessor_unary_node_
            @operand_node: 
            @op:
                struct: __preprocessor_unary_indirection__
                    @depth: depth of indirection
            @indirection: depth of indirection
    @unary: unary type
        struct: _preprocessor_parenthesis_
            @exp: expression
    @parenthesis: parenthesis type
        struct: _preprocessor_joined_node_
            @left: left side
            @right: right side
    @joined: joined type
        struct: _preprocessor_tenary_node_
            @true_node: ternary true node
            @false_node: ternary false node
    @ternary: ternary type
@s_val: string value
=========================================================
*/
typedef struct c_compiler_preprocessor_node_t c_compiler_preprocessor_node_t;
struct c_compiler_preprocessor_node_t {
    s32 type;
    struct _preprocessor_const_val_ {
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
    } const_val;

    union {
        struct _preprocessor_exp_node_ {
            c_compiler_preprocessor_node_t *left;
            c_compiler_preprocessor_node_t *right;
            const char *op;
        } exp;

        struct _preprocessor_unary_node_ {
            c_compiler_preprocessor_node_t *operand_node;
            const char *op;
            struct __preprocessor_unary_indirection__ {
                s32 depth;
            } indirection;
        } unary_node;

        struct _preprocessor_parenthesis_ {
            c_compiler_preprocessor_node_t *exp;
        } parenthesis;

        struct _preprocessor_joined_node_ {
            c_compiler_preprocessor_node_t *left;
            c_compiler_preprocessor_node_t *right;
        } joined;

        struct _preprocessor_tenary_node_ {
            c_compiler_preprocessor_node_t *true_node;
            c_compiler_preprocessor_node_t *false_node;
        } tenary;
    };

    const char *s_val;
};

/*
=========================================================
handle preprocessor token
@compiler: compiler process
@token: token
=========================================================
*/
void c_compiler_preprocessor_handle_token(c_compiler_process_t *compiler, c_compiler_token_t *token);

/*
=========================================================
preprocessor parse evaluation
@compiler: compiler process
@token_arr: token array
=========================================================
*/
s32 c_compiler_preprocessor_parse_evaluate(c_compiler_process_t *compiler, c_array_t *token_arr);

/*
=========================================================
preprocessor evaluate
@compiler: compiler process
@root_node: root node
=========================================================
*/
s32 c_compiler_preprocessor_evaluate(c_compiler_process_t *compiler, c_compiler_preprocessor_node_t *root_node);

/*
=========================================================
handle preprocessor ident for toekn array
@compiler: compiler process
@src_arr: source array
@dst_arr: dest array
@token: token
=========================================================
*/
s32 c_compiler_preprocessor_handle_identifier_for_token_array(c_compiler_process_t *compiler, c_array_t *src_arr, c_array_t *dst_arr, c_compiler_token_t *token);

/*
=========================================================
preprocessor definition value
@definition: def
=========================================================
*/
c_array_t *c_compiler_preprocessor_definition_value(c_compiler_preprocessor_definition_t *definition);

/*
=========================================================
preprocessor token arr push and resolution
@compiler: process
@src_arr: source array
@dst_arr: destination array
@token: token
=========================================================
*/
void c_compiler_preprocessor_token_arr_push_src_resolve_definition(c_compiler_process_t *compiler, c_array_t *src_arr, c_array_t *dst_arr, c_compiler_token_t *token);

/*
=========================================================
preprocessor macro function
@compiler: process
@definition: preprocessor defintion
@arguments: its arguements
@arg_token: and token
@definition_tokens: with definitions
@value_arr_target: and array target
=========================================================
*/
void c_compiler_preprocessor_macro_function_push_something(c_compiler_process_t *compiler, c_compiler_preprocessor_definition_t *definition, c_compiler_preprocessor_function_arguments_t *arguments, c_compiler_token_t *arg_token, c_array_t *definition_tokens, c_array_t *value_arr_target);

#endif


