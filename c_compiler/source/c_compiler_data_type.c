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

boolean c_compiler_datatype_is_struct_or_union(c_compiler_data_type_t *data_type) {
	return data_type->type == C_COMPILER_DATA_TYPE_STRUCT || data_type->type == C_COMPILER_DATA_TYPE_UNION;
}

boolean c_compiler_datatype_is_struct_or_union_for_name(const char *name) {
	return C_COMPILER_STRING_EQUAL(name, "union") || C_COMPILER_STRING_EQUAL(name, "struct");
}

s16 c_compiler_datatype_size_for_array_access(c_compiler_data_type_t *data_type) {
	if(c_compiler_datatype_is_struct_or_union(data_type) && data_type->flags & C_COMPILER_DATATYPE_FLAG_IS_POINTER && data_type->pointer_depth == 1) {
		// struct abc* abc; abc[0];
		return data_type->type_size;
	}
	return c_compiler_datatype_size(data_type);
}

boolean c_compiler_datatype_is_void_no_ptr(c_compiler_data_type_t *data_type) {
	return C_COMPILER_STRING_EQUAL(data_type->type_str, "void") && !(data_type->flags & C_COMPILER_DATATYPE_FLAG_IS_POINTER);
}

void c_compiler_datatype_set_void(c_compiler_data_type_t *data_type) {
	data_type->type = C_COMPILER_DATA_TYPE_VOID;
	data_type->type_str = "void";
	data_type->type_size = 0;
}

s16 c_compiler_datatype_element_size(c_compiler_data_type_t *data_type) {
	if(data_type->flags & C_COMPILER_DATATYPE_FLAG_IS_POINTER) {
		return C_COMPILER_DATA_SIZE_DWORD;
	}
	return data_type->type_size;
}

s16 c_compiler_datatype_size_no_ptr(c_compiler_data_type_t *data_type) {
	if(data_type->flags & C_COMPILER_DATATYPE_FLAG_IS_ARRAY) {
		return data_type->array.size;
	}
	return data_type->type_size;
}

s16 c_compiler_datatype_size(c_compiler_data_type_t *data_type) {
	if(data_type->flags & C_COMPILER_DATATYPE_FLAG_IS_POINTER && data_type->pointer_depth > 0) {
		return C_COMPILER_DATA_SIZE_DWORD;
	}
	if(data_type->flags & C_COMPILER_DATATYPE_FLAG_IS_ARRAY) {
		return data_type->array.size;
	}
	return data_type->type_size;
}

boolean c_compiler_datatype_is_primitive(c_compiler_data_type_t *data_type) {
	return !c_compiler_datatype_is_struct_or_union(data_type);
}

boolean c_compiler_datatype_is_struct_or_union_non_pointer(c_compiler_data_type_t *data_type) {
	return data_type->type != C_COMPILER_DATA_TYPE_UNKNOWN && !c_compiler_datatype_is_primitive(data_type) && !(data_type->flags & C_COMPILER_DATATYPE_FLAG_IS_POINTER);
}