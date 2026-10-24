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

void c_compiler_preprocessor_stddef_include(c_compiler_preprocessor_t *preprocessor, c_compiler_preprocessor_included_file_t *included_file) {}
void c_compiler_preprocessor_stdarg_internal_include(c_compiler_preprocessor_t *preprocessor, c_compiler_preprocessor_included_file_t *file);

// va_start(list, final_argument_in_function)
void c_compiler_native_va_start(c_compiler_generator_t *generator, c_compiler_native_function_t *func, c_array_t *arguments) {
	c_compiler_process_t *compiler = generator->compiler;
	if(c_array_count(arguments) != 2) {
		c_compiler_error(compiler, "va_start expects two arguments %i was provided", c_array_count(arguments));
	}

	c_compiler_node_t *list_arg = c_array_peek_ptr(arguments);
	c_compiler_node_t *stack_arg = c_array_peek_ptr(arguments);
	if(stack_arg->type != C_COMPILER_NODE_TYPE_IDENTIFIER) {
		c_compiler_error(compiler, "Expecting a valid stack argument for va_start");
	}
	generator->asm_push("; va_start on variable %s", stack_arg->s_val);
	c_array_set_peek_pointer(arguments, 0);
	generator->gen_exp(generator, stack_arg, C_COMPILER_EXPRESSION_GET_ADDRESS);

	c_compiler_resolver_result_t *result = c_compiler_resolver_follow(compiler->resolver, list_arg);
	c_assert(c_compiler_resolver_result_ok(result));
	c_compiler_resolver_entity_t *list_arg_entity = c_compiler_resolver_result_entity_root(result);
	c_compiler_generator_entity_address_t address_out = {0};
	generator->entity_address(generator, list_arg_entity, &address_out);
	generator->asm_push("mov dword [%s], ebx", address_out.address);
	generator->asm_push("; va_start end for variable %s", stack_arg->s_val);

	c_compiler_data_type_t void_datatype = {0};
	c_compiler_datatype_set_void(&void_datatype);
	generator->ret(&void_datatype, "0");
}

// __builtin_va_arg(list, 4);
void c_compiler_native__builtin_va_arg(c_compiler_generator_t *generator, c_compiler_native_function_t *func, c_array_t *arguments) {
	c_compiler_process_t *compiler = generator->compiler;
	if(c_array_count(arguments) != 2) {
		c_compiler_error(compiler, "va_arg expects two arguments, %i provided", c_array_count(arguments));
	}

	generator->asm_push("; native__builtin_va_arg start");
	c_array_set_peek_pointer(arguments, 0);
	c_compiler_node_t *list_arg = c_array_peek_ptr(arguments);
	generator->gen_exp(generator, list_arg, C_COMPILER_EXPRESSION_GET_ADDRESS);
	c_compiler_node_t *size_argument = c_array_peek_ptr(arguments);
	if(size_argument->type != C_COMPILER_NODE_TYPE_NUMBER) {
		c_compiler_error(compiler, "native__builtin_va_arg expects a second argument to be numeric size of variable argument. Use the macro va_arg for automation");
	}

	generator->asm_push("add dword [ebx], %i", size_argument->ll_num);
	generator->asm_push("mov dword eax, [ebx]");
	c_compiler_data_type_t void_data_type = {0};
	c_compiler_datatype_set_void(&void_data_type);
	void_data_type.pointer_depth++;
	void_data_type.flags |= C_COMPILER_DATATYPE_FLAG_IS_POINTER;
	generator->ret(&void_data_type, "dword [eax]");
	generator->asm_push("; native__builtin_va_arg end");
}

void c_compiler_native_va_end(c_compiler_generator_t *generator, c_compiler_native_function_t *func, c_array_t *arguments) {
	c_compiler_data_type_t void_datatype;
	c_compiler_datatype_set_void(&void_datatype);
	generator->ret(&void_datatype, "0");
}

void c_compiler_preprocessor_stdarg_internal_include(c_compiler_preprocessor_t *preprocessor, c_compiler_preprocessor_included_file_t *file) {
	c_compiler_native_create_function(preprocessor->compiler, "va_start", &(c_compiler_native_function_t){.callback = c_compiler_native_va_start});
	c_compiler_native_create_function(preprocessor->compiler, "__builtin_va_arg", &(c_compiler_native_function_t){.callback = c_compiler_native__builtin_va_arg});
	c_compiler_native_create_function(preprocessor->compiler, "va_end", &(c_compiler_native_function_t){.callback = c_compiler_native_va_end});
}

PREPROCESSOR_STATIC_INCLUDE_HANDLER_POST_CREATION c_compiler_preprocessor_static_include_handler_for(const char *filename) {
	if(C_COMPILER_STRING_EQUAL(filename, "stddef-internal.h")) {
		return c_compiler_preprocessor_stddef_include;
	} else if(C_COMPILER_STRING_EQUAL(filename, "stdarg-internal.h")) {
		return c_compiler_preprocessor_stdarg_internal_include;
	}
	return NULL;
}