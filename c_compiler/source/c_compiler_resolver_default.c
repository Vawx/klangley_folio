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

c_compiler_resolver_default_entity_data_t *c_compiler_resolver_default_entity_private(c_compiler_resolver_entity_t *entity) {
    return entity->user_data;
}

c_compiler_resolver_default_scope_data_t *c_compiler_resolver_default_scope_private(c_compiler_resolver_scope_t *scope) {
    return scope->user_data;
}

char* c_compiler_resolver_default_stack_asm_address(s32 stack_offset, char *out) {
    if (stack_offset < 0) {
        sprintf(out, "ebp%i", stack_offset);
        return out;
    }
    sprintf(out, "ebp+%i", stack_offset);
    return out;
}

c_compiler_resolver_default_entity_data_t* c_compiler_resolver_default_new_entity_data() {
    c_compiler_resolver_default_entity_data_t* entity_data = C_COMPILER_ALLOC(sizeof(c_compiler_resolver_default_entity_data_t), 1);
    return entity_data;
}

void c_compiler_resolver_default_global_asm_address(const char* name, s32 offset, char* address_out) {
    if (offset == 0) {
        sprintf(address_out, "%s", name);
        return;
    }
    sprintf(address_out, "%s+%i", name, offset);
}

void c_compiler_resolver_default_entity_data_set_address(c_compiler_resolver_default_entity_data_t* entity_data, c_compiler_node_t* var_node, s32 offset, s32 flags) {
    if (!var_node) {
        return;
    }

    if (!c_compiler_variable_node(var_node)->var.name) {
        return;
    }

    entity_data->offset = offset;
    if (flags & C_COMPILER_RESOLVER_DEFAULT_ENTITY_FLAG_IS_LOCAL_STACK) {
        c_compiler_resolver_default_stack_asm_address(offset, entity_data->address);
        sprintf(entity_data->base_address, "ebp");
    } else {
        c_compiler_resolver_default_global_asm_address(c_compiler_variable_node(var_node)->var.name, offset, entity_data->address);
        sprintf(entity_data->base_address, "%s", c_compiler_variable_node(var_node)->var.name);
    }
}

void* c_compiler_resolver_default_make_private(c_compiler_resolver_entity_t *entity, c_compiler_node_t *node, s32 offset, c_compiler_resolver_scope_t* scope) {
    c_compiler_resolver_default_entity_data_t* entity_data = c_compiler_resolver_default_new_entity_data();
    s32 entity_flags = 0x00;
    if (entity->flags & C_COMPILER_RESOLVER_ENTITY_FLAG_IS_STACK) {
        entity_flags |= C_COMPILER_RESOLVER_DEFAULT_ENTITY_FLAG_IS_LOCAL_STACK;
    }
    entity_data->offset = offset;
    entity_data->flags = entity_flags;
    entity_data->type = entity->type;
    if (c_compiler_variable_node(node)) {
        c_compiler_resolver_default_entity_data_set_address(entity_data, c_compiler_variable_node(node), offset, entity_flags);
    }
    return entity_data;
}

void c_compiler_resolver_default_set_result_base(c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *base_entity) {
    c_compiler_resolver_default_entity_data_t* data = c_compiler_resolver_default_entity_private(base_entity);
    if (!data) {
        return;
    }

    strncpy(result->base.base_address, data->base_address, sizeof(result->base.base_address));
    strncpy(result->base.address, data->address, sizeof(result->base.address));
    result->base.offset = data->offset;
}

c_compiler_resolver_default_entity_data_t* c_compiler_resolver_default_new_entity_data_for_var_node(c_compiler_node_t* var_node, s32 offset, s32 flags) {
    c_compiler_resolver_default_entity_data_t* entity_data = c_compiler_resolver_default_new_entity_data();
    c_assert(c_compiler_variable_node(var_node));
    entity_data->offset = offset;
    entity_data->flags = flags;
    entity_data->type = C_COMPILER_RESOLVER_DEFAULT_ENTITY_DATA_TYPE_VARIABLE;
    c_compiler_resolver_default_entity_data_set_address(entity_data, c_compiler_variable_node(var_node), offset,flags);
    return entity_data;
}

c_compiler_resolver_default_entity_data_t* c_compiler_resolver_default_new_entity_data_for_array_bracket(c_compiler_node_t* breacket_node) {
    c_compiler_resolver_default_entity_data_t* entity_data = c_compiler_resolver_default_new_entity_data();
    entity_data->type = C_COMPILER_RESOLVER_DEFAULT_ENTITY_DATA_TYPE_ARRAY_BRACKET;
    return entity_data;
}

c_compiler_resolver_default_entity_data_t* c_compiler_resolver_default_new_entity_data_for_function(c_compiler_node_t* func_node, s32 flags) {
    c_compiler_resolver_default_entity_data_t* entity_data = c_compiler_resolver_default_new_entity_data();
    entity_data->flags = flags;
    entity_data->type = C_COMPILER_RESOLVER_DEFAULT_ENTITY_DATA_TYPE_FUNCTION;
    c_compiler_resolver_default_global_asm_address(func_node->func.name, 0, entity_data->address);
    return entity_data;
}

c_compiler_resolver_entity_t* c_compiler_resolver_default_new_scope_entity(c_compiler_resolver_process_t* resolver, c_compiler_node_t* var_node, s32 offset, s32 flags) {
    c_assert(var_node->type == C_COMPILER_NODE_TYPE_VARIABLE);
    c_compiler_resolver_default_entity_data_t* entity_data = c_compiler_resolver_default_new_entity_data_for_var_node(c_compiler_variable_node(var_node), offset, flags);
    return c_compiler_resolver_new_entity_for_var_node(resolver, c_compiler_variable_node(var_node), entity_data, offset);
}

c_compiler_resolver_entity_t* c_compiler_resolver_default_register_function(c_compiler_resolver_process_t* resolver, c_compiler_node_t* func_node, s32 flags) {
    c_compiler_resolver_default_entity_data_t* private = c_compiler_resolver_default_new_entity_data_for_function(func_node, flags);
    return c_compiler_resolver_register_function(resolver, func_node, private);
}

void c_compiler_resolver_default_new_scope(c_compiler_resolver_process_t* resolver, s32 flags) {
    c_compiler_resolver_default_scope_data_t* scope_data = C_COMPILER_ALLOC(1, sizeof(c_compiler_resolver_default_scope_data_t));
    *scope_data |= flags;
    c_compiler_resolver_new_scope(resolver, scope_data, flags);
}

void c_compiler_resolver_default_finish_scope(c_compiler_resolver_process_t* resolver) {
    c_compiler_resolver_finish_scope(resolver);
}

void* c_compiler_resolver_default_new_array_entity(c_compiler_resolver_result_t* result, c_compiler_node_t* array_entity_node) {
    return c_compiler_resolver_default_new_entity_data_for_array_bracket(array_entity_node);
}

void c_compiler_resolver_default_delete_entity(c_compiler_resolver_entity_t* entity) {
    C_COMPILER_FREE(entity->user_data);
}

void c_compiler_resolver_default_delete_scope(c_compiler_resolver_scope_t* scope) {
    C_COMPILER_FREE(scope->user_data);
}

static void c_compiler_resolver_default_merge_array_calculate_out_offset(c_compiler_data_type_t *data_type, c_compiler_resolver_entity_t *entity, s32 *out_offset) {
    c_assert(entity->array.array_index_node->type == C_COMPILER_NODE_TYPE_NUMBER);
    s32 index_val = entity->array.array_index_node->ll_num;
    *(out_offset) += c_compiler_array_offset(data_type, entity->array.index, index_val);
}

c_compiler_resolver_entity_t *c_compiler_resolver_default_merge_entities(c_compiler_resolver_process_t* process, c_compiler_resolver_result_t* result, c_compiler_resolver_entity_t* left_entity, c_compiler_resolver_entity_t* right_entity) {
    s32 new_pos = left_entity->offset + right_entity->offset;
    return c_compiler_resolver_make_entity(process, result, &right_entity->data_type, left_entity->node, &(c_compiler_resolver_entity_t){.type=right_entity->type, .flags=left_entity->flags,.offset=new_pos,.array=right_entity->array}, left_entity->scope);
}

c_compiler_resolver_process_t *c_compiler_resolver_default_new_process(struct compile_process* compiler) {
    return c_compiler_resolver_new_process(compiler, &(c_compiler_resolver_callbacks_t){.new_array_entity=c_compiler_resolver_default_new_array_entity, .delete_entity=c_compiler_resolver_default_delete_entity,.delete_scope=c_compiler_resolver_default_delete_scope,.merge_entities=c_compiler_resolver_default_merge_entities,.make_private=c_compiler_resolver_default_make_private,.set_result_base=c_compiler_resolver_default_set_result_base });

}