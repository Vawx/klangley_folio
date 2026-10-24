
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

// internal
#include "c_compiler.h"
#include "c_compiler_codegen.h"
#include "c_array.h"

// external
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/*
=========================================================
globals
@current_process: current active process
@current_fucntion: current active function node
=========================================================
*/
static c_compiler_process_t *current_process = NULL;
static c_compiler_node_t *current_function = NULL;
static x86_generator_private_t x86_generator = {0};

c_compiler_generator_t x86_codegen = {
    .asm_push       = c_compiler_asm_push,
    .gen_exp        = c_compiler_codegen_gen_exp,
    .end_exp        = c_compiler_codegen_end_exp,
    .entity_address = c_compiler_codegen_entity_address,
    .ret            = c_compiler_asm_push_ins_with_datatype,
    .user_data      = &x86_generator
};

void c_compiler_codegen_response_expect() {
    c_compiler_response_t *res = C_COMPILER_ALLOC(1, sizeof(c_compiler_response_t));
    c_array_push(current_process->generator->responses, &res);
}

c_compiler_response_data_t *c_compiler_codegen_response_data(c_compiler_response_t *response) {
    return &response->data;
}

c_compiler_response_t *c_compiler_codegen_response_pull() {
    c_compiler_response_t *res = c_array_back_ptr_or_null(current_process->generator->responses);
    if (res) {
        c_array_pop(current_process->generator->responses);
    }
    return res;
}

void c_compiler_codegen_response_acknowledge(c_compiler_response_t *response_in) {
    c_compiler_response_t *res = c_array_back_ptr_or_null(current_process->generator->responses);
    if (res) {
        res->flags |= response_in->flags;
        if (response_in->data.resolved_entity) {
            res->data.resolved_entity = response_in->data.resolved_entity;
        }
        res->flags |= C_COMPILER_RESPONSE_FLAG_ACKNOWLEDGED;
    }
}

boolean c_compiler_codegen_response_acknowledged(c_compiler_response_t *res) {
    return res && res->flags && C_COMPILER_RESPONSE_FLAG_ACKNOWLEDGED;
}

boolean c_compiler_codegen_response_has_entity(c_compiler_response_t *res) {
    return c_compiler_codegen_response_acknowledged(res) && res->flags & C_COMPILER_RESPONSE_FLAG_RESOLVED_ENTITY && res->data.resolved_entity;
}


c_compiler_history_t *c_compiler_history_begin(s32 flags) {
    c_compiler_history_t *history = C_COMPILER_ALLOC(1, sizeof(c_compiler_history_t));
    history->flags = flags;
    return history;
}

static c_compiler_history_t *c_compiler_history_down(c_compiler_history_t *history, s32 flags) {
    c_compiler_history_t *new_history = C_COMPILER_ALLOC(1, sizeof(c_compiler_history_t));
    memcpy(new_history, history, sizeof(c_compiler_history_t));
    new_history->flags = flags;
    return new_history;
}


void c_compiler_codegen_new_scope(s32 flags) {
    c_compiler_resolver_default_new_scope(current_process->resolver, flags);
}

void c_compiler_codegen_finish_scope() {
    c_compiler_resolver_default_finish_scope(current_process->resolver);
}

c_compiler_node_t *c_compiler_codegen_node_next() {
    return c_array_peek_ptr(current_process->node_tree);
}

c_compiler_resolver_default_entity_data_t *codegen_entity_private(c_compiler_resolver_entity_t *entity) {
    return c_compiler_resolver_default_entity_private(entity);
}

void c_compiler_codegen_entity_address(c_compiler_generator_t *generator, c_compiler_resolver_entity_t *entity, c_compiler_generator_entity_address_t *address_out) {
    c_compiler_resolver_default_entity_data_t *data = codegen_entity_private(entity);
    address_out->address = data->address;
    address_out->base_address = data->base_address;
    address_out->is_stack = data->flags & C_COMPILER_RESOLVER_DEFAULT_ENTITY_FLAG_IS_LOCAL_STACK;
    address_out->offset = data->offset;
}

void c_compiler_asm_push_args(const char *ins, va_list args) {
    va_list args2;
    va_copy(args2, args);
    vfprintf(stdout, ins, args);
    fprintf(stdout, "\n");
    if (current_process->o_file) {
        vfprintf(current_process->o_file, ins, args2);
        fprintf(current_process->o_file, "\n");
    }
}

void c_compiler_asm_push(const char *ins, ...) {
    va_list args;
    va_start(args, ins);
    c_compiler_asm_push_args(ins, args);
    va_end(args);
}

void c_compiler_asm_push_ins_with_datatype(c_compiler_data_type_t *data_type, const char* fmt, ...) {
    char tmp_buf[200];
    sprintf(tmp_buf, "push %s", fmt);
    va_list args;
    va_start(args, fmt);
    c_compiler_asm_push_args(tmp_buf, args);
    va_end(args);

    c_assert(current_function != NULL);
    c_compiler_stackframe_push(current_function, &(c_compiler_stack_frame_element_t){.type = C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, .name="result_value", .flags=C_COMPILER_STACK_FRAME_ELEMENT_FLAG_HAS_DATATYPE, .data.data_type = *data_type});
}

void c_compiler_asm_push_no_nl(const char *ins, ...) {
    va_list args;
    va_start(args, ins);
    vfprintf(stdout, ins, args);
    va_end(args);

    if (current_process->o_file) {
        va_list args;
        va_start(args, ins);
        vfprintf(current_process->o_file, ins, args);
        va_end(args);
    }
}

void c_compiler_asm_push_ins_push(const char *fmt, s32 stack_entity_type, const char *stack_entity_name, ...) {
    char tmp_buf[200];
    sprintf(tmp_buf, "push %s", fmt);
    va_list args;
    va_start(args, stack_entity_name);
    c_compiler_asm_push_args(tmp_buf, args);
    va_end(args);

    c_assert(current_function != NULL);
    c_compiler_stackframe_push(current_function, &(c_compiler_stack_frame_element_t){.type = stack_entity_type, .name = stack_entity_name});
}

void c_compiler_asm_push_ins_push_with_flags(const char *fmt, s32 stack_entity_type, const char *stack_entity_name, s32 flags, ...) {
    char tmp_buf[200];
    sprintf(tmp_buf, "push %s", fmt);
    va_list args;
    va_start(args, flags);
    c_compiler_asm_push_args(tmp_buf, args);
    va_end(args);
    c_assert(current_function);
    c_compiler_stackframe_push(current_function, &(c_compiler_stack_frame_element_t){.flags = flags, .type = stack_entity_type, .name = stack_entity_name});
}

s32 c_compiler_asm_push_ins_pop(const char *fmt, s32 expecting_stack_entity_type, const char *expecting_stack_entity_name, ...) {
    char tmp_buf[200];
    sprintf(tmp_buf, "pop %s", fmt);
    va_list args;
    va_start(args, expecting_stack_entity_name);
    c_compiler_asm_push_args(tmp_buf, args);
    va_end(args);

    c_assert(current_function);
    c_compiler_stack_frame_element_t *element = c_compiler_stackframe_back(current_function);
    s32 flags = element->flags;
    c_compiler_stackframe_pop_expecting(current_function, expecting_stack_entity_type, expecting_stack_entity_name);
    return flags;
}

void c_compiler_asm_push_ins_push_with_data(const char *fmt, s32 stack_entity_type, const char *stack_entity_name, s32 flags, c_compiler_stack_frame_data_t *data, ...) {
    char tmp_buf[200];
    sprintf(tmp_buf, "push %s", fmt);
    va_list args;
    va_start(args, data);
    c_compiler_asm_push_args(tmp_buf, args);
    va_end(args);

    flags |= C_COMPILER_STACK_FRAME_ELEMENT_FLAG_HAS_DATATYPE;
    c_assert(current_function);
    c_compiler_stackframe_push(current_function, &(c_compiler_stack_frame_element_t){.type = stack_entity_type, .name = stack_entity_name, .flags = flags, .data = *data});
}

void c_compiler_asm_push_ebp() {
    c_compiler_asm_push_ins_push("ebp", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_SAVED_BP, "function_entry_saved_ebp");
}

void c_compiler_asm_pop_ebp() {
    c_compiler_asm_push_ins_pop("ebp", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_SAVED_BP, "function_entry_saved_ebp");
}

s32 c_compiler_asm_push_ins_pop_or_ignore(const char *fmt, s32 expecting_stack_entity_type, const char *expecting_stack_entity_name, ...) {
    if (!c_compiler_stackframe_back_expect(current_function, expecting_stack_entity_type, expecting_stack_entity_name)) {
        return C_COMPILER_STACK_FRAME_ELEMENT_FLAG_ELEMENT_NOT_FOUND;
    }

    char tmp_buf[200];
    sprintf(tmp_buf, "pop %s", fmt);
    va_list args;
    va_start(args, expecting_stack_entity_name);
    c_compiler_asm_push_args(tmp_buf, args);
    va_end(args);

    c_compiler_stack_frame_element_t *element = c_compiler_stackframe_back(current_function);
    s32 flags = element->flags;
    c_compiler_stackframe_pop_expecting(current_function, expecting_stack_entity_type, expecting_stack_entity_name);
    return flags;
}

void c_compiler_codegen_data_section_add(const char *data, ...) {
    va_list args;
    va_start(args, data);
    char* new_data= malloc(256);
    vsprintf(new_data, data, args);
    c_array_push(current_process->generator->custom_data_section, &new_data);
}

void c_compiler_codegen_stack_add_no_compile_time_stack_frame_restore(s16 stack_size) {
    if (stack_size != 0) {
        c_compiler_asm_push("add esp, %lld", stack_size);
    }
}

void c_compiler_asm_pop_ebp_no_stack_frame_restore() {
    c_compiler_asm_push("pop ebp");
}

void c_compiler_codegen_stack_sub_with_name(s16 stack_size, const char *name) {
    if (stack_size != 0) {
        c_compiler_stackframe_sub(current_function, C_COMPILER_STACK_FRAME_ELEMENT_TYPE_UNKNOWN, name, stack_size);
        c_compiler_asm_push("sub esp, %lld", stack_size);
    }
}

void c_compiler_codegen_stack_sub(s16 stack_size) {
    c_compiler_codegen_stack_sub_with_name(stack_size, "literal_stack_change");
}

void c_compiler_codegen_stack_add_with_name(s16 stack_size, const char *name) {
    if (stack_size != 0) {
        c_compiler_stackframe_add(current_function, C_COMPILER_STACK_FRAME_ELEMENT_TYPE_UNKNOWN, name, stack_size);
        c_compiler_asm_push("add esp, %lld", stack_size);
    }
}

void c_compiler_codegen_stack_add(s16 stack_size) {
    c_compiler_codegen_stack_add_with_name(stack_size, "literal_stack_change");
}

c_compiler_resolver_entity_t *c_compiler_codegen_new_scope_entity(c_compiler_node_t *var_node, s32 offset, s32 flags) {
    return c_compiler_resolver_default_new_scope_entity(current_process->resolver, var_node, offset, flags);
}

const char *c_compiler_codegen_get_label_for_string(const char *str) {
    const char *result = NULL;
    c_compiler_code_generator_t *generator = current_process->generator;
    c_array_set_peek_pointer(generator->string_table, 0);
    c_compiler_string_table_element_t *current = c_array_peek_ptr(generator->string_table);
    while (current) {
        if (C_COMPILER_STRING_EQUAL(current->str, str)) {
            result = current->label;
            break;
        }
        current = c_array_peek_ptr(generator->string_table);
    }
    return result;
}

const char *c_compiler_codegen_register_string(const char *str) {
    const char *label = c_compiler_codegen_get_label_for_string(str);
    if (label)  {
        // string is registered, return the label to the string memory
        return label;
    }

    c_compiler_string_table_element_t *str_elem = C_COMPILER_ALLOC(1, sizeof(c_compiler_string_table_element_t));
    s32 label_id = c_compiler_codegen_label_count();
    sprintf((char *)str_elem->label, "str_%i", label_id);
    str_elem->str = str;
    c_array_push(current_process->generator->string_table, &str_elem);
    return str_elem->label;
}

c_compiler_code_generator_t *c_compiler_code_generator_new(c_compiler_process_t*process) {
    c_compiler_code_generator_t *generator = C_COMPILER_ALLOC(1, sizeof(c_compiler_code_generator_t));
    generator->string_table = c_array_create(sizeof(c_compiler_string_table_element_t *));
    generator->entry_points = c_array_create(sizeof(c_compiler_code_gen_point_t *));
    generator->exit_points = c_array_create(sizeof(c_compiler_code_gen_point_t *));
    generator->responses = c_array_create(sizeof(c_compiler_response_t *));
    generator->switch_stmt.switches = c_array_create(sizeof(s32));
    generator->custom_data_section = c_array_create(sizeof(const char*));
    return generator;
}

void c_compiler_codegen_register_exit_point(s32 exit_point_id) {
    c_compiler_code_generator_t *gen = current_process->generator;
    c_compiler_code_gen_point_t *exit_point = C_COMPILER_ALLOC(1, sizeof(c_compiler_code_gen_point_t));
    exit_point->id = exit_point_id;
    c_array_push(gen->exit_points, &exit_point);
}

c_compiler_code_gen_point_t *c_compiler_codegen_current_exit_point() {
    c_compiler_code_generator_t *gen = current_process->generator;
    return c_array_back_ptr_or_null(gen->exit_points);
}

s32 c_compiler_codegen_label_count() {
    static s32 count = 0;
    count++;
    return count;
}

void c_compiler_codegen_begin_exit_point() {
    s32 exit_point_id = c_compiler_codegen_label_count();
    c_compiler_codegen_register_exit_point(exit_point_id);
}

void c_compiler_codegen_end_exit_point() {
    c_compiler_code_generator_t *gen = current_process->generator;
    c_compiler_code_gen_point_t *exit_point = c_compiler_codegen_current_exit_point();
    c_assert(exit_point);
    c_compiler_asm_push(".exit_point_%i:", exit_point->id);
    free(exit_point);
    c_array_pop(gen->exit_points);
}

void c_compiler_codegen_goto_exit_point(c_compiler_node_t *node) {
    c_compiler_code_generator_t *gen = current_process->generator;
    c_compiler_code_gen_point_t *exit_point = c_compiler_codegen_current_exit_point();
    c_compiler_asm_push("jmp .exit_point_%i", exit_point->id);
}

void c_compiler_codegen_goto_exit_point_maintain_stack(c_compiler_node_t *node)
{
    c_compiler_code_generator_t *gen = current_process->generator;
    c_compiler_code_gen_point_t *exit_point = c_compiler_codegen_current_exit_point();
    c_compiler_asm_push("jmp .exit_point_%i", exit_point->id);
}

void c_compiler_codegen_register_entry_point(s32 entry_point_id) {
    c_compiler_code_generator_t *gen = current_process->generator;
    c_compiler_code_gen_point_t *entry_point = C_COMPILER_ALLOC(1, sizeof(c_compiler_code_gen_point_t));
    entry_point->id = entry_point_id;
    c_array_push(gen->entry_points, &entry_point);
}

c_compiler_code_gen_point_t *c_compiler_codegen_current_entry_point() {
    c_compiler_code_generator_t *gen = current_process->generator;
    return c_array_back_ptr_or_null(gen->entry_points);
}

void c_compiler_codegen_begin_entry_point() {
    s32 entry_point_id = c_compiler_codegen_label_count();
    c_compiler_codegen_register_entry_point(entry_point_id);
    c_compiler_asm_push(".entry_point_%i:", entry_point_id);
}

void c_compiler_codegen_end_entry_point() {
    c_compiler_code_generator_t *gen = current_process->generator;
    c_compiler_code_gen_point_t *entry_point = c_compiler_codegen_current_entry_point();
    c_assert(entry_point);
    free(entry_point);
    c_array_pop(gen->entry_points);
}

void c_compiler_codegen_goto_entry_point(c_compiler_node_t *current_node) {
    c_compiler_code_generator_t *gen = current_process->generator;
    c_compiler_code_gen_point_t *entry_point = c_compiler_codegen_current_entry_point();
    c_compiler_asm_push("jmp .entry_point_%i", entry_point->id);
}

void c_compiler_codegen_begin_entry_exit_point() {
    c_compiler_codegen_begin_entry_point();
    c_compiler_codegen_begin_exit_point();
}

void c_compiler_codegen_end_entry_exit_point() {
    c_compiler_codegen_end_entry_point();
    c_compiler_codegen_end_exit_point();
}

void c_compiler_codegen_begin_switch_statement() {
    c_compiler_code_generator_t *generator = current_process->generator;
    c_compiler_code_gen_switch_statement_t *switch_stmt_data = &generator->switch_stmt;
    c_array_push(switch_stmt_data->switches, &switch_stmt_data->current_id);
    memset(&switch_stmt_data->current_id, 0, sizeof(s32));
    s32 switch_stmt_id = c_compiler_codegen_label_count();
    c_compiler_asm_push(".switch_stmt_%i:", switch_stmt_id);
    switch_stmt_data->current_id = switch_stmt_id;
}

void c_compiler_codegen_end_switch_statement() {
    c_compiler_code_generator_t *generator = current_process->generator;
    c_compiler_code_gen_switch_statement_t *switch_stmt_data = &generator->switch_stmt;
    c_compiler_asm_push(".switch_stmt_%i_end:", switch_stmt_data->current_id);
    // Lets restore the older switch statement
    memcpy(&switch_stmt_data->current_id, c_array_back(switch_stmt_data->switches), sizeof(s32));
    c_array_pop(switch_stmt_data->switches);
}

s32 c_compiler_codegen_switch_id() {
    c_compiler_code_generator_t *generator = current_process->generator;
    c_compiler_code_gen_switch_statement_t *switch_stmt_data = &generator->switch_stmt;
    return switch_stmt_data->current_id;
}

void c_compiler_codegen_begin_case_statement(s32 index) {
    c_compiler_code_generator_t *generator = current_process->generator;
    c_compiler_code_gen_switch_statement_t *switch_stmt_data = &generator->switch_stmt;
    c_compiler_asm_push(".switch_stmt_%i_case_%i:", switch_stmt_data->current_id, index);
}

void c_compiler_codegen_end_case_statement() { /* nothing */}

static const char *c_compiler_asm_keyword_for_size(s16 size, char *tmp_buf) {
    const char *keyword = NULL;
    switch(size) {
        case C_COMPILER_DATA_SIZE_BYTE: {
            keyword = "db";
        } break;
        case C_COMPILER_DATA_SIZE_WORD: {
            keyword = "dw";
        } break;
        case C_COMPILER_DATA_SIZE_DWORD: {
            keyword = "dd";
        } break;
        case C_COMPILER_DATA_SIZE_DDWORD: {
            keyword = "dq";
        }break;

        default: {
            sprintf(tmp_buf, "times %lu db ", (unsigned long)size);
            return tmp_buf;
        }
    }

    strcpy(tmp_buf, keyword);
    return tmp_buf;
}

void c_compiler_codegen_generate_global_variable_for_primitive(c_compiler_node_t *node) {
    char tmp_buf[256] = {0};
    if (node->var.val != NULL)  {
        if (node->var.val->type == C_COMPILER_NODE_TYPE_STRING) {
            const char *label = c_compiler_codegen_register_string(node->var.val->s_val);
            c_compiler_asm_push("%s: %s %s", node->var.name, c_compiler_asm_keyword_for_size(c_compiler_variable_size(node), tmp_buf), label);
        } else {
            c_compiler_asm_push("%s: %s %lld", node->var.name, c_compiler_asm_keyword_for_size(c_compiler_variable_size(node), tmp_buf), node->var.val->ll_num);
        }
    } else {
        c_compiler_asm_push("%s: %s 0", node->var.name, c_compiler_asm_keyword_for_size(c_compiler_variable_size(node), tmp_buf));
    }
}

void c_compiler_codegen_generate_global_variable_for_struct(c_compiler_node_t *node) {
    if (node->var.val != NULL) {
        c_compiler_error(current_process, "values for structures unsupported");
        return;
    }

    char tmp_buf[256] = {0};
    c_compiler_asm_push("%s: %s 0", node->var.name, c_compiler_asm_keyword_for_size(c_compiler_variable_size(node), tmp_buf));
}

void c_compiler_codegen_generate_global_variable_for_union(c_compiler_node_t *node) {
    if (node->var.val != NULL) {
        c_compiler_error(current_process, "We dont yet support values for unions");
        return;
    }

    char tmp_buf[256] = {0};
    c_compiler_asm_push("%s: %s 0", node->var.name, c_compiler_asm_keyword_for_size(c_compiler_variable_size(node), tmp_buf));
}

void c_compiler_codegen_generate_variable_for_array(c_compiler_node_t *node) {
    if (node->var.val != NULL) {
        c_compiler_error(current_process, "We don't support values for arrays yet");
        return;
    }

    char tmp_buf[256] = {0};
    c_compiler_asm_push("%s: %s 0", node->var.name, c_compiler_asm_keyword_for_size(c_compiler_variable_size(node), tmp_buf));
}

void c_compiler_codegen_generate_global_variable(c_compiler_node_t *node) {
    c_compiler_asm_push("; %s %s", node->var.type.type_str, node->var.name);
    if (node->var.type.flags & C_COMPILER_DATATYPE_FLAG_IS_ARRAY) {
        c_compiler_codegen_generate_variable_for_array(node);
        c_compiler_codegen_new_scope_entity(node, 0, 0);
        return;
    }

    switch (node->var.type.type)  {
        case C_COMPILER_DATA_TYPE_VOID:
        case C_COMPILER_DATA_TYPE_CHAR:
        case C_COMPILER_DATA_TYPE_SHORT:
        case C_COMPILER_DATA_TYPE_INTEGER:
        case C_COMPILER_DATA_TYPE_LONG: {
            c_compiler_codegen_generate_global_variable_for_primitive(node);
        } break;
        case C_COMPILER_DATA_TYPE_STRUCT: {
            c_compiler_codegen_generate_global_variable_for_struct(node);
        } break;
        case C_COMPILER_DATA_TYPE_UNION: {
            c_compiler_codegen_generate_global_variable_for_union(node);
        } break;
        case C_COMPILER_DATA_TYPE_DOUBLE:
        case C_COMPILER_DATA_TYPE_FLOAT: {
            c_compiler_error(current_process, "Doubles and floats are not supported in our subset of C\n");
        } break;
    }

    c_assert(node->type == C_COMPILER_NODE_TYPE_VARIABLE);
    c_compiler_codegen_new_scope_entity(node, 0, 0);
}

void c_compiler_codegen_generate_struct(c_compiler_node_t *node) {
    if (node->flags & C_COMPILER_NODE_FLAG_HAS_VARIABLE_COMBINED) {
        c_compiler_codegen_generate_global_variable(node->struct_or_union.var);
    }
}

void c_compiler_codegen_generate_union(c_compiler_node_t *node) {
    if (node->flags & C_COMPILER_NODE_FLAG_HAS_VARIABLE_COMBINED) {
        c_compiler_codegen_generate_global_variable(node->struct_or_union.var);
    }
}

void c_compiler_codegen_generate_global_variable_list(c_compiler_node_t *var_list_node) {
    c_assert(var_list_node->type == C_COMPILER_NODE_TYPE_VARIABLE_LIST);
    c_array_set_peek_pointer(var_list_node->var_list.list, 0);
    c_compiler_node_t *var_node = c_array_peek_ptr(var_list_node->var_list.list);
    while (var_node) {
        c_compiler_codegen_generate_global_variable(var_node);
        var_node = c_array_peek_ptr(var_list_node->var_list.list);
    }
}

void c_compiler_codegen_generate_data_section_part(c_compiler_node_t *node) {
    switch (node->type) {
        case C_COMPILER_NODE_TYPE_VARIABLE: {
            c_compiler_codegen_generate_global_variable(node);
        } break;
        case C_COMPILER_NODE_TYPE_VARIABLE_LIST: {
            c_compiler_codegen_generate_global_variable_list(node);
        } break;
        case C_COMPILER_NODE_TYPE_STRUCT: {
            c_compiler_codegen_generate_struct(node);
        } break;
        case C_COMPILER_NODE_TYPE_UNION: {
            c_compiler_codegen_generate_union(node);
        } break;
    }
}

void c_compiler_codegen_generate_data_section() {
    c_compiler_asm_push("section .data");
    c_compiler_node_t *node = c_compiler_codegen_node_next();
    while (node) {
        c_compiler_codegen_generate_data_section_part(node);
        node = c_compiler_codegen_node_next();
    }
}

c_compiler_resolver_entity_t *c_compiler_codegen_register_function(c_compiler_node_t *func_node, s32 flags) {
    return c_compiler_resolver_default_register_function(current_process->resolver, func_node, flags);
}

void c_compiler_codegen_generate_function_prototype(c_compiler_node_t *node) {
    c_compiler_codegen_register_function(node, 0);
    c_compiler_asm_push("extern %s", node->func.name);
}

void c_compiler_codegen_generate_function_arguments(c_array_t *argument_vector) {
    c_array_set_peek_pointer(argument_vector, 0);
    c_compiler_node_t *current = c_array_peek_ptr(argument_vector);
    while (current) {
        c_compiler_codegen_new_scope_entity(current, current->var.a_offset, C_COMPILER_RESOLVER_DEFAULT_ENTITY_FLAG_IS_LOCAL_STACK);
        current = c_array_peek_ptr(argument_vector);
    }
}

void c_compiler_codegen_generate_number_node(c_compiler_node_t *node, c_compiler_history_t *history) {
    c_compiler_asm_push_ins_push_with_data("dword %i", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", C_COMPILER_STACK_FRAME_ELEMENT_FLAG_IS_NUMERICAL, &(c_compiler_stack_frame_data_t){.data_type = c_compiler_datatype_for_numeric()}, node->ll_num);
}

boolean c_compiler_codegen_is_exp_root_for_flags(s32 flags) {
    return !(flags & C_COMPILER_EXPRESSION_IS_NOT_ROOT_NODE);
}

boolean c_compiler_codegen_is_exp_root(c_compiler_history_t *history) {
    return c_compiler_codegen_is_exp_root_for_flags(history->flags);
}

void c_compiler_codegen_reduce_register(const char *reg, s16 size, boolean is_signed) {
    if (size != C_COMPILER_DATA_SIZE_DWORD && size > 0) {
        const char *ins = "movsx";
        if (!is_signed) {
            ins = "movzx";
        }
        c_compiler_asm_push("%s eax, %s", ins, c_compiler_codegen_sub_register("eax", size));
    }
}

void c_compiler_codegen_gen_mem_access_get_address(c_compiler_node_t *node, s32 flags, c_compiler_resolver_entity_t *entity) {
    c_compiler_asm_push("lea ebx, [%s]", codegen_entity_private(entity)->address);
    c_compiler_asm_push_ins_push_with_flags("ebx", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", C_COMPILER_STACK_FRAME_ELEMENT_FLAG_IS_PUSHED_ADDRESS);
}

void c_compiler_codegen_generate_structure_push_or_return(c_compiler_resolver_entity_t *entity, c_compiler_history_t *history, s32 start_pos) {
    c_compiler_codegen_generate_structure_push(entity, history, start_pos);
}

void c_compiler_codegen_gen_mem_access(c_compiler_node_t *node, s32 flags, c_compiler_resolver_entity_t *entity) {
    if (flags & C_COMPILER_EXPRESSION_GET_ADDRESS) {
        c_compiler_codegen_gen_mem_access_get_address(node, flags, entity);
        return;
    }

    // is struct
    if (c_compiler_datatype_is_struct_or_union_non_pointer(&entity->data_type)) {
        c_compiler_codegen_gen_mem_access_get_address(node, 0, entity);
        c_compiler_asm_push_ins_pop("ebx", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
        c_compiler_codegen_generate_structure_push_or_return(entity, c_compiler_history_begin(0), 0);
    // is not DWORD
    } else if (c_compiler_datatype_element_size(&entity->data_type) != C_COMPILER_DATA_SIZE_DWORD) {
        c_compiler_asm_push("mov eax, [%s]", codegen_entity_private(entity)->address);
        c_compiler_codegen_reduce_register("eax", c_compiler_datatype_element_size(&entity->data_type), entity->data_type.flags & C_COMPILER_DATATYPE_FLAG_IS_SIGNED);
        c_compiler_asm_push_ins_push_with_data("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = entity->data_type});
    } else {
        // push this straight to the stack
        c_compiler_asm_push_ins_push_with_data("dword [%s]", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = entity->data_type}, codegen_entity_private(entity)->address);
    }
}

void c_compiler_codegen_generate_variable_access_for_entity(c_compiler_node_t *node, c_compiler_resolver_entity_t *entity, c_compiler_history_t *history) {
    c_compiler_codegen_gen_mem_access(node, history->flags, entity);
}

void c_compiler_codegen_generate_variable_access(c_compiler_node_t *node, c_compiler_resolver_entity_t *entity, c_compiler_history_t *history) {
    c_compiler_codegen_generate_variable_access_for_entity(node, entity, c_compiler_history_down(history, history->flags));
}

void c_compiler_codegen_generate_identifier(c_compiler_node_t *node, c_compiler_history_t *history) {
    c_compiler_resolver_result_t *result = c_compiler_resolver_follow(current_process->resolver, node);
    c_assert(c_compiler_resolver_result_ok(result));

    c_compiler_resolver_entity_t *entity = c_compiler_resolver_result_entity(result);
    c_compiler_codegen_generate_variable_access(node, entity, history);
    c_compiler_codegen_response_acknowledge(&(c_compiler_response_t){.flags = C_COMPILER_RESPONSE_FLAG_RESOLVED_ENTITY, .data.resolved_entity = entity});
}

void c_compiler_codegen_generate_unary_address(c_compiler_node_t *node, c_compiler_history_t *history) {
    s32 flags = history->flags;
    c_compiler_codegen_generate_expressionable(node->unary.operand, c_compiler_history_down(history, flags | C_COMPILER_EXPRESSION_GET_ADDRESS));
    c_compiler_codegen_response_acknowledge(&(c_compiler_response_t){.flags = C_COMPILER_RESPONSE_FLAG_UNARY_GET_ADDRESS});
}

void c_compiler_codegen_generate_unary_indirection(c_compiler_node_t *node, c_compiler_history_t *history) {
    const char *reg_to_use = "ebx";
    s32 flags = history->flags;
    c_compiler_codegen_response_expect();
    c_compiler_codegen_generate_expressionable(node->unary.operand, c_compiler_history_down(history, flags | C_COMPILER_EXPRESSION_GET_ADDRESS | C_COMPILER_EXPRESSION_INDIRECTION));
    c_compiler_response_t *res = c_compiler_codegen_response_pull();
    c_assert(c_compiler_codegen_response_has_entity(res));
    c_compiler_data_type_t operand_datatype;
    c_assert(c_compiler_asm_datatype_back(&operand_datatype));
    c_compiler_asm_push_ins_pop(reg_to_use, C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");

    s32 depth = node->unary.indirection.depth;
    s32 real_depth = depth;
    if (!(history->flags & C_COMPILER_EXPRESSION_GET_ADDRESS)) {
        ++depth;
    }

    for (s32 i = 0; i < depth; ++i) {
        c_compiler_asm_push("mov %s, [%s]", reg_to_use, reg_to_use);
    }

    if (real_depth == res->data.resolved_entity->data_type.pointer_depth) {
        c_compiler_codegen_reduce_register(reg_to_use, c_compiler_datatype_size_no_ptr(&operand_datatype), operand_datatype.flags & C_COMPILER_DATATYPE_FLAG_IS_SIGNED);
    }
    c_compiler_asm_push_ins_push_with_data(reg_to_use, C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = operand_datatype});
    c_compiler_codegen_response_acknowledge(&(c_compiler_response_t){.flags = C_COMPILER_RESPONSE_FLAG_RESOLVED_ENTITY, .data.resolved_entity = res->data.resolved_entity});
}

void c_compiler_codegen_generate_normal_unary(c_compiler_node_t *node, c_compiler_history_t *history) {
    c_compiler_codegen_generate_expressionable(node->unary.operand, history);

    c_compiler_data_type_t last_dtype;
    c_assert(c_compiler_asm_datatype_back(&last_dtype));

    c_compiler_asm_push_ins_pop("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
    if (C_COMPILER_STRING_EQUAL(node->unary.op, "-")) {
        c_compiler_asm_push("neg eax");
        c_compiler_asm_push_ins_push_with_data("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = last_dtype});
    } else if (C_COMPILER_STRING_EQUAL(node->unary.op, "~")) {
        c_compiler_asm_push("not eax");
        c_compiler_asm_push_ins_push_with_data("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = last_dtype});
    } else if (C_COMPILER_STRING_EQUAL(node->unary.op, "*")) {
        c_compiler_codegen_generate_unary_indirection(node, history);
    } else if (C_COMPILER_STRING_EQUAL(node->unary.op, "++")) {
        if (node->unary.flags & C_COMPILER_UNARY_FLAG_IS_LEFT_OPERANDED_UNARY) {
            // var++
            c_compiler_asm_push_ins_push_with_data("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = last_dtype});
            c_compiler_asm_push("inc eax");
            c_compiler_asm_push_ins_push_with_data("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = last_dtype});
            c_compiler_codegen_generate_assignment_part(node->unary.operand, "=", history);
        } else {
            // ++var
            c_compiler_asm_push("inc eax");
            c_compiler_asm_push_ins_push_with_data("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = last_dtype});
            c_compiler_codegen_generate_assignment_part(node->unary.operand, "=", history);
            c_compiler_asm_push_ins_push_with_data("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = last_dtype});
        }
    } else if (C_COMPILER_STRING_EQUAL(node->unary.op, "--")) {
        if (node->unary.flags & C_COMPILER_UNARY_FLAG_IS_LEFT_OPERANDED_UNARY) {
            // var--
            c_compiler_asm_push_ins_push_with_data("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = last_dtype});
            c_compiler_asm_push("dec eax");
            c_compiler_asm_push_ins_push_with_data("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = last_dtype});
            c_compiler_codegen_generate_assignment_part(node->unary.operand, "=", history);
        } else {
            // --var
            c_compiler_asm_push("dec eax");
            c_compiler_asm_push_ins_push_with_data("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = last_dtype});
            c_compiler_codegen_generate_assignment_part(node->unary.operand, "=", history);
            c_compiler_asm_push_ins_push_with_data("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = last_dtype});
        }
    } else if(C_COMPILER_STRING_EQUAL(node->unary.op, "!")) {
        c_compiler_asm_push("cmp eax, 0");
        c_compiler_asm_push("sete al");
        c_compiler_asm_push("movzx eax, al");
        c_compiler_asm_push_ins_push_with_data("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type=last_dtype});
    }
}

void c_compiler_codegen_generate_unary(c_compiler_node_t *node, c_compiler_history_t *history) {
    s32 flags = history->flags;
    if (c_compiler_codegen_resolve_node_for_value(node, history)) {
        return;
    }

    if (c_compiler_op_is_indirection(node->unary.op)) {
        c_compiler_codegen_generate_unary_indirection(node, history);
        return;
    } else if (c_compiler_op_is_address(node->unary.op)) {
        c_compiler_codegen_generate_unary_address(node, history);
        return;
    }
    c_compiler_codegen_generate_normal_unary(node, history);
}

void c_compiler_codegen_gen_mov_for_value(const char *reg, const char *value, const char *datatype, s32 flags) {
    c_compiler_asm_push("mov %s, %s", reg, value);
}

void c_compiler_codegen_generate_string(c_compiler_node_t *node, c_compiler_history_t *history) {
    const char *label = c_compiler_codegen_register_string(node->s_val);
    c_compiler_codegen_gen_mov_for_value("eax", label, "dword", history->flags);
    c_compiler_asm_push_ins_push_with_data("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = c_compiler_datatype_for_string()});
}

void c_compiler_codegen_generate_exp_parenthesis_node(c_compiler_node_t *node, c_compiler_history_t *history) {
    c_compiler_codegen_generate_expressionable(node->parenthesis.exp, c_compiler_history_down(history, c_compiler_codegen_remove_uninheritable_flags(history->flags)));
}

void c_compiler_codegen_generate_tenary(c_compiler_node_t *node, c_compiler_history_t *history) {
    s32 true_label_id = c_compiler_codegen_label_count();
    s32 false_label_id = c_compiler_codegen_label_count();
    s32 tenary_end_label_id = c_compiler_codegen_label_count();

    c_compiler_data_type_t last_dtype;
    c_assert(c_compiler_asm_datatype_back(&last_dtype));
    c_compiler_asm_push_ins_pop("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
    c_compiler_asm_push("cmp eax, 0");
    c_compiler_asm_push("je .tenary_false_%i", false_label_id);
    c_compiler_asm_push(".tenary_true_%i:", true_label_id);

    c_compiler_codegen_generate_expressionable(node->tenary.true_node, c_compiler_history_down(history, 0));
    c_compiler_asm_push_ins_pop_or_ignore("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
    c_compiler_asm_push("jmp .tenary_end_%i", tenary_end_label_id);

    c_compiler_asm_push(".tenary_false_%i:", false_label_id);
    c_compiler_codegen_generate_expressionable(node->tenary.false_node, c_compiler_history_down(history, 0));
    c_compiler_asm_push_ins_pop_or_ignore("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
    c_compiler_asm_push(".tenary_end_%i:", tenary_end_label_id);
}

void c_compiler_codegen_generate_cast(c_compiler_node_t *node, c_compiler_history_t *history) {
    if (!c_compiler_codegen_resolve_node_for_value(node, history)) {
        c_compiler_codegen_generate_expressionable(node->cast.operand, history);
    }

    c_compiler_asm_push_ins_pop("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
    c_compiler_codegen_reduce_register("eax", c_compiler_datatype_size(&node->cast.data_type), node->cast.data_type.flags & C_COMPILER_DATATYPE_FLAG_IS_SIGNED);
    c_compiler_asm_push_ins_push_with_data("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = node->cast.data_type});
}

void c_compiler_codegen_generate_expressionable(c_compiler_node_t *node, c_compiler_history_t *history) {
    boolean is_root = c_compiler_codegen_is_exp_root(history);
    if (is_root) {
        history->flags |= C_COMPILER_EXPRESSION_IS_NOT_ROOT_NODE;
    }

    switch (node->type) {
        case C_COMPILER_NODE_TYPE_IDENTIFIER: {
            c_compiler_codegen_generate_identifier(node, history);
        } break;
        case C_COMPILER_NODE_TYPE_NUMBER: {
            c_compiler_codegen_generate_number_node(node, history);
        } break;
        case C_COMPILER_NODE_TYPE_STRING: {
            c_compiler_codegen_generate_string(node, history);
        }break;
        case C_COMPILER_NODE_TYPE_EXPRESSION: {
            c_compiler_codegen_generate_exp_node(node, history);
        }break;
        case C_COMPILER_NODE_TYPE_EXPRESSION_PARENTHESES: {
            c_compiler_codegen_generate_exp_parenthesis_node(node, history);
        } break;
        case C_COMPILER_NODE_TYPE_UNARY: {
            c_compiler_codegen_generate_unary(node, history);
        } break;
        case C_COMPILER_NODE_TYPE_TENARY: {
            c_compiler_codegen_generate_tenary(node, history);
        }break;
        case C_COMPILER_NODE_TYPE_CAST: {
            c_compiler_codegen_generate_cast(node, history);
        } break;
    }
}

x86_generator_private_t *c_compiler_x86_generator_private(c_compiler_generator_t *generator) {
    return generator->user_data;
}

void c_compiler_codegen_gen_exp(c_compiler_generator_t* generator, c_compiler_node_t* node, s32 flags) {
    c_compiler_codegen_generate_expressionable(node, c_compiler_history_begin(flags));
}

void c_compiler_codegen_end_exp(c_compiler_generator_t* generator) {}

const char *c_compiler_codegen_sub_register(const char *original_register, s16 size) {
    const char *reg = NULL;
    if (C_COMPILER_STRING_EQUAL(original_register, "eax")) {
        if (size == C_COMPILER_DATA_SIZE_BYTE) {
            reg = "al";
        } else if (size == C_COMPILER_DATA_SIZE_WORD) {
            reg = "ax";
        } else if (size == C_COMPILER_DATA_SIZE_DWORD) {
            reg = "eax";
        }
    } else if (C_COMPILER_STRING_EQUAL(original_register, "ebx")) {
        if (size == C_COMPILER_DATA_SIZE_BYTE) {
            reg = "bl";
        } else if (size == C_COMPILER_DATA_SIZE_WORD) {
            reg = "bx";
        } else if (size == C_COMPILER_DATA_SIZE_DWORD) {
            reg = "ebx";
        }
    } else if (C_COMPILER_STRING_EQUAL(original_register, "ecx")) {
        if (size == C_COMPILER_DATA_SIZE_BYTE) {
            reg = "cl";
        } else if (size == C_COMPILER_DATA_SIZE_WORD) {
            reg = "cx";
        } else if (size == C_COMPILER_DATA_SIZE_DWORD) {
            reg = "ecx";
        }
    } else if (C_COMPILER_STRING_EQUAL(original_register, "edx")) {
        if (size == C_COMPILER_DATA_SIZE_BYTE) {
            reg = "dl";
        } else if (size == C_COMPILER_DATA_SIZE_WORD) {
            reg = "dx";
        } else if (size == C_COMPILER_DATA_SIZE_DWORD) {
            reg = "edx";
        }
    }
    return reg;
}

const char *c_compiler_codegen_byte_word_or_dword_or_ddword(s16 size, const char **reg_to_use) {
    const char *type = NULL;
    const char *new_register = *reg_to_use;
    if (size == C_COMPILER_DATA_SIZE_BYTE) {
        type = "byte";
        new_register = c_compiler_codegen_sub_register(*reg_to_use, C_COMPILER_DATA_SIZE_BYTE);
    } else if (size == C_COMPILER_DATA_SIZE_WORD) {
        type = "word";
        new_register = c_compiler_codegen_sub_register(*reg_to_use, C_COMPILER_DATA_SIZE_WORD);
    } else if (size == C_COMPILER_DATA_SIZE_DWORD) {
        type = "dword";
        new_register = c_compiler_codegen_sub_register(*reg_to_use, C_COMPILER_DATA_SIZE_DWORD);
    } else if (size == C_COMPILER_DATA_SIZE_DDWORD) {
        type = "ddword";
        new_register = c_compiler_codegen_sub_register(*reg_to_use, C_COMPILER_DATA_SIZE_DDWORD);
    }
    *reg_to_use = new_register;
    return type;
}

void c_compiler_codegen_generate_assignment_instruction_for_operator(const char *mov_type_keyword, const char *address, const char *reg_to_use, const char *op, boolean is_signed) {
    c_assert(reg_to_use != "ecx");
    if (C_COMPILER_STRING_EQUAL(op, "=")) {
        c_compiler_asm_push("mov %s [%s], %s", mov_type_keyword, address, reg_to_use);
    } else if (C_COMPILER_STRING_EQUAL(op, "+=")) {
        c_compiler_asm_push("add %s [%s], %s", mov_type_keyword, address, reg_to_use);
    } else if (C_COMPILER_STRING_EQUAL(op, "-=")) {
        c_compiler_asm_push("sub %s [%s], %s", mov_type_keyword, address, reg_to_use);
    } else if (C_COMPILER_STRING_EQUAL(op, "*=")) {
        c_compiler_asm_push("mov ecx, %s", reg_to_use);
        c_compiler_asm_push("mov eax, [%s]", address);
        if (is_signed) {
            c_compiler_asm_push("imul %s", reg_to_use);
        }else {
            c_compiler_asm_push("mul %s", reg_to_use);
        }
        c_compiler_asm_push("mov %s [%s], eax", mov_type_keyword, address);
    } else if (C_COMPILER_STRING_EQUAL(op, "/=")) {
        c_compiler_asm_push("mov ecx, eax");
        c_compiler_asm_push("mov eax, [%s]", address);
        c_compiler_asm_push("cdq");
        if (is_signed) {
            c_compiler_asm_push("idiv ecx");
        } else {
            c_compiler_asm_push("div ecx");
        }
        c_compiler_asm_push("mov %s [%s], %s", mov_type_keyword, address, reg_to_use);
    } else if (C_COMPILER_STRING_EQUAL(op, "<<=")) {
        c_compiler_asm_push("mov ecx, %s", reg_to_use);
        c_compiler_asm_push("sal %s [%s], cl", mov_type_keyword, address);
    } else if (C_COMPILER_STRING_EQUAL(op, ">>=")) {
        c_compiler_asm_push("mov ecx, %s", reg_to_use);
        if (is_signed) {
            c_compiler_asm_push("sar %s [%s], cl", mov_type_keyword, address);
        } else {
            c_compiler_asm_push("shr %s [%s], cl", mov_type_keyword, address);
        }
    }
}

void c_compiler_codegen_generate_scope_variable(c_compiler_node_t *node)
{
    c_compiler_resolver_entity_t *entity = c_compiler_codegen_new_scope_entity(node, node->var.a_offset, C_COMPILER_RESOLVER_DEFAULT_ENTITY_FLAG_IS_LOCAL_STACK);
    if (node->var.val) {
        c_compiler_codegen_generate_expressionable(node->var.val, c_compiler_history_begin(C_COMPILER_EXPRESSION_IS_ASSIGNMENT | C_COMPILER_IS_RIGHT_OPERAND_OF_ASSIGNMENT));
        // pop eax
        c_compiler_asm_push_ins_pop("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
        const char *reg_to_use = "eax";
        const char *mov_type = c_compiler_codegen_byte_word_or_dword_or_ddword(c_compiler_datatype_element_size(&entity->data_type), &reg_to_use);
        c_compiler_codegen_generate_assignment_instruction_for_operator(mov_type, codegen_entity_private(entity)->address, reg_to_use, "=", entity->data_type.flags & C_COMPILER_DATATYPE_FLAG_IS_SIGNED);
    }
}

void c_compiler_codegen_generate_entity_access_start(c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *root_assignment_entity, c_compiler_history_t *history) {
    if (root_assignment_entity->type == C_COMPILER_RESOLVER_ENTITY_TYPE_UNSUPPORTED) {
        // not supported entity - process it
        c_compiler_codegen_generate_expressionable(root_assignment_entity->node, history);
    } else if (result->flags & C_COMPILER_RESOLVER_RESULT_FLAG_FIRST_ENTITY_PUSH_VALUE) {
        c_compiler_asm_push_ins_push_with_data("dword [%s]", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = root_assignment_entity->data_type}, result->base.address);
    } else if (result->flags & C_COMPILER_RESOLVER_RESULT_FLAG_FIRST_ENTITY_LOAD_TO_EBX) {
        if (root_assignment_entity->next && root_assignment_entity->next->flags & C_COMPILER_RESOLVER_ENTITY_FLAG_IS_POINTER_ARRAY_ENTITY) {
            c_compiler_asm_push("mov ebx, [%s]", result->base.address);
        } else {
            c_compiler_asm_push("lea ebx, [%s]", result->base.address);
        }
        c_compiler_asm_push_ins_push_with_data("ebx", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = root_assignment_entity->data_type});
    }
}

void c_compiler_codegen_generate_entity_access_for_variable_or_general(c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *entity) {
    // restore ebx register
    c_compiler_asm_push_ins_pop("ebx", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
    if (entity->flags & C_COMPILER_RESOLVER_ENTITY_FLAG_DO_INDIRECTION) {
        c_compiler_asm_push("mov ebx, [ebx]");
    }
    c_compiler_asm_push("add ebx, %i", entity->offset);
    c_compiler_asm_push_ins_push_with_data("ebx", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = entity->data_type});
}

s32 c_compiler_codegen_entity_rules(c_compiler_resolver_entity_t *last_entity, c_compiler_history_t *history) {
    s32 rule_flags = 0;
    if (!last_entity) {
        return 0;
    }

    if (c_compiler_datatype_is_struct_or_union_non_pointer(&last_entity->data_type)) {
        rule_flags |= C_COMPILER_CODEGEN_ENTITY_RULE_IS_STRUCT_OR_UNION_NON_POINTER;
    }

    if (last_entity->type == C_COMPILER_RESOLVER_ENTITY_TYPE_FUNCTION_CALL)  {
        rule_flags |= C_COMPILER_CODEGEN_ENTITY_RULE_IS_FUNCTION_CALL;
    } else if (history->flags & C_COMPILER_EXPRESSION_GET_ADDRESS) {
        rule_flags |= C_COMPILER_CODEGEN_ENTITY_RULE_IS_GET_ADDRESS;
    } else if (last_entity->type == C_COMPILER_RESOLVER_ENTITY_TYPE_UNARY_GET_ADDRESS) {
        rule_flags |= C_COMPILER_CODEGEN_ENTITY_RULE_IS_GET_ADDRESS;
    } else {
        rule_flags |= C_COMPILER_CODEGEN_ENTITY_RULE_WILL_PEEK_AT_EBX;
    }
    return rule_flags;
}

void c_compiler_codegen_apply_unary_access(s32 depth) {
    for (s32 i = 0; i < depth; ++i) {
        c_compiler_asm_push("mov ebx, [ebx]");
    }
}

void c_compiler_codegen_generate_entity_access_for_unary_indirection_for_assignment_left_operand(c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *entity, c_compiler_history_t *history) {
    c_compiler_asm_push("; INDIRECTION");
    s32 flags = c_compiler_asm_push_ins_pop("ebx", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
    s32 gen_entity_rules = c_compiler_codegen_entity_rules(result->last_entity, history);
    s32 depth = entity->indirection.depth - 1;
    c_compiler_codegen_apply_unary_access(depth);
    c_compiler_asm_push_ins_push_with_flags("ebx", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", C_COMPILER_STACK_FRAME_ELEMENT_FLAG_IS_PUSHED_ADDRESS);
}

void c_compiler_codegen_generate_entity_access_for_unsupported(c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *entity) {
    c_compiler_codegen_generate_expressionable(entity->node, c_compiler_history_begin(0));
}

void c_compiler_codegen_generate_entity_access_for_cast(c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *entity) {
    c_compiler_asm_push("; CAST");
}

void c_compiler_codegen_generate_entity_access_array_bracket_pointer(c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *entity) {
    c_compiler_asm_push_ins_pop("ebx", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
    c_compiler_codegen_generate_expressionable(entity->array.array_index_node, c_compiler_history_begin(0));
    c_compiler_asm_push_ins_pop("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
    if (c_compiler_datatype_element_size(&entity->data_type) > C_COMPILER_DATA_SIZE_BYTE) {
        c_compiler_asm_push("imul eax, %i", c_compiler_datatype_size_for_array_access(&entity->data_type));
    }
    c_compiler_asm_push("add ebx, eax");
    c_compiler_asm_push_ins_push_with_data("ebx", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = entity->data_type});
}

void c_compiler_codegen_generate_entity_access_array_bracket(c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *entity) {
    if (entity->flags & C_COMPILER_RESOLVER_ENTITY_FLAG_IS_POINTER_ARRAY_ENTITY) {
        c_compiler_codegen_generate_entity_access_array_bracket_pointer(result, entity);
        return;
    }

    c_compiler_asm_push_ins_pop("ebx", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
    c_compiler_codegen_generate_expressionable(entity->array.array_index_node, c_compiler_history_begin(0));
    c_compiler_asm_push_ins_pop("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");

    if (entity->flags & C_COMPILER_RESOLVER_ENTITY_FLAG_JUST_USE_OFFSET) {
        c_compiler_asm_push("add ebx, %i", entity->offset);
    } else {
        c_compiler_asm_push("imul eax, %i", entity->offset);
        c_compiler_asm_push("add ebx, eax");
    }
    c_compiler_asm_push_ins_push_with_data("ebx", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = entity->data_type});
}

void c_compiler_codegen_generate_entity_access_for_entity_for_assignment_left_operand(c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *entity, c_compiler_history_t *history) {
    switch (entity->type) {
        case C_COMPILER_RESOLVER_ENTITY_TYPE_ARRAY_BRACKET: {
            c_compiler_codegen_generate_entity_access_array_bracket(result, entity);
        } break;
        case C_COMPILER_RESOLVER_ENTITY_TYPE_VARIABLE:
        case C_COMPILER_RESOLVER_ENTITY_TYPE_GENERAL: {
            c_compiler_codegen_generate_entity_access_for_variable_or_general(result, entity);
        } break;
        case C_COMPILER_RESOLVER_ENTITY_TYPE_FUNCTION_CALL: {
            c_compiler_codegen_generate_entity_access_for_function_call(result, entity);
        } break;
        case C_COMPILER_RESOLVER_ENTITY_TYPE_UNARY_INDIRECTION: {
            c_compiler_codegen_generate_entity_access_for_unary_indirection_for_assignment_left_operand(result, entity, history);
        } break;
        case C_COMPILER_RESOLVER_ENTITY_TYPE_UNARY_GET_ADDRESS: {
            c_compiler_codegen_generate_entity_access_for_unary_get_address(result, entity);
        } break;
        case C_COMPILER_RESOLVER_ENTITY_TYPE_UNSUPPORTED: {
            c_compiler_codegen_generate_entity_access_for_unsupported(result, entity);
        } break;
        case C_COMPILER_RESOLVER_ENTITY_TYPE_CAST: {
            c_compiler_codegen_generate_entity_access_for_cast(result, entity);
        }break;
        default: {
            c_compiler_error(current_process, "COMPILER BUG...");
        }
    }
}

void c_compiler_codegen_generate_entity_access_for_assignment_left_operand(c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *root_assignment_entity, c_compiler_node_t *top_most_node, c_compiler_history_t *history) {
    c_compiler_codegen_generate_entity_access_start(result, root_assignment_entity, history);
    c_compiler_resolver_entity_t *current = c_compiler_resolver_result_entity_next(root_assignment_entity);
    while (current) {
        c_compiler_codegen_generate_entity_access_for_entity_for_assignment_left_operand(result, current, history);
        current = c_compiler_resolver_result_entity_next(current);
    }
}

void c_compiler_codegen_generate_move_struct(c_compiler_data_type_t *data_type, const char *base_address, u32 offset) {
    s16 structure_size = c_compiler_align_value(c_compiler_datatype_size(data_type), C_COMPILER_DATA_SIZE_DWORD);
    s32 pops = structure_size / C_COMPILER_DATA_SIZE_DWORD;
    for (s32 i = 0; i < pops; ++i) {
        c_compiler_asm_push_ins_pop("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
        char fmt[10];
        s32 chunk_offset = offset + (i * C_COMPILER_DATA_SIZE_DWORD);
        c_compiler_codegen_plus_or_minus_string_for_value(fmt, chunk_offset, sizeof(fmt));
        c_compiler_asm_push("mov [%s%s], eax", base_address, fmt);
    }
}

void c_compiler_codegen_generate_assignment_part(c_compiler_node_t *node, const char *op, c_compiler_history_t *history) {
    c_compiler_resolver_result_t *result = c_compiler_resolver_follow(current_process->resolver, node);
    c_assert(c_compiler_resolver_result_ok(result));
    c_compiler_resolver_entity_t *root_assignment_entity = c_compiler_resolver_result_entity_root(result);
    const char *reg_to_use = "eax";
    const char *mov_type = c_compiler_codegen_byte_word_or_dword_or_ddword(c_compiler_datatype_element_size(&result->last_entity->data_type), &reg_to_use);
    c_compiler_resolver_entity_t *next_entity = c_compiler_resolver_result_entity_next(root_assignment_entity);
    if (!next_entity) {
        if (c_compiler_datatype_is_struct_or_union_non_pointer(&result->last_entity->data_type)) {
            c_compiler_codegen_generate_move_struct(&result->last_entity->data_type, result->base.address, 0);
        } else {
            c_compiler_asm_push_ins_pop("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
            c_compiler_codegen_generate_assignment_instruction_for_operator(mov_type, result->base.address, reg_to_use, op, result->last_entity->data_type.flags & C_COMPILER_DATATYPE_FLAG_IS_SIGNED);
        }
    } else {
        c_compiler_codegen_generate_entity_access_for_assignment_left_operand(result, root_assignment_entity, node, history);
        c_compiler_asm_push_ins_pop("edx", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
        c_compiler_asm_push_ins_pop("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
        c_compiler_codegen_generate_assignment_instruction_for_operator(mov_type, "edx", reg_to_use, op, result->last_entity->flags & C_COMPILER_DATATYPE_FLAG_IS_SIGNED);
    }
}

void c_compiler_codegen_generate_assignment_expression(c_compiler_node_t *node, c_compiler_history_t *history) {
    c_compiler_codegen_generate_expressionable(node->exp.right, c_compiler_history_down(history, C_COMPILER_EXPRESSION_IS_ASSIGNMENT | C_COMPILER_IS_RIGHT_OPERAND_OF_ASSIGNMENT));
    c_compiler_codegen_generate_assignment_part(node->exp.left, node->exp.op, history);
}

void c_compiler_codegen_generate_entity_access_for_function_call(c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *entity) {
    c_array_set_flag(entity->func_call_data.arguments, C_ARRAY_FLAG_PEEK_DECREMENT);
    c_array_set_peek_pointer_end(entity->func_call_data.arguments);

    c_compiler_node_t *node = c_array_peek_ptr(entity->func_call_data.arguments);
    s32 function_call_label_id = c_compiler_codegen_label_count();
    c_compiler_codegen_data_section_add("function_call_%i: dd 0", function_call_label_id);
    c_compiler_asm_push_ins_pop("ebx", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
    c_compiler_asm_push("mov dword [function_call_%i], ebx", function_call_label_id);

    if (c_compiler_datatype_is_struct_or_union_non_pointer(&entity->data_type)) {
        c_compiler_asm_push("; SUBTRACT ROOM FOR RETURNED STRUCTURE/UNION DATATYPE");
        c_compiler_codegen_stack_sub_with_name(c_compiler_align_value(c_compiler_datatype_size(&entity->data_type), C_COMPILER_DATA_SIZE_DWORD), "result_value");
        c_compiler_asm_push_ins_push("esp", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
    }

    while (node) {
        c_compiler_codegen_generate_expressionable(node, c_compiler_history_begin(C_COMPILER_EXPRESSION_IN_FUNCTION_CALL_ARGUMENTS));
        node = c_array_peek_ptr(entity->func_call_data.arguments);
    }

    c_compiler_asm_push("call [function_call_%i]", function_call_label_id);
    s16 stack_size = entity->func_call_data.stack_size;
    if (c_compiler_datatype_is_struct_or_union_non_pointer(&entity->data_type)) {
        stack_size += C_COMPILER_DATA_SIZE_DWORD;
    }

    c_compiler_codegen_stack_add(stack_size);
    if (c_compiler_datatype_is_struct_or_union_non_pointer(&entity->data_type)) {
        c_compiler_asm_push("mov ebx, eax");
        c_compiler_codegen_generate_structure_push(entity, c_compiler_history_begin(0), 0);
    } else {
        c_compiler_asm_push_ins_push_with_data("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = entity->data_type});
    }

    c_compiler_resolver_entity_t *next_entity = c_compiler_resolver_result_entity_next(entity);
    if (next_entity && c_compiler_datatype_is_struct_or_union(&entity->data_type)) {
        c_compiler_asm_push_ins_pop("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
        c_compiler_asm_push("mov ebx, eax");
        c_compiler_asm_push_ins_push("ebx", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
    }
}

void c_compiler_codegen_generate_entity_access_for_unary_indirection(c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *entity, c_compiler_history_t *history) {
    c_compiler_asm_push("; INDIRECTION");
    c_compiler_data_type_t operand_datatype;
    c_assert(c_compiler_asm_datatype_back(&operand_datatype));

    s32 flags = c_compiler_asm_push_ins_pop("ebx", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
    s32 gen_entity_rules = c_compiler_codegen_entity_rules(result->last_entity, history);
    s32 depth = entity->indirection.depth;
    c_compiler_codegen_apply_unary_access(depth);
    c_compiler_asm_push_ins_push_with_data("ebx", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", C_COMPILER_STACK_FRAME_ELEMENT_FLAG_IS_PUSHED_ADDRESS, &(c_compiler_stack_frame_data_t){.data_type = operand_datatype});
}

void c_compiler_codegen_generate_entity_access_for_unary_get_address(c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *entity) {
    c_compiler_asm_push_ins_pop("ebx", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
    c_compiler_asm_push("; PUSH ADDRESS &");
    c_compiler_asm_push_ins_push_with_data("ebx", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = entity->data_type});
}

void c_compiler_codegen_generate_entity_access_for_entity(c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *entity, c_compiler_history_t *history) {
    switch (entity->type) {
        case C_COMPILER_RESOLVER_ENTITY_TYPE_ARRAY_BRACKET: {
            c_compiler_codegen_generate_entity_access_array_bracket(result, entity);
        } break;
        case C_COMPILER_RESOLVER_ENTITY_TYPE_VARIABLE:
        case C_COMPILER_RESOLVER_ENTITY_TYPE_GENERAL: {
            c_compiler_codegen_generate_entity_access_for_variable_or_general(result, entity);
        } break;
        case C_COMPILER_RESOLVER_ENTITY_TYPE_FUNCTION_CALL: {
            c_compiler_codegen_generate_entity_access_for_function_call(result, entity);
        } break;
        case C_COMPILER_RESOLVER_ENTITY_TYPE_UNARY_INDIRECTION: {
            c_compiler_codegen_generate_entity_access_for_unary_indirection(result, entity, history);
        }break;
        case C_COMPILER_RESOLVER_ENTITY_TYPE_UNARY_GET_ADDRESS: {
            c_compiler_codegen_generate_entity_access_for_unary_get_address(result, entity);
        } break;
        case C_COMPILER_RESOLVER_ENTITY_TYPE_UNSUPPORTED: {
            c_compiler_codegen_generate_entity_access_for_unsupported(result, entity);
        }break;
        case C_COMPILER_RESOLVER_ENTITY_TYPE_CAST: {
            c_compiler_codegen_generate_entity_access_for_cast(result, entity);
        }break;
        default: {
           c_compiler_error(current_process, "COMPILER BUG...");
        }
    }
}

void c_compiler_codegen_generate_entity_access(c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *root_assignment_entity, c_compiler_node_t *top_most_node, c_compiler_history_t *history) {
    // For native entity access.
    if (root_assignment_entity->type == C_COMPILER_RESOLVER_ENTITY_TYPE_NATIVE_FUNCTION) {
        c_compiler_native_function_t *native_func = c_compiler_native_function_get(current_process, root_assignment_entity->name);
        if (native_func) {
            c_compiler_asm_push("; NATIVE FUNCTION %s", root_assignment_entity->name);
            c_compiler_resolver_entity_t* func_call_entity = c_compiler_resolver_result_entity_next(root_assignment_entity);
            c_assert(func_call_entity && func_call_entity->type == C_COMPILER_RESOLVER_ENTITY_TYPE_FUNCTION_CALL);
            native_func->callback(&x86_codegen, native_func, func_call_entity->func_call_data.arguments);
            return;
        }
    }

    // "normal" entity access
    c_compiler_codegen_generate_entity_access_start(result, root_assignment_entity, history);
    c_compiler_resolver_entity_t *current = c_compiler_resolver_result_entity_next(root_assignment_entity);
    while (current) {
        c_compiler_codegen_generate_entity_access_for_entity(result, current, history);
        current = c_compiler_resolver_result_entity_next(current);
    }

    c_compiler_resolver_entity_t *last_entity = result->last_entity;
    c_compiler_codegen_response_acknowledge(&(c_compiler_response_t){.flags = C_COMPILER_RESPONSE_FLAG_RESOLVED_ENTITY, .data.resolved_entity = last_entity});
}

boolean c_compiler_codegen_resolve_node_return_result(c_compiler_node_t *node, c_compiler_history_t *history, c_compiler_resolver_result_t **result_out) {
    c_compiler_resolver_result_t *result = c_compiler_resolver_follow(current_process->resolver, node);
    if (c_compiler_resolver_result_ok(result)) {
        c_compiler_resolver_entity_t *root_assignment_entity = c_compiler_resolver_result_entity_root(result);
        c_compiler_codegen_generate_entity_access(result, root_assignment_entity, node, history);
        if (result_out) {
            *result_out = result;
        }
        c_compiler_codegen_response_acknowledge(&(c_compiler_response_t){.flags = C_COMPILER_RESPONSE_FLAG_RESOLVED_ENTITY, .data.resolved_entity = result->last_entity});
        return c_true;
    }
    return c_false;
}

boolean c_compiler_codegen_resolve_node_for_value(c_compiler_node_t *node, c_compiler_history_t *history) {
    c_compiler_resolver_result_t *result = NULL;
    if (!c_compiler_codegen_resolve_node_return_result(node, history, &result)) {
        return c_false;
    }

    c_compiler_data_type_t data_type;
    c_assert(c_compiler_asm_datatype_back(&data_type));
    if (result->flags & C_COMPILER_RESOLVER_RESULT_FLAG_DOES_GET_ADDRESS) {
        // nothing
    } else if(result->last_entity->type == C_COMPILER_RESOLVER_ENTITY_TYPE_FUNCTION_CALL && c_compiler_datatype_is_struct_or_union_non_pointer(&result->last_entity->data_type)) {
        // nothing 
    } else if (c_compiler_datatype_is_struct_or_union_non_pointer(&data_type)) {
        c_compiler_codegen_generate_structure_push(result->last_entity, history, 0);
    } else if (!(data_type.flags & C_COMPILER_DATATYPE_FLAG_IS_POINTER))  {
        c_compiler_asm_push_ins_pop("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
        if (result->flags & C_COMPILER_RESOLVER_RESULT_FLAG_FINAL_INDIRECTION_REQUIRED_FOR_VALUE) {
            c_compiler_asm_push("mov eax, [eax]");
        }
        c_compiler_codegen_reduce_register("eax", c_compiler_datatype_element_size(&data_type), data_type.flags & C_COMPILER_DATATYPE_FLAG_IS_SIGNED);
        c_compiler_asm_push_ins_push_with_data("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = data_type});
    }
    return c_true;
}

s32 c_compiler_get_additional_flags(s32 current_flags, c_compiler_node_t *node) {
    if (node->type != C_COMPILER_NODE_TYPE_EXPRESSION) {
        return 0;
    }

    s32 additional_flags = 0;
    boolean maintain_function_call_argument_flag = (current_flags & C_COMPILER_EXPRESSION_IN_FUNCTION_CALL_ARGUMENTS) && C_COMPILER_STRING_EQUAL(node->exp.op, ",");
    if (maintain_function_call_argument_flag) {
        additional_flags |= C_COMPILER_EXPRESSION_IN_FUNCTION_CALL_ARGUMENTS;
    }
    return additional_flags;
}

s32 c_compiler_codegen_set_flag_for_operator(const char *op) {
    s32 flag = 0;
    if (C_COMPILER_STRING_EQUAL(op, "+")) {
        flag |= C_COMPILER_EXPRESSION_IS_ADDITION;
    } else if (C_COMPILER_STRING_EQUAL(op, "-")) {
        flag |= C_COMPILER_EXPRESSION_IS_SUBTRACTION;
    } else if (C_COMPILER_STRING_EQUAL(op, "*")) {
        flag |= C_COMPILER_EXPRESSION_IS_MULTIPLICATION;
    } else if (C_COMPILER_STRING_EQUAL(op, "/")) {
        flag |= C_COMPILER_EXPRESSION_IS_DIVISION;
    } else if (C_COMPILER_STRING_EQUAL(op, "%")) {
        flag |= C_COMPILER_EXPRESSION_IS_MODULAS;
    } else if (C_COMPILER_STRING_EQUAL(op, ">")) {
        flag |= C_COMPILER_EXPRESSION_IS_ABOVE;
    } else if (C_COMPILER_STRING_EQUAL(op, "<")) {
        flag |= C_COMPILER_EXPRESSION_IS_BELOW;
    } else if (C_COMPILER_STRING_EQUAL(op, ">=")) {
        flag |= C_COMPILER_EXPRESSION_IS_ABOVE_OR_EQUAL;
    } else if (C_COMPILER_STRING_EQUAL(op, "<=")) {
        flag |= C_COMPILER_EXPRESSION_IS_BELOW_OR_EQUAL;
    } else if (C_COMPILER_STRING_EQUAL(op, "!=")) {
        flag |= C_COMPILER_EXPRESSION_IS_NOT_EQUAL;
    } else if (C_COMPILER_STRING_EQUAL(op, "==")) {
        flag |= C_COMPILER_EXPRESSION_IS_EQUAL;
    } else if (C_COMPILER_STRING_EQUAL(op, "&&")) {
        flag |= C_COMPILER_EXPRESSION_LOGICAL_AND;
    } else if (C_COMPILER_STRING_EQUAL(op, "<<")) {
        flag |= C_COMPILER_EXPRESSION_IS_BITSHIFT_LEFT;
    } else if (C_COMPILER_STRING_EQUAL(op, ">>")) {
        flag |= C_COMPILER_EXPRESSION_IS_BITSHIFT_RIGHT;
    } else if (C_COMPILER_STRING_EQUAL(op, "&")) {
        flag |= C_COMPILER_EXPRESSION_IS_BITWISE_AND;
    } else if (C_COMPILER_STRING_EQUAL(op, "|")) {
        flag |= C_COMPILER_EXPRESSION_IS_BITWISE_OR;
    } else if (C_COMPILER_STRING_EQUAL(op, "^")) { 
        flag |= C_COMPILER_EXPRESSION_IS_BITWISE_XOR;
    }
    return flag;
}

c_compiler_stack_frame_element_t *c_compiler_asm_stack_back() {
    return c_compiler_stackframe_back(current_function);
}

c_compiler_stack_frame_element_t *c_compiler_asm_stack_peek() {
    return c_compiler_stackframe_peek(current_function);
}

void c_compiler_asm_stack_peek_start() {
    c_compiler_stackframe_peek_start(current_function);
}

boolean c_compiler_asm_datatype_back(c_compiler_data_type_t *data_type_out) {
    c_compiler_stack_frame_element_t *last_stack_frame_element = c_compiler_asm_stack_back();
    if (!last_stack_frame_element) {
        return c_false;
    }

    if (!(last_stack_frame_element->flags & C_COMPILER_STACK_FRAME_ELEMENT_FLAG_HAS_DATATYPE)) {
        return c_false;
    }

    *data_type_out = last_stack_frame_element->data.data_type;
    return c_true;
}

boolean c_compiler_codegen_can_gen_math(s32 flags) {
    return flags & C_COMPILER_EXPRESSION_GEN_MATHABLE;
}

void c_compiler_codegen_gen_cmp(const char *value, const char *set_ins) {
    c_compiler_asm_push("cmp eax, %s", value);
    c_compiler_asm_push("%s al", set_ins);
    c_compiler_asm_push("movzx eax, al");
}

void c_compiler_codegen_gen_math_for_value(const char *reg, const char *value, s32 flags, boolean is_signed) {
    if (flags & C_COMPILER_EXPRESSION_IS_ADDITION) {
        c_compiler_asm_push("add %s, %s", reg, value);
    } else if (flags & C_COMPILER_EXPRESSION_IS_SUBTRACTION) {
        c_compiler_asm_push("sub %s, %s", reg, value);
    } else if (flags & C_COMPILER_EXPRESSION_IS_MULTIPLICATION) {
        c_compiler_asm_push("mov ecx, %s", value);
        if (is_signed) {
            c_compiler_asm_push("imul ecx");
        } else {
            c_compiler_asm_push("mul ecx");
        }
    } else if (flags & C_COMPILER_EXPRESSION_IS_DIVISION) {
        c_compiler_asm_push("mov ecx, %s", value);
        c_compiler_asm_push("cdq");
        if (is_signed) {
            c_compiler_asm_push("idiv ecx");
        } else {
            c_compiler_asm_push("div ecx");
        }
    } else if (flags & C_COMPILER_EXPRESSION_IS_MODULAS) {
        c_compiler_asm_push("mov ecx, %s", value);
        c_compiler_asm_push("cdq");
        if (is_signed) {
            c_compiler_asm_push("idiv ecx");
        } else {
            c_compiler_asm_push("div ecx");
        }
        c_compiler_asm_push("mov eax, edx");
    } else if (flags & C_COMPILER_EXPRESSION_IS_ABOVE) {
        c_compiler_codegen_gen_cmp(value, "setg");
    } else if (flags & C_COMPILER_EXPRESSION_IS_BELOW) {
        c_compiler_codegen_gen_cmp(value, "setl");
    }  else if (flags & C_COMPILER_EXPRESSION_IS_EQUAL) {
        c_compiler_codegen_gen_cmp(value, "sete");
    } else if (flags & C_COMPILER_EXPRESSION_IS_ABOVE_OR_EQUAL) {
        c_compiler_codegen_gen_cmp(value, "setge");
    } else if (flags & C_COMPILER_EXPRESSION_IS_BELOW_OR_EQUAL) {
        c_compiler_codegen_gen_cmp(value, "setle");
    } else if (flags & C_COMPILER_EXPRESSION_IS_NOT_EQUAL) {
        c_compiler_codegen_gen_cmp(value, "setne");
    } else if (flags & C_COMPILER_EXPRESSION_IS_BITSHIFT_LEFT) {
        value = c_compiler_codegen_sub_register(value, C_COMPILER_DATA_SIZE_BYTE);
        c_compiler_asm_push("sal %s, %s", reg, value);
    } else if (flags & C_COMPILER_EXPRESSION_IS_BITSHIFT_RIGHT) {
        value = c_compiler_codegen_sub_register(value, C_COMPILER_DATA_SIZE_BYTE);
        if (is_signed) {
            c_compiler_asm_push("sar %s, %s", reg, value);
        } else {
            c_compiler_asm_push("shr %s, %s", reg, value);
        }
    } else if (flags & C_COMPILER_EXPRESSION_IS_BITWISE_AND) {
        c_compiler_asm_push("and %s, %s", reg, value);
    } else if (flags & C_COMPILER_EXPRESSION_IS_BITWISE_OR) {
        c_compiler_asm_push("or %s, %s", reg, value);
    } else if (flags & C_COMPILER_EXPRESSION_IS_BITWISE_XOR) {
        c_compiler_asm_push("xor %s, %s", reg, value);
    }
}

void c_compiler_codegen_setup_new_logical_expression(c_compiler_history_t *history, c_compiler_node_t *node) {
    s32 label_index = c_compiler_codegen_label_count();
    sprintf(history->exp.logical_end_label, ".endc_%i", label_index);
    sprintf(history->exp.logical_end_label_positive, ".endc_%i_positive", label_index);
    history->exp.logical_start_op = node->exp.op;
    history->flags |= C_COMPILER_EXPRESSION_IN_LOGICAL_EXPRESSION;
}

void c_compiler_codegen_generate_logical_cmp_and(const char *reg, const char *fail_label) {
    c_compiler_asm_push("cmp %s, 0", reg);
    c_compiler_asm_push("je %s", fail_label);
}

void c_compiler_codegen_generate_logical_cmp_or(const char *reg, const char *equal_label) {
    c_compiler_asm_push("cmp %s, 0", reg);
    c_compiler_asm_push("jg %s", equal_label);
}

void c_compiler_codegen_generate_logical_cmp(const char *op, const char *fail_label, const char *equal_label) {
    if (C_COMPILER_STRING_EQUAL(op, "&&")) {
        c_compiler_codegen_generate_logical_cmp_and("eax", fail_label);
    } else if (C_COMPILER_STRING_EQUAL(op, "||")) {
        c_compiler_codegen_generate_logical_cmp_or("eax", equal_label);
    }
}

void c_compiler_codegen_generate_end_labels_for_logical_expression(const char *op, const char *end_label, const char *end_label_positive) {
    if (C_COMPILER_STRING_EQUAL(op, "&&")) {
        c_compiler_asm_push("; && END CLAUSE");
        c_compiler_asm_push("mov eax, 1");
        c_compiler_asm_push("jmp %s", end_label_positive);
        c_compiler_asm_push("%s:", end_label);
        c_compiler_asm_push("xor eax, eax");
        c_compiler_asm_push("%s:", end_label_positive);
    } else if (C_COMPILER_STRING_EQUAL(op, "||")) {
        c_compiler_asm_push("; || END CLAUSE");
        c_compiler_asm_push("jmp %s", end_label);
        c_compiler_asm_push("%s:", end_label_positive);
        c_compiler_asm_push("mov eax, 1");
        c_compiler_asm_push("%s:", end_label);
    }
}

void c_compiler_codegen_generate_exp_node_for_logical_arithmetic(c_compiler_node_t *node, c_compiler_history_t *history) {
    boolean start_of_logical_exp = !(history->flags & C_COMPILER_EXPRESSION_IN_LOGICAL_EXPRESSION);
    if (start_of_logical_exp) {
        c_compiler_codegen_setup_new_logical_expression(history, node);
    }

    c_compiler_codegen_generate_expressionable(node->exp.left, c_compiler_history_down(history, history->flags | C_COMPILER_EXPRESSION_IN_LOGICAL_EXPRESSION));
    c_compiler_asm_push_ins_pop("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
    c_compiler_codegen_generate_logical_cmp(node->exp.op, history->exp.logical_end_label, history->exp.logical_end_label_positive);
    c_compiler_codegen_generate_expressionable(node->exp.right, c_compiler_history_down(history, history->flags | C_COMPILER_EXPRESSION_IN_LOGICAL_EXPRESSION));
    if (!c_compiler_is_logical_node(node->exp.right)) {
        c_compiler_asm_push_ins_pop("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
        c_compiler_codegen_generate_logical_cmp(node->exp.op, history->exp.logical_end_label, history->exp.logical_end_label_positive);
        c_compiler_codegen_generate_end_labels_for_logical_expression(node->exp.op, history->exp.logical_end_label, history->exp.logical_end_label_positive);
        c_compiler_asm_push_ins_push("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
    }
}

void c_compiler_codegen_generate_exp_node_for_arithmetic(c_compiler_node_t *node, c_compiler_history_t *history) {
    c_assert(node->type == C_COMPILER_NODE_TYPE_EXPRESSION);
    s32 flags = history->flags;

    if (c_compiler_is_logical_operator(node->exp.op)) {
        c_compiler_codegen_generate_exp_node_for_logical_arithmetic(node, history);
        return;
    }

    c_compiler_node_t *left_node = node->exp.left;
    c_compiler_node_t *right_node = node->exp.right;
    s32 op_flags = c_compiler_codegen_set_flag_for_operator(node->exp.op);
    c_compiler_codegen_generate_expressionable(left_node, c_compiler_history_down(history, flags));
    c_compiler_codegen_generate_expressionable(right_node, c_compiler_history_down(history, flags));
    c_compiler_data_type_t last_dtype = c_compiler_datatype_for_numeric();
    c_compiler_asm_datatype_back(&last_dtype);
    if (c_compiler_codegen_can_gen_math(op_flags)) {
        c_compiler_data_type_t right_dtype = c_compiler_datatype_for_numeric();
        c_compiler_asm_datatype_back(&right_dtype);
        c_compiler_asm_push_ins_pop("ecx", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
        if (last_dtype.flags & C_COMPILER_DATATYPE_FLAG_IS_LITERAL) {
            c_compiler_asm_datatype_back(&last_dtype);
        }

        c_compiler_data_type_t left_dtype = c_compiler_datatype_for_numeric();
        c_compiler_asm_datatype_back(&left_dtype);
        c_compiler_asm_push_ins_pop("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
        c_compiler_data_type_t *pointer_datatype = c_compiler_datatype_thats_a_pointer(&left_dtype, &right_dtype);
        if (pointer_datatype && c_compiler_datatype_size(c_compiler_datatype_pointer_reduce(pointer_datatype, 1)) > C_COMPILER_DATA_SIZE_BYTE) {
            const char *reg = "ecx";
            if (pointer_datatype == &right_dtype){
                reg = "eax";
            }
            c_compiler_asm_push("imul %s, %i", reg, c_compiler_datatype_size(c_compiler_datatype_pointer_reduce(pointer_datatype, 1)));
        }
        c_compiler_codegen_gen_math_for_value("eax", "ecx", op_flags, last_dtype.flags & C_COMPILER_DATATYPE_FLAG_IS_SIGNED);
    }
    c_compiler_asm_push_ins_push_with_data("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = last_dtype});
}

s32 c_compiler_codegen_remove_uninheritable_flags(s32 flags) {
    return flags & ~C_COMPILER_EXPRESSION_UNINHERITABLE_FLAGS;
}

void c_compiler_codegen_generate_exp_node(c_compiler_node_t *node, c_compiler_history_t *history) {
    if (c_compiler_is_node_assignment(node)) {
        c_compiler_codegen_generate_assignment_expression(node, history);
        return;
    }

    if (c_compiler_codegen_resolve_node_for_value(node, history)) {
        // cant write var for this expression
        return;
    }

    s32 additional_flags = c_compiler_get_additional_flags(history->flags, node);
    c_compiler_codegen_generate_exp_node_for_arithmetic(node, c_compiler_history_down(history, c_compiler_codegen_remove_uninheritable_flags(history->flags) | additional_flags));
}

void c_compiler_codegen_discard_unused_stack() {
    c_compiler_asm_stack_peek_start();
    c_compiler_stack_frame_element_t *element = c_compiler_asm_stack_peek();
    s16 stack_adjustment = 0;
    while (element) {
        if (!C_COMPILER_STRING_EQUAL(element->name, "result_value")) {
            break;
        }
        stack_adjustment += C_COMPILER_DATA_SIZE_DWORD;
        element = c_compiler_asm_stack_peek();
    }
    c_compiler_codegen_stack_add(stack_adjustment);
}

void c_compiler_codegen_plus_or_minus_string_for_value(char *out, s32 val, s16 len) {
    memset(out, 0, len);
    if (val < 0) {
        sprintf(out, "%i", val);
    } else {
        sprintf(out, "+%i", val);
    }
}

void c_compiler_codegen_generate_structure_push(c_compiler_resolver_entity_t *entity, c_compiler_history_t *history, s32 start_pos) {
    c_compiler_asm_push("; STRUCTURE PUSH");
    s16 structure_size = c_compiler_align_value(entity->data_type.type_size, C_COMPILER_DATA_SIZE_DWORD);
    s32 pushes = structure_size / C_COMPILER_DATA_SIZE_DWORD;
    for (s32 i = pushes - 1; i >= start_pos; i--)
    {
        char fmt[10];
        s32 chunk_offset = (i * C_COMPILER_DATA_SIZE_DWORD);
        c_compiler_codegen_plus_or_minus_string_for_value(fmt, chunk_offset, sizeof(fmt));
        c_compiler_asm_push_ins_push_with_data("dword [%s%s]", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value", 0, &(c_compiler_stack_frame_data_t){.data_type = entity->data_type}, "ebx", fmt);
    }
    c_compiler_asm_push("; END STRUCTURE PUSH");
    c_compiler_codegen_response_acknowledge(C_COMPILER_RESPONSE_SET(.flags = C_COMPILER_RESPONSE_FLAG_PUSHED_STRUCTURE));
}

void c_compiler_codegen_generate_statement_return_exp(c_compiler_node_t *node) {
    c_compiler_codegen_response_expect();
    c_compiler_codegen_generate_expressionable(node->stmt.return_stmt.exp, c_compiler_history_begin(C_COMPILER_IS_STATEMENT_RETURN));
    c_compiler_data_type_t data_type;
    c_assert(c_compiler_asm_datatype_back(&data_type));
    if (c_compiler_datatype_is_struct_or_union_non_pointer(&data_type)) {
        c_compiler_asm_push("mov edx, [ebp+8]");
        c_compiler_codegen_generate_move_struct(&data_type, "edx", 0);
        c_compiler_asm_push("mov eax, [ebp+8]");
        return;
    }
    c_compiler_asm_push_ins_pop("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
}

void c_compiler_codegen_generate_statement_return(c_compiler_node_t *node) {
    if (node->stmt.return_stmt.exp) {
        c_compiler_codegen_generate_statement_return_exp(node);
    }

    c_compiler_codegen_stack_add_no_compile_time_stack_frame_restore(C_COMPILER_ALIGN(c_compiler_function_node_stack_size(node->binded.function)));
    c_compiler_asm_pop_ebp_no_stack_frame_restore();
    c_compiler_asm_push("ret");
}

// dependancy
void c_compiler_codegen_generate_else_or_else_if(c_compiler_node_t *node, s32 end_label_id);
void c_compiler_codegen_generate_if_stmt(c_compiler_node_t *node);

void c_compiler_codegen_generate_else_stmt(c_compiler_node_t *node) {
    c_compiler_codegen_generate_body(node->stmt.else_stmt.body_node, c_compiler_history_begin(0));
}

void c_compiler_codegen_generate_else_or_else_if(c_compiler_node_t *node, s32 end_label_id) {
    if (node->type == C_COMPILER_NODE_TYPE_STATEMENT_IF) {
        c_compiler_codegen_generate_if_stmt(node);
    } else if (node->type == C_COMPILER_NODE_TYPE_STATEMENT_ELSE) {
        c_compiler_codegen_generate_else_stmt(node);
    } else {
        c_compiler_error(current_process, "unexpected keyword");
    }
}

void c_compiler_codegen_generate_if_stmt(c_compiler_node_t *node) {
    s32 end_label_id = c_compiler_codegen_label_count();
    c_compiler_codegen_generate_expressionable(node->stmt.if_stmt.cond_node, c_compiler_history_begin(0));
    c_compiler_asm_push_ins_pop("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
    c_compiler_asm_push("cmp eax, 0");
    c_compiler_asm_push("je .if_%i", end_label_id);
    c_compiler_codegen_generate_body(node->stmt.if_stmt.body_node, c_compiler_history_begin(C_COMPILER_IS_ALONE_STATEMENT));
    c_compiler_asm_push("jmp .if_end_%i", end_label_id);
    c_compiler_asm_push(".if_%i:", end_label_id);

    if (node->stmt.if_stmt.next) {
        c_compiler_codegen_generate_else_or_else_if(node->stmt.if_stmt.next, end_label_id);
    }
    c_compiler_asm_push(".if_end_%i:", end_label_id);
}

void c_compiler_codegen_generate_while_stmt(c_compiler_node_t *node) {
    c_compiler_codegen_begin_entry_exit_point();
    s32 while_start_id = c_compiler_codegen_label_count();
    s32 while_end_id = c_compiler_codegen_label_count();
    c_compiler_asm_push(".while_start_%i:", while_start_id);
    c_compiler_codegen_generate_expressionable(node->stmt.while_stmt.exp_node, c_compiler_history_begin(0));
    c_compiler_asm_push_ins_pop("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
    c_compiler_asm_push("cmp eax, 0");
    c_compiler_asm_push("je .while_end_%i", while_end_id);
    c_compiler_codegen_generate_body(node->stmt.while_stmt.body_node, c_compiler_history_begin(C_COMPILER_IS_ALONE_STATEMENT));
    c_compiler_asm_push("jmp .while_start_%i", while_start_id);
    c_compiler_asm_push(".while_end_%i:", while_end_id);
    c_compiler_codegen_end_entry_exit_point();
}

void c_compiler_codegen_generate_do_while_stmt(c_compiler_node_t *node) {
    c_compiler_codegen_begin_entry_exit_point();
    s32 do_while_start_id = c_compiler_codegen_label_count();
    c_compiler_asm_push(".do_while_start_%i:", do_while_start_id);
    c_compiler_codegen_generate_body(node->stmt.do_while_stmt.body_node, c_compiler_history_begin(C_COMPILER_IS_ALONE_STATEMENT));
    c_compiler_codegen_generate_expressionable(node->stmt.do_while_stmt.exp_node, c_compiler_history_begin(0));
    c_compiler_asm_push_ins_pop("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
    c_compiler_asm_push("cmp eax, 0");
    c_compiler_asm_push("jne .do_while_start_%i", do_while_start_id);
    c_compiler_codegen_end_entry_exit_point();
}

void c_compiler_codegen_generate_for_stmt(c_compiler_node_t *node) {
    c_compiler_for_stmt_t *for_stmt = &node->stmt.for_stmt;
    s32 for_loop_start_id = c_compiler_codegen_label_count();
    s32 for_loop_end_id = c_compiler_codegen_label_count();
    if (for_stmt->init_node)  {
        c_compiler_codegen_generate_expressionable(for_stmt->init_node, c_compiler_history_begin(0));
        c_compiler_asm_push_ins_pop_or_ignore("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
    }

    c_compiler_asm_push("jmp .for_loop%i", for_loop_start_id);
    c_compiler_codegen_begin_entry_exit_point();
    if (for_stmt->loop_node) {
        c_compiler_codegen_generate_expressionable(for_stmt->loop_node, c_compiler_history_begin(0));
        c_compiler_asm_push_ins_pop_or_ignore("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
    }

    c_compiler_asm_push(".for_loop%i:", for_loop_start_id);
    if (for_stmt->cond_node) {
        c_compiler_codegen_generate_expressionable(for_stmt->cond_node, c_compiler_history_begin(0));
        c_compiler_asm_push_ins_pop_or_ignore("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
        c_compiler_asm_push("cmp eax, 0");
        c_compiler_asm_push("je .for_loop_end%i", for_loop_end_id);
    }

    if (for_stmt->body_node) {
        c_compiler_codegen_generate_body(for_stmt->body_node, c_compiler_history_begin(C_COMPILER_IS_ALONE_STATEMENT));
    }

    if (for_stmt->loop_node) {
        c_compiler_codegen_generate_expressionable(for_stmt->loop_node, c_compiler_history_begin(0));
        c_compiler_asm_push_ins_pop_or_ignore("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");
    }

    c_compiler_asm_push("jmp .for_loop%i", for_loop_start_id);
    c_compiler_asm_push(".for_loop_end%i:", for_loop_end_id);

    c_compiler_codegen_end_entry_exit_point();
}

void c_compiler_codegen_generate_switch_default_stmt(c_compiler_node_t *node) {
    c_compiler_asm_push("; DEFAULT CASE");
    c_compiler_code_generator_t *generator = current_process->generator;
    c_compiler_code_gen_switch_statement_t *switch_stmt_data = &generator->switch_stmt;
    c_compiler_asm_push(".switch_stmt_%i_case_default:", switch_stmt_data->current_id);
}

void c_compiler_codegen_generate_switch_stmt_case_jumps(c_compiler_node_t *node) {
    c_array_set_peek_pointer(node->stmt.switch_stmt.cases, 0);
    c_compiler_parsed_switch_case_t *switch_case = c_array_peek(node->stmt.switch_stmt.cases);
    while (switch_case) {
        c_compiler_asm_push("cmp eax, %i", switch_case->index);
        c_compiler_asm_push("je .switch_stmt_%i_case_%i", c_compiler_codegen_switch_id(), switch_case->index);
        switch_case = c_array_peek(node->stmt.switch_stmt.cases);
    }

    if (node->stmt.switch_stmt.has_default_case) {
        c_compiler_asm_push("jmp .switch_stmt_%i_case_default", c_compiler_codegen_switch_id());
        return;
    }
    c_compiler_codegen_goto_exit_point_maintain_stack(node);
}

void c_compiler_codegen_generate_switch_stmt(c_compiler_node_t *node) {
    c_compiler_codegen_begin_entry_exit_point();
    c_compiler_codegen_begin_switch_statement();

    c_compiler_codegen_generate_expressionable(node->stmt.switch_stmt.exp, c_compiler_history_begin(0));
    c_compiler_asm_push_ins_pop_or_ignore("eax", C_COMPILER_STACK_FRAME_ELEMENT_TYPE_PUSHED_VALUE, "result_value");

    c_compiler_codegen_generate_switch_stmt_case_jumps(node);

    c_compiler_codegen_generate_body(node->stmt.switch_stmt.body, c_compiler_history_begin(C_COMPILER_IS_ALONE_STATEMENT));
    c_compiler_codegen_end_switch_statement();
    c_compiler_codegen_end_entry_exit_point();
}

void c_compiler_codegen_generate_switch_case_stmt(c_compiler_node_t *node) {
    c_compiler_node_t *case_stmt_exp = node->stmt.case_stmt.exp;
    c_assert(case_stmt_exp->type == C_COMPILER_NODE_TYPE_NUMBER);
    c_compiler_codegen_begin_case_statement(case_stmt_exp->ll_num);
    c_compiler_asm_push("; CASE %i", case_stmt_exp->ll_num);
    c_compiler_codegen_end_case_statement();
}

void c_compiler_codegen_generate_break_stmt(c_compiler_node_t *node) {
    c_compiler_codegen_goto_exit_point(node);
}

void c_compiler_codegen_generate_continue_stmt(c_compiler_node_t *node) {
    c_compiler_codegen_goto_entry_point(node);
}

void c_compiler_codegen_generate_goto_stmt(c_compiler_node_t *node) {
    c_compiler_asm_push("jmp label_%s", node->stmt.goto_stmt.label->s_val);
}

void c_compiler_codegen_generate_label(c_compiler_node_t *node) {
    c_compiler_asm_push("label_%s:", node->label.name->s_val);
}

void c_compiler_codegen_generate_scope_variable_for_list(c_compiler_node_t *var_list_node) {
    c_assert(var_list_node->type == C_COMPILER_NODE_TYPE_VARIABLE_LIST);
    c_array_set_peek_pointer(var_list_node->var_list.list, 0);
    c_compiler_node_t *var_node = c_array_peek_ptr(var_list_node->var_list.list);
    while (var_node) {
        c_compiler_codegen_generate_scope_variable(var_node);
        var_node = c_array_peek_ptr(var_list_node->var_list.list);
    }
}

void c_compiler_codegen_generate_statement(c_compiler_node_t *node, c_compiler_history_t *history) {
    switch (node->type) {
        case C_COMPILER_NODE_TYPE_EXPRESSION: {
            c_compiler_codegen_generate_exp_node(node, c_compiler_history_begin(history->flags));
        } break;
        case C_COMPILER_NODE_TYPE_UNARY: {
            c_compiler_codegen_generate_unary(node, c_compiler_history_begin(history->flags));
        } break;
        case C_COMPILER_NODE_TYPE_VARIABLE: {
            c_compiler_codegen_generate_scope_variable(node);
        } break;
        case C_COMPILER_NODE_TYPE_VARIABLE_LIST: {
            c_compiler_codegen_generate_scope_variable_for_list(node);
        } break;
        case C_COMPILER_NODE_TYPE_STATEMENT_IF: {
            c_compiler_codegen_generate_if_stmt(node);
        } break;
        case C_COMPILER_NODE_TYPE_STATEMENT_RETURN: {
            c_compiler_codegen_generate_statement_return(node);
        } break;
        case C_COMPILER_NODE_TYPE_STATEMENT_WHILE: {
            c_compiler_codegen_generate_while_stmt(node);
        } break;
        case C_COMPILER_NODE_TYPE_STATEMENT_DO_WHILE: {
            c_compiler_codegen_generate_do_while_stmt(node);
        } break;
        case C_COMPILER_NODE_TYPE_STATEMENT_FOR: {
            c_compiler_codegen_generate_for_stmt(node);
        } break;
        case C_COMPILER_NODE_TYPE_STATEMENT_BREAK: {
            c_compiler_codegen_generate_break_stmt(node);
        } break;
        case C_COMPILER_NODE_TYPE_STATEMENT_CONTINUE: {
            c_compiler_codegen_generate_continue_stmt(node);
        } break;
        case C_COMPILER_NODE_TYPE_STATEMENT_SWITCH: {
            c_compiler_codegen_generate_switch_stmt(node);
        } break;
        case C_COMPILER_NODE_TYPE_STATEMENT_CASE: {
            c_compiler_codegen_generate_switch_case_stmt(node);
        } break;
        case C_COMPILER_NODE_TYPE_STATEMENT_DEFAULT: {
            c_compiler_codegen_generate_switch_default_stmt(node);
        } break;
        case C_COMPILER_NODE_TYPE_STATEMENT_GOTO: {
            c_compiler_codegen_generate_goto_stmt(node);
        } break;
        case C_COMPILER_NODE_TYPE_LABEL: {
            c_compiler_codegen_generate_label(node);
        } break;
    }
    c_compiler_codegen_discard_unused_stack();
}

void c_compiler_codegen_generate_scope_no_new_scope(c_array_t *statements, c_compiler_history_t *history) {
    c_array_set_peek_pointer(statements, 0);
    c_compiler_node_t *statement_node = c_array_peek_ptr(statements);
    while (statement_node)     {
        c_compiler_codegen_generate_statement(statement_node, history);
        statement_node = c_array_peek_ptr(statements);
    }
}

void c_compiler_codegen_generate_stack_scope(c_array_t *statements, s16 scope_size, c_compiler_history_t *history) {
    c_compiler_codegen_new_scope(C_COMPILER_RESOLVER_SCOPE_FLAG_IS_STACK);
    c_compiler_codegen_generate_scope_no_new_scope(statements, history);
    c_compiler_codegen_finish_scope();
}

void c_compiler_codegen_generate_body(c_compiler_node_t *node, c_compiler_history_t *history) {
    c_compiler_codegen_generate_stack_scope(node->body.statements, node->body.size, history);
}

void c_compiler_codegen_generate_function_with_body(c_compiler_node_t *node) {
    c_compiler_codegen_register_function(node, 0);
    c_compiler_asm_push("global %s", node->func.name);
    c_compiler_asm_push("; %s function", node->func.name);
    c_compiler_asm_push("%s:", node->func.name);

    c_compiler_asm_push_ebp();
    c_compiler_asm_push("mov ebp, esp");
    c_compiler_codegen_stack_sub(C_COMPILER_ALIGN(c_compiler_function_node_stack_size(node)));
    c_compiler_codegen_new_scope(C_COMPILER_RESOLVER_DEFAULT_ENTITY_FLAG_IS_LOCAL_STACK);
    c_compiler_codegen_generate_function_arguments(c_compiler_function_node_argument_array(node));

    c_compiler_codegen_generate_body(node->func.body_n, c_compiler_history_begin(C_COMPILER_IS_ALONE_STATEMENT));
    c_compiler_codegen_finish_scope();
    c_compiler_codegen_stack_add(C_COMPILER_ALIGN(c_compiler_function_node_stack_size(node)));
    c_compiler_asm_pop_ebp();
    c_compiler_stackframe_assert_empty(current_function);
    c_compiler_asm_push("ret");
}
void c_compiler_codegen_generate_function(c_compiler_node_t *node) {
    current_function = node;
    if (c_compiler_function_node_is_prototype(node)) {
        c_compiler_codegen_generate_function_prototype(node);
        return;
    }
    c_compiler_codegen_generate_function_with_body(node);
}

void c_compiler_codegen_generate_root_node(c_compiler_node_t *node) {
    if(node->type == C_COMPILER_NODE_TYPE_FUNCTION) {
        c_compiler_codegen_generate_function(node);
    }
}

void c_compiler_codegen_generate_root() {
    c_compiler_asm_push("section .text");
    c_compiler_node_t *node = NULL;
    while ((node = c_compiler_codegen_node_next()) != NULL) {
        c_compiler_codegen_generate_root_node(node);
    }
}

boolean c_compiler_codegen_write_string_char_escaped(char c) {
    const char *c_out = NULL;
    switch (c) {
        case '\n': {
            c_out = "10";
        } break;
        case '\t': {
            c_out = "9";
        } break;
    }

    if (c_out) {
        c_compiler_asm_push_no_nl("%s, ", c_out);
    }
    return c_out != NULL;
}

void c_compiler_codegen_write_string(c_compiler_string_table_element_t *element) {
    c_compiler_asm_push_no_nl("%s: db ", element->label);
    s16 len = (s16)strlen(element->str);
    for (s32 i = 0; i < len; ++i) {
        char c = element->str[i];
        boolean handled = c_compiler_codegen_write_string_char_escaped(c);
        if (handled) {
            continue;
        }
        c_compiler_asm_push_no_nl("'%c', ", c);
    }
    c_compiler_asm_push_no_nl("0");
    c_compiler_asm_push("");
}

void c_compiler_codegen_write_strings() {
    c_compiler_code_generator_t *generator = current_process->generator;
    c_array_set_peek_pointer(generator->string_table, 0);
    c_compiler_string_table_element_t *element = c_array_peek_ptr(generator->string_table);
    while (element) {
        c_compiler_codegen_write_string(element);
        element = c_array_peek_ptr(generator->string_table);
    }
}

void c_compiler_codegen_generate_rod() {
    c_compiler_asm_push("section .rodata");
    c_compiler_codegen_write_strings();
}

void c_compiler_codegen_generate_data_section_add_ons() {
    c_compiler_asm_push("section .data");
    c_array_set_peek_pointer(current_process->generator->custom_data_section, 0);
    const char* str = c_array_peek_ptr(current_process->generator->custom_data_section);
    while(str) {
        c_compiler_asm_push(str);
        str = c_array_peek_ptr(current_process->generator->custom_data_section);
    }
}

s32 c_compiler_codegen(c_compiler_process_t*process) {
    current_process = process;
    x86_codegen.compiler = current_process;
    c_compiler_scope_create_root(process);
    c_array_set_peek_pointer(process->nodes, 0);
    c_compiler_codegen_new_scope(0);
    c_compiler_codegen_generate_data_section();
    c_array_set_peek_pointer(process->nodes, 0);
    c_compiler_codegen_generate_root();
    c_compiler_codegen_finish_scope();

    c_compiler_codegen_generate_data_section_add_ons();

    // read only data
    c_compiler_codegen_generate_rod();

    return 0;
}