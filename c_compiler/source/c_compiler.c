
/* 
==============================================================================================================
written by kyle langley in 2026 as a portfolio piece. 

written as if its a "production" code base, or my expectations of a production code base; one with
multiple team members working within it.

notible mentions:

this work is a culmination of a few different learning resources / instruction and therefore will resemble 
specific areas of other source material.

Creating a C Compiler From Scratch: https://dragonzap.com/course/creating-a-c-compiler-from-scratch
Modern Compiler Implementation in C: https://www.amazon.com/dp/052158390X?psc=1&ref=ppx_pop_dt_b_product_details
Build Your Own Programming Language: A programmer's guide to designing compilers, s32erpreters, and DSLs for solving modern computing problems:
https://www.amazon.com/dp/1800204809?ref_=ppx_hzsearch_conn_dt_b_fed_asin_title_3

_NO_ "AI", "Agent" or other generative large-language models was used in any part of this code base
==============================================================================================================
*/

#include "c_compiler.h"

#include <stdarg.h>
#include <stdlib.h>

#include <varargs.h>

static c_compiler_lexical_process_functions_t compiler_lexical_functions = {
	.next_char = c_compile_process_next_char,
	.peek_char = c_compile_process_peek_char,
	.push_char = c_compile_process_push_char
};

void c_compiler_node_error(c_compiler_node_t *node, const char *msg, ...) {
	va_list args;
	va_start(args, msg);
	vfprintf(stderr, msg, args);
	va_end(args);
	fprintf(stderr, " on line %i, col %i in file %s\n", node->pos.line, node->pos.col, node->pos.file_name);
	
	__debugbreak();
}

void c_compiler_error(c_compiler_process_t *compiler, const char *msg, ...) {
	va_list args;
	va_start(args, msg);
	vfprintf(stderr, msg, args);
	va_end(args);
	fprintf(stderr, " on line %i, col %i in file %s\n", compiler->pos.line, compiler->pos.col, compiler->pos.file_name);
		
	__debugbreak();
}

void c_compiler_warning(c_compiler_process_t *compiler, const char *msg, ...) {
	va_list args;
	va_start(args, msg);
	vfprintf(stderr, msg, args);
	va_end(args);
	fprintf(stderr, " on line %i, col %i in file %s\n", compiler->pos.line, compiler->pos.col, compiler->pos.file_name);
}

static c_compiler_process_t *c_compiler_compile_include_for_include_dir(const char *include_dir, const char *filename, c_compiler_process_t *parent_process) {
	char tmp_filename[512] = {0};
	sprintf(tmp_filename, "%s/%s", include_dir, filename);
	if(c_compiler_file_exists(tmp_filename)) {
		filename = tmp_filename;
	}

	c_compiler_process_t *process = c_compiler_process_create(filename, NULL, parent_process->flags, parent_process);
	if(!process) {
		return NULL;
	}

	c_compiler_lexical_process_t *lex_process = c_compiler_lexical_process_create(process, &compiler_lexical_functions, NULL);
	if(!lex_process) {
		return NULL;
	}

	if(c_compiler_lexical(lex_process) != C_COMPILER_LEXICAL_ANALYSIS_OK) {
		return NULL;
	}

	process->token_original = c_compiler_lexical_process_tokens(lex_process);
	c_compiler_preprocessor_run(process);
	return process;
}

c_compiler_process_t *c_compiler_compile_include(const char *filename, c_compiler_process_t *parent_process) {
	c_compiler_process_t *new_process = NULL;
	const char *include_dir = c_compiler_include_dir_begin(parent_process);
	while(include_dir && !new_process) {
		new_process = c_compiler_compile_include_for_include_dir(include_dir, filename, parent_process);
		include_dir = c_compiler_include_dir_next(parent_process);
	}
	return new_process;
}

s32 c_compiler_compile_file(const char *filename, const char *out_filename, s32 flags) {
	c_compiler_process_t *process = c_compiler_process_create(filename, out_filename, flags, NULL);
	if(!process) {
		return C_COMPILER_FAILED_WITH_ERRORS;
	}

	// lexical
	c_compiler_lexical_process_t *lex_process = c_compiler_lexical_process_create(process, &compiler_lexical_functions, NULL);
	if(!lex_process) {
		return C_COMPILER_FAILED_WITH_ERRORS;
	}

	if(c_compiler_lexical(lex_process) != C_COMPILER_LEXICAL_ANALYSIS_OK) {
		return C_COMPILER_FAILED_WITH_ERRORS;
	}

	// tokens from lexcical
	process->tokens = c_compiler_lexical_process_tokens(lex_process);
	
	// preprocessor
	c_compiler_preprocessor_run(process);

	// parse
	if(c_compiler_parser(process) != C_COMPILER_PARSE_OK) {
		return C_COMPILER_FAILED_WITH_ERRORS;
	}

	// validate
	if(c_compiler_validate(process) != C_COMPILER_VALIDATION_OK) {
		return C_COMPILER_FAILED_WITH_ERRORS;
	}

	// code gen
	if(c_compiler_codegen(process) != C_COMPILER_CODEGEN_OK) {
		return C_COMPILER_FAILED_WITH_ERRORS;
	}

	// close file
	fclose(process->o_file);

	// success
	return C_COMPILER_FILE_COMPILED_OK;
}

s16 c_compiler_variable_size(c_compiler_node_t *var_node) {
	c_assert(var_node->type == C_COMPILER_NODE_TYPE_VARIABLE);
	return c_compiler_datatype_size(&var_node->var.type);
}

c_compiler_data_type_t *c_compiler_datatype_thats_a_pointer(c_compiler_data_type_t *d1, c_compiler_data_type_t *d2) {
	if(d1->flags & C_COMPILER_DATATYPE_FLAG_IS_POINTER) { return d1; }
	if(d2->flags & C_COMPILER_DATATYPE_FLAG_IS_POINTER) { return d2; }
	return NULL;
}

boolean c_compiler_is_logical_operator(const char *op) {
	return C_COMPILER_STRING_EQUAL(op, "&&") || C_COMPILER_STRING_EQUAL(op, "||");
}

boolean c_compiler_is_logical_node(c_compiler_node_t *node) {
	return node->type == C_COMPILER_NODE_TYPE_EXPRESSION && c_compiler_is_logical_operator(node->exp.op);
}

c_compiler_data_type_t *c_compiler_datatype_pointer_reduce(c_compiler_data_type_t *datatype, s32 by) {
	c_compiler_data_type_t *new_datatype = C_COMPILER_ALLOC(1, sizeof(c_compiler_data_type_t));
	memcpy(new_datatype, datatype, sizeof(c_compiler_data_type_t));
	new_datatype->pointer_depth -= by;
	if(new_datatype->pointer_depth <= 0) {
		new_datatype->flags &= ~C_COMPILER_DATATYPE_FLAG_IS_POINTER;
		new_datatype->pointer_depth = 0;
	}
	return new_datatype;
}

s16 c_compiler_variable_size_for_list(c_compiler_node_t *var_list_node) {
	c_assert(var_list_node->type == C_COMPILER_NODE_TYPE_VARIABLE_LIST);
	s32 size = 0;
	c_array_set_peek_pointer(var_list_node->var_list.list, 0);
	c_compiler_node_t *var_node = c_array_peek_ptr(var_list_node->var_list.list);
	while(var_node) {
		size += c_compiler_variable_size(var_node);
		var_node = c_array_peek_ptr(var_list_node->var_list.list);
	}
	return size;
}

c_compiler_node_t *c_compiler_variable_struct_or_union_body_node(c_compiler_node_t *node) {
	if(!c_compiler_node_is_struct_or_union_variable(node)) {
		return NULL;
	}
	if(node->var.type.type == C_COMPILER_DATA_TYPE_STRUCT) {
		return node->var.type.struct_node->struct_or_union.body_n;
	}
	// return the union body.
	if(node->var.type.type == C_COMPILER_DATA_TYPE_UNION) {
		return node->var.type.union_node->struct_or_union.body_n;
	}
	return NULL;
}

s32 c_compiler_padding(s32 val, s32 to) {
	if(to <= 0) { return 0; }
	if((val % to) == 0) { return 0; }
	return to - (val % to) % to;
}

s32 c_compiler_align_value(s32 val, s32 to) {
	if(val % to) {
		val += c_compiler_padding(val, to);
	}
	return val;
}

s32 c_compiler_align_value_treat_positive(s32 val, s32 to) {
	c_assert(to >= 0);
	if(val < 0) {
		to = -to;
	}
	return c_compiler_align_value(val, to);
}

s32 c_compiler_compute_sum_padding(c_array_t *vec) {
	s32 padding = 0;
	s32 last_type = -1;
	boolean mixed_types = c_false;
	c_array_set_peek_pointer(vec, 0);
	c_compiler_node_t *cur_node = c_array_peek_ptr(vec);
	c_compiler_node_t *last_node = NULL;
	while(cur_node) {
		if(cur_node->type != C_COMPILER_NODE_TYPE_VARIABLE) {
			cur_node = c_array_peek_ptr(vec);
			continue;
		}
		padding += cur_node->var.padding;
		last_type = cur_node->var.type.type;
		last_node = cur_node;
		cur_node = c_array_peek_ptr(vec);
	}
	return padding;
}

s32 c_compiler_array_multiplier(c_compiler_data_type_t *data_type, s32 index, s32 index_value) {
	if(!(data_type->flags & C_COMPILER_DATATYPE_FLAG_IS_ARRAY)) {
		return index_value;
	}

	c_array_set_peek_pointer(data_type->array.brackets->brackets, index + 1);
	s32 size_sum = index_value;
	c_compiler_node_t *bracket_node = c_array_peek_ptr(data_type->array.brackets->brackets);
	while(bracket_node) {
		c_assert(bracket_node->bracket.inner->type == C_COMPILER_NODE_TYPE_NUMBER);
		s32 declared_index = bracket_node->bracket.inner->ll_num;
		s32 size_value = declared_index;
		size_sum *= size_value;
		bracket_node = c_array_peek_ptr(data_type->array.brackets->brackets);
	}
	return size_sum;
}

s32 c_compiler_array_offset(c_compiler_data_type_t *data_type, s32 index, s32 index_value) {
	if(!(data_type->flags & C_COMPILER_DATATYPE_FLAG_IS_ARRAY) || (index == c_array_count(data_type->array.brackets->brackets) - 1)) {
		return index_value * c_compiler_datatype_element_size(data_type);
	}
	return c_compiler_array_multiplier(data_type, index, index_value) * c_compiler_datatype_element_size(data_type);
}

c_compiler_node_t *c_compiler_body_largest_variable_node(c_compiler_node_t *body_node) {
	if(!body_node) {
		return NULL;
	}
	if(body_node->type != C_COMPILER_NODE_TYPE_BODY) {
		return NULL;
	}
	return body_node->body.largest_var_node;
}

c_compiler_node_t *c_compiler_variable_struct_or_union_largest_variable_node(c_compiler_node_t *var_node) {
	return c_compiler_body_largest_variable_node(c_compiler_variable_struct_or_union_body_node(var_node));
}

s32 c_compiler_struct_offset(c_compiler_process_t *compile_proc, const char *struct_name, const char *var_name, c_compiler_node_t **var_node_out, s32 last_pos, s32 flags) {
	c_compiler_symbol_t *struct_sym = c_compiler_symresolver_get_symbol(compile_proc, struct_name);
	c_assert(struct_sym && struct_sym->type == C_COMPILER_SYMBOL_TYPE_NODE);
	c_compiler_node_t *node = struct_sym->data;
	c_assert(c_compiler_node_is_struct_or_union(node));

	c_array_t *struct_vars_vec = node->struct_or_union.body_n->body.statements;
	c_array_set_peek_pointer(struct_vars_vec, 0);
	if(flags & C_COMPILER_STRUCT_ACCESS_BACKWARDS) {
		c_array_set_peek_pointer_end(struct_vars_vec);
		c_array_set_flag(struct_vars_vec, C_ARRAY_FLAG_PEEK_DECREMENT);
	}

	c_compiler_node_t *var_node_cur = c_compiler_variable_node(c_array_peek_ptr(struct_vars_vec));
	c_compiler_node_t *var_node_last = NULL;
	s32 position = last_pos;
	*var_node_out = NULL;
	while(var_node_cur) {
		*var_node_out = var_node_cur;
		if(var_node_last) {
			position += c_compiler_variable_size(var_node_last);
			if(c_compiler_variable_node_is_primitive(var_node_cur)) {
				position = c_compiler_align_value_treat_positive(position, var_node_cur->var.type.type_size);
			} else {
				position = c_compiler_align_value_treat_positive(position, c_compiler_variable_struct_or_union_largest_variable_node(var_node_cur)->var.type.type_size);
			}
		}

		// found the variable? done
		if(C_COMPILER_STRING_EQUAL(var_node_cur->var.name, var_name)) {
			break;
		}

		var_node_last = var_node_cur;
		var_node_cur = c_compiler_variable_node(c_array_peek_ptr(struct_vars_vec));
	}

	c_array_unset_flag(struct_vars_vec, C_ARRAY_FLAG_PEEK_DECREMENT);
	return position;
}

boolean c_compiler_is_access_operator(const char *op) {
	return C_COMPILER_STRING_EQUAL(op, "->") || C_COMPILER_STRING_EQUAL(op, ".");
}

boolean c_compiler_is_access_node(c_compiler_node_t *node) {
	return node->type == C_COMPILER_NODE_TYPE_EXPRESSION && c_compiler_is_access_operator(node->exp.op);
}

boolean c_compiler_is_access_node_with_op(c_compiler_node_t *node, const char *op) {
	return c_compiler_is_access_node(node) && C_COMPILER_STRING_EQUAL(node->exp.op, op);
}

boolean c_compiler_is_array_operator(const char *op) {
	return C_COMPILER_STRING_EQUAL(op, "[]");
}

boolean c_compiler_is_array_node(c_compiler_node_t *node) {
	return node->type == C_COMPILER_NODE_TYPE_EXPRESSION && c_compiler_is_array_operator(node->exp.op);
}

boolean c_compiler_is_parentheses_operator(const char *op) {
	return C_COMPILER_STRING_EQUAL(op, "()");
}

boolean c_compiler_is_parentheses_node(c_compiler_node_t *node) {
	return node->type == C_COMPILER_NODE_TYPE_EXPRESSION && c_compiler_is_parentheses_operator(node->exp.op);
}

boolean c_compiler_is_argument_operator(const char *op) {
	return C_COMPILER_STRING_EQUAL(op, ",");
}

boolean c_compiler_is_argument_node(c_compiler_node_t *node) {
	return node->type == C_COMPILER_NODE_TYPE_EXPRESSION && c_compiler_is_argument_operator(node->exp.op);
}

boolean c_compiler_is_unary_operator(const char *op) {
	return C_COMPILER_STRING_EQUAL(op, "-") || C_COMPILER_STRING_EQUAL(op, "!") || C_COMPILER_STRING_EQUAL(op, "~") || C_COMPILER_STRING_EQUAL(op, "*") || C_COMPILER_STRING_EQUAL(op, "&") || C_COMPILER_STRING_EQUAL(op, "++") || C_COMPILER_STRING_EQUAL(op, "--");
}

boolean c_compiler_op_is_indirection(const char *op) {
	return C_COMPILER_STRING_EQUAL(op, "*");
}

boolean c_compiler_op_is_address(const char *op) {
	return C_COMPILER_STRING_EQUAL(op, "&");
}

boolean c_compiler_file_exists(const char *filename) {
	FILE *f = fopen(filename, "r");
	if(!f) {
		return c_false;
	}
	fclose(f);
	return c_true;
}

c_compiler_data_type_t c_compiler_datatype_for_numeric() {
	c_compiler_data_type_t data_type = {0};
	data_type.flags |= C_COMPILER_DATATYPE_FLAG_IS_LITERAL;
	data_type.type = C_COMPILER_DATA_TYPE_INTEGER;
	data_type.type_str = "s32";
	data_type.type_size = C_COMPILER_DATA_SIZE_DWORD;
	return data_type;
}

c_compiler_data_type_t c_compiler_datatype_for_string() {
	c_compiler_data_type_t data_type = {0};
	data_type.type = C_COMPILER_DATA_TYPE_INTEGER;
	data_type.type_str = "char";
	data_type.flags |= C_COMPILER_DATATYPE_FLAG_IS_POINTER | C_COMPILER_DATATYPE_FLAG_IS_LITERAL;
	data_type.pointer_depth = 1;
	data_type.type_size = C_COMPILER_DATA_SIZE_DWORD;
	return data_type;
}

boolean c_compiler_is_parentheses(const char *op) {
	return (C_COMPILER_STRING_EQUAL(op, "("));
}

boolean c_compiler_is_left_operanded_unary_operator(const char *op) {
	return C_COMPILER_STRING_EQUAL(op, "++") || C_COMPILER_STRING_EQUAL(op, "--");
}

boolean c_compiler_unary_operand_compatible(c_compiler_token_t *token) {
	return  c_compiler_is_access_operator(token->s_val) ||
		c_compiler_is_array_operator(token->s_val) ||
		c_compiler_is_parentheses(token->s_val);
}

void c_compiler_datatype_decrement_pointer(c_compiler_data_type_t *data_type) {
	--data_type->pointer_depth;
	if(data_type->pointer_depth <= 0) {
		data_type->flags &= ~C_COMPILER_DATATYPE_FLAG_IS_POINTER;
	}
}

u32 c_compiler_arithmetic(c_compiler_process_t *compiler, u32 left_operand, u32 right_operand, const char *op, boolean *success) {
	*success = c_true;
	s32 result = 0;
	if(C_COMPILER_STRING_EQUAL(op, "*")) {
		result = left_operand * right_operand;
	} else if(C_COMPILER_STRING_EQUAL(op, "/")) {
		result = left_operand / right_operand;
	} else if(C_COMPILER_STRING_EQUAL(op, "+")) {
		result = left_operand + right_operand;
	} else if(C_COMPILER_STRING_EQUAL(op, "-")) {
		result = left_operand - right_operand;
	} else if(C_COMPILER_STRING_EQUAL(op, "==")) {
		result = left_operand == right_operand;
	} else if(C_COMPILER_STRING_EQUAL(op, "!=")) {
		result = left_operand != right_operand;
	} else if(C_COMPILER_STRING_EQUAL(op, ">")) {
		result = left_operand > right_operand;
	} else if(C_COMPILER_STRING_EQUAL(op, "<")) {
		result = left_operand < right_operand;
	} else if(C_COMPILER_STRING_EQUAL(op, ">=")) {
		result = left_operand >= right_operand;
	} else if(C_COMPILER_STRING_EQUAL(op, "<=")) {
		result = left_operand <= right_operand;
	} else if(C_COMPILER_STRING_EQUAL(op, "<<")) {
		result = left_operand << right_operand;
	} else if(C_COMPILER_STRING_EQUAL(op, ">>")) {
		result = left_operand >> right_operand;
	} else if(C_COMPILER_STRING_EQUAL(op, "&&")) {
		result = left_operand && right_operand;
	} else if(C_COMPILER_STRING_EQUAL(op, "||")) {
		result = left_operand || right_operand;
	} else {
		*success = c_false;
	}
	return result;
}

c_compiler_lexical_process_t *c_compiler_lexical_process_create(c_compiler_process_t *compiler, c_compiler_lexical_process_functions_t *functions, void *private) {
	c_compiler_lexical_process_t *process = C_COMPILER_ALLOC(1, sizeof(c_compiler_lexical_process_t));
	process->functions = functions;
	process->tokens = c_array_create(sizeof(c_compiler_token_t));
	process->compiler = compiler;
	process->user_data = private;
	process->pos.line = 1;
	process->pos.col = 1;
	return process;
}

void c_compiler_lexical_process_free(c_compiler_lexical_process_t *process) {
	c_array_free(process->tokens);
	C_COMPILER_FREE(process);
}

void *c_compiler_lexical_process_private(c_compiler_lexical_process_t *process) {
	return process->user_data;
}

c_array_t *c_compiler_lexical_process_tokens(c_compiler_lexical_process_t *process) {
	return process->tokens;
}

c_compiler_array_brackets_t *c_compiler_array_brackets_new() {
	c_compiler_array_brackets_t *brackets = C_COMPILER_ALLOC(1, sizeof(c_compiler_array_brackets_t));
	brackets->brackets = c_array_create(sizeof(c_compiler_node_t *));
	return brackets;
}

void c_compiler_array_brackets_free(c_compiler_array_brackets_t *brackets) {
	C_COMPILER_FREE(brackets);
}

void c_compiler_array_brackets_add(c_compiler_array_brackets_t *brackets, c_compiler_node_t *bracket_node) {
	c_assert(bracket_node->type == C_COMPILER_NODE_TYPE_BRACKET);
	c_array_push(brackets->brackets, &bracket_node);
}

c_array_t *c_compiler_array_brackets_node_vector(c_compiler_array_brackets_t *brackets) {
	return brackets->brackets;
}

u32 c_compiler_array_brackets_calculate_size_from_index(c_compiler_data_type_t *data_type, c_compiler_array_brackets_t *brackets, u32 index) {
	c_array_t *array_vec = c_compiler_array_brackets_node_vector(brackets);
	u16 size = data_type->type_size;
	if(index >= c_array_count(array_vec)) {
		// char* abc;
		// return abc[0]; return abc[1];
		return size;
	}

	c_array_set_peek_pointer(array_vec, index);
	c_compiler_node_t *array_bracket_node = c_array_peek_ptr(array_vec);
	if(!array_bracket_node) {
		return 0;
	}

	while(array_bracket_node) {
		c_assert(array_bracket_node->bracket.inner->type == C_COMPILER_NODE_TYPE_NUMBER);
		s32 number = array_bracket_node->bracket.inner->ll_num;
		size *= number;
		array_bracket_node = c_array_peek_ptr(array_vec);
	}

	return size;
}

s32 c_compiler_array_brackets_count(c_compiler_data_type_t *data_type) {
	return c_array_count(data_type->array.brackets->brackets);
}

s32 c_compiler_array_brackets_calculate_size(c_compiler_data_type_t *data_type, c_compiler_array_brackets_t *brackets) {
	return c_compiler_array_brackets_calculate_size_from_index(data_type, brackets, 0);
}

s32 main(s32 argc, char **argv) {
	if(argc < 2) {
		c_assert(!false);
	}

	const char *out = "test.obj";
	const char *file_name = argv[1];
	s32 r = c_compiler_compile_file(file_name, out, 0);

	return 0;
}
