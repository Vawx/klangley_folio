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
#include "c_array.h"
#include "c_assert.h"

#include <stdlib.h>

c_array_t *nodes = NULL;
c_array_t *nodes_root = NULL;

extern c_compiler_node_t *parser_current_body = NULL;
extern c_compiler_node_t *parser_current_function = NULL;

void c_compiler_node_set_array(c_array_t *vec, c_array_t *root_vec) {
    nodes = vec;
    nodes_root = root_vec;
}

void c_compiler_node_push(c_compiler_node_t *node) {
    c_array_push(nodes, &node);
}

c_compiler_node_t *c_compiler_node_peek_or_null() {
    return c_array_back_ptr_or_null(nodes);
}

c_compiler_node_t *c_compiler_node_peek() {
    return *(c_compiler_node_t **)(c_array_back(nodes));
}

c_compiler_node_t *c_compiler_node_pop() {
    c_compiler_node_t *last_node = c_array_back_ptr(nodes);
    c_compiler_node_t *last_node_root = c_array_empty(nodes) ? NULL : c_array_back_ptr_or_null(nodes_root);

    c_array_pop(nodes);

    if (last_node == last_node_root) {
        c_array_pop(nodes_root);
    }
    return last_node;
}

boolean c_compiler_node_is_expressionable(c_compiler_node_t *node) {
    return node->type == C_COMPILER_NODE_TYPE_EXPRESSION || node->type == C_COMPILER_NODE_TYPE_EXPRESSION_PARENTHESES || node->type == C_COMPILER_NODE_TYPE_UNARY || node->type == C_COMPILER_NODE_TYPE_IDENTIFIER || node->type == C_COMPILER_NODE_TYPE_NUMBER || node->type == C_COMPILER_NODE_TYPE_STRING;
}

c_compiler_node_t *c_compiler_node_peek_expressionable_or_null() {
    c_compiler_node_t *last_node = c_compiler_node_peek_or_null();
    return c_compiler_node_is_expressionable(last_node) ? last_node : NULL;
}

void c_compiler_make_default_node() {
    c_compiler_node_create(&(c_compiler_node_t){.type=C_COMPILER_NODE_TYPE_STATEMENT_DEFAULT});
}

void c_compiler_make_cast_node(c_compiler_data_type_t *data_type, c_compiler_node_t *operand_node) {
    c_compiler_node_create(&(c_compiler_node_t){.type = C_COMPILER_NODE_TYPE_CAST, .cast.data_type=*data_type, .cast.operand = operand_node});
}

void c_compiler_make_tenary_node(c_compiler_node_t *true_node, c_compiler_node_t *false_node) {
    c_compiler_node_create(&(c_compiler_node_t){.type = C_COMPILER_NODE_TYPE_TENARY, .tenary.true_node = true_node, .tenary.false_node = false_node});
}

void c_compiler_make_case_node(c_compiler_node_t *exp_node) {
    c_compiler_node_create(&(c_compiler_node_t){.type = C_COMPILER_NODE_TYPE_STATEMENT_CASE, .stmt.case_stmt.exp = exp_node});
}

void c_compiler_make_goto_node(c_compiler_node_t *label_node) {
    c_compiler_node_create(&(c_compiler_node_t){.type = C_COMPILER_NODE_TYPE_STATEMENT_GOTO, .stmt.goto_stmt.label = label_node});
}

void c_compiler_make_label_node(c_compiler_node_t *name_node) {
    c_compiler_node_create(&(c_compiler_node_t){.type = C_COMPILER_NODE_TYPE_LABEL, .label.name = name_node});
}

void c_compiler_make_continue_node() {
    c_compiler_node_create(&(c_compiler_node_t){.type = C_COMPILER_NODE_TYPE_STATEMENT_CONTINUE});
}

void c_compiler_make_break_node() {
    c_compiler_node_create(&(c_compiler_node_t){.type = C_COMPILER_NODE_TYPE_STATEMENT_BREAK});
}

void c_compiler_make_exp_node(c_compiler_node_t *left_node, c_compiler_node_t *right_node, const char *op) {
    c_assert(left_node);
    c_assert(right_node);
    c_compiler_node_create(&(c_compiler_node_t){.type = C_COMPILER_NODE_TYPE_EXPRESSION, .exp.left = left_node, .exp.right = right_node, .exp.op = op});
}

void c_compiler_make_exp_parentheses_node(c_compiler_node_t *exp_node) {
    c_compiler_node_create(&(c_compiler_node_t){.type = C_COMPILER_NODE_TYPE_EXPRESSION_PARENTHESES, .parenthesis.exp = exp_node});
}

void c_compiler_make_bracket_node(c_compiler_node_t *node) {
    c_compiler_node_create(&(c_compiler_node_t){.type = C_COMPILER_NODE_TYPE_BRACKET, .bracket.inner = node});
}

void c_compiler_make_body_node(c_array_t *body_vec, s16 size, boolean padded, c_compiler_node_t *largest_var_node) {
    c_compiler_node_create(&(c_compiler_node_t){.type = C_COMPILER_NODE_TYPE_BODY, .body.statements = body_vec, .body.size = size, .body.padded = padded, .body.largest_var_node = largest_var_node});
}

void c_compiler_make_struct_node(const char *name, c_compiler_node_t *body_node) {
    s32 flags = 0;
    if (!body_node) {
        flags |= C_COMPILER_NODE_FLAG_IS_FORWARD_DECLARATION;
    }

    c_compiler_node_create(&(c_compiler_node_t){.type = C_COMPILER_NODE_TYPE_STRUCT, .struct_or_union.body_n = body_node, .struct_or_union.name = name, .flags = flags});
}

void c_compiler_make_union_node(const char *name, c_compiler_node_t *body_node) {
    s32 flags = 0;
    if (!body_node) {
        flags |= C_COMPILER_NODE_FLAG_IS_FORWARD_DECLARATION;
    }
    c_compiler_node_create(&(c_compiler_node_t){.type = C_COMPILER_NODE_TYPE_UNION, .struct_or_union.body_n = body_node, .struct_or_union.name = name, .flags = flags});
}

void c_compiler_make_function_node(c_compiler_data_type_t *ret_type, const char *name, c_array_t *arguments, c_compiler_node_t *body_node) {
    c_compiler_node_t* function_node = c_compiler_node_create(&(c_compiler_node_t){.type = C_COMPILER_NODE_TYPE_FUNCTION, .func.name = name, .func.args.vector = arguments, .func.body_n = body_node, .func.r_type = *ret_type, .func.args.stack_addition = C_COMPILER_DATA_SIZE_DDWORD});
    function_node->func.frame.elements = c_array_create(sizeof(c_compiler_stack_frame_element_t));
}

void c_compiler_make_switch_node(c_compiler_node_t *exp_node, c_compiler_node_t *body_node, c_array_t *cases, boolean has_default_case) {
    c_compiler_node_create(&(c_compiler_node_t){.type = C_COMPILER_NODE_TYPE_STATEMENT_SWITCH, .stmt.switch_stmt.exp = exp_node, .stmt.switch_stmt.body = body_node, .stmt.switch_stmt.cases = cases, .stmt.switch_stmt.has_default_case = has_default_case});
}

void c_compiler_make_do_while_node(c_compiler_node_t *body_node, c_compiler_node_t *exp_node) {
    c_compiler_node_create(&(c_compiler_node_t){.type = C_COMPILER_NODE_TYPE_STATEMENT_DO_WHILE, .stmt.do_while_stmt.body_node = body_node, .stmt.do_while_stmt.exp_node = exp_node});
}

void c_compiler_make_while_node(c_compiler_node_t *exp_node, c_compiler_node_t *body_node) {
    c_compiler_node_create(&(c_compiler_node_t){.type = C_COMPILER_NODE_TYPE_STATEMENT_WHILE, .stmt.while_stmt.exp_node = exp_node, .stmt.while_stmt.body_node = body_node});
}

void c_compiler_make_for_node(c_compiler_node_t *init_node, c_compiler_node_t *cond_node, c_compiler_node_t *loop_node, c_compiler_node_t *body_node) {
    c_compiler_node_create(&(c_compiler_node_t){.type = C_COMPILER_NODE_TYPE_STATEMENT_FOR, .stmt.for_stmt.init_node = init_node, .stmt.for_stmt.cond_node = cond_node, .stmt.for_stmt.loop_node = loop_node, .stmt.for_stmt.body_node = body_node});
}

void c_compiler_make_return_node(c_compiler_node_t *exp_node) {
    c_compiler_node_create(&(c_compiler_node_t){.type = C_COMPILER_NODE_TYPE_STATEMENT_RETURN, .stmt.return_stmt.exp = exp_node});
}

void c_compiler_make_else_node(c_compiler_node_t *body_node) {
    c_compiler_node_create(&(c_compiler_node_t){.type = C_COMPILER_NODE_TYPE_STATEMENT_ELSE, .stmt.else_stmt.body_node = body_node});
}

void c_compiler_make_if_node(c_compiler_node_t *cond_node, c_compiler_node_t *body_node, c_compiler_node_t *next_node) {
    c_compiler_node_create(&(c_compiler_node_t){.type = C_COMPILER_NODE_TYPE_STATEMENT_IF, .stmt.if_stmt.cond_node = cond_node, .stmt.if_stmt.body_node = body_node, .stmt.if_stmt.next = next_node});
}

void c_compiler_make_unary_node(const char* op, c_compiler_node_t* operand_node, s32 flags) {
    c_compiler_node_create(&(c_compiler_node_t){.type=C_COMPILER_NODE_TYPE_UNARY,.unary.op=op, .unary.operand=operand_node, .unary.flags=flags});
}

c_compiler_node_t *node_from_sym(c_compiler_symbol_t *sym) {
    if (sym->type != C_COMPILER_SYMBOL_TYPE_NODE) {
        return NULL;
    }
    return sym->data;
}

c_compiler_node_t *c_compiler_node_from_symbol(c_compiler_process_t *current_process, const char *name) {
    c_compiler_symbol_t *sym = c_compiler_symresolver_get_symbol(current_process, name);
    if (!sym) {
        return NULL;
    }
    return node_from_sym(sym);
}

c_compiler_node_t *c_compiler_struct_node_for_name(c_compiler_process_t *current_process, const char *name) {
    c_compiler_node_t *node = c_compiler_node_from_symbol(current_process, name);
    if(!node) {
        return NULL;
    }
    if(node->type != C_COMPILER_NODE_TYPE_STRUCT) {
        return NULL;
    }
    return node;
}

c_compiler_node_t *c_compiler_union_node_for_name(c_compiler_process_t *current_process, const char *name) {
    c_compiler_node_t *node = c_compiler_node_from_symbol(current_process, name);
    if(!node) { return NULL; }
    if(node->type != C_COMPILER_NODE_TYPE_UNION) { return NULL; }
    return node;
}

c_compiler_node_t *c_compiler_node_create(c_compiler_node_t *_node) {
    c_compiler_node_t *node = malloc(sizeof(c_compiler_node_t));
    memcpy(node, _node, sizeof(c_compiler_node_t));
    node->binded.owner = parser_current_body;
    node->binded.function = parser_current_function;
    c_compiler_node_push(node);
    return node;
}

boolean c_compiler_node_is_struct_or_union(c_compiler_node_t* node) {
    return node->type == C_COMPILER_NODE_TYPE_STRUCT || node->type == C_COMPILER_NODE_TYPE_UNION;
}

boolean c_compiler_node_is_struct_or_union_variable(c_compiler_node_t *node) {
    if (node->type != C_COMPILER_NODE_TYPE_VARIABLE) {
        return c_false;
    }
    return c_compiler_datatype_is_struct_or_union(&node->var.type);
}

c_compiler_node_t *c_compiler_variable_node(c_compiler_node_t *node) {
    c_compiler_node_t *var_node = NULL;
    switch (node->type) {
        case C_COMPILER_NODE_TYPE_VARIABLE: {
            var_node = node;
        } break;
        case C_COMPILER_NODE_TYPE_STRUCT: {
            var_node = node->struct_or_union.var;
        }break;
        case C_COMPILER_NODE_TYPE_UNION: {
            var_node = node->struct_or_union.var;
        }break;
    }
    return var_node;
}

boolean c_compiler_variable_node_is_primitive(c_compiler_node_t *node) {
    c_assert(node->type == C_COMPILER_NODE_TYPE_VARIABLE);
    return c_compiler_datatype_is_primitive(&node->var.type);
}

c_compiler_node_t *c_compiler_variable_node_or_list(c_compiler_node_t *node) {
    if (node->type == C_COMPILER_NODE_TYPE_VARIABLE_LIST){
        return node;
    }
    return c_compiler_variable_node(node);
}

s16 c_compiler_function_node_argument_stack_addition(c_compiler_node_t *node) {
    c_assert(node->type == C_COMPILER_NODE_TYPE_FUNCTION);
    return node->func.args.stack_addition;
}

s16 c_compiler_function_node_stack_size(c_compiler_node_t* node) {
    c_assert(node->type == C_COMPILER_NODE_TYPE_FUNCTION);
    return node->func.stack_size;
}

boolean c_compiler_function_node_is_prototype(c_compiler_node_t* node) {
    return node->func.body_n == NULL;
}

c_array_t* c_compiler_function_node_argument_array(c_compiler_node_t* node) {
    c_assert(node->type == C_COMPILER_NODE_TYPE_FUNCTION);
    return node->func.args.vector;
}

boolean c_compiler_node_is_expression_or_parentheses(c_compiler_node_t *node) {
    return node->type == C_COMPILER_NODE_TYPE_EXPRESSION_PARENTHESES || node->type == C_COMPILER_NODE_TYPE_EXPRESSION;
}

boolean c_compiler_node_is_value_type(c_compiler_node_t *node) {
    return c_compiler_node_is_expression_or_parentheses(node) || node->type == C_COMPILER_NODE_TYPE_IDENTIFIER || node->type == C_COMPILER_NODE_TYPE_NUMBER || node->type == C_COMPILER_NODE_TYPE_UNARY || node->type == C_COMPILER_NODE_TYPE_TENARY || node->type == C_COMPILER_NODE_TYPE_STRING;
}

boolean c_compiler_node_is_expression(c_compiler_node_t *node, const char *op) {
    return node->type == C_COMPILER_NODE_TYPE_EXPRESSION && C_COMPILER_STRING_EQUAL(node->exp.op, op);
}

boolean c_compiler_is_node_assignment(c_compiler_node_t *node) {
    if(node->type != C_COMPILER_NODE_TYPE_EXPRESSION) {
        return c_false;
    }
    return C_COMPILER_STRING_EQUAL(node->exp.op, "=") ||
           C_COMPILER_STRING_EQUAL(node->exp.op, "+=") ||
           C_COMPILER_STRING_EQUAL(node->exp.op, "-=") ||
           C_COMPILER_STRING_EQUAL(node->exp.op, "/=") ||
           C_COMPILER_STRING_EQUAL(node->exp.op, "*=") ||
           C_COMPILER_STRING_EQUAL(node->exp.op, ">>=") ||
           C_COMPILER_STRING_EQUAL(node->exp.op, "<<=");
}

boolean c_compiler_node_valid(c_compiler_node_t* node) {
    return node && node->type != C_COMPILER_NODE_TYPE_BLANK;
}





