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
#include "c_array.h"
#include "c_assert.h"

// external
#include <stdlib.h>

boolean c_compiler_resolver_result_failed(c_compiler_resolver_result_t *result) {
	return result->flags & C_COMPILER_RESOLVER_RESULT_FLAG_FAILED;
}

boolean c_compiler_resolver_result_ok(c_compiler_resolver_result_t *result) {
	return !c_compiler_resolver_result_failed(result);
}

boolean c_compiler_resolver_result_finished(c_compiler_resolver_result_t *result) {
	return result->flags & C_COMPILER_RESOLVER_RESULT_FLAG_RUNTIME_NEEDED_TO_FINISH_PATH;
}

c_compiler_resolver_entity_t *c_compiler_resolver_result_entity_root(c_compiler_resolver_result_t *result) {
	return result->entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_result_entity_next(c_compiler_resolver_entity_t *entity) {
	return entity->next;
}

c_compiler_resolver_entity_t *c_compiler_resolver_entity_clone(c_compiler_resolver_entity_t *entity) {
	if(!entity) {
		return NULL;
	}

	c_compiler_resolver_entity_t *new_entity = C_COMPILER_ALLOC(1, sizeof(c_compiler_resolver_entity_t));
	memcpy(new_entity, entity, sizeof(c_compiler_resolver_entity_t));
	return new_entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_result_entity(c_compiler_resolver_result_t *result) {
	if(c_compiler_resolver_result_failed(result)) {
		return NULL;
	}

	return result->entity;
}

c_compiler_resolver_result_t *c_compiler_resolver_new_result(c_compiler_resolver_process_t *process) {
	c_compiler_resolver_result_t *result = C_COMPILER_ALLOC(1, sizeof(c_compiler_resolver_result_t));
	result->data.entities = c_array_create(sizeof(c_compiler_resolver_entity_t *));
	return result;
}

void c_compiler_resolver_result_free(c_compiler_resolver_result_t *result) {
	c_array_free(result->data.entities);
	C_COMPILER_FREE(result);
}

c_compiler_resolver_scope_t *c_compiler_resolver_process_scope_current(c_compiler_resolver_process_t *process) {
	return process->scope.current;
}

void c_compiler_resolver_runtime_needed(c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *last_entity) {
	result->entity = last_entity;
	result->flags &= ~C_COMPILER_RESOLVER_RESULT_FLAG_RUNTIME_NEEDED_TO_FINISH_PATH;
}

void c_compiler_resolver_result_entity_push(c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *entity) {
	if(!result->first_entity_const) {
		result->first_entity_const = entity;
	}

	if(!result->last_entity) {
		result->entity = entity;
		result->last_entity = entity;
		result->count++;
		return;
	}

	result->last_entity->next = entity;
	entity->prev = result->last_entity;
	result->last_entity = entity;
	result->count++;
}

c_compiler_resolver_entity_t *c_compiler_resolver_result_peek(c_compiler_resolver_result_t *result) {
	return result->last_entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_result_peek_ignore_rule_entity(c_compiler_resolver_result_t *result) {
	c_compiler_resolver_entity_t *entity = c_compiler_resolver_result_peek(result);
	while(entity && entity->type == C_COMPILER_RESOLVER_ENTITY_TYPE_RULE) {
		entity = entity->prev;
	}

	return entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_result_pop(c_compiler_resolver_result_t *result) {
	c_compiler_resolver_entity_t *entity = result->last_entity;
	if(!result->entity) {
		return NULL;
	}

	if(result->entity == result->last_entity) {
		result->entity = result->last_entity->prev;
		result->last_entity = result->last_entity->prev;
		result->count--;
		goto out;
	}

	result->last_entity = result->last_entity->prev;
	result->count--;
out:
	if(result->count == 0) {
		result->first_entity_const = NULL;
		result->last_entity = NULL;
		result->entity = NULL;
	}
	entity->prev = NULL;
	entity->next = NULL;
	return entity;
}

c_array_t *c_compiler_resolver_array_data_vec(c_compiler_resolver_result_t *result) {
	return result->data.entities;
}

c_compiler_process_t *resolver_compiler(c_compiler_resolver_process_t *process) {
	return process->compiler;
}

c_compiler_resolver_scope_t *c_compiler_resolver_scope_current(c_compiler_resolver_process_t *process) {
	return process->scope.current;
}

c_compiler_resolver_scope_t *rc_compiler_esolver_scope_root(c_compiler_resolver_process_t *process) {
	return process->scope.root;
}

c_compiler_resolver_scope_t *c_compiler_resolver_new_scope_create() {
	c_compiler_resolver_scope_t *scope = C_COMPILER_ALLOC(1, sizeof(c_compiler_resolver_scope_t));
	scope->entities = c_array_create(sizeof(c_compiler_resolver_entity_t *));
	return scope;
}

c_compiler_resolver_scope_t *c_compiler_resolver_new_scope(c_compiler_resolver_process_t *resolver, void *private, s32 flags) {
	c_compiler_resolver_scope_t *scope = c_compiler_resolver_new_scope_create();
	if(!scope) {
		return NULL;
	}

	resolver->scope.current->next = scope;
	scope->prev = resolver->scope.current;
	resolver->scope.current = scope;
	scope->user_data = private;
	scope->flags = flags;
	return scope;
}

void c_compiler_resolver_finish_scope(c_compiler_resolver_process_t *resolver) {
	c_compiler_resolver_scope_t *scope = resolver->scope.current;
	resolver->scope.current = scope->prev;
	resolver->callbacks.delete_scope(scope);
	C_COMPILER_FREE(scope);
}

c_compiler_resolver_process_t *c_compiler_resolver_new_process(c_compiler_process_t *compiler, c_compiler_resolver_callbacks_t *callbacks) {
	c_compiler_resolver_process_t *process = C_COMPILER_ALLOC(1, sizeof(c_compiler_resolver_process_t));
	process->compiler = compiler;
	memcpy(&process->callbacks, callbacks, sizeof(process->callbacks));
	process->scope.root = c_compiler_resolver_new_scope_create();
	process->scope.current = process->scope.root;
	return process;
}

c_compiler_resolver_entity_t *c_compiler_resolver_create_new_entity(c_compiler_resolver_result_t *result, s32 type, void *private) {
	c_compiler_resolver_entity_t *entity = C_COMPILER_ALLOC(1, sizeof(c_compiler_resolver_entity_t));
	if(!entity) {
		return NULL;
	}

	entity->type = type;
	entity->user_data = private;
	return entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_create_new_entity_for_unsupported_node(c_compiler_resolver_result_t *result, c_compiler_node_t *node) {
	c_compiler_resolver_entity_t *entity = c_compiler_resolver_create_new_entity(result, C_COMPILER_RESOLVER_ENTITY_TYPE_UNSUPPORTED, NULL);
	if(!entity) {
		return NULL;
	}

	entity->node = node;
	entity->flags = C_COMPILER_RESOLVER_ENTITY_FLAG_NO_MERGE_WITH_LEFT_ENTITY | C_COMPILER_RESOLVER_ENTITY_FLAG_NO_MERGE_WITH_NEXT_ENTITY;
	return entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_create_new_entity_for_array_bracket(c_compiler_resolver_result_t *result, c_compiler_resolver_process_t *process, c_compiler_node_t *node, c_compiler_node_t *array_index_node, s32 index, c_compiler_data_type_t *data_type, void *private, c_compiler_resolver_scope_t *scope) {
	c_compiler_resolver_entity_t *entity = c_compiler_resolver_create_new_entity(result, C_COMPILER_RESOLVER_ENTITY_TYPE_ARRAY_BRACKET, private);
	if(!entity) {
		return NULL;
	}

	entity->scope = scope;
	c_assert(entity->scope);
	entity->name = NULL;
	entity->data_type = *data_type;
	entity->node = node;
	entity->array.index = index;
	entity->array.data_type = *data_type;
	entity->array.array_index_node = array_index_node;
	s32 array_index_val = 1;
	if(array_index_node->type == C_COMPILER_NODE_TYPE_NUMBER) {
		array_index_val = array_index_node->ll_num;
	}
	entity->offset = c_compiler_array_offset(data_type, index, array_index_val);
	return entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_create_new_entity_for_merged_array_bracket(c_compiler_resolver_result_t *result, c_compiler_resolver_process_t *process, c_compiler_node_t *node, c_compiler_node_t *array_index_node, s32 index, c_compiler_data_type_t *data_type, void *private, c_compiler_resolver_scope_t *scope) {
	c_compiler_resolver_entity_t *entity = c_compiler_resolver_create_new_entity(result, C_COMPILER_RESOLVER_ENTITY_TYPE_ARRAY_BRACKET, private);
	if(!entity) {
		return NULL;
	}

	entity->scope = scope;
	c_assert(entity->scope);
	entity->name = NULL;
	entity->data_type = *data_type;
	entity->node = node;
	entity->array.index = index;
	entity->array.data_type = *data_type;
	entity->array.array_index_node = array_index_node;
	return entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_create_new_unknown_entity(c_compiler_resolver_process_t *process, c_compiler_resolver_result_t *result, c_compiler_data_type_t *data_type, c_compiler_node_t *node, c_compiler_resolver_scope_t *scope, s32 offset) {
	c_compiler_resolver_entity_t *entity = c_compiler_resolver_create_new_entity(result, C_COMPILER_RESOLVER_ENTITY_TYPE_GENERAL, NULL);
	if(!entity) {
		return NULL;
	}

	entity->flags |= C_COMPILER_RESOLVER_ENTITY_FLAG_NO_MERGE_WITH_NEXT_ENTITY | C_COMPILER_RESOLVER_ENTITY_FLAG_NO_MERGE_WITH_LEFT_ENTITY;
	entity->scope = scope;
	entity->data_type = *data_type;
	entity->node = node;
	entity->offset = offset;
	return entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_create_new_unary_indirection_entity(c_compiler_resolver_process_t *process, c_compiler_resolver_result_t *result, c_compiler_node_t *node, s32 indirection_depth) {
	c_compiler_resolver_entity_t *entity = c_compiler_resolver_create_new_entity(result, C_COMPILER_RESOLVER_ENTITY_TYPE_UNARY_INDIRECTION, NULL);
	if(!entity) {
		return NULL;
	}

	entity->flags = C_COMPILER_RESOLVER_ENTITY_FLAG_NO_MERGE_WITH_LEFT_ENTITY | C_COMPILER_RESOLVER_ENTITY_FLAG_NO_MERGE_WITH_NEXT_ENTITY;
	entity->node = node;
	entity->indirection.depth = indirection_depth;
	return entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_create_new_unary_get_address_entity(c_compiler_resolver_process_t *process, c_compiler_resolver_result_t *result, c_compiler_data_type_t *data_type, c_compiler_node_t *node, c_compiler_resolver_scope_t *scope, s32 offset) {
	c_compiler_resolver_entity_t *entity = c_compiler_resolver_create_new_entity(result, C_COMPILER_RESOLVER_ENTITY_TYPE_UNARY_GET_ADDRESS, NULL);
	if(!entity) {
		return NULL;
	}

	entity->flags = C_COMPILER_RESOLVER_ENTITY_FLAG_NO_MERGE_WITH_LEFT_ENTITY | C_COMPILER_RESOLVER_ENTITY_FLAG_NO_MERGE_WITH_NEXT_ENTITY;
	entity->node = node;
	entity->scope = scope;

	entity->data_type = *data_type;
	entity->data_type.flags |= C_COMPILER_DATATYPE_FLAG_IS_POINTER;
	entity->data_type.pointer_depth++;
	return entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_create_new_cast_entity(c_compiler_resolver_process_t *process, c_compiler_resolver_scope_t *scope, c_compiler_data_type_t *cast_dtype) {
	c_compiler_resolver_entity_t *entity = c_compiler_resolver_create_new_entity(NULL, C_COMPILER_RESOLVER_ENTITY_TYPE_CAST, NULL);
	if(!entity) {
		return NULL;
	}

	entity->flags = C_COMPILER_RESOLVER_ENTITY_FLAG_NO_MERGE_WITH_LEFT_ENTITY | C_COMPILER_RESOLVER_ENTITY_FLAG_NO_MERGE_WITH_NEXT_ENTITY;
	entity->scope = scope;
	entity->data_type = *cast_dtype;
	return entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_create_new_entity_for_var_node_custom_scope(c_compiler_resolver_process_t *process, c_compiler_node_t *var_node, void *private, c_compiler_resolver_scope_t *scope, s32 offset) {
	c_assert(var_node->type == C_COMPILER_NODE_TYPE_VARIABLE);
	c_compiler_resolver_entity_t *entity = c_compiler_resolver_create_new_entity(NULL, C_COMPILER_RESOLVER_ENTITY_TYPE_VARIABLE, private);
	if(!entity) {
		return NULL;
	}

	entity->scope = scope;
	c_assert(entity->scope);
	entity->data_type = var_node->var.type;
	entity->var_data.data_type = var_node->var.type;
	entity->node = var_node;
	entity->name = var_node->var.name;
	entity->offset = offset;
	return entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_create_new_entity_for_var_node(c_compiler_resolver_process_t *process, c_compiler_node_t *var_node, void *private, s32 offset) {
	return c_compiler_resolver_create_new_entity_for_var_node_custom_scope(process, var_node, private, c_compiler_resolver_scope_current(process), offset);
}

c_compiler_resolver_entity_t *c_compiler_resolver_new_entity_for_var_node_no_push(c_compiler_resolver_process_t *process, c_compiler_node_t *var_node, void *private, s32 offset, c_compiler_resolver_scope_t *scope) {
	c_compiler_resolver_entity_t *entity = c_compiler_resolver_create_new_entity_for_var_node_custom_scope(process, var_node, private, scope, offset);
	if(!entity) {
		return NULL;
	}

	if(scope->flags & C_COMPILER_RESOLVER_SCOPE_FLAG_IS_STACK) {
		entity->flags |= C_COMPILER_RESOLVER_ENTITY_FLAG_IS_STACK;
	}

	return entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_new_entity_for_var_node(c_compiler_resolver_process_t *process, c_compiler_node_t *var_node, void *private, s32 offset) {
	c_compiler_resolver_entity_t *entity = c_compiler_resolver_new_entity_for_var_node_no_push(process, var_node, private, offset, c_compiler_resolver_process_scope_current(process));
	if(!entity) {
		return NULL;
	}

	c_array_push(process->scope.current->entities, &entity);
	return entity;
}

void c_compiler_resolver_new_entity_for_rule(c_compiler_resolver_process_t *process, c_compiler_resolver_result_t *result, c_compiler_resolver_entity_rule_t *rule) {
	c_compiler_resolver_entity_t *entity_rule = c_compiler_resolver_create_new_entity(result, C_COMPILER_RESOLVER_ENTITY_TYPE_RULE, NULL);
	entity_rule->rule = *rule;
	c_compiler_resolver_result_entity_push(result, entity_rule);
}

c_compiler_resolver_entity_t *c_compiler_resolver_make_entity(c_compiler_resolver_process_t *process, c_compiler_resolver_result_t *result, c_compiler_data_type_t *custom_dtype, c_compiler_node_t *node, c_compiler_resolver_entity_t *guided_entity, c_compiler_resolver_scope_t *scope) {
	c_compiler_resolver_entity_t *entity = NULL;
	s32 offset = guided_entity->offset;
	s32 flags = guided_entity->flags;
	switch(node->type) {
		case C_COMPILER_NODE_TYPE_VARIABLE:
		entity = c_compiler_resolver_new_entity_for_var_node_no_push(process, node, NULL, offset, scope);
		break;

		default:
		entity = c_compiler_resolver_create_new_unknown_entity(process, result, custom_dtype, node, scope, offset);
	}

	if(entity) {
		entity->flags |= flags;
		if(custom_dtype) {
			entity->data_type = *custom_dtype;
		}

		entity->user_data = process->callbacks.make_private(entity, node, offset, scope);
	}
	return entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_create_new_entity_for_function_call(c_compiler_resolver_result_t *result, c_compiler_resolver_process_t *process, c_compiler_resolver_entity_t *left_operand_entity, void *private) {
	c_compiler_resolver_entity_t *entity = c_compiler_resolver_create_new_entity(result, C_COMPILER_RESOLVER_ENTITY_TYPE_FUNCTION_CALL, private);
	if(!entity) {
		return NULL;
	}

	entity->data_type = left_operand_entity->data_type;
	entity->name = left_operand_entity->name;
	entity->func_call_data.arguments = c_array_create(sizeof(c_compiler_node_t *));
	return entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_register_function(c_compiler_resolver_process_t *process, c_compiler_node_t *func_node, void *private) {
	c_compiler_resolver_entity_t *entity = c_compiler_resolver_create_new_entity(NULL, C_COMPILER_RESOLVER_ENTITY_TYPE_FUNCTION, private);
	if(!entity) {
		return NULL;
	}

	entity->name = func_node->func.name;
	entity->node = func_node;
	entity->data_type = func_node->func.r_type;
	entity->scope = c_compiler_resolver_process_scope_current(process);
	c_array_push(process->scope.root->entities, &entity);
	return entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_create_new_entity_for_native_function(c_compiler_resolver_process_t *process, const char *name, c_compiler_symbol_t *native_func_symbol) {
	c_compiler_resolver_entity_t *entity = c_compiler_resolver_create_new_entity(NULL, C_COMPILER_RESOLVER_ENTITY_TYPE_NATIVE_FUNCTION, NULL);
	if(!entity) {
		return NULL;
	}

	c_compiler_datatype_set_void(&entity->data_type);
	c_compiler_make_function_node(&entity->data_type, name, NULL, NULL);
	entity->node = c_compiler_node_pop();
	entity->name = name;
	entity->native_func.symbol = native_func_symbol;
	entity->scope = c_compiler_resolver_process_scope_current(process);
	c_array_push(process->scope.root->entities, &entity);
	return entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_get_entity_in_scope_with_entity_type(c_compiler_resolver_result_t *result, c_compiler_resolver_process_t *resolver, c_compiler_resolver_scope_t *scope, const char *entity_name, s32 entity_type) {
	if(result && result->last_struct_union_entity) {
		c_compiler_resolver_scope_t *scope = result->last_struct_union_entity->scope;
		c_compiler_node_t *out_node = NULL;
		c_compiler_data_type_t *node_var_datatype = &result->last_struct_union_entity->data_type;
		s32 offset = c_compiler_struct_offset(resolver_compiler(resolver), node_var_datatype->type_str, entity_name, &out_node, 0, 0);
		if(node_var_datatype->type == C_COMPILER_DATA_TYPE_UNION) {
			offset = 0;
		}
		return c_compiler_resolver_make_entity(resolver, result, NULL, out_node, &(c_compiler_resolver_entity_t){.type = C_COMPILER_RESOLVER_ENTITY_TYPE_VARIABLE, .offset = offset}, scope);
	}

	// primitive
	c_array_set_peek_pointer_end(scope->entities);
	c_array_set_flag(scope->entities, C_ARRAY_FLAG_PEEK_DECREMENT);
	c_compiler_resolver_entity_t *current = c_array_peek_ptr(scope->entities);
	while(current) {
		if(entity_type != -1 && current->type != entity_type) {
			current = c_array_peek_ptr(scope->entities);
			continue;
		}

		if(C_COMPILER_STRING_EQUAL(current->name, entity_name)) {
			break;
		}

		current = c_array_peek_ptr(scope->entities);
	}

	return current;
}

c_compiler_resolver_entity_t *c_compiler_resolver_get_entity_for_type(c_compiler_resolver_result_t *result, c_compiler_resolver_process_t *resolver, const char *entity_name, s32 entity_type) {
	c_compiler_resolver_scope_t *scope = resolver->scope.current;
	c_compiler_resolver_entity_t *entity = NULL;
	while(scope) {
		entity = c_compiler_resolver_get_entity_in_scope_with_entity_type(result, resolver, scope, entity_name, entity_type);
		if(entity) {
			break;
		}

		scope = scope->prev;
	}

	if(entity) {
		memset(&entity->last_resolve, 0, sizeof(entity->last_resolve));
	}
	return entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_get_entity(c_compiler_resolver_result_t *result, c_compiler_resolver_process_t *resolver, const char *entity_name) {
	return  c_compiler_resolver_get_entity_for_type(result, resolver, entity_name, -1);
}

c_compiler_resolver_entity_t *c_compiler_resolver_get_entity_in_scope(c_compiler_resolver_result_t *result, c_compiler_resolver_process_t *resolver, c_compiler_resolver_scope_t *scope, const char *entity_name) {
	return  c_compiler_resolver_get_entity_in_scope_with_entity_type(result, resolver, scope, entity_name, -1);
}

c_compiler_resolver_entity_t *c_compiler_resolver_get_variable(c_compiler_resolver_result_t *result, c_compiler_resolver_process_t *resolver, const char *var_name) {
	return  c_compiler_resolver_get_entity_for_type(result, resolver, var_name, C_COMPILER_RESOLVER_ENTITY_TYPE_VARIABLE);
}

c_compiler_resolver_entity_t *c_compiler_resolver_get_variable_from_local_scope(c_compiler_resolver_process_t *resolver, const char *var_name) {
	c_compiler_resolver_result_t *result = c_compiler_resolver_new_result(resolver);
	return  c_compiler_resolver_get_entity_in_scope(result, resolver, c_compiler_resolver_scope_current(resolver), var_name);
}

c_compiler_resolver_entity_t *c_compiler_resolver_get_function_in_scope(c_compiler_resolver_result_t *result, c_compiler_resolver_process_t *resolver, const char *func_name, c_compiler_resolver_scope_t *scope) {
	c_compiler_resolver_entity_t *entity = c_compiler_resolver_get_entity_for_type(result, resolver, func_name, C_COMPILER_RESOLVER_ENTITY_TYPE_FUNCTION);

	if(!entity) {
		entity = c_compiler_resolver_get_entity_for_type(result, resolver, func_name, C_COMPILER_RESOLVER_ENTITY_TYPE_NATIVE_FUNCTION);
	}

	return entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_get_function(c_compiler_resolver_result_t *result, c_compiler_resolver_process_t *resolver, const char *func_name) {
	c_compiler_resolver_entity_t *entity = NULL;
	c_compiler_resolver_scope_t *scope = resolver->scope.root;
	entity = c_compiler_resolver_get_function_in_scope(result, resolver, func_name, scope);
	return entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_follow_for_name(c_compiler_resolver_process_t *resolver, const char *name, c_compiler_resolver_result_t *result) {
	c_compiler_resolver_entity_t *entity = c_compiler_resolver_entity_clone(c_compiler_resolver_get_entity(result, resolver, name));
	if(!entity) {
		return NULL;
	}

	c_compiler_resolver_result_entity_push(result, entity);

	// first found ident
	if(!result->identifier) {
		result->identifier = entity;
	}

	if(entity->type == C_COMPILER_RESOLVER_ENTITY_TYPE_VARIABLE && c_compiler_datatype_is_struct_or_union(&entity->var_data.data_type) || (entity->type == C_COMPILER_RESOLVER_ENTITY_TYPE_FUNCTION && c_compiler_datatype_is_struct_or_union(&entity->data_type))) {
		result->last_struct_union_entity = entity;
	}

	return entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_follow_identifier(c_compiler_resolver_process_t *resolver, c_compiler_node_t *node, c_compiler_resolver_result_t *result) {
	c_compiler_resolver_entity_t *entity = c_compiler_resolver_follow_for_name(resolver, node->s_val, result);
	if(!entity) {
		c_compiler_symbol_t *symbol = c_compiler_symresolver_get_symbol_for_native_function(resolver->compiler, node->s_val);
		if(symbol) {
			// native function
			entity = c_compiler_resolver_create_new_entity_for_native_function(resolver, symbol->name, symbol);
			c_compiler_resolver_result_entity_push(result, entity);
		}
	}
	if(entity) {
		entity->last_resolve.referencing_node = node;
	}
	return entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_follow_variable(c_compiler_resolver_process_t *resolver, c_compiler_node_t *var_node, c_compiler_resolver_result_t *result) {
	c_compiler_resolver_entity_t *entity = c_compiler_resolver_follow_for_name(resolver, var_node->var.name, result);
	return entity;
}

boolean c_compiler_resolver_do_indirection(c_compiler_resolver_entity_t *entity) {
	c_compiler_resolver_result_t *result = entity->result;
	return entity->type != C_COMPILER_RESOLVER_ENTITY_TYPE_FUNCTION_CALL && !(result->flags & C_COMPILER_RESOLVER_RESULT_FLAG_DOES_GET_ADDRESS) && entity->type != C_COMPILER_RESOLVER_ENTITY_TYPE_CAST;
}

c_compiler_resolver_entity_t *c_compiler_resolver_follow_struct_exp(c_compiler_resolver_process_t *resolver, c_compiler_node_t *node, c_compiler_resolver_result_t *result) {
	// a.b
	c_compiler_resolver_follow_part(resolver, node->exp.left, result);
	c_compiler_resolver_entity_t *left_entity = c_compiler_resolver_result_peek(result);
	c_compiler_resolver_entity_rule_t rule = {0};
	if(c_compiler_is_access_node_with_op(node, "->")) {
		// a->b (do not merge)
		rule.left.flags = C_COMPILER_RESOLVER_ENTITY_FLAG_NO_MERGE_WITH_NEXT_ENTITY;
		if(c_compiler_resolver_do_indirection(left_entity)) {
			// s32* a;
			// *a = 50;
			rule.right.flags = C_COMPILER_RESOLVER_ENTITY_FLAG_DO_INDIRECTION;
		}
	}

	c_compiler_resolver_new_entity_for_rule(resolver, result, &rule);
	c_compiler_resolver_follow_part(resolver, node->exp.right, result);
	return NULL;
}

c_compiler_resolver_entity_t *c_compiler_resolver_follow_array(c_compiler_resolver_process_t *resolver, c_compiler_node_t *node, c_compiler_resolver_result_t *result) {
	c_compiler_resolver_follow_part(resolver, node->exp.left, result);
	c_compiler_resolver_entity_t *left_entity = c_compiler_resolver_result_peek(result);
	c_compiler_resolver_follow_part(resolver, node->exp.right, result);
	return left_entity;
}

c_compiler_data_type_t *c_compiler_resolver_get_datatype(c_compiler_resolver_process_t *resolver, c_compiler_node_t *node) {
	c_compiler_resolver_result_t *result = c_compiler_resolver_follow(resolver, node);
	if(!c_compiler_resolver_result_ok(result)) {
		return NULL;
	}

	return &result->last_entity->data_type;
}

void c_compiler_resolver_build_function_call_arguments(c_compiler_resolver_process_t *resolver, c_compiler_node_t *argument_node, c_compiler_resolver_entity_t *root_func_call_entity, s32 *total_size_out) {
	if(c_compiler_is_argument_node(argument_node)) {
		c_compiler_resolver_build_function_call_arguments(resolver, argument_node->exp.left, root_func_call_entity, total_size_out);
		c_compiler_resolver_build_function_call_arguments(resolver, argument_node->exp.right, root_func_call_entity, total_size_out);
	} else if(argument_node->type == C_COMPILER_NODE_TYPE_EXPRESSION_PARENTHESES) {
		c_compiler_resolver_build_function_call_arguments(resolver, argument_node->parenthesis.exp, root_func_call_entity, total_size_out);
	} else if(c_compiler_node_valid(argument_node)) {
		c_array_push(root_func_call_entity->func_call_data.arguments, &argument_node);
		s32 stack_change = C_COMPILER_DATA_SIZE_DWORD;
		c_compiler_data_type_t *data_type = c_compiler_resolver_get_datatype(resolver, argument_node);
		if(data_type) {
			// 4 bytes unless struct
			stack_change = c_compiler_datatype_element_size(data_type);
			if(stack_change < C_COMPILER_DATA_SIZE_DWORD) {
				stack_change = C_COMPILER_DATA_SIZE_DWORD;
			}

			stack_change = c_compiler_align_value(stack_change, C_COMPILER_DATA_SIZE_DWORD);
		}
		*total_size_out += stack_change;
	}
}

c_compiler_resolver_entity_t *c_compiler_resolver_follow_function_call(c_compiler_resolver_process_t *resolver, c_compiler_resolver_result_t *result, c_compiler_node_t *node) {
	c_compiler_resolver_follow_part(resolver, node->exp.left, result);
	c_compiler_resolver_entity_t *left_entity = c_compiler_resolver_result_peek(result);

	c_compiler_resolver_entity_t *func_call_entity = c_compiler_resolver_create_new_entity_for_function_call(result, resolver, left_entity, NULL);
	c_assert(func_call_entity);
	func_call_entity->flags |= C_COMPILER_RESOLVER_ENTITY_FLAG_NO_MERGE_WITH_NEXT_ENTITY | C_COMPILER_RESOLVER_ENTITY_FLAG_NO_MERGE_WITH_LEFT_ENTITY;

	c_compiler_resolver_build_function_call_arguments(resolver, node->exp.right, func_call_entity, &func_call_entity->func_call_data.stack_size);

	c_compiler_resolver_result_entity_push(result, func_call_entity);
	return func_call_entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_follow_parentheses(c_compiler_resolver_process_t *resolver, c_compiler_node_t *node, c_compiler_resolver_result_t *result) {
	if(node->exp.left->type == C_COMPILER_NODE_TYPE_IDENTIFIER) {
		return c_compiler_resolver_follow_function_call(resolver, result, node);
	}

	return c_compiler_resolver_follow_exp(resolver, node->parenthesis.exp, result);
}

c_compiler_resolver_entity_t *c_compiler_resolver_follow_exp(c_compiler_resolver_process_t *resolver, c_compiler_node_t *node, c_compiler_resolver_result_t *result) {
	c_compiler_resolver_entity_t *entity = NULL;
	if(c_compiler_is_access_node(node)) {
		entity = c_compiler_resolver_follow_struct_exp(resolver, node, result);
	} else if(c_compiler_is_array_node(node)) {
		entity = c_compiler_resolver_follow_array(resolver, node, result);
	} else if(c_compiler_is_parentheses_node(node)) {
		entity = c_compiler_resolver_follow_parentheses(resolver, node, result);
	}
	return entity;
}

void c_compiler_resolver_array_bracket_set_flags(c_compiler_resolver_entity_t *bracket_entity, c_compiler_data_type_t *data_type, c_compiler_node_t *bracket_node, s32 index) {
	if(!(data_type->flags & C_COMPILER_DATATYPE_FLAG_IS_ARRAY) || c_compiler_array_brackets_count(data_type) <= index) {
		bracket_entity->flags = C_COMPILER_RESOLVER_ENTITY_FLAG_NO_MERGE_WITH_LEFT_ENTITY | C_COMPILER_RESOLVER_ENTITY_FLAG_NO_MERGE_WITH_NEXT_ENTITY | C_COMPILER_RESOLVER_ENTITY_FLAG_IS_POINTER_ARRAY_ENTITY;
	} else if(bracket_node->bracket.inner->type != C_COMPILER_NODE_TYPE_NUMBER) {
		bracket_entity->flags = C_COMPILER_RESOLVER_ENTITY_FLAG_NO_MERGE_WITH_LEFT_ENTITY | C_COMPILER_RESOLVER_ENTITY_FLAG_NO_MERGE_WITH_NEXT_ENTITY;
	} else {
		bracket_entity->flags = C_COMPILER_RESOLVER_ENTITY_FLAG_JUST_USE_OFFSET;
	}
}

c_compiler_resolver_entity_t *c_compiler_resolver_follow_array_bracket(c_compiler_resolver_process_t *resolver, c_compiler_node_t *node, c_compiler_resolver_result_t *result) {
	c_assert(node->type == C_COMPILER_NODE_TYPE_BRACKET);
	s32 index = 0;
	c_compiler_data_type_t data_type;
	c_compiler_resolver_scope_t *scope = NULL;
	c_compiler_resolver_entity_t *last_entity = c_compiler_resolver_result_peek_ignore_rule_entity(result);
	scope = last_entity->scope;
	data_type = last_entity->data_type;
	if(last_entity->type == C_COMPILER_RESOLVER_ENTITY_TYPE_ARRAY_BRACKET) {
		index = last_entity->array.index + 1;
	}

	if(data_type.flags & C_COMPILER_DATATYPE_FLAG_IS_ARRAY) {
		data_type.array.size = c_compiler_array_brackets_calculate_size_from_index(&data_type, data_type.array.brackets, index + 1);
	}

	// reduce the data type
	void *private = resolver->callbacks.new_array_entity(result, node);
	c_compiler_resolver_entity_t *array_bracket_entity = c_compiler_resolver_create_new_entity_for_array_bracket(result, resolver, node, node->bracket.inner, index, &data_type, private, scope);
	c_compiler_resolver_entity_rule_t rule = {0};
	c_compiler_resolver_array_bracket_set_flags(array_bracket_entity, &data_type, node, index);
	last_entity->flags |= C_COMPILER_RESOLVER_ENTITY_FLAG_USES_ARRAY_BRACKETS;
	if(array_bracket_entity->flags & C_COMPILER_RESOLVER_ENTITY_FLAG_IS_POINTER_ARRAY_ENTITY) {
		c_compiler_datatype_decrement_pointer(&array_bracket_entity->data_type);
	}

	c_compiler_resolver_result_entity_push(result, array_bracket_entity);
	return array_bracket_entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_follow_exp_parenthesis(c_compiler_resolver_process_t *resolver, c_compiler_node_t *node, c_compiler_resolver_result_t *result) {
	return c_compiler_resolver_follow_part_return_entity(resolver, node->parenthesis.exp, result);
}

c_compiler_resolver_entity_t *c_compiler_resolver_follow_unsupported_unary_node(c_compiler_resolver_process_t *resolver, c_compiler_node_t *node, c_compiler_resolver_result_t *result) {
	return c_compiler_resolver_follow_part_return_entity(resolver, node->unary.operand, result);
}

c_compiler_resolver_entity_t *c_compiler_resolver_follow_unsupported_node(c_compiler_resolver_process_t *resolver, c_compiler_node_t *node, c_compiler_resolver_result_t *result) {
	boolean followed = c_false;
	switch(node->type) {
		case C_COMPILER_NODE_TYPE_UNARY: {
			c_compiler_resolver_follow_unsupported_unary_node(resolver, node, result);
			followed = c_true;
		}break;
		default: {
			followed = c_false;
		}
	}

	c_compiler_resolver_entity_t *unsupported_entity = c_compiler_resolver_create_new_entity_for_unsupported_node(result, node);
	c_assert(unsupported_entity);
	c_compiler_resolver_result_entity_push(result, unsupported_entity);
	return unsupported_entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_follow_cast(c_compiler_resolver_process_t *resolver, c_compiler_node_t *node, c_compiler_resolver_result_t *result) {
	c_compiler_resolver_entity_t *operand_entity = NULL;
	c_compiler_resolver_follow_unsupported_node(resolver, node->cast.operand, result);
	operand_entity = c_compiler_resolver_result_peek(result);
	operand_entity->flags |= C_COMPILER_RESOLVER_ENTITY_FLAG_WAS_CASTED;

	c_compiler_resolver_entity_t *cast_entity = c_compiler_resolver_create_new_cast_entity(resolver, operand_entity->scope, &node->cast.data_type);
	if(c_compiler_datatype_is_struct_or_union(&node->cast.data_type)) {
		if(!cast_entity->scope) {
			cast_entity->scope = resolver->scope.current;
		}

		result->last_struct_union_entity = cast_entity;
	}

	c_compiler_resolver_result_entity_push(result, cast_entity);
	return cast_entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_follow_indirection(c_compiler_resolver_process_t *resolver, c_compiler_node_t *node, c_compiler_resolver_result_t *result) {
	// indirection **a.b *a.b *****k
	c_compiler_resolver_follow_part(resolver, node->unary.operand, result);

	c_compiler_resolver_entity_t *last_entity = c_compiler_resolver_result_peek(result);
	if(!last_entity) {
		last_entity = c_compiler_resolver_follow_unsupported_node(resolver, node->unary.operand, result);
	}
	c_compiler_resolver_entity_t *unary_indirection_entity = c_compiler_resolver_create_new_unary_indirection_entity(resolver, result, node, node->unary.indirection.depth);
	c_compiler_resolver_result_entity_push(result, unary_indirection_entity);
	return unary_indirection_entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_follow_unary_address(c_compiler_resolver_process_t *resolver, c_compiler_node_t *node, c_compiler_resolver_result_t *result) {
	// &a.b.c
	result->flags |= C_COMPILER_RESOLVER_RESULT_FLAG_DOES_GET_ADDRESS;
	c_compiler_resolver_follow_part(resolver, node->unary.operand, result);
	c_compiler_resolver_entity_t *last_entity = c_compiler_resolver_result_peek(result);
	c_compiler_resolver_entity_t *unary_address_entity = c_compiler_resolver_create_new_unary_get_address_entity(resolver, result, &last_entity->data_type, node, last_entity->scope, last_entity->offset);
	c_compiler_resolver_result_entity_push(result, unary_address_entity);
	return unary_address_entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_follow_unary(c_compiler_resolver_process_t *resolver, c_compiler_node_t *node, c_compiler_resolver_result_t *result) {
	c_compiler_resolver_entity_t *result_entity = NULL;
	if(c_compiler_op_is_indirection(node->unary.op)) {
		result_entity = c_compiler_resolver_follow_indirection(resolver, node, result);
	} else if(c_compiler_op_is_address(node->unary.op)) {
		result_entity = c_compiler_resolver_follow_unary_address(resolver, node, result);
	}

	return result_entity;
}

c_compiler_resolver_entity_t *c_compiler_resolver_follow_part_return_entity(c_compiler_resolver_process_t *resolver, c_compiler_node_t *node, c_compiler_resolver_result_t *result) {
	c_compiler_resolver_entity_t *entity = NULL;
	switch(node->type) {
		case C_COMPILER_NODE_TYPE_IDENTIFIER: {
			entity = c_compiler_resolver_follow_identifier(resolver, node, result);
		} break;
		case C_COMPILER_NODE_TYPE_VARIABLE: {
			entity = c_compiler_resolver_follow_variable(resolver, node, result);
		} break;
		case C_COMPILER_NODE_TYPE_EXPRESSION: {
			entity = c_compiler_resolver_follow_exp(resolver, node, result);
		} break;
		case C_COMPILER_NODE_TYPE_BRACKET: {
			entity = c_compiler_resolver_follow_array_bracket(resolver, node, result);
		} break;
		case C_COMPILER_NODE_TYPE_EXPRESSION_PARENTHESES: {
			entity = c_compiler_resolver_follow_exp_parenthesis(resolver, node, result);
		} break;
		case C_COMPILER_NODE_TYPE_CAST: {
			entity = c_compiler_resolver_follow_cast(resolver, node, result);
		} break;
		case C_COMPILER_NODE_TYPE_UNARY: {
			entity = c_compiler_resolver_follow_unary(resolver, node, result);
		} break;
		default: {
			entity = c_compiler_resolver_follow_unsupported_node(resolver, node, result);
		}
	}

	if(entity) {
		entity->result = result;
		entity->resolver = resolver;
	}

	return entity;
}

void c_compiler_resolver_follow_part(c_compiler_resolver_process_t *resolver, c_compiler_node_t *node, c_compiler_resolver_result_t *result) {
	c_compiler_resolver_follow_part_return_entity(resolver, node, result);
}

void c_compiler_resolver_rule_apply(c_compiler_resolver_entity_t *rule_entity, c_compiler_resolver_entity_t *left_entity, c_compiler_resolver_entity_t *right_entity) {
	c_assert(rule_entity->type == C_COMPILER_RESOLVER_ENTITY_TYPE_RULE);
	if(left_entity) {
		left_entity->flags |= rule_entity->rule.left.flags;
	}

	if(right_entity) {
		right_entity->flags |= rule_entity->rule.right.flags;
	}
}

void c_compiler_resolver_push_c_array_of_entities(c_compiler_resolver_result_t *result, c_array_t *vec) {
	c_array_set_peek_pointer_end(vec);
	c_array_set_flag(vec, C_ARRAY_FLAG_PEEK_DECREMENT);
	c_compiler_resolver_entity_t *entity = c_array_peek_ptr(vec);
	while(entity) {
		c_compiler_resolver_result_entity_push(result, entity);
		entity = c_array_peek_ptr(vec);
	}
}

void c_compiler_resolver_execute_rules(c_compiler_resolver_process_t *resolver, c_compiler_resolver_result_t *result) {
	c_array_t *saved_entities = c_array_create(sizeof(c_compiler_resolver_entity_t *));
	c_compiler_resolver_entity_t *entity = c_compiler_resolver_result_pop(result);
	c_compiler_resolver_entity_t *last_processed_entity = NULL;
	while(entity) {
		if(entity->type == C_COMPILER_RESOLVER_ENTITY_TYPE_RULE) {
			c_compiler_resolver_entity_t *left_entity = c_compiler_resolver_result_pop(result);
			c_compiler_resolver_rule_apply(entity, left_entity, last_processed_entity);
			entity = left_entity;
		}

		c_array_push(saved_entities, &entity);
		last_processed_entity = entity;
		entity = c_compiler_resolver_result_pop(result);
	}

	c_compiler_resolver_push_c_array_of_entities(result, saved_entities);
}

c_compiler_resolver_entity_t *c_compiler_resolver_merge_compile_time_result(c_compiler_resolver_process_t *resolver, c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *left_entity, c_compiler_resolver_entity_t *right_entity) {
	if(left_entity && right_entity) {
		if(left_entity->flags & C_COMPILER_RESOLVER_ENTITY_FLAG_NO_MERGE_WITH_NEXT_ENTITY || right_entity->flags & C_COMPILER_RESOLVER_ENTITY_FLAG_NO_MERGE_WITH_LEFT_ENTITY) {
			return NULL;
		}

		c_compiler_resolver_entity_t *result_entity = resolver->callbacks.merge_entities(resolver, result, left_entity, right_entity);
		if(!result_entity) {
			return NULL;
		}

		return result_entity;
	}
	return NULL;
}

void c_compiler_resolver_internal_merge_compile_times(c_compiler_resolver_process_t *resolver, c_compiler_resolver_result_t *result) {
	c_array_t *saved_entities = c_array_create(sizeof(c_compiler_resolver_entity_t *));
	for(;;) {
		c_compiler_resolver_entity_t *right_entity = c_compiler_resolver_result_pop(result);
		c_compiler_resolver_entity_t *left_entity = c_compiler_resolver_result_pop(result);
		if(!right_entity) {
			break;
		}

		if(!left_entity) {
			// only one entity
			c_compiler_resolver_result_entity_push(result, right_entity);
			break;
		}

		c_compiler_resolver_entity_t *merged_entity = c_compiler_resolver_merge_compile_time_result(resolver, result, left_entity, right_entity);
		if(merged_entity) {
			c_compiler_resolver_result_entity_push(result, merged_entity);
			continue;
		}

		right_entity->flags |= C_COMPILER_RESOLVER_ENTITY_FLAG_NO_MERGE_WITH_LEFT_ENTITY;
		c_array_push(saved_entities, &right_entity);
		// left entity goes back to the result. might be able to merge with next entity
		c_compiler_resolver_result_entity_push(result, left_entity);
	}

	c_compiler_resolver_push_c_array_of_entities(result, saved_entities);
	c_array_free(saved_entities);
}

void c_compiler_resolver_merge_compile_times(c_compiler_resolver_process_t *resolver, c_compiler_resolver_result_t *result) {
	s32 total_entities = 0;
	do {
		total_entities = result->count;
		c_compiler_resolver_internal_merge_compile_times(resolver, result);
	} while(total_entities != 1 && total_entities != result->count);
}

void c_compiler_resolver_finalize_result_flags(c_compiler_resolver_process_t *resolver, c_compiler_resolver_result_t *result) {
	s32 flags = C_COMPILER_RESOLVER_RESULT_FLAG_FIRST_ENTITY_PUSH_VALUE;
	c_compiler_resolver_entity_t *entity = result->entity;
	c_compiler_resolver_entity_t *first_entity = entity;
	c_compiler_resolver_entity_t *last_entity = result->last_entity;
	boolean does_get_address = c_false;
	if(entity == last_entity) {
		if(last_entity->type == C_COMPILER_RESOLVER_ENTITY_TYPE_VARIABLE && c_compiler_datatype_is_struct_or_union_non_pointer(&last_entity->data_type)) {
			flags |= C_COMPILER_RESOLVER_RESULT_FLAG_FIRST_ENTITY_LOAD_TO_EBX;
			flags &= ~C_COMPILER_RESOLVER_RESULT_FLAG_FIRST_ENTITY_PUSH_VALUE;
		}

		result->flags = flags;
		return;
	}

	while(entity) {
		if(entity->flags & C_COMPILER_RESOLVER_ENTITY_FLAG_DO_INDIRECTION) {
			// address of the first entity, since we have indirection
			flags |= C_COMPILER_RESOLVER_RESULT_FLAG_FIRST_ENTITY_LOAD_TO_EBX | C_COMPILER_RESOLVER_RESULT_FLAG_FINAL_INDIRECTION_REQUIRED_FOR_VALUE;
			flags &= ~C_COMPILER_RESOLVER_RESULT_FLAG_FIRST_ENTITY_PUSH_VALUE;
		}

		if(entity->type == C_COMPILER_RESOLVER_ENTITY_TYPE_UNARY_GET_ADDRESS) {
			flags |= C_COMPILER_RESOLVER_RESULT_FLAG_FIRST_ENTITY_LOAD_TO_EBX | C_COMPILER_RESOLVER_RESULT_FLAG_DOES_GET_ADDRESS;
			flags &= ~C_COMPILER_RESOLVER_RESULT_FLAG_FIRST_ENTITY_PUSH_VALUE | C_COMPILER_RESOLVER_RESULT_FLAG_FINAL_INDIRECTION_REQUIRED_FOR_VALUE;
			does_get_address = c_true;
		}

		if(entity->type == C_COMPILER_RESOLVER_ENTITY_TYPE_FUNCTION_CALL) {
			flags |= C_COMPILER_RESOLVER_RESULT_FLAG_FIRST_ENTITY_LOAD_TO_EBX;
			flags &= ~C_COMPILER_RESOLVER_RESULT_FLAG_FIRST_ENTITY_PUSH_VALUE;
		}

		if(entity->type == C_COMPILER_RESOLVER_ENTITY_TYPE_ARRAY_BRACKET) {
			if(entity->data_type.flags & C_COMPILER_DATATYPE_FLAG_IS_POINTER) {
				flags |= C_COMPILER_RESOLVER_RESULT_FLAG_FIRST_ENTITY_PUSH_VALUE;
				flags &= ~C_COMPILER_RESOLVER_RESULT_FLAG_FIRST_ENTITY_LOAD_TO_EBX;
			} else {
				flags |= C_COMPILER_RESOLVER_RESULT_FLAG_FIRST_ENTITY_LOAD_TO_EBX;
				flags &= ~C_COMPILER_RESOLVER_RESULT_FLAG_FIRST_ENTITY_PUSH_VALUE;
			}

			if(entity->flags & C_COMPILER_RESOLVER_ENTITY_FLAG_IS_POINTER_ARRAY_ENTITY) {
				flags |= C_COMPILER_RESOLVER_RESULT_FLAG_FINAL_INDIRECTION_REQUIRED_FOR_VALUE;
			}
		}

		if(entity->type == C_COMPILER_RESOLVER_ENTITY_TYPE_GENERAL) {
			flags |= C_COMPILER_RESOLVER_RESULT_FLAG_FIRST_ENTITY_LOAD_TO_EBX | C_COMPILER_RESOLVER_RESULT_FLAG_FINAL_INDIRECTION_REQUIRED_FOR_VALUE;
			flags &= ~C_COMPILER_RESOLVER_RESULT_FLAG_FIRST_ENTITY_PUSH_VALUE;
		}

		entity = entity->next;
	}

	if(last_entity->data_type.flags & C_COMPILER_DATATYPE_FLAG_IS_ARRAY && (!does_get_address && last_entity->type == C_COMPILER_RESOLVER_ENTITY_TYPE_VARIABLE && !(last_entity->flags & C_COMPILER_RESOLVER_ENTITY_FLAG_USES_ARRAY_BRACKETS))) {
		// char abc[50]; 
		// char* p = abc; 
		// abc[0];

		flags &= ~C_COMPILER_RESOLVER_RESULT_FLAG_FINAL_INDIRECTION_REQUIRED_FOR_VALUE;
	} else if(last_entity->type == C_COMPILER_RESOLVER_ENTITY_TYPE_VARIABLE) {
		flags |= C_COMPILER_RESOLVER_RESULT_FLAG_FINAL_INDIRECTION_REQUIRED_FOR_VALUE;
	}

	if(does_get_address) {
		flags &= ~C_COMPILER_RESOLVER_RESULT_FLAG_FINAL_INDIRECTION_REQUIRED_FOR_VALUE;
	}
	result->flags |= flags;
}

void c_compiler_resolver_finalize_unary(c_compiler_resolver_process_t *resolver, c_compiler_resolver_result_t *result, c_compiler_resolver_entity_t *entity) {
	c_compiler_resolver_entity_t *previous_entity = entity->prev;
	if(!previous_entity) {
		return;
	}

	entity->scope = previous_entity->scope;
	entity->data_type = previous_entity->data_type;
	entity->offset = previous_entity->offset;
	if(entity->type == C_COMPILER_RESOLVER_ENTITY_TYPE_UNARY_INDIRECTION) {
		s32 indirection_depth = entity->indirection.depth;
		entity->data_type.pointer_depth -= indirection_depth;
		if(entity->data_type.pointer_depth <= 0) {
			entity->data_type.flags &= ~C_COMPILER_DATATYPE_FLAG_IS_POINTER;
		}
	} else if(entity->type == C_COMPILER_RESOLVER_ENTITY_TYPE_UNARY_GET_ADDRESS) {
		entity->data_type.flags |= C_COMPILER_DATATYPE_FLAG_IS_POINTER;
		entity->data_type.pointer_depth++;
	}
}

void c_compiler_resolver_finalize_last_entity(c_compiler_resolver_process_t *resolver, c_compiler_resolver_result_t *result) {
	c_compiler_resolver_entity_t *last_entity = c_compiler_resolver_result_peek(result);
	switch(last_entity->type) {
		case C_COMPILER_RESOLVER_ENTITY_TYPE_UNARY_INDIRECTION:
		case C_COMPILER_RESOLVER_ENTITY_TYPE_UNARY_GET_ADDRESS:
		c_compiler_resolver_finalize_unary(resolver, result, last_entity);
		break;
	}
}

void c_compiler_resolver_finalize_result(c_compiler_resolver_process_t *resolver, c_compiler_resolver_result_t *result) {
	c_compiler_resolver_entity_t *first_entity = c_compiler_resolver_result_entity_root(result);
	if(!first_entity) {
		return;
	}
	resolver->callbacks.set_result_base(result, first_entity);
	c_compiler_resolver_finalize_result_flags(resolver, result);
	c_compiler_resolver_finalize_last_entity(resolver, result);
}

c_compiler_resolver_result_t *c_compiler_resolver_follow(c_compiler_resolver_process_t *resolver, c_compiler_node_t *node) {
	c_assert(resolver);
	c_assert(node);
	c_compiler_resolver_result_t *result = c_compiler_resolver_new_result(resolver);
	c_compiler_resolver_follow_part(resolver, node, result);
	if(!c_compiler_resolver_result_entity_root(result)) {
		result->flags |= C_COMPILER_RESOLVER_RESULT_FLAG_FAILED;
	}
	c_compiler_resolver_execute_rules(resolver, result);
	c_compiler_resolver_merge_compile_times(resolver, result);
	c_compiler_resolver_finalize_result(resolver, result);
	return result;
}