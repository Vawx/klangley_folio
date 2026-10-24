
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
#include <stdlib.h>

s32 c_compiler_preprocessor_line_macro_evaluate(c_compiler_preprocessor_definition_t *definition, c_compiler_preprocessor_function_arguments_t *arguments) {
	c_compiler_preprocessor_t *preprocessor = definition->preprocessor;
	c_compiler_process_t *compiler = preprocessor->compiler;

	if(arguments) {
		c_compiler_error(compiler, "__LINE__ macro expects no arguments");
	}

	c_compiler_token_t *previous_token = c_compiler_preprocessor_previous_token(compiler);
	return previous_token->pos.line;
}

c_array_t *c_compiler_preprocessor_line_macro_value(c_compiler_preprocessor_definition_t *definition, c_compiler_preprocessor_function_arguments_t *arguments) {
	c_compiler_preprocessor_t *preprocessor = definition->preprocessor;
	c_compiler_process_t *compiler = preprocessor->compiler;

	if(arguments) {
		c_compiler_error(compiler, "__LINE__ macro expects no arguments");
	}
	c_compiler_token_t *previous_token = c_compiler_preprocessor_previous_token(compiler);
	return c_compiler_preprocessor_build_value_array_for_integer(previous_token->pos.line);
}

void c_compiler_preprocessor_create_definitions(c_compiler_preprocessor_t *preprocessor) {
	c_compiler_preprocessor_definition_create_native("__LINE__", c_compiler_preprocessor_line_macro_evaluate, c_compiler_preprocessor_line_macro_value, preprocessor);
}

c_compiler_symbol_t *c_compiler_native_create_function(c_compiler_process_t *compiler, const char *name, c_compiler_native_function_t *callbacks) {
	c_compiler_native_function_t *func = C_COMPILER_ALLOC(1, sizeof(c_compiler_native_function_t));
	memcpy(&func->callback, callbacks, sizeof(func->callback));
	func->name = name;
	return c_compiler_symresolver_register_symbol(compiler, name, C_COMPILER_SYMBOL_TYPE_NATIVE_FUNCTION, func);
}

c_compiler_native_function_t *c_compiler_native_function_get(c_compiler_process_t *compiler, const char *name) {
	c_compiler_symbol_t *sym = c_compiler_symresolver_get_symbol_for_native_function(compiler, name);
	if(!sym) {
		return NULL;
	}
	return sym->data;
}