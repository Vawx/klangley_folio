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

void c_compiler_stackframe_pop(c_compiler_node_t *func_node) {
	c_compiler_stack_frame_t *frame = &func_node->func.frame;
	c_array_pop(frame->elements);
}

c_compiler_stack_frame_element_t *c_compiler_stackframe_back(c_compiler_node_t *func_node) {
	return c_array_back_or_null(func_node->func.frame.elements);
}

c_compiler_stack_frame_element_t *c_compiler_stackframe_back_expect(c_compiler_node_t *func_node, s32 expecting_type, const char *expecting_name) {
	c_compiler_stack_frame_element_t *element = c_compiler_stackframe_back(func_node);
	if(element && element->type != expecting_type || !C_COMPILER_STRING_EQUAL(element->name, expecting_name)) {
		return NULL;
	}
	return element;
}

void c_compiler_stackframe_pop_expecting(c_compiler_node_t *func_node, s32 expecting_type, const char *expecting_name) {
	c_compiler_stack_frame_t *frame = &func_node->func.frame;
	c_compiler_stack_frame_element_t *last_element = c_compiler_stackframe_back(func_node);
	c_assert(last_element);
	c_assert(last_element->type == expecting_type && C_COMPILER_STRING_EQUAL(last_element->name, expecting_name));
	c_compiler_stackframe_pop(func_node);
}

void c_compiler_stackframe_peek_start(c_compiler_node_t *func_node) {
	c_compiler_stack_frame_t *frame = &func_node->func.frame;
	c_array_set_peek_pointer_end(frame->elements);
	c_array_set_flag(frame->elements, C_ARRAY_FLAG_PEEK_DECREMENT);
}

c_compiler_stack_frame_element_t *c_compiler_stackframe_peek(c_compiler_node_t *func_node) {
	c_compiler_stack_frame_t *frame = &func_node->func.frame;
	return c_array_peek(frame->elements);
}


void c_compiler_stackframe_push(c_compiler_node_t *func_node, c_compiler_stack_frame_element_t *element) {
	c_compiler_stack_frame_t *frame = &func_node->func.frame;
	// The stack grows downwards 
	element->offset_from_base_ptr = (c_array_count(frame->elements) * C_COMPILER_STACK_PUSH_SIZE) * -1;
	c_array_push(frame->elements, element);
}

void c_compiler_stackframe_sub(c_compiler_node_t *func_node, s32 type, const char *name, s32 amount) {
	c_assert((amount % C_COMPILER_STACK_PUSH_SIZE) == 0);
	s32 total_pushes = amount / C_COMPILER_STACK_PUSH_SIZE;
	for(s32 i = 0; i < total_pushes; i++) {
		c_compiler_stackframe_push(func_node, &(c_compiler_stack_frame_element_t){.type = type, .name = name});
	}
}

void c_compiler_stackframe_add(c_compiler_node_t *func_node, s32 type, const char *name, s32 amount) {
	c_assert((amount % C_COMPILER_STACK_PUSH_SIZE) == 0);
	s32 total_pushes = amount / C_COMPILER_STACK_PUSH_SIZE;
	for(s32 i = 0; i < total_pushes; i++) {
		c_compiler_stackframe_pop(func_node);
	}
}

void c_compiler_stackframe_assert_empty(c_compiler_node_t *func_node) {
	c_compiler_stack_frame_t *frame = &func_node->func.frame;
	c_assert(c_array_count(frame->elements) == 0);
}