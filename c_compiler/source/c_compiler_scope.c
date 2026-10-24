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
#include <memory.h>
#include <stdlib.h>

c_compiler_scope_t *c_compiler_scope_alloc() {
	c_compiler_scope_t *scope = C_COMPILER_ALLOC(1, sizeof(c_compiler_scope_t));
	scope->entities = c_array_create(sizeof(void *));
	c_array_set_peek_pointer_end(scope->entities);
	c_array_set_flag(scope->entities, C_ARRAY_FLAG_PEEK_DECREMENT);
	return scope;
}

void c_compiler_scope_dealloc(c_compiler_scope_t *scope) {/*todo: impl*/}

c_compiler_scope_t *c_compiler_scope_create_root(c_compiler_process_t *process) {
	c_assert(!process->scope.root);
	c_assert(!process->scope.current);

	c_compiler_scope_t *root_scope = c_compiler_scope_alloc();
	process->scope.root = root_scope;
	process->scope.current = root_scope;
	return root_scope;
}

void c_compiler_scope_free_root(c_compiler_process_t *process) { 
	c_compiler_scope_dealloc(process->scope.root);
	process->scope.root = NULL;
	process->scope.current = NULL;
}

c_compiler_scope_t *c_compiler_scope_new(c_compiler_process_t *process, int flags) {
	c_assert(process->scope.root);
	c_assert(process->scope.current);

	c_compiler_scope_t *new_scope = c_compiler_scope_alloc();
	new_scope->flags = flags;
	new_scope->parent = process->scope.current;
	process->scope.current = new_scope;
	return new_scope;
}

void c_compiler_scope_iteration_start(c_compiler_scope_t *scope) {
	c_array_set_peek_pointer(scope->entities, 0);
	if(scope->entities->flags & C_ARRAY_FLAG_PEEK_DECREMENT) {
		c_array_set_peek_pointer_end(scope->entities);
	}
}

void c_compiler_scope_iteration_end(c_compiler_scope_t *scope) { /*todo: impl*/ }
void *c_compiler_scope_iterate_back(c_compiler_scope_t *scope) {
	if(c_array_count(scope->entities) == 0) {
		return NULL;
	}
	return c_array_peek_ptr(scope->entities);
}

void *c_compiler_scope_last_entity_at_scope(c_compiler_scope_t *scope) {
	if(c_array_count(scope->entities) == 0) {
		return NULL;
	}
	return c_array_back_ptr(scope->entities);
}

void *c_compiler_scope_last_entity_from_scope_stop_at(c_compiler_scope_t *scope, c_compiler_scope_t *stop_scope) {
	if(scope == stop_scope) {
		return NULL;
	}
	void *last = c_compiler_scope_last_entity_at_scope(scope);
	if(last) {
		return last;
	}

	c_compiler_scope_t *parent = scope->parent;
	if(parent) {
		return c_compiler_scope_last_entity_from_scope_stop_at(parent, stop_scope);
	}

	return NULL;
}

void *c_compiler_scope_last_entity_stop_at(c_compiler_process_t *process, c_compiler_scope_t *stop_scope) {
	return c_compiler_scope_last_entity_from_scope_stop_at(process->scope.current, stop_scope);
}

void *c_compiler_scope_last_entity(c_compiler_process_t *process) {
	return c_compiler_scope_last_entity_stop_at(process, NULL);
}

void c_compiler_scope_push(c_compiler_process_t *process, void *ptr, s32 elem_size) {
	c_array_push(process->scope.current->entities, &ptr);
	process->scope.current->size += elem_size;
}

void c_compiler_scope_finish(c_compiler_process_t *process) {
	c_compiler_scope_t *new_current_scope = process->scope.current->parent;
	c_compiler_scope_dealloc(process->scope.current);
	process->scope.current = new_current_scope;
	if(process->scope.root && !process->scope.current) {
		process->scope.root = NULL;
	}
}

c_compiler_scope_t *c_compiler_scope_current(c_compiler_process_t *process) {
	return process->scope.current;
}