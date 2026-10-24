/* 
============================================================================================================
c_assert.h - general asserts
written by kyle langley in 2026 as a portfolio piece, seeking employement
No "AI", "Agent" or other generative large-language models was used in any part of this code base
============================================================================================================ 
*/

/*
=========================================================
enum: compiler parser scope
=========================================================
*/
enum {
    C_COMPILER_PARSER_SCOPE_ENTITY_ON_STACK = 0b00000001,
    C_COMPILER_PARSER_SCOPE_ENTITY_STRUCTURE_SCOPE = 0b00000010,
};

/*
=========================================================
struct representing parser scope
@flags: entity flags
@stack_offset: stack offset
@node: variable declaration
=========================================================
*/
typedef struct c_compiler_parser_scope_entity_t {
    s32 flags;
    s32 stack_offset;
    c_compiler_node_t *node;
} c_compiler_parser_scope_entity_t;

/*
=========================================================
enum: parser history flag
=========================================================
*/
enum {
    C_COMPILER_PARSER_HISTORY_FLAG_INSIDE_UNION = 0b00000001,
    C_COMPILER_PARSER_HISTORY_FLAG_IS_UPWARD_STACK = 0b00000010,
    C_COMPILER_PARSER_HISTORY_FLAG_IS_GLOBAL_SCOPE = 0b00000100,
    C_COMPILER_PARSER_HISTORY_FLAG_INSIDE_STRUCTURE = 0b00001000,
    C_COMPILER_PARSER_HISTORY_FLAG_INSIDE_FUNCTION_BODY = 0b00010000,
    C_COMPILER_PARSER_HISTORY_FLAG_IN_SWITCH_STATEMENT = 0b00100000,
    C_COMPILER_PARSER_HISTORY_FLAG_PARENTHESES_IS_NOT_A_FUNCTION_CALL = 0b01000000,
};

/*
=========================================================
struct reprsenting parser history cases
@cases: switch cases
@boolean: does this have default case
=========================================================
*/
typedef struct c_compiler_parser_history_cases_t {
    c_array_t *cases;
    boolean has_default_case;
} c_compiler_parser_history_cases_t;

/*
=========================================================
[typedef of struct above]
struct represents parser history switch
@case_data: holds cases for switch
=========================================================
*/
typedef struct c_compiler_parser_history_switch_t {
    c_compiler_parser_history_cases_t* case_data;
} c_compiler_parser_history_switch_t;

/*
=========================================================
struct represents parser history. parser history is a way to
manage the scope during the process of creating nodes from tokens
for the abstract sysntax tree (ast)
@case_data: holds cases for switch
=========================================================
*/
typedef struct c_compiler_parser_history_t {
    s32 flags;
    c_compiler_parser_history_switch_t switch_stmt;
} c_compiler_parser_history_t;

/*
=========================================================
struct represents parser history switch
@case_data: holds cases for switch
=========================================================
*/
typedef struct c_compiler_data_type_struct_node_fix_private_t {
    c_compiler_node_t *node;
} c_compiler_data_type_struct_node_fix_private_t;

/*
=========================================================
get parser pointer depth
return: depth value (s32)
=========================================================
*/
s32 c_compiler_parser_get_pointer_depth();

/*
=========================================================
parser to deal with additional expression(s)
return: void
=========================================================
*/
void c_compiler_parser_deal_with_additional_expression();

/*
=========================================================
parse history for parentheses
@history: to look
return: void
=========================================================
*/
void c_compiler_parse_for_parentheses(c_compiler_parser_history_t *history);

/*
=========================================================
single expression parser handling
@history: to handle
return: -1 is invalid; 0 or more is valid
=========================================================
*/
s32 c_compiler_parser_expressionable_single(c_compiler_parser_history_t *history);

/*
=========================================================
expressionable parsing 
@history: parser history
=========================================================
*/
void c_compiler_parser_expressionable(c_compiler_parser_history_t *history);

/*
=========================================================
parsing body
@variable_size: size of the variable
@history: parser history
return: void
=========================================================
*/
void c_compiler_parser_body(s32 *variable_size, c_compiler_parser_history_t *history);

/*
=========================================================
parsing keyword
@history: parser history
return: void
=========================================================
*/
void c_compiler_parser_keyword(c_compiler_parser_history_t *history);

/*
=========================================================
parsing function arguements
@history: parser history
return: array of arguments
=========================================================
*/
c_array_t *c_compiler_parser_function_arguments(c_compiler_parser_history_t *history);

/*
=========================================================
parsing expressionable root
@history: parser history
return: void
=========================================================
*/
void c_compiler_parser_expressionable_root(c_compiler_parser_history_t *history);

/*
=========================================================
parsing labels
@history: parser history
return: void
=========================================================
*/
void c_compiler_parser_label(c_compiler_parser_history_t *history);

/*
=========================================================
parsing ternary statement
@history: parser history
return: void
=========================================================
*/
void c_compiler_parser_for_tenary(c_compiler_parser_history_t *history);

/*
=========================================================
parsing data type
@data_type: data type for parser
return: void
=========================================================
*/
void c_compiler_parser_data_type(c_compiler_data_type_t *data_type);

/*
=========================================================
parsing cast
return: void
=========================================================
*/
void c_compiler_parser_for_cast();