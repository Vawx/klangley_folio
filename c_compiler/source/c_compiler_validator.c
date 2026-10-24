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

static c_compiler_process_t *validator_current_compile_process = NULL;
static c_compiler_node_t *current_function = NULL;

void c_compiler_validate_variable(c_compiler_node_t* var_node);
void c_compiler_validate_body(c_compiler_body_t* body);

void c_compiler_validation_new_scope(s32 flags) {
	c_compiler_resolver_default_new_scope(validator_current_compile_process->resolver, flags);
}

void c_compiler_validation_end_scope() {
	c_compiler_resolver_default_finish_scope(validator_current_compile_process->resolver);
}

c_compiler_node_t *c_compiler_validation_next_tree_node() {
	return c_array_peek_ptr(validator_current_compile_process->node_tree);
}

void c_compiler_validate_initialize(c_compiler_process_t *process) {
	validator_current_compile_process = process;
	c_array_set_peek_pointer(process->node_tree, 0);
	c_compiler_symresolver_new_table(process);
}

void c_compiler_validate_destruct(c_compiler_process_t *process) {
	c_compiler_symresolver_end_table(process);
	c_array_set_peek_pointer(process->node_tree, 0);
}

void c_compiler_validate_symbol_unique(const char *name, const char *type_of_symbol, c_compiler_node_t *node) {
	struct symbol *sym = c_compiler_symresolver_get_symbol(validator_current_compile_process, name);
	if(sym) {
		c_compiler_node_error(node, "Cannot define %s you have already defined a symbol with the name %s", type_of_symbol, name);
	}
}

void c_compiler_validate_identifier(c_compiler_node_t *node) {
	c_compiler_resolver_result_t *result = c_compiler_resolver_follow(validator_current_compile_process->resolver, node);
	if(!c_compiler_resolver_result_ok(result)) {
		c_compiler_error(validator_current_compile_process, "The variable does not exist");
	}
}

void c_compiler_validate_expressionable(c_compiler_node_t *node) {
	if(node->type == C_COMPILER_NODE_TYPE_IDENTIFIER) {
		c_compiler_validate_identifier(node);
	}
}

void c_compiler_validate_return_node(c_compiler_node_t *node) {
	if(node->stmt.return_stmt.exp) {
		if(c_compiler_datatype_is_void_no_ptr(&current_function->func.r_type)) {
			c_compiler_node_error(node, "trying to return 'void' as type\n", current_function->func.name);
		}
		c_compiler_validate_expressionable(node->stmt.return_stmt.exp);
	}
}

void c_compiler_validate_if_stmt(c_compiler_node_t *node) {
	c_compiler_validation_new_scope(0);
	c_compiler_validate_body(&node->stmt.if_stmt.body_node->body);
	c_compiler_validation_end_scope();
}

void c_compiler_validate_statement(c_compiler_node_t *node) {
	switch(node->type) {
		case C_COMPILER_NODE_TYPE_VARIABLE: {
			c_compiler_validate_variable(node);
		} break;
		case C_COMPILER_NODE_TYPE_STATEMENT_RETURN: {
			c_compiler_validate_return_node(node);
		} break;
		case C_COMPILER_NODE_TYPE_STATEMENT_IF: {
			c_compiler_validate_if_stmt(node);
		} break;
		case C_COMPILER_NODE_TYPE_STATEMENT_FOR: {
			// todo
		} break;
		case C_COMPILER_NODE_TYPE_STATEMENT_WHILE: {
			// todo
		} break;
		case C_COMPILER_NODE_TYPE_STATEMENT_SWITCH: {
			// todo
		} break;
	}
}

void c_compiler_validate_body(c_compiler_body_t *body) {
	c_array_set_peek_pointer(body->statements, 0);
	c_compiler_node_t *statement = c_array_peek_ptr(body->statements);
	while(statement) {
		// validate the statement
		c_compiler_validate_statement(statement);
		statement = c_array_peek_ptr(body->statements);
	}
}

void c_compiler_validate_function_body(c_compiler_node_t *node) {
	c_compiler_validate_body(&node->body);
}

void c_compiler_validate_variable(c_compiler_node_t *var_node) {
	c_compiler_resolver_entity_t *entity = c_compiler_resolver_get_variable_from_local_scope(validator_current_compile_process->resolver, var_node->var.name);
	if(entity) {
		c_compiler_node_error(var_node, "You have already defined the variable %s in the given scope", var_node->var.name);
	}
	c_compiler_resolver_default_new_scope_entity(validator_current_compile_process->resolver, var_node, 0, 0);
}

void c_compiler_validate_function_argument(c_compiler_node_t *func_argument_var_node) {
	c_compiler_validate_variable(func_argument_var_node);
}

void c_compiler_validate_function_arguments(c_compiler_function_arguments_t *func_arguments) {
	c_array_t *func_arg_vec = func_arguments->vector;
	c_array_set_peek_pointer(func_arg_vec, 0);
	c_compiler_node_t *current = c_array_peek_ptr(func_arg_vec);
	while(current) {
		c_compiler_validate_function_argument(current);
		current = c_array_peek_ptr(func_arg_vec);
	}
}

void c_compiler_validate_function_node(c_compiler_node_t *node) {
	current_function = node;
	if(!(node->flags & C_COMPILER_NODE_FLAG_IS_FORWARD_DECLARATION)) {
		c_compiler_validate_symbol_unique(node->func.name, "function", node);
	}

	c_compiler_symresolver_register_symbol(validator_current_compile_process, node->func.name, C_COMPILER_SYMBOL_TYPE_NODE, node);
	c_compiler_validation_new_scope(0);

	// validate args
	c_compiler_validate_function_arguments(&node->func.args);

	// validate func body
	if(node->func.body_n) {
		c_compiler_validate_function_body(node->func.body_n);
	}
	c_compiler_validation_end_scope();

	current_function = NULL;
}

void c_compiler_validate_structure_node(c_compiler_node_t *node) {
	if(!(node->flags & C_COMPILER_NODE_FLAG_IS_FORWARD_DECLARATION)) {
		c_compiler_validate_symbol_unique(node->struct_or_union.name, "struct", node);
	}
	c_compiler_symresolver_register_symbol(validator_current_compile_process, node->struct_or_union.name, C_COMPILER_SYMBOL_TYPE_NODE, node);
}

void c_compiler_validate_union_node(c_compiler_node_t *node) {
	if(!(node->flags & C_COMPILER_NODE_FLAG_IS_FORWARD_DECLARATION)) {
		c_compiler_validate_symbol_unique(node->struct_or_union.name, "union", node);
	}
	c_compiler_symresolver_register_symbol(validator_current_compile_process, node->struct_or_union.name, C_COMPILER_SYMBOL_TYPE_NODE, node);

}

void c_compiler_validate_node(c_compiler_node_t *node) {
	switch(node->type) {
		case C_COMPILER_NODE_TYPE_FUNCTION: {
			c_compiler_validate_function_node(node);
		} break;
		case C_COMPILER_NODE_TYPE_STRUCT: {
			c_compiler_validate_structure_node(node);
		} break;
		case C_COMPILER_NODE_TYPE_UNION: {
			c_compiler_validate_union_node(node);
		} break;
	}
}

s32 c_compiler_validate_tree() {
	c_compiler_validation_new_scope(0);
	c_compiler_node_t *node = c_compiler_validation_next_tree_node();
	while(node) {
		c_compiler_validate_node(node);
		node = c_compiler_validation_next_tree_node();
	}
	c_compiler_validation_end_scope();
	return C_COMPILER_VALIDATION_OK;
}

s32 c_compiler_validate(c_compiler_process_t *process) {
	s32 res = 0;
	c_compiler_validate_initialize(process);
	res = c_compiler_validate_tree(process);
	c_compiler_validate_destruct(process);
	return res;
}