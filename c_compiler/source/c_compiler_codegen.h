/* 
============================================================================================================
c_assert.h - general asserts
written by kyle langley in 2026 as a portfolio piece, seeking employement
No "AI", "Agent" or other generative large-language models was used in any part of this code base
============================================================================================================ 
*/

#if !defined(_C_CODEGEN_H_)
#define _C_CODEGEN_H_

#include "c_compiler_int.h"

/*
=========================================================
structure push start value
=========================================================
*/
#define C_COMPILER_STRUCTURE_PUSH_START_POSITION_ONE 1

/*
=========================================================
forward typedef dependancy
=========================================================
*/
typedef struct c_compiler_history_t c_compiler_history_t;

/*
=========================================================
x86 generator
@remembered: history
=========================================================
*/
typedef struct x86_generator_private_t {
    c_compiler_history_t* remembered;
} x86_generator_private_t;

/*
=========================================================
entity rules for codegen
=========================================================
*/
enum {
    C_COMPILER_CODEGEN_ENTITY_RULE_IS_STRUCT_OR_UNION_NON_POINTER = 0b00000001,
    C_COMPILER_CODEGEN_ENTITY_RULE_IS_FUNCTION_CALL = 0b00000010,
    C_COMPILER_CODEGEN_ENTITY_RULE_IS_GET_ADDRESS = 0b00000100,
    C_COMPILER_CODEGEN_ENTITY_RULE_WILL_PEEK_AT_EBX = 0b00001000,
};

/*
=========================================================
response flags from compiler
=========================================================
*/
enum {
    C_COMPILER_RESPONSE_FLAG_ACKNOWLEDGED = 0b00000001,
    C_COMPILER_RESPONSE_FLAG_PUSHED_STRUCTURE = 0b00000010,
    C_COMPILER_RESPONSE_FLAG_RESOLVED_ENTITY = 0b00000100,
    C_COMPILER_RESPONSE_FLAG_UNARY_GET_ADDRESS = 0b00001000,
};

/*
=========================================================
forward typedef declare struct types for circular dependancies.
=========================================================
*/
typedef struct c_compiler_resolver_result_t             c_compiler_resolver_result_t;
typedef struct c_compiler_resolver_process_t            c_compiler_resolver_process_t;
typedef struct c_compiler_resolver_scope_t              c_compiler_resolver_scope_t;
typedef struct c_compiler_resolver_entity_t             c_compiler_resolver_entity_t;
typedef struct c_compiler_generator_t                   c_compiler_generator_t;
typedef struct c_compiler_node_t                        c_compiler_node_t;
typedef struct c_compiler_generator_entity_address_t    c_compiler_generator_entity_address_t;
typedef struct c_compiler_data_type_t                   c_compiler_data_type_t;

/*
=========================================================
struct representing response data for code gen
@resolved_entity: resolve entity in response
=========================================================
*/
typedef struct c_compiler_response_data_t {
    c_compiler_resolver_entity_t *resolved_entity;
} c_compiler_response_data_t;

/*
=========================================================
struct representing a response from the compiler
@flags: response flags
@data: response data
=========================================================
*/
typedef struct c_compiler_response_t {
    s32 flags;
    c_compiler_response_data_t data;
} c_compiler_response_t;

/*
=========================================================
max history expression label length for c_compiler_history_exp_t
=========================================================
*/
#define C_COMPILER_HISTORY_EXPRESSION_LABEL_LENGTH 32

/*
=========================================================
struct that represents history expression
@logical_start_op:
@logical_end_label:
@local_end_label_positive:
=========================================================
*/
typedef struct c_compiler_history_exp_t {
    const char *logical_start_op;
    char logical_end_label[C_COMPILER_HISTORY_EXPRESSION_LABEL_LENGTH];
    char logical_end_label_positive[C_COMPILER_HISTORY_EXPRESSION_LABEL_LENGTH];
} c_compiler_history_exp_t;

/*
=========================================================
history struct
@flags: flags
@exp: expression
=========================================================
*/
typedef struct c_compiler_history_t {
    s32 flags;
    c_compiler_history_exp_t exp;
} c_compiler_history_t;

/*
=========================================================
macro util to set c_compiler_response_t
=========================================================
*/
#define C_COMPILER_RESPONSE_SET(x) (&(c_compiler_response_t){x})

/*
=========================================================
macro util for empty response
=========================================================
*/
#define C_COMPILER_RESPONSE_EMPTY  C_COMPILER_RESPONSE_SET()

/*
=========================================================
push asm to out file of current process
@ins:
@...:
return: void
=========================================================
*/
void c_compiler_asm_push(const char *ins, ...);

/*
=========================================================
make a x86 generator
@generator:
return: initialized x86 generator
=========================================================
*/
x86_generator_private_t *c_compiler_x86_generator_private(c_compiler_generator_t *generator);

/*
=========================================================
generator expression handling
@generator:
@node: node to handle
@flags: flags to use in handling
return: void
=========================================================
*/
void c_compiler_codegen_gen_exp(c_compiler_generator_t *generator, c_compiler_node_t* node, s32 flags);

/*
=========================================================
generator end expression handlilng
@generator: 
return: void
=========================================================
*/
void c_compiler_codegen_end_exp(c_compiler_generator_t *generator);

/*
=========================================================
out entity address for generator entity
@generator:
@entity:
@address_out: out entity addres
return: void
=========================================================
*/
void c_compiler_codegen_entity_address(c_compiler_generator_t *generator, c_compiler_resolver_entity_t *entity, c_compiler_generator_entity_address_t *address_out);

/*
=========================================================
push asm instruction with datatype
@data_type:
@fmt: formatting
@...: variadics
return: void
=========================================================
*/
void c_compiler_asm_push_ins_with_datatype(c_compiler_data_type_t *data_type, const char* fmt, ...);

/*
=========================================================
generates an expression node
@node:
@history:
retrurn: void
=========================================================
*/
void c_compiler_codegen_generate_exp_node(c_compiler_node_t *node, c_compiler_history_t *history);

/*
=========================================================
sub gen register
@original_register:
@size:
return: const char * to sub register
=========================================================
*/
const char *c_compiler_codegen_sub_register(const char *original_register, s16 size);

/*
=========================================================
entity access for function call
@result:
@entity:
return: void
=========================================================
*/
void c_compiler_codegen_generate_entity_access_for_function_call(c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *entity);

/*
=========================================================
structure push, code gen
@entity:
@history:
@start_pos
return: void
=========================================================
*/
void c_compiler_codegen_generate_structure_push(c_compiler_resolver_entity_t *entity, c_compiler_history_t *history, s32 start_pos);

/*
=========================================================
plus or minus string from value
@out:
@val:
@len:
return: void
=========================================================
*/
void c_compiler_codegen_plus_or_minus_string_for_value(char *out, int val, s16 len);

/*
=========================================================
resolve node value
@node:
@history:
return: true success
=========================================================
*/
boolean c_compiler_codegen_resolve_node_for_value(c_compiler_node_t *node, c_compiler_history_t *history);

/*
=========================================================
get back of data type
@data_table_out:
return: true success
=========================================================
*/
boolean c_compiler_asm_datatype_back(c_compiler_data_type_t *data_type_out);

/*
=========================================================
entity access for unary address
@result:
@entity:
return: void
=========================================================
*/
void c_compiler_codegen_generate_entity_access_for_unary_get_address(c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *entity);

/*
=========================================================
generate expressionable from node and history
@node:
@history:
return: void
=========================================================
*/
void c_compiler_codegen_generate_expressionable(c_compiler_node_t *node, c_compiler_history_t *history);

/*
=========================================================
get label count
return: label count (s32)
=========================================================
*/
s32 c_compiler_codegen_label_count();

/*
=========================================================
generate body
@node:
@history:
return: void
=========================================================
*/
void c_compiler_codegen_generate_body(c_compiler_node_t *node, c_compiler_history_t *history);

/*
=========================================================
removes uninheritable flag from "flags"
@flags:
return: updated flag
=========================================================
*/
s32 c_compiler_codegen_remove_uninheritable_flags(s32 flags);

/*
=========================================================
generate assignement part
@node:
@op:
@history:
return: void
=========================================================
*/
void c_compiler_codegen_generate_assignment_part(c_compiler_node_t *node, const char *op, c_compiler_history_t *history);


#endif

