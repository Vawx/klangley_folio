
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

#include "c_file_buffer.h"
#include "c_assert.h"
#include "c_compiler_preprocessor.h"

/* 
===============================================================
fwd declares
===============================================================
*/
void c_compiler_preprocessor_handle_typedef_body_for_struct_or_union(c_compiler_process_t *compiler, c_array_t *token_array, c_compiler_typedef_type_t *td, c_array_t *src_array, bool overflow_use_token_array);
void c_compiler_preprocessor_token_array_push_src_resolve_definition(c_compiler_process_t *compiler, c_array_t *src_array, c_array_t *dst_array, c_compiler_token_t *token);
void c_compiler_preprocessor_token_push_semicolon(c_compiler_process_t *compiler);

void c_compiler_preprocessor_execute_warning(c_compiler_process_t *compiler, const char *msg) {
    c_compiler_warning(compiler, "#warning %s", msg);
}

void c_compiler_preprocessor_execute_error(c_compiler_process_t *compiler, const char *msg) {
    c_compiler_error(compiler, "#error %s", msg);
}

c_compiler_preprocessor_included_file_t *c_compiler_preprocessor_add_included_file(c_compiler_preprocessor_t *preprocessor, const char *filename) {
    c_compiler_preprocessor_included_file_t *included_file = C_COMPILER_ALLOC(1, sizeof(c_compiler_preprocessor_included_file_t));
    strncpy(included_file->filename, filename, sizeof(included_file->filename));
    c_array_push(preprocessor->includes, &included_file);
    return included_file;
}

void c_compiler_preprocessor_create_static_include(c_compiler_preprocessor_t *preprocessor, const char *filename, C_COMPILER_PREPROCESSOR_STATIC_INCLUDE_HANDLER_POST_CREATION creation_handler) {
    c_compiler_preprocessor_included_file_t *included_file = c_compiler_preprocessor_add_included_file(preprocessor, filename);
    creation_handler(preprocessor, included_file);
}

bool c_compiler_preprocessor_is_keyword(const char *type) {
    return C_COMPILER_STRING_EQUAL(type, "defined");
}

c_array_t *c_compiler_preprocessor_build_value_array_for_integer(s32 value) {
    c_array_t *token_array = c_array_create(sizeof(c_compiler_token_t));
    c_compiler_token_t t1 = {0};
    t1.type = C_COMPILER_TOKEN_TYPE_NUMBER;
    t1.ll_num = value;
    c_array_push(token_array, &t1);
    return token_array;
}

void c_compiler_preprocessor_token_array_push_keyword_and_identifier(c_array_t *token_array, const char *keyword, const char *identifier) {
    c_compiler_token_t t1 = {0};
    t1.type = C_COMPILER_TOKEN_TYPE_KEYWORD;
    t1.s_val = keyword;
    c_compiler_token_t t2 = {0};
    t2.type = C_COMPILER_TOKEN_TYPE_IDENTIFIER;
    t2.s_val = identifier;
    c_array_push(token_array, &t1);
    c_array_push(token_array, &t2);
}

void *c_compiler_preprocessor_node_create(c_compiler_preprocessor_node_t *node) {
    c_compiler_preprocessor_node_t *result = C_COMPILER_ALLOC(1, sizeof(c_compiler_preprocessor_node_t));
    memcpy(result, node, sizeof(c_compiler_preprocessor_node_t));
    return result;
}

s32 c_compiler_preprocessor_definition_argument_exists(c_compiler_preprocessor_definition_t *definition, const char *name) {
    c_array_set_peek_pointer(definition->standard.arguments, 0);
    s32 i = 0;
    const char *current = c_array_peek(definition->standard.arguments);
    while (current) {
        if(C_COMPILER_STRING_EQUAL(current, name)) {
            return i;
        }
        i++;
        current = c_array_peek(definition->standard.arguments);
    }

    return -1;
}

c_compiler_preprocessor_function_argument_t *c_compiler_preprocessor_function_argument_at(c_compiler_preprocessor_function_arguments_t *arguments, s32 index) {
    c_compiler_preprocessor_function_argument_t *argument = c_array_at(arguments->arguments, index);
    return argument;
}

void c_compiler_preprocessor_token_push_to_function_arguments(c_compiler_preprocessor_function_arguments_t *arguments, c_compiler_token_t *token) {
    c_compiler_preprocessor_function_argument_t arg = {0};
    arg.tokens = c_array_create(sizeof(c_compiler_token_t));
    c_array_push(arg.tokens, token);
    c_array_push(arguments->arguments, &arg);
}

void c_compiler_preprocessor_function_argument_push_to_array(c_compiler_preprocessor_function_argument_t *argument, c_array_t *c_array_out) {
    c_array_set_peek_pointer(argument->tokens, 0);
    c_compiler_token_t *token = c_array_peek(argument->tokens);
    while (token)     {
        c_array_push(c_array_out, token);
        token = c_array_peek(argument->tokens);
    }
}

void c_compiler_preprocessor_token_push_to_dst(c_array_t *token_array, c_compiler_token_t *token) {
    c_compiler_token_t t = *token;
    c_array_push(token_array, &t);
}

void c_compiler_preprocessor_token_push_dst(c_compiler_process_t *compiler, c_compiler_token_t *token) {
    c_compiler_preprocessor_token_push_to_dst(compiler->tokens, token);
}

void c_compiler_preprocessor_token_array_push_src_to_dst(c_compiler_process_t *compiler, c_array_t *src_array, c_array_t *dst_array) {
    c_array_set_peek_pointer(src_array, 0);
    c_compiler_token_t *token = c_array_peek(src_array);
    while (token) {
        c_array_push(dst_array, token);
        token = c_array_peek(src_array);
    }
}

void c_compiler_preprocessor_token_array_push_src(c_compiler_process_t *compiler, c_array_t *src_array) {
    c_compiler_preprocessor_token_array_push_src_to_dst(compiler, src_array, compiler->tokens);
}

void c_compiler_preprocessor_token_array_push_src_token(c_compiler_process_t *compiler, c_compiler_token_t *token) {
    c_array_push(compiler->tokens, token);
}

void c_compiler_preprocessor_initialize(c_compiler_preprocessor_t *preprocessor) {
    memset(preprocessor, 0, sizeof(c_compiler_preprocessor_t));
    preprocessor->definitions = c_array_create(sizeof(c_compiler_preprocessor_definition_t *));
    preprocessor->includes = c_array_create(sizeof(c_compiler_preprocessor_included_file_t *));
    c_compiler_preprocessor_create_definitions(preprocessor);
}

c_compiler_preprocessor_t *c_compiler_preprocessor_create(c_compiler_process_t *compiler) {
    #if _WIN32
    c_compiler_preprocessor_t *preprocessor = VirtualAlloc(0, sizeof(c_compiler_preprocessor_t), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    #else
    c_compiler_preprocessor_t *preprocessor = C_COMPILER_ALLOC(1, sizeof(c_compiler_preprocessor_t));
    #endif
    c_compiler_preprocessor_initialize(preprocessor);
    preprocessor->compiler = compiler;
    return preprocessor;
}

c_compiler_token_t *c_compiler_preprocessor_previous_token(c_compiler_process_t *compiler) {
    return c_array_peek_at(compiler->token_original, compiler->token_original->p_index - 1);
}

c_compiler_token_t *c_compiler_preprocessor_next_token(c_compiler_process_t *compiler) {
    return c_array_peek(compiler->token_original);
}

c_compiler_token_t *c_compiler_preprocessor_next_token_no_increment(c_compiler_process_t *compiler) {
    return c_array_peek_no_increment(compiler->token_original);
}

c_compiler_token_t *c_compiler_preprocessor_peek_next_token_skip_nl(c_compiler_process_t *compiler) {
    c_compiler_token_t *token = c_compiler_preprocessor_next_token_no_increment(compiler);
    while (token && token->type == C_COMPILER_TOKEN_TYPE_NEWLINE) {
        token = c_compiler_preprocessor_next_token(compiler);
    }
    token = c_compiler_preprocessor_next_token_no_increment(compiler);
    return token;
}

c_compiler_token_t *c_compiler_preprocessor_peek_next_token_with_c_array_no_increment(c_compiler_process_t *compiler, c_array_t *priority_token_array, bool overflow_use_compiler_tokens) {
    c_compiler_token_t *token = c_array_peek_no_increment(priority_token_array);
    if (token == NULL && overflow_use_compiler_tokens) {
        token = c_compiler_preprocessor_peek_next_token_skip_nl(compiler);
    }
    return token;
}

c_compiler_token_t *c_compiler_preprocessor_next_token_with_array(c_compiler_process_t *compiler, c_array_t *priority_token_array, bool overflow_use_compiler_tokens) {
    c_compiler_token_t *token = c_array_peek(priority_token_array);
    if (token == NULL && overflow_use_compiler_tokens) {
        token = c_compiler_preprocessor_peek_next_token_skip_nl(compiler);
    }
    return token;
}

void *c_compiler_preprocessor_handle_number_token(struct expressionable *expressionable) {
    c_compiler_token_t *token = c_compiler_expressionable_token_next(expressionable);
    return c_compiler_preprocessor_node_create(&(c_compiler_preprocessor_node_t){.type = C_COMPILER_PREPROCESSOR_NUMBER_NODE, .const_val.ll_num = token->ll_num});
}

void *c_compiler_preprocessor_handle_identifier_token(struct expressionable *expressionable) {
    c_compiler_token_t *token = c_compiler_expressionable_token_next(expressionable);
    bool is_preprocessor_keyword = c_compiler_preprocessor_is_keyword(token->s_val);
    s32 type = C_COMPILER_PREPROCESSOR_IDENTIFIER_NODE;
    if (is_preprocessor_keyword) {
        type = C_COMPILER_PREPROCESSOR_KEYWORD_NODE;
    }
    return c_compiler_preprocessor_node_create(&(c_compiler_preprocessor_node_t){.type = type, .s_val = token->s_val});
}

void c_compiler_preprocessor_make_unary_node(struct expressionable *expressionable, const char *op, void *right_operand_node_ptr) {
    c_compiler_preprocessor_node_t *right_operand_node = right_operand_node_ptr;
    void *unary_node = c_compiler_preprocessor_node_create(&(c_compiler_preprocessor_node_t){.type = C_COMPILER_PREPROCESSOR_UNARY_NODE, .unary_node.op = op, .unary_node.operand_node = right_operand_node});
    c_compiler_expressionable_node_push(expressionable, unary_node);
}

void c_compiler_preprocessor_make_expression_node(struct expressionable *expressionable, void *left_node_ptr, void *right_node_ptr, const char *op) {
    c_compiler_preprocessor_node_t exp_node  = {0};
    exp_node.type = C_COMPILER_PREPROCESSOR_EXPRESSION_NODE;
    exp_node.exp.left = left_node_ptr;
    exp_node.exp.right = right_node_ptr;
    exp_node.exp.op = op;
    c_compiler_expressionable_node_push(expressionable, c_compiler_preprocessor_node_create(&exp_node));
}

void c_compiler_preprocessor_make_parentheses_node(struct expressionable *expressionable, void *node_ptr) {
    c_compiler_preprocessor_node_t *node = node_ptr;
    c_compiler_preprocessor_node_t parentheses_node = {0};
    parentheses_node.type = C_COMPILER_PREPROCESSOR_PARENTHESES_NODE;
    parentheses_node.parenthesis.exp = node_ptr;
    c_compiler_expressionable_node_push(expressionable, c_compiler_preprocessor_node_create(&parentheses_node));
}

void c_compiler_preprocessor_make_tenary_node(struct expressionable *expressionable, void *true_result_node_ptr, void *false_result_node_ptr) {
    c_compiler_preprocessor_node_t *true_result_node = true_result_node_ptr;
    c_compiler_preprocessor_node_t *false_result_node = false_result_node_ptr;
    c_compiler_expressionable_node_push(expressionable, c_compiler_preprocessor_node_create(&(c_compiler_preprocessor_node_t){.type = C_COMPILER_PREPROCESSOR_TENARY_NODE, .tenary.true_node = true_result_node, .tenary.false_node = false_result_node}));
}

s32 c_compiler_preprocessor_get_node_type(struct expressionable *expressionable, void *node) {
    s32 generic_type = C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_NON_GENERIC;
    c_compiler_preprocessor_node_t *preprocessor_node = node;
    switch (preprocessor_node->type) {
        case C_COMPILER_PREPROCESSOR_NUMBER_NODE: {
            generic_type = C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_NUMBER;
        } break;
        case C_COMPILER_PREPROCESSOR_IDENTIFIER_NODE:
        case C_COMPILER_PREPROCESSOR_KEYWORD_NODE: {
            generic_type = C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_IDENTIFIER;
        } break;
        case C_COMPILER_PREPROCESSOR_UNARY_NODE: {
            generic_type = C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_UNARY;
        } break;
        case C_COMPILER_PREPROCESSOR_EXPRESSION_NODE: {
            generic_type = C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_EXPRESSION;
        }break;
        case C_COMPILER_PREPROCESSOR_PARENTHESES_NODE: {
            generic_type = C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_PARENTHESES;
        }break;
    }

    return generic_type;
}

void *c_compiler_preprocessor_get_left_node(struct expressionable *expressionable, void *target_node) {
    c_compiler_preprocessor_node_t *node = target_node;
    return node->exp.left;
}

void *c_compiler_preprocessor_get_right_node(struct expressionable *expressionable, void *target_node) {
    c_compiler_preprocessor_node_t *node = target_node;
    return node->exp.right;
}

const char *c_compiler_preprocessor_get_node_operator(struct expressionable *expressionable, void *target_node) {
    c_compiler_preprocessor_node_t *preprocessor_node = target_node;
    return preprocessor_node->exp.op;
}

void **c_compiler_preprocessor_get_left_node_address(struct expressionable *expressionable, void *target_node) {
    return (void **)&((c_compiler_preprocessor_node_t *)(target_node))->exp.left;
}

void **c_compiler_preprocessor_get_right_node_address(struct expressionable *expressionable, void *target_node) {
    return (void **)&((c_compiler_preprocessor_node_t *)(target_node))->exp.right;
}

void c_compiler_preprocessor_set_expression_node(struct expressionable *expressionable, void *node, void *left_node, void *right_node, const char *op) {
    c_compiler_preprocessor_node_t *preprocessor_node = node;
    preprocessor_node->exp.left = left_node;
    preprocessor_node->exp.right = right_node;
    preprocessor_node->exp.op = op;
}

bool c_compiler_preprocessor_should_join_nodes(struct expressionable *expressionable, void *previous_node_ptr, void *node_ptr) {
    return true;
}

void *c_compiler_preprocessor_join_nodes(struct expressionable *expressionable, void *previous_node_ptr, void *node_ptr) {
    c_compiler_preprocessor_node_t *previous_node = previous_node_ptr;
    c_compiler_preprocessor_node_t *node = node_ptr;
    return c_compiler_preprocessor_node_create(&(c_compiler_preprocessor_node_t){.type = C_COMPILER_PREPROCESSOR_JOINED_NODE, .joined.left = previous_node, .joined.right = node});
}

bool c_compiler_preprocessor_expecting_additional_node(struct expressionable *expressionable, void *node_ptr) {
    c_compiler_preprocessor_node_t *node = node_ptr;
    return node->type == C_COMPILER_PREPROCESSOR_KEYWORD_NODE && C_COMPILER_STRING_EQUAL(node->s_val, "defined");
}

bool c_compiler_preprocessor_is_custom_operator(struct expressionable *expressionable, c_compiler_token_t *token) {
    return false;
}

static c_compiler_expressionable_config_t c_compiler_preprocessor_expressionable_config = {
    .callbacks.handle_number_callback       = c_compiler_preprocessor_handle_number_token,
    .callbacks.handle_identifier_callback   = c_compiler_preprocessor_handle_identifier_token,
    .callbacks.make_unary_node              = c_compiler_preprocessor_make_unary_node,
    .callbacks.make_expression_node         = c_compiler_preprocessor_make_expression_node,
    .callbacks.make_parentheses_node        = c_compiler_preprocessor_make_parentheses_node,
    .callbacks.make_tenary_node             = c_compiler_preprocessor_make_tenary_node,
    .callbacks.get_node_type                = c_compiler_preprocessor_get_node_type,
    .callbacks.get_left_node                = c_compiler_preprocessor_get_left_node,
    .callbacks.get_right_node               = c_compiler_preprocessor_get_right_node,
    .callbacks.get_node_operator            = c_compiler_preprocessor_get_node_operator,
    .callbacks.get_left_node_address        = c_compiler_preprocessor_get_left_node_address,
    .callbacks.get_right_node_address       = c_compiler_preprocessor_get_right_node_address,
    .callbacks.set_exp_node                 = c_compiler_preprocessor_set_expression_node,
    .callbacks.should_join_nodes            = c_compiler_preprocessor_should_join_nodes,
    .callbacks.join_nodes                   = c_compiler_preprocessor_join_nodes,
    .callbacks.expecting_additional_node    = c_compiler_preprocessor_expecting_additional_node,
    .callbacks.is_custom_operator           = c_compiler_preprocessor_is_custom_operator,
};

bool c_compiler_preprocessor_is_preprocessor_keyword(const char *value) {
    return C_COMPILER_STRING_EQUAL(value, "define") ||
        C_COMPILER_STRING_EQUAL(value, "undef") ||
        C_COMPILER_STRING_EQUAL(value, "warning") ||
        C_COMPILER_STRING_EQUAL(value, "error") ||
        C_COMPILER_STRING_EQUAL(value, "if") ||
        C_COMPILER_STRING_EQUAL(value, "eleif") ||
        C_COMPILER_STRING_EQUAL(value, "ifdef") ||
        C_COMPILER_STRING_EQUAL(value, "ifndef") ||
        C_COMPILER_STRING_EQUAL(value, "endif") ||
        C_COMPILER_STRING_EQUAL(value, "include") ||
        C_COMPILER_STRING_EQUAL(value, "typedef");
}

bool c_compiler_preprocessor_token_is_preprocessor_keyword(c_compiler_token_t *token) {
    return token->type == C_COMPILER_TOKEN_TYPE_IDENTIFIER || token->type == C_COMPILER_TOKEN_TYPE_KEYWORD && c_compiler_preprocessor_is_preprocessor_keyword(token->s_val);
}

bool c_compiler_preprocessor_token_is_define(c_compiler_token_t *token) {
    if (!c_compiler_preprocessor_token_is_preprocessor_keyword(token)) {
        return false;
    }
    return (C_COMPILER_STRING_EQUAL(token->s_val, "define"));
}

bool c_compiler_preprocessor_token_is_undef(c_compiler_token_t *token) {
    if (!c_compiler_preprocessor_token_is_preprocessor_keyword(token)) {
        return false;
    }
    return (C_COMPILER_STRING_EQUAL(token->s_val, "undef"));
}

bool c_compiler_preprocessor_token_is_warning(c_compiler_token_t *token) {
    if (!c_compiler_preprocessor_token_is_preprocessor_keyword(token)) {
        return false;
    }
    return (C_COMPILER_STRING_EQUAL(token->s_val, "warning"));
}

bool c_compiler_preprocessor_token_is_error(c_compiler_token_t *token) {
    if (!c_compiler_preprocessor_token_is_preprocessor_keyword(token)) {
        return false;
    }
    return (C_COMPILER_STRING_EQUAL(token->s_val, "error"));
}

bool c_compiler_preprocessor_token_is_if(c_compiler_token_t *token) {
    if (!c_compiler_preprocessor_token_is_preprocessor_keyword(token)) {
        return false;
    }
    return (C_COMPILER_STRING_EQUAL(token->s_val, "if"));
}

bool c_compiler_preprocessor_token_is_ifdef(c_compiler_token_t *token) {
    if (!c_compiler_preprocessor_token_is_preprocessor_keyword(token)) {
        return false;
    }
    return (C_COMPILER_STRING_EQUAL(token->s_val, "ifdef"));
}

bool c_compiler_preprocessor_token_is_ifndef(c_compiler_token_t *token) {
    if (!c_compiler_preprocessor_token_is_preprocessor_keyword(token)) {
        return false;
    }
    return (C_COMPILER_STRING_EQUAL(token->s_val, "ifndef"));
}

bool c_compiler_preprocessor_token_is_include(c_compiler_token_t *token) {
    if (!c_compiler_preprocessor_token_is_preprocessor_keyword(token)) {
        return false;
    }
    return (C_COMPILER_STRING_EQUAL(token->s_val, "include"));
}

c_source_file_buffer_t *c_compiler_preprocessor_multi_value_string(c_compiler_process_t *compiler) {
    c_source_file_buffer_t *buffer = c_source_file_buffer_create();
    c_compiler_token_t *value_token = c_compiler_preprocessor_next_token(compiler);
    while (value_token) {
        if (value_token->type == C_COMPILER_TOKEN_TYPE_NEWLINE) {
            break;
        }
        if (c_compiler_token_is_symbol(value_token, '\\')) {
            // skip new line
            c_compiler_preprocessor_next_token(compiler);
            value_token = c_compiler_preprocessor_next_token(compiler);
            continue;
        }
        c_source_file_buffer_printf(buffer, "%s", value_token->s_val);
        value_token = c_compiler_preprocessor_next_token(compiler);
    }
    return buffer;
}

void c_compiler_preprocessor_multi_value_insert_to_array(c_compiler_process_t *compiler, c_array_t *value_token_array) {
    c_compiler_token_t *value_token = c_compiler_preprocessor_next_token(compiler);
    while (value_token) {
        if (value_token->type == C_COMPILER_TOKEN_TYPE_NEWLINE) {
            break;
        }
        if (c_compiler_token_is_symbol(value_token, '\\')) {
            // allows for another line skip the new line
            c_compiler_preprocessor_next_token(compiler);
            value_token = c_compiler_preprocessor_next_token(compiler);
            continue;
        }
        c_array_push(value_token_array, value_token);
        value_token = c_compiler_preprocessor_next_token(compiler);
    }
}

void c_compiler_preprocessor_definition_remove(c_compiler_preprocessor_t *preprocessor, const char *name) {
    c_array_set_peek_pointer(preprocessor->definitions, 0);
    c_compiler_preprocessor_definition_t *current_definition = c_array_peek_ptr(preprocessor->definitions);
    while (current_definition) {
        if (C_COMPILER_STRING_EQUAL(current_definition->name, name)) {
            c_array_pop_last_peek(preprocessor->definitions);
        }
        current_definition = c_array_peek_ptr(preprocessor->definitions);
    }
}

c_compiler_preprocessor_definition_t *c_compiler_preprocessor_definition_create(const char *name, c_array_t *value_array, c_array_t *arguments, c_compiler_preprocessor_t *preprocessor) {
    // unset the definition if its already created
    c_compiler_preprocessor_definition_remove(preprocessor, name);

    c_compiler_preprocessor_definition_t *definition = C_COMPILER_ALLOC(1, sizeof(c_compiler_preprocessor_definition_t));
    definition->type = C_COMPILER_PREPROCESSOR_DEFINITION_STANDARD;
    definition->name = name;
    definition->standard.value = value_array;
    definition->standard.arguments = arguments;
    definition->preprocessor = preprocessor;

    if (arguments && c_array_count(definition->standard.arguments)) {
        definition->type = C_COMPILER_PREPROCESSOR_DEFINITION_MACRO_FUNCTION;
    }
    c_array_push(preprocessor->definitions, &definition);
    return definition;
}

c_compiler_preprocessor_definition_t *c_compiler_preprocessor_definition_create_native(const char *name, C_COMPILER_PREPROCESSOR_DEFINITION_NATIVE_CALL_EVALUATE evaluate, C_COMPILER_PREPROCESSOR_DEFINITION_NATIVE_CALL_VALUE value, c_compiler_preprocessor_t *preprocessor) {
    #if _WIN32
    c_compiler_preprocessor_definition_t *definition = VirtualAlloc(0, sizeof(c_compiler_preprocessor_definition_t), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    #else
    c_compiler_preprocessor_definition_t *definition = C_COMPILER_ALLOC(sizeof(c_compiler_preprocessor_definition_t), 1);
    #endif
    
    definition->type = C_COMPILER_PREPROCESSOR_DEFINITION_NATIVE_CALLBACK;
    definition->name = name;
    definition->native.evaluate = evaluate;
    definition->native.value = value;
    definition->preprocessor = preprocessor;
    c_array_push(preprocessor->definitions, &definition);
    return definition;
}

c_compiler_preprocessor_definition_t *c_compiler_preprocessor_definition_create_typedef(const char *name, c_array_t *value_array, c_compiler_preprocessor_t *preprocessor) {
    #if _WIN32
    c_compiler_preprocessor_definition_t *definition = VirtualAlloc(0, sizeof(c_compiler_preprocessor_definition_t), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    #else
    c_compiler_preprocessor_definition_t *definition = C_COMPILER_ALLOC(sizeof(c_compiler_preprocessor_definition_t), 1);
    #endif

    definition->type = C_COMPILER_PREPROCESSOR_DEFINITION_TYPEDEF;
    definition->name = name;
    definition->type_definition.value = value_array;
    definition->preprocessor = preprocessor;
    c_array_push(preprocessor->definitions, &definition);
    return definition;
}

c_compiler_preprocessor_definition_t *c_compiler_preprocessor_get_definition(c_compiler_preprocessor_t *preprocessor, const char *name) {
    c_array_set_peek_pointer(preprocessor->definitions, 0);
    c_compiler_preprocessor_definition_t *definition = c_array_peek_ptr(preprocessor->definitions);
    while (definition) {
        if (C_COMPILER_STRING_EQUAL(definition->name, name)) {
            break;
        }
        definition = c_array_peek_ptr(preprocessor->definitions);
    }

    return definition;
}

c_array_t *c_compiler_preprocessor_definition_value_for_standard(c_compiler_preprocessor_definition_t *definition) {
    return definition->standard.value;
}

c_array_t *c_compiler_preprocessor_definition_value_for_typedef_or_other(c_compiler_preprocessor_definition_t *definition) {
    if (definition->type != C_COMPILER_PREPROCESSOR_DEFINITION_TYPEDEF)  {
        return c_compiler_preprocessor_definition_value(definition);
    }
    return definition->type_definition.value;
}

c_array_t *c_compiler_preprocessor_definition_value_for_typedef(c_compiler_preprocessor_definition_t *definition) {
    return c_compiler_preprocessor_definition_value_for_typedef_or_other(definition);
}

c_array_t *c_compiler_preprocessor_definition_value_for_native(c_compiler_preprocessor_definition_t *definition, c_compiler_preprocessor_function_arguments_t *arguments) {
    return definition->native.value(definition, arguments);
}

c_array_t *c_compiler_preprocessor_definition_value_with_arguments(c_compiler_preprocessor_definition_t *definition, c_compiler_preprocessor_function_arguments_t *arguments) {
    if (definition->type == C_COMPILER_PREPROCESSOR_DEFINITION_NATIVE_CALLBACK) {
        return c_compiler_preprocessor_definition_value_for_native(definition, arguments);
    } else if (definition->type == C_COMPILER_PREPROCESSOR_DEFINITION_TYPEDEF) {
        return c_compiler_preprocessor_definition_value_for_typedef(definition);
    }
    return c_compiler_preprocessor_definition_value_for_standard(definition);
}

c_array_t *c_compiler_preprocessor_definition_value(c_compiler_preprocessor_definition_t *definition) {
    return c_compiler_preprocessor_definition_value_with_arguments(definition, NULL);
}

s32 c_compiler_preprocessor_parse_evaluate_token(c_compiler_process_t *compiler, c_compiler_token_t *token) {
    c_array_t *token_array = c_array_create(sizeof(c_compiler_token_t));
    c_array_push(token_array, token);
    return c_compiler_preprocessor_parse_evaluate(compiler, token_array);
}

s32 c_compiler_preprocessor_definition_evaluated_value_for_standard(c_compiler_preprocessor_definition_t *definition) {
    c_compiler_token_t *token = c_array_back(definition->standard.value);
    if (token->type == C_COMPILER_TOKEN_TYPE_IDENTIFIER) {
        return c_compiler_preprocessor_parse_evaluate_token(definition->preprocessor->compiler, token);
    }
    if (token->type != C_COMPILER_TOKEN_TYPE_NUMBER) {
        c_compiler_error(definition->preprocessor->compiler, "The definition must hold a number value. Unable to use macro IF");
    }
    return token->ll_num;
}

s32 c_compiler_preprocessor_definition_evaluated_value_for_native(c_compiler_preprocessor_definition_t* definition, c_compiler_preprocessor_function_arguments_t* arguments) {
    return definition->native.evaluate(definition, arguments);
}

s32 c_compiler_preprocessor_definition_evaluated_value(c_compiler_preprocessor_definition_t *definition, c_compiler_preprocessor_function_arguments_t *arguments) {
    if (definition->type == C_COMPILER_PREPROCESSOR_DEFINITION_STANDARD) {
        return c_compiler_preprocessor_definition_evaluated_value_for_standard(definition);
    } else if (definition->type == C_COMPILER_PREPROCESSOR_DEFINITION_NATIVE_CALLBACK) {
        return c_compiler_preprocessor_definition_evaluated_value_for_native(definition, arguments);
    }
    c_compiler_error(definition->preprocessor->compiler, "The definition cannot be evaluated into a number");
}

bool c_compiler_preprocessor_is_next_macro_arguments(c_compiler_process_t *compiler) {
    bool res = false;
    c_array_save(compiler->token_original);
    c_compiler_token_t *last_token = c_compiler_preprocessor_previous_token(compiler);
    c_compiler_token_t *current_token = c_compiler_preprocessor_next_token(compiler);

    if (c_compiler_token_is_operator(current_token, "(") && (!last_token || !last_token->whitespace)) {
        res = true;
    }

    c_array_restore(compiler->token_original);
    return res;
}

void c_compiler_preprocessor_parse_macro_argument_declaration(c_compiler_process_t *compiler, c_array_t *arguments) {
    if (c_compiler_token_is_operator(c_compiler_preprocessor_next_token_no_increment(compiler), "(")) {
        // skip '('
        c_compiler_preprocessor_next_token(compiler);
        c_compiler_token_t *next_token = c_compiler_preprocessor_next_token(compiler);
        while (!c_compiler_token_is_symbol(next_token, ')')) {
            if (next_token->type != C_COMPILER_TOKEN_TYPE_IDENTIFIER) {
                c_compiler_error(compiler, "must provide an identifier in the preprocessor definition");
            }

            c_array_push(arguments, (void *)next_token->s_val);
            next_token = c_compiler_preprocessor_next_token(compiler);
            if (!c_compiler_token_is_operator(next_token, ",") && !c_compiler_token_is_symbol(next_token, ')')) {
                c_compiler_error(compiler, "incomplete sequence for macro argument(s)");
            }

            if (c_compiler_token_is_symbol(next_token, ')')) {
                break;
            }

            // skip ',' operator
            next_token = c_compiler_preprocessor_next_token(compiler);
        }
    }
}

void c_compiler_preprocessor_handle_definition_token(c_compiler_process_t *compiler) {
    c_compiler_token_t *name_token = c_compiler_preprocessor_next_token(compiler);
    c_array_t *arguments = c_array_create(sizeof(const char *));

    if (c_compiler_preprocessor_is_next_macro_arguments(compiler)) {
        c_compiler_preprocessor_parse_macro_argument_declaration(compiler, arguments);
    }

    // value can be composed of many tokens
    c_array_t *value_token_array = c_array_create(sizeof(c_compiler_token_t));
    c_compiler_preprocessor_multi_value_insert_to_array(compiler, value_token_array);

    c_compiler_preprocessor_t *preprocessor = compiler->preprocessor;
    c_compiler_preprocessor_definition_create(name_token->s_val, value_token_array, arguments, preprocessor);
}

void c_compiler_preprocessor_handle_undef_token(c_compiler_process_t *compiler) {
    c_compiler_token_t *name_token = c_compiler_preprocessor_next_token(compiler);
    c_compiler_preprocessor_definition_remove(compiler->preprocessor, name_token->s_val);
}

void c_compiler_preprocessor_handle_warning_token(c_compiler_process_t *compiler) {
    c_source_file_buffer_t *str_buf = c_compiler_preprocessor_multi_value_string(compiler);
    c_compiler_preprocessor_execute_warning(compiler, c_source_file_buffer_ptr(str_buf));
}

void c_compiler_preprocessor_handle_error_token(c_compiler_process_t *compiler) {
    c_source_file_buffer_t *str_buf = c_compiler_preprocessor_multi_value_string(compiler);
    c_compiler_preprocessor_execute_error(compiler, c_source_file_buffer_ptr(str_buf));
}

c_compiler_token_t *c_compiler_preprocessor_hashtag_and_identifier(c_compiler_process_t *compiler, const char *str) {
    if (!c_compiler_preprocessor_next_token_no_increment(compiler)) {
        return NULL;
    }

    if (!c_compiler_token_is_symbol(c_compiler_preprocessor_next_token_no_increment(compiler), '#')) {
        return NULL;
    }

    c_array_save(compiler->token_original);
    // skip '#'
    c_compiler_preprocessor_next_token(compiler);

    c_compiler_token_t *target_token = c_compiler_preprocessor_next_token_no_increment(compiler);
    if ((c_compiler_token_is_identifier(target_token) && C_COMPILER_STRING_EQUAL(target_token->s_val, str)) || c_compiler_token_is_keyword(target_token, str)) {
        // pop off the target token
        c_compiler_preprocessor_next_token(compiler);
        // purge the arr save
        c_array_save_purge(compiler->token_original);
        return target_token;
    }

    c_array_restore(compiler->token_original);
    return NULL;
}

bool c_compiler_preprocessor_is_hashtag_and_any_starting_if(c_compiler_process_t *compiler) {
    return  c_compiler_preprocessor_hashtag_and_identifier(compiler, "if")      ||
            c_compiler_preprocessor_hashtag_and_identifier(compiler, "ifdef")   ||
            c_compiler_preprocessor_hashtag_and_identifier(compiler, "ifndef");
}

void c_compiler_preprocessor_skip_to_endif(c_compiler_process_t *compiler) {
    while (!c_compiler_preprocessor_hashtag_and_identifier(compiler, "endif")) {
        if (c_compiler_preprocessor_is_hashtag_and_any_starting_if(compiler)) {
            c_compiler_preprocessor_skip_to_endif(compiler);
            continue;
        }
        c_compiler_preprocessor_next_token(compiler);
    }
}

void c_compiler_preprocessor_read_to_end_if(c_compiler_process_t *compiler, bool true_clause) {
    while (c_compiler_preprocessor_next_token_no_increment(compiler) && !c_compiler_preprocessor_hashtag_and_identifier(compiler, "endif"))   {
        if (true_clause) {
            c_compiler_preprocessor_handle_token(compiler, c_compiler_preprocessor_next_token(compiler));
            continue;
        }

        // skip unexpected token
        c_compiler_preprocessor_next_token(compiler);

        if (c_compiler_preprocessor_is_hashtag_and_any_starting_if(compiler)) {
            c_compiler_preprocessor_skip_to_endif(compiler);
        }
    }
}

s32 c_compiler_preprocessor_evaluate_number(c_compiler_preprocessor_node_t *node) {
    return node->const_val.ll_num;
}

s32 c_compiler_preprocessor_evaluate_identifier(c_compiler_process_t *compiler, c_compiler_preprocessor_node_t *node) {
    c_compiler_preprocessor_t *preprocessor = compiler->preprocessor;
    c_compiler_preprocessor_definition_t *definition = c_compiler_preprocessor_get_definition(preprocessor, node->s_val);
    if (!definition) {
        return true;
    }

    if (c_array_count(c_compiler_preprocessor_definition_value(definition)) > 1) {
        c_array_t *node_array = c_array_create(sizeof(c_compiler_preprocessor_node_t *));
        struct expressionable *expressionable = c_compiler_expressionable_create(&c_compiler_preprocessor_expressionable_config, c_compiler_preprocessor_definition_value(definition), node_array, C_COMPILER_EXPRESSIONABLE_FLAG_IS_PREPROCESSOR_EXPRESSION);
        c_compiler_expressionable_parse(expressionable);
        c_compiler_preprocessor_node_t *node = c_compiler_expressionable_node_pop(expressionable);
        s32 val = c_compiler_preprocessor_evaluate(compiler, node);
        return val;
    }

    if (c_array_count(c_compiler_preprocessor_definition_value(definition)) == 0) {
        return false;
    }

    return c_compiler_preprocessor_definition_evaluated_value(definition, NULL);
}

s32 c_compiler_preprocessor_arithmetic(c_compiler_process_t *compiler, long left_operand, long right_operand, const char *op) {
    bool success = false;
    long result = c_compiler_arithmetic(compiler, left_operand, right_operand, op, &success);
    if (!success) {
        c_compiler_error(compiler, "no support the operator %s for preprocessor arithmetic\n", op);
    }
    return result;
}

c_compiler_preprocessor_function_arguments_t *c_compiler_preprocessor_function_arguments_create() {
    c_compiler_preprocessor_function_arguments_t *args = C_COMPILER_ALLOC(1, sizeof(c_compiler_preprocessor_function_arguments_t));
    args->arguments = c_array_create(sizeof(c_compiler_preprocessor_function_argument_t));
    return args;
}

void c_compiler_preprocessor_number_push_to_function_arguments(c_compiler_preprocessor_function_arguments_t *arguments, int64_t number) {
    c_compiler_token_t t = {0};
    t.type = C_COMPILER_TOKEN_TYPE_NUMBER;
    t.ll_num = number;
    c_compiler_preprocessor_token_push_to_function_arguments(arguments, &t);
}

bool c_compiler_preprocessor_exp_is_macro_function_call(c_compiler_preprocessor_node_t *node) {
    return node->type == C_COMPILER_PREPROCESSOR_EXPRESSION_NODE && C_COMPILER_STRING_EQUAL(node->exp.op, "()") && node->exp.left->type == C_COMPILER_PREPROCESSOR_IDENTIFIER_NODE;
}

void c_compiler_preprocessor_evaluate_function_call_argument(c_compiler_process_t *compiler, c_compiler_preprocessor_node_t *node, c_compiler_preprocessor_function_arguments_t *arguments) {
    if (node->type == C_COMPILER_PREPROCESSOR_EXPRESSION_NODE && C_COMPILER_STRING_EQUAL(node->exp.op, ",")) {
        c_compiler_preprocessor_evaluate_function_call_argument(compiler, node->exp.left, arguments);
        c_compiler_preprocessor_evaluate_function_call_argument(compiler, node->exp.right, arguments);
        return;
    } else if (node->type == C_COMPILER_PREPROCESSOR_PARENTHESES_NODE) {
        c_compiler_preprocessor_evaluate_function_call_argument(compiler, node->parenthesis.exp, arguments);
        return;
    }
    c_compiler_preprocessor_number_push_to_function_arguments(arguments, c_compiler_preprocessor_evaluate(compiler, node));
}

void c_compiler_preprocessor_evaluate_function_call_arguments(c_compiler_process_t *compiler, c_compiler_preprocessor_node_t *node, c_compiler_preprocessor_function_arguments_t *arguments) {
    c_compiler_preprocessor_evaluate_function_call_argument(compiler, node, arguments);
}

bool c_compiler_preprocessor_is_macro_function(c_compiler_preprocessor_definition_t *definition) {
    return definition->type == C_COMPILER_PREPROCESSOR_DEFINITION_MACRO_FUNCTION || definition->type == C_COMPILER_PREPROCESSOR_DEFINITION_NATIVE_CALLBACK;
}

s32 c_compiler_preprocessor_function_arguments_count(c_compiler_preprocessor_function_arguments_t *arguments) {
    if (!arguments) {
        return 0;
    }
    return c_array_count(arguments->arguments);
}

s32 c_compiler_preprocessor_macro_function_push_argument(c_compiler_process_t *compiler, c_compiler_preprocessor_definition_t *definition, c_compiler_preprocessor_function_arguments_t *arguments, const char *arg_name, c_array_t *definition_token_array, c_array_t *value_array_target) {
    s32 argument_index = c_compiler_preprocessor_definition_argument_exists(definition, arg_name);
    if (argument_index != -1) {
        c_compiler_preprocessor_function_argument_push_to_array(c_compiler_preprocessor_function_argument_at(arguments, argument_index), value_array_target);
    }
    return argument_index;
}

void c_compiler_preprocessor_token_array_push_src_token_to_dst(c_compiler_process_t *compiler, c_compiler_token_t *token, c_array_t *dst_array) {
    c_array_push(dst_array, token);
}

bool c_compiler_preprocessor_token_is_typedef(c_compiler_token_t *token) {
    if (!c_compiler_preprocessor_token_is_preprocessor_keyword(token)) {
        return false;
    }
    return C_COMPILER_STRING_EQUAL(token->s_val, "typedef");
}

void c_compiler_preprocessor_handle_typedef_body_for_non_struct_or_union(c_compiler_process_t *compiler, c_array_t *token_array, c_compiler_typedef_type_t *td, c_array_t *src_array, bool overflow_use_token_array) {
    td->type = C_COMPILER_TYPEDEF_STANDARD;
    c_compiler_token_t *token =  c_compiler_preprocessor_next_token_with_array(compiler, src_array, overflow_use_token_array);
    while (token) {
        if (c_compiler_token_is_symbol(token, ';')) {
            break;
        }
        c_compiler_preprocessor_token_array_push_src_resolve_definition(compiler, src_array, token_array, token);
        token = c_compiler_preprocessor_next_token_with_array(compiler, src_array, overflow_use_token_array);
    }
}

void c_compiler_preprocessor_handle_typedef_body_for_brackets(c_compiler_process_t *compiler, c_array_t *token_array, c_array_t *src_array, bool overflow_use_token_array) {
    c_compiler_token_t *token =  c_compiler_preprocessor_next_token_with_array(compiler, src_array, overflow_use_token_array);
    while (token) {
        if ( c_compiler_token_is_symbol(token, '{')) {
            c_array_push(token_array, token);
            c_compiler_preprocessor_handle_typedef_body_for_brackets(compiler, token_array, src_array, overflow_use_token_array);
            token = c_compiler_preprocessor_next_token_with_array(compiler, src_array, overflow_use_token_array);
            continue;
        }

        c_array_push(token_array, token);
        if (c_compiler_token_is_symbol(token, '}')) {
            break;
        }
        token = c_compiler_preprocessor_next_token_with_array(compiler, src_array, overflow_use_token_array);
    }
}

void c_compiler_preprocessor_handle_typedef_body(c_compiler_process_t *compiler, c_array_t *token_array, c_compiler_typedef_type_t *td, c_array_t *src_array, bool overflow_use_token_array) {
    memset(td, 0, sizeof(c_compiler_typedef_type_t));
    c_compiler_token_t *token = c_compiler_preprocessor_peek_next_token_with_c_array_no_increment(compiler, src_array, overflow_use_token_array);
    if (c_compiler_token_is_keyword(token, "struct") || c_compiler_token_is_keyword(token, "union")) {
        c_compiler_preprocessor_handle_typedef_body_for_struct_or_union(compiler, token_array, td, src_array, overflow_use_token_array);
    } else {
        c_compiler_preprocessor_handle_typedef_body_for_non_struct_or_union(compiler, token_array, td, src_array, overflow_use_token_array);
    }
}

void c_compiler_preprocessor_handle_typedef_token(c_compiler_process_t *compiler, c_array_t *src_array, bool overflow_use_token_array) {
    // expect format like: typedef unsigned s32 var_name;
    c_array_t *token_array = c_array_create(sizeof(c_compiler_token_t));
    c_compiler_typedef_type_t td = {0};
    c_compiler_preprocessor_handle_typedef_body(compiler, token_array, &td, src_array, overflow_use_token_array);

    c_compiler_token_t *name_token = c_array_back_or_null(token_array);
    if (!name_token) {
        c_compiler_error(compiler, "expected name token for typedef");
    }

    if (name_token->type != C_COMPILER_TOKEN_TYPE_IDENTIFIER) {
        c_compiler_error(compiler, "typedef name is invalid identifier");
    }

    td.definiton_name = name_token->s_val;

    c_array_pop(token_array);

    // typedef structure needed to push the structure body to the output so it can be found
    if (td.type == C_COMPILER_TYPEDEF_STRUCTURE) {
        c_compiler_preprocessor_token_array_push_src(compiler, token_array);
        c_compiler_preprocessor_token_push_semicolon(compiler);

        token_array = c_array_create(sizeof(c_compiler_token_t));
        c_compiler_preprocessor_token_array_push_keyword_and_identifier(token_array, "struct", td.structure.sname);
    }

    c_compiler_preprocessor_t *preprocessor = compiler->preprocessor;
    c_compiler_preprocessor_definition_create_typedef(td.definiton_name, token_array, preprocessor);
}

void c_compiler_preprocessor_token_array_push_src_resolve_definition(c_compiler_process_t *compiler, c_array_t *src_array, c_array_t *dst_array, c_compiler_token_t *token) {
    if (c_compiler_preprocessor_token_is_typedef(token)) {
        c_compiler_preprocessor_handle_typedef_token(compiler, src_array, true);
        return;
    }
    if (token->type == C_COMPILER_TOKEN_TYPE_IDENTIFIER) {
        c_compiler_preprocessor_handle_identifier_for_token_array(compiler, src_array, dst_array, token);
        return;
    }
    c_compiler_preprocessor_token_array_push_src_token_to_dst(compiler, token, dst_array);
}

void c_compiler_preprocessor_handle_typedef_body_for_struct_or_union(c_compiler_process_t *compiler, c_array_t *token_array, c_compiler_typedef_type_t *td, c_array_t *src_array, bool overflow_use_token_array) {
    c_compiler_token_t *token = c_compiler_preprocessor_next_token_with_array(compiler, src_array, overflow_use_token_array);
    c_assert(c_compiler_token_is_keyword(token, "struct"));

    td->type = C_COMPILER_TYPEDEF_STRUCTURE;

    // push the struct keyword
    c_array_push(token_array, token);

    token = c_compiler_preprocessor_next_token_with_array(compiler, src_array, overflow_use_token_array);
    // check if theres a name for this structure
    if (token->type == C_COMPILER_TOKEN_TYPE_IDENTIFIER) {
        td->structure.sname = token->s_val;
        c_array_push(token_array, token);
        token = c_compiler_preprocessor_peek_next_token_with_c_array_no_increment(compiler, src_array, overflow_use_token_array);
        if (token->type == C_COMPILER_TOKEN_TYPE_IDENTIFIER)  {
            c_array_push(token_array, token);
            return;
        }
    }

    // typedef stucture with body.
    while (token) {
        if (c_compiler_token_is_symbol(token, '{')) {
            // structure typedef
            td->type = C_COMPILER_TYPEDEF_STRUCTURE;
            c_array_push(token_array, token);
            c_compiler_preprocessor_handle_typedef_body_for_brackets(compiler, token_array, src_array, overflow_use_token_array);
            token = c_compiler_preprocessor_next_token_with_array(compiler, src_array, overflow_use_token_array);
            continue;
        }

        if (c_compiler_token_is_symbol(token, ';')) {
            break;
        }

        c_compiler_preprocessor_token_array_push_src_resolve_definition(compiler, src_array, token_array, token);
        token = c_compiler_preprocessor_next_token_with_array(compiler, src_array, overflow_use_token_array);
    }
}

void c_compiler_preprocessor_token_push_semicolon(c_compiler_process_t *compiler) {
    c_compiler_token_t t1 = {0};
    t1.type = C_COMPILER_TOKEN_TYPE_SYMBOL;
    t1.c_val = ';';
    c_array_push(compiler->tokens, &t1);
}

void c_compiler_preprocessor_token_array_push_src_resolve_definitions(c_compiler_process_t *compiler, c_array_t *src_array, c_array_t *dst_array) {
    c_assert(src_array != compiler->tokens);
    c_array_set_peek_pointer(src_array, 0);
    c_compiler_token_t *token = c_array_peek(src_array);
    while (token) {
        c_compiler_preprocessor_token_array_push_src_resolve_definition(compiler, src_array, dst_array, token);
        token = c_array_peek(src_array);
    }
}

s32 c_compiler_preprocessor_macro_function_push_something_definition(c_compiler_process_t *compiler, c_compiler_preprocessor_definition_t *definition, c_compiler_preprocessor_function_arguments_t *arguments, c_compiler_token_t *arg_token, c_array_t *definition_token_array, c_array_t *value_array_target) {
    if (arg_token->type != C_COMPILER_TOKEN_TYPE_IDENTIFIER) {
        return -1;
    }

    const char *arg_name = arg_token->s_val;
    s32 res = c_compiler_preprocessor_macro_function_push_argument(compiler, definition, arguments, arg_name, definition_token_array, value_array_target);
    if (res != -1) {
        return 0;
    }

    c_compiler_preprocessor_definition_t *arg_definition = c_compiler_preprocessor_get_definition(compiler->preprocessor, arg_name);
    if (arg_definition) {
        c_compiler_preprocessor_token_array_push_src_resolve_definitions(compiler, c_compiler_preprocessor_definition_value(arg_definition), compiler->tokens);
        return 0;
    }

    return -1;
}

void c_compiler_preprocessor_handle_concat_part(c_compiler_process_t *compiler, c_compiler_preprocessor_definition_t *definition, c_compiler_preprocessor_function_arguments_t *arguments, c_compiler_token_t *token, c_array_t *definition_token_array, c_array_t *value_array_target) {
    c_compiler_preprocessor_macro_function_push_something(compiler, definition, arguments, token, definition_token_array, value_array_target);
}

void c_compiler_preprocessor_handle_concat_finalize(c_compiler_process_t *compiler, c_array_t *tmp_array, c_array_t *value_array_target) {
    c_array_t *joined_array = c_compiler_tokens_join_array(compiler, tmp_array);
    c_array_insert(value_array_target, joined_array, 0);
}

void c_compiler_preprocessor_handle_concat(c_compiler_process_t *compiler, c_compiler_preprocessor_definition_t *definition, c_compiler_preprocessor_function_arguments_t *arguments, c_compiler_token_t *arg_token, c_array_t *definition_token_array, c_array_t *value_array_target) {
    // skip '#'
    c_array_peek(definition_token_array);
    c_array_peek(definition_token_array);

    c_compiler_token_t *right_token = c_array_peek(definition_token_array);
    if (!right_token) {
        c_compiler_error(compiler, "No right operand provided for concat preprocessor operator ##");
    }

    c_array_t *tmp_array = c_array_create(sizeof(c_compiler_token_t));
    c_compiler_preprocessor_handle_concat_part(compiler, definition, arguments, arg_token, definition_token_array, tmp_array);
    c_compiler_preprocessor_handle_concat_part(compiler, definition, arguments, right_token, definition_token_array, tmp_array);
    c_compiler_preprocessor_handle_concat_finalize(compiler, tmp_array, value_array_target);
}

static void c_compiler_preprocessor_double_hash(c_array_t *definition_token_array) {
    c_array_restore(definition_token_array);
}

bool c_compiler_preprocessor_is_next_double_hash(c_array_t *definition_token_array) {
    c_array_save(definition_token_array);
    c_compiler_token_t *next_token = c_array_peek(definition_token_array);
    if (!c_compiler_token_is_symbol(next_token, '#')) {
        return false;
    }

    next_token = c_array_peek(definition_token_array);
    if (!c_compiler_token_is_symbol(next_token, '#')) {
        return false;
    }
    
    c_compiler_preprocessor_double_hash(definition_token_array);
    return true;
}

void c_compiler_preprocessor_macro_function_push_something(c_compiler_process_t *compiler, c_compiler_preprocessor_definition_t *definition, c_compiler_preprocessor_function_arguments_t *arguments, c_compiler_token_t *arg_token, c_array_t *definition_token_array, c_array_t *value_array_target) {
    if (c_compiler_preprocessor_is_next_double_hash(definition_token_array)) {
        c_compiler_preprocessor_handle_concat(compiler, definition, arguments, arg_token, definition_token_array, value_array_target);
        return;
    }

    s32 res = c_compiler_preprocessor_macro_function_push_something_definition(compiler, definition, arguments, arg_token, definition_token_array, value_array_target);
    if (res == -1) {
        c_array_push(value_array_target, arg_token);
    }
}

void c_compiler_preprocessor_handle_function_argument_to_string(c_compiler_process_t *compiler, c_array_t *src_array, c_array_t *value_array_target, c_compiler_preprocessor_definition_t *definition, c_compiler_preprocessor_function_arguments_t *arguments) {
    c_compiler_token_t *next_token = c_array_peek(src_array);
    if (!next_token || next_token->type != C_COMPILER_TOKEN_TYPE_IDENTIFIER) {
        c_compiler_error(compiler, "macro function argument was provided to convert to a string");
    }

    s32 argument_index = c_compiler_preprocessor_definition_argument_exists(definition, next_token->s_val);
    if (argument_index < 0) {
        c_compiler_error(compiler, "unexpected macro function argument %s", next_token->s_val);
    }

    c_compiler_preprocessor_function_argument_t *argument = c_compiler_preprocessor_function_argument_at(arguments, argument_index);
    if (!argument) {
        c_compiler_error(compiler, "argument exists but failed to pull");
    }

    c_compiler_token_t *first_token_for_argument = c_array_peek_at(argument->tokens, 0);
    // Lets create a string token
    c_compiler_token_t str_token = {0};
    str_token.type = C_COMPILER_TOKEN_TYPE_STRING;
    str_token.s_val = first_token_for_argument->between_arguments;
    c_array_push(value_array_target, &str_token);
}

s32 c_compiler_preprocessor_macro_function_execute(c_compiler_process_t *compiler, const char *function_name, c_compiler_preprocessor_function_arguments_t *arguments, s32 flags) {
    c_compiler_preprocessor_t *preprocessor = compiler->preprocessor;
    c_compiler_preprocessor_definition_t *definition = c_compiler_preprocessor_get_definition(preprocessor, function_name);
    if (!definition) {
        c_compiler_error(compiler, "calling unknown macro function %s", function_name);
    }

    if (!c_compiler_preprocessor_is_macro_function(definition)) {
        c_compiler_error(compiler, "definition %s is not a macro function", function_name);
    }

    if (c_array_count(definition->standard.arguments) != c_compiler_preprocessor_function_arguments_count(arguments) && definition->type != C_COMPILER_PREPROCESSOR_DEFINITION_NATIVE_CALLBACK) {
        c_compiler_error(compiler, "too many arguments to function %s", function_name);
    }

    c_array_t *value_array_target = c_array_create(sizeof(c_compiler_token_t));
    c_array_t *definition_token_array = c_compiler_preprocessor_definition_value_with_arguments(definition, arguments);
    c_array_set_peek_pointer(definition_token_array, 0);
    c_compiler_token_t *token = c_array_peek(definition_token_array);
    while (token) {
        if (c_compiler_token_is_symbol(token, '#')) {
            c_compiler_preprocessor_handle_function_argument_to_string(compiler, definition_token_array, value_array_target, definition, arguments);
            token = c_array_peek(definition_token_array);
            continue;
        }
        c_compiler_preprocessor_macro_function_push_something(compiler, definition, arguments, token, definition_token_array, value_array_target);
        token = c_array_peek(definition_token_array);
    }

    if (flags & C_COMPILER_PREPROCESSOR_FLAG_EVALUATE_NODE) {
        return c_compiler_preprocessor_parse_evaluate(compiler, value_array_target);
    }

    c_compiler_preprocessor_token_array_push_src(compiler, value_array_target);
    return 0;
}

s32 c_compiler_preprocessor_evaluate_function_call(c_compiler_process_t *compiler, c_compiler_preprocessor_node_t *node) {
    const char *macro_func_name = node->exp.left->s_val;
    c_compiler_preprocessor_node_t *call_arguments = node->exp.right->parenthesis.exp;
    c_compiler_preprocessor_function_arguments_t *arguments = c_compiler_preprocessor_function_arguments_create();

    // eval preprocessor arguments
    c_compiler_preprocessor_evaluate_function_call_arguments(compiler, call_arguments, arguments);
    return c_compiler_preprocessor_macro_function_execute(compiler, macro_func_name, arguments, C_COMPILER_PREPROCESSOR_FLAG_EVALUATE_NODE);
}

s32 c_compiler_preprocessor_evaluate_exp(c_compiler_process_t *compiler, c_compiler_preprocessor_node_t *node) {
    if (c_compiler_preprocessor_exp_is_macro_function_call(node)) {
        return c_compiler_preprocessor_evaluate_function_call(compiler, node);
    }

    long left_operand = c_compiler_preprocessor_evaluate(compiler, node->exp.left);
    if (node->exp.right->type == C_COMPILER_PREPROCESSOR_TENARY_NODE) {
        if (left_operand) {
            return c_compiler_preprocessor_evaluate(compiler, node->exp.right->tenary.true_node);
        } else {
            return c_compiler_preprocessor_evaluate(compiler, node->exp.right->tenary.false_node);
        }
    }

    long right_operand = c_compiler_preprocessor_evaluate(compiler, node->exp.right);
    return c_compiler_preprocessor_arithmetic(compiler, left_operand, right_operand, node->exp.op);
}

s32 c_compiler_preprocessor_evaluate_unary(c_compiler_process_t *compiler, c_compiler_preprocessor_node_t *node) {
    s32 res = 0;
    const char *op = node->unary_node.op;
    c_compiler_preprocessor_node_t *right_operand = node->unary_node.operand_node;
    if (C_COMPILER_STRING_EQUAL(op, "!")) {
        res = !c_compiler_preprocessor_evaluate(compiler, right_operand);
    } else if (C_COMPILER_STRING_EQUAL(op, "~")) {
        res = ~c_compiler_preprocessor_evaluate(compiler, right_operand);
    } else if (C_COMPILER_STRING_EQUAL(op, "-")) {
        res = -c_compiler_preprocessor_evaluate(compiler, right_operand);
    } else {
        c_compiler_error(compiler, "The operator is not supported");
    }
    return res;
}

s32 c_compiler_preprocessor_evaluate_parentheses(c_compiler_process_t *compiler, c_compiler_preprocessor_node_t *node) {
    return c_compiler_preprocessor_evaluate(compiler, node->parenthesis.exp);
}

const char *c_compiler_preprocessor_pull_string_from(c_compiler_preprocessor_node_t *root_node) {
    const char *result = NULL;
    switch (root_node->type) {
        case C_COMPILER_PREPROCESSOR_PARENTHESES_NODE: {
            result = c_compiler_preprocessor_pull_string_from(root_node->parenthesis.exp);
        } break;
        case C_COMPILER_PREPROCESSOR_KEYWORD_NODE:
        case C_COMPILER_PREPROCESSOR_IDENTIFIER_NODE: {
            result = root_node->s_val;
        } break;
        case C_COMPILER_PREPROCESSOR_EXPRESSION_NODE: {
            result = c_compiler_preprocessor_pull_string_from(root_node->exp.left);
        } break;
    }
    return result;
}

const char *c_compiler_preprocessor_pull_defined_value(c_compiler_process_t *compiler, c_compiler_preprocessor_node_t *joined_node) {
    const char *val = c_compiler_preprocessor_pull_string_from(joined_node->joined.right);
    if (!val) {
        c_compiler_error(compiler, "Expecting an identifier node for defined keyword right operand");
    }
    return val;
}

s32 c_compiler_preprocessor_evaluate_joined_node_defined(c_compiler_process_t *compiler, c_compiler_preprocessor_node_t *node) {
    const char *right_val = c_compiler_preprocessor_pull_defined_value(compiler, node);
    return c_compiler_preprocessor_get_definition(compiler->preprocessor, right_val) != NULL;
}

s32 c_compiler_preprocessor_evaluate_joined_node(c_compiler_process_t *compiler, c_compiler_preprocessor_node_t *node) {
    if (node->joined.left->type != C_COMPILER_PREPROCESSOR_KEYWORD_NODE) {
        return 0;
    }
    s32 res = 0;
    if (C_COMPILER_STRING_EQUAL(node->joined.left->s_val, "defined")) {
        res = c_compiler_preprocessor_evaluate_joined_node_defined(compiler, node);
    }
    return res;
}

s32 c_compiler_preprocessor_evaluate(c_compiler_process_t *compiler, c_compiler_preprocessor_node_t *root_node)
{
    c_compiler_preprocessor_node_t *current = root_node;
    s32 result = 0;
    switch (current->type) {
        case C_COMPILER_PREPROCESSOR_NUMBER_NODE: {
            result = c_compiler_preprocessor_evaluate_number(current);
        } break;
        case C_COMPILER_PREPROCESSOR_IDENTIFIER_NODE: {
            result = c_compiler_preprocessor_evaluate_identifier(compiler, current);
        } break;
        case C_COMPILER_PREPROCESSOR_UNARY_NODE: {
            result = c_compiler_preprocessor_evaluate_unary(compiler, current);
        } break;
        case C_COMPILER_PREPROCESSOR_EXPRESSION_NODE: {
            result = c_compiler_preprocessor_evaluate_exp(compiler, current);
        } break;
        case C_COMPILER_PREPROCESSOR_PARENTHESES_NODE: {
            result = c_compiler_preprocessor_evaluate_parentheses(compiler, current);
        } break;
        case C_COMPILER_PREPROCESSOR_JOINED_NODE: {
            result = c_compiler_preprocessor_evaluate_joined_node(compiler, current);
        } break;
    }
    return result;
}

s32 c_compiler_preprocessor_parse_evaluate(c_compiler_process_t *compiler, c_array_t *token_array) {
    c_array_t *node_array = c_array_create(sizeof(c_compiler_preprocessor_node_t *));
    struct expressionable *expressionable = c_compiler_expressionable_create(&c_compiler_preprocessor_expressionable_config, token_array, node_array, 0);
    c_compiler_expressionable_parse(expressionable);
    c_compiler_preprocessor_node_t *root_node = c_compiler_expressionable_node_pop(expressionable);
    return c_compiler_preprocessor_evaluate(compiler, root_node);
}

void c_compiler_preprocessor_handle_if_token(c_compiler_process_t *compiler) {
    s32 result = c_compiler_preprocessor_parse_evaluate(compiler, compiler->token_original);
    c_compiler_preprocessor_read_to_end_if(compiler, result > 0);
}

void c_compiler_preprocessor_handle_ifdef_token(c_compiler_process_t *compiler) {
    c_compiler_token_t *condition_token = c_compiler_preprocessor_next_token(compiler);
    if (!condition_token) {
        c_compiler_error(compiler, "no condition token was provided.\n");
    }

    c_compiler_preprocessor_definition_t *definition = c_compiler_preprocessor_get_definition(compiler->preprocessor, condition_token->s_val);

    // body of the ifdef
    c_compiler_preprocessor_read_to_end_if(compiler, definition != NULL);
}

void c_compiler_preprocessor_handle_ifndef_token(c_compiler_process_t *compiler) {
    c_compiler_token_t *condition_token = c_compiler_preprocessor_next_token(compiler);
    if (!condition_token) {
        c_compiler_error(compiler, "no condition token was provided\n");
    }
    c_compiler_preprocessor_definition_t *definition = c_compiler_preprocessor_get_definition(compiler->preprocessor, condition_token->s_val);
    c_compiler_preprocessor_read_to_end_if(compiler, definition == NULL);
}

c_compiler_token_t* c_compiler_preprocessor_next_token_skip_nl(c_compiler_process_t* compiler) {
    c_compiler_token_t* token = c_compiler_preprocessor_next_token(compiler);
    while(token && token->type == C_COMPILER_TOKEN_TYPE_NEWLINE) {
        token = c_compiler_preprocessor_next_token(compiler);
    }
    return token;
}

void c_compiler_preprocessor_handle_include_token(c_compiler_process_t* compiler) {
    c_compiler_token_t* file_path_token = c_compiler_preprocessor_next_token_skip_nl(compiler);
    if (!file_path_token) {
        c_compiler_error(compiler, "no file path for include");
    }

    c_compiler_process_t* new_compile_process = c_compiler_compile_include(file_path_token->s_val, compiler);
    if (!new_compile_process) {
        C_COMPILER_PREPROCESSOR_STATIC_INCLUDE_HANDLER_POST_CREATION handler = c_compiler_preprocessor_static_include_handler_for(file_path_token->s_val);
        if (handler) {
            c_compiler_preprocessor_create_static_include(compiler->preprocessor, file_path_token->s_val, handler);
            return;
        }
        c_compiler_error(compiler, "file %s does not exist unable to include", file_path_token->s_val);
    }

    c_compiler_preprocessor_token_array_push_src(compiler, new_compile_process->tokens);
}

s32 c_compiler_preprocessor_handle_hashtag_token(c_compiler_process_t *compiler, c_compiler_token_t *token) {
    bool is_preprocessed = false;
    c_compiler_token_t *next_token = c_compiler_preprocessor_next_token(compiler);
    if (c_compiler_preprocessor_token_is_define(next_token)) {
        // definition token
        c_compiler_preprocessor_handle_definition_token(compiler);
        is_preprocessed = true;
    } else if (c_compiler_preprocessor_token_is_undef(next_token)) {
        c_compiler_preprocessor_handle_undef_token(compiler);
        is_preprocessed = true;
    } else if (c_compiler_preprocessor_token_is_warning(next_token)) {
        c_compiler_preprocessor_handle_warning_token(compiler);
        is_preprocessed = true;
    } else if (c_compiler_preprocessor_token_is_error(next_token)) {
        c_compiler_preprocessor_handle_error_token(compiler);
        is_preprocessed = true;
    } else if (c_compiler_preprocessor_token_is_if(next_token)) {
        c_compiler_preprocessor_handle_if_token(compiler);
        is_preprocessed = true;
    } else if (c_compiler_preprocessor_token_is_ifdef(next_token)) {
        c_compiler_preprocessor_handle_ifdef_token(compiler);
        is_preprocessed = true;
    } else if (c_compiler_preprocessor_token_is_ifndef(next_token)) {
        c_compiler_preprocessor_handle_ifndef_token(compiler);
        is_preprocessed = true;
    } else if(c_compiler_preprocessor_token_is_include(next_token)) {
        c_compiler_preprocessor_handle_include_token(compiler);
        is_preprocessed = true;
    }
    return is_preprocessed;
}

void c_compiler_preprocessor_handle_symbol(c_compiler_process_t *compiler, c_compiler_token_t *token) {
    s32 is_preprocessed = false;
    if (token->c_val == '#') {
        is_preprocessed = c_compiler_preprocessor_handle_hashtag_token(compiler, token);
    }
    if (!is_preprocessed) {
        c_compiler_preprocessor_token_push_dst(compiler, token);
    }
}

c_compiler_token_t *c_compiler_preprocessor_handle_identifier_macro_call_argument_parse_parentheses(c_compiler_process_t *compiler, c_array_t *src_array, c_array_t *value_array, c_compiler_preprocessor_function_arguments_t *arguments, c_compiler_token_t *left_bracket_token) {
    // left bracket token to the stack
    c_array_push(value_array, left_bracket_token);

    c_compiler_token_t *next_token = c_array_peek(src_array);
    while (next_token && !c_compiler_token_is_symbol(next_token, ')')) {
        if (c_compiler_token_is_operator(next_token, "(")) {
            next_token = c_compiler_preprocessor_handle_identifier_macro_call_argument_parse_parentheses(compiler, src_array, value_array, arguments, next_token);
        }
        c_array_push(value_array, next_token);
        next_token = c_array_peek(src_array);
    }

    if (!next_token) {
        c_compiler_error(compiler, "expecting )");
    }
    c_array_push(value_array, next_token);
    return c_array_peek(src_array);
}

void c_compiler_preprocessor_function_argument_push(c_compiler_preprocessor_function_arguments_t *arguments, c_array_t *value_array) {
    c_compiler_preprocessor_function_argument_t arg = {0};
    arg.tokens = c_array_clone(value_array);
    c_array_push(arguments->arguments, &arg);
}

void c_compiler_preprocessor_handle_identifier_macro_call_argument(c_compiler_preprocessor_function_arguments_t *arguments, c_array_t *token_array) {
    c_compiler_preprocessor_function_argument_push(arguments, token_array);
}

c_compiler_token_t *c_compiler_preprocessor_handle_identifier_macro_call_argument_parse(c_compiler_process_t *compiler, c_array_t *src_array, c_array_t *value_array, c_compiler_preprocessor_function_arguments_t *arguments, c_compiler_token_t *token) {
    if (c_compiler_token_is_operator(token, "(")) {
        return c_compiler_preprocessor_handle_identifier_macro_call_argument_parse_parentheses(compiler, src_array, value_array, arguments, token);
    }
    if (c_compiler_token_is_symbol(token, ')')) {
        // done with call argument
        c_compiler_preprocessor_handle_identifier_macro_call_argument(arguments, value_array);
        return NULL;
    }

    if (c_compiler_token_is_operator(token, ",")) {
        c_compiler_preprocessor_handle_identifier_macro_call_argument(arguments, value_array);
        // clear the value array
        c_array_clear(value_array);
        token = c_array_peek(src_array);
        return token;
    }

    c_array_push(value_array, token);
    token = c_array_peek(src_array);
    return token;
}

c_compiler_preprocessor_function_arguments_t *c_compiler_preprocessor_handle_identifier_macro_call_arguments(c_compiler_process_t *compiler, c_array_t *src_array) {
    // skip the left bracket
    c_array_peek(src_array);

    c_compiler_preprocessor_function_arguments_t *arguments = c_compiler_preprocessor_function_arguments_create();
    c_compiler_token_t *token = c_array_peek(src_array);
    c_array_t *value_array = c_array_create(sizeof(c_compiler_token_t));
    while (token) {
        token = c_compiler_preprocessor_handle_identifier_macro_call_argument_parse(compiler, src_array, value_array, arguments, token);
    }

    c_array_free(value_array);
    return arguments;
}

s32 c_compiler_preprocessor_handle_identifier_for_token_array(c_compiler_process_t *compiler, c_array_t *src_array, c_array_t *dst_array, c_compiler_token_t *token) {
    c_compiler_preprocessor_definition_t *definition = c_compiler_preprocessor_get_definition(compiler->preprocessor, token->s_val);
    if (!definition) {
        // maybe a variable of some kind - not macro related
        c_compiler_preprocessor_token_push_to_dst(dst_array, token);
        return -1;
    }

    if (definition->type == C_COMPILER_PREPROCESSOR_DEFINITION_TYPEDEF) {
        c_compiler_preprocessor_token_array_push_src_to_dst(compiler, c_compiler_preprocessor_definition_value(definition), dst_array);
        return 0;
    }

    if (c_compiler_token_is_operator(c_array_peek_no_increment(src_array), "(")) {
        c_compiler_preprocessor_function_arguments_t *arguments = c_compiler_preprocessor_handle_identifier_macro_call_arguments(compiler, src_array);
        const char *function_name = token->s_val;
        c_compiler_preprocessor_macro_function_execute(compiler, function_name, arguments, 0);
        return 0;
    }

    c_array_t *definition_val = c_compiler_preprocessor_definition_value(definition);
    c_compiler_preprocessor_token_array_push_src_resolve_definitions(compiler, c_compiler_preprocessor_definition_value(definition), dst_array);
    return 0;
}

s32 c_compiler_preprocessor_handle_identifier(c_compiler_process_t *compiler, c_compiler_token_t *token) {
    return c_compiler_preprocessor_handle_identifier_for_token_array(compiler, compiler->token_original, compiler->tokens, token);
}

void c_compiler_preprocessor_handle_keyword(c_compiler_process_t *compiler, c_compiler_token_t *token) {
    if (c_compiler_preprocessor_token_is_typedef(token)) {
        c_compiler_preprocessor_handle_typedef_token(compiler, compiler->token_original, false);
        return;
    }
    // not a typedef
    c_compiler_preprocessor_token_push_dst(compiler, token);
}

void c_compiler_preprocessor_handle_token(c_compiler_process_t *compiler, c_compiler_token_t *token)
{
    switch (token->type) {
        case C_COMPILER_TOKEN_TYPE_SYMBOL: {
            c_compiler_preprocessor_handle_symbol(compiler, token);
        } break;
        case C_COMPILER_TOKEN_TYPE_KEYWORD: {
            c_compiler_preprocessor_handle_keyword(compiler, token);
        } break;
        case C_COMPILER_TOKEN_TYPE_IDENTIFIER: {
            c_compiler_preprocessor_handle_identifier(compiler, token);
        } break;
        case C_COMPILER_TOKEN_TYPE_NEWLINE: {
        }break;
        default: {
            c_compiler_preprocessor_token_push_dst(compiler, token);
        }
    };
}

void c_compiler_preprocessor_run(c_compiler_process_t *compiler) {
    c_compiler_preprocessor_add_included_file(compiler->preprocessor, compiler->c_file.abs_path);
    c_array_set_peek_pointer(compiler->token_original, 0);
    c_compiler_token_t *token = c_compiler_preprocessor_next_token(compiler);
    while (token) {
        c_compiler_preprocessor_handle_token(compiler, token);
        token = c_compiler_preprocessor_next_token(compiler);
    }
    return 0;
}