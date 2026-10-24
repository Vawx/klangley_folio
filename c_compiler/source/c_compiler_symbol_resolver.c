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

static void c_compiler_symresolver_push_symbol(c_compiler_process_t *process, c_compiler_symbol_t *sym) {
	c_array_push(process->symbols.table, &sym);
}

void c_compiler_symresolver_initialize(c_compiler_process_t *process) {
	process->symbols.tables = c_array_create(sizeof(struct vector *));
}

void c_compiler_symresolver_new_table(c_compiler_process_t *process) {
	// save the current table
	c_array_push(process->symbols.tables, &process->symbols.table);

	// write over active table
	process->symbols.table = c_array_create(sizeof(c_compiler_symbol_t *));
}

void c_compiler_symresolver_end_table(c_compiler_process_t *process) {
	struct vector *last_table = c_array_back_ptr(process->symbols.tables);
	process->symbols.table = last_table;
	c_array_pop(process->symbols.tables);
}

c_compiler_symbol_t *c_compiler_symresolver_get_symbol(c_compiler_process_t *process, const char *name) {
	c_array_set_peek_pointer(process->symbols.table, 0);
	c_compiler_symbol_t *symbol = c_array_peek_ptr(process->symbols.table);
	while(symbol) {
		if(C_COMPILER_STRING_EQUAL(symbol->name, name)) {
			break;
		}
		symbol = c_array_peek_ptr(process->symbols.table);
	}
	return symbol;
}

c_compiler_symbol_t *c_compiler_symresolver_get_symbol_for_native_function(c_compiler_process_t *process, const char *name) {
	c_compiler_symbol_t *sym = c_compiler_symresolver_get_symbol(process, name);
	if(!sym) {
		return NULL;
	}
	if(sym->type != C_COMPILER_SYMBOL_TYPE_NATIVE_FUNCTION) {
		return NULL;
	}
	return sym;
}

c_compiler_symbol_t *c_compiler_symresolver_register_symbol(c_compiler_process_t *process, const char *sym_name, int type, void *data) {
	if(c_compiler_symresolver_get_symbol(process, sym_name)) {
		return NULL;
	}

	c_compiler_symbol_t *sym = C_COMPILER_ALLOC(1, sizeof(c_compiler_symbol_t));
	sym->name = sym_name;
	sym->type = type;
	sym->data = data;
	c_compiler_symresolver_push_symbol(process, sym);
	return sym;
}

c_compiler_node_t *c_compiler_symresolver_node(c_compiler_symbol_t *sym) {
	if(sym->type != C_COMPILER_SYMBOL_TYPE_NODE) {
		return NULL;
	}
	return sym->data;
}

void c_compiler_symresolver_build_for_variable_node(c_compiler_process_t *process, c_compiler_node_t *node) {
	c_compiler_symresolver_register_symbol(process, node->var.name, C_COMPILER_SYMBOL_TYPE_NODE, node);
}

void c_compiler_symresolver_build_for_function_node(c_compiler_process_t *process, c_compiler_node_t *node) {
	c_compiler_symresolver_register_symbol(process, node->func.name, C_COMPILER_SYMBOL_TYPE_NODE, node);
}

void c_compiler_symresolver_build_for_structure_node(c_compiler_process_t *process, c_compiler_node_t *node) {
	if(node->flags & C_COMPILER_NODE_FLAG_IS_FORWARD_DECLARATION) {
		// do not register forward declarations
		return;
	}

	c_compiler_symresolver_register_symbol(process, node->struct_or_union.name, C_COMPILER_SYMBOL_TYPE_NODE, node);
}

void c_compiler_symresolver_build_for_union_node(c_compiler_process_t *process, c_compiler_node_t *node) {
	if(node->flags & C_COMPILER_NODE_FLAG_IS_FORWARD_DECLARATION) {
		// do not register forward declarations
		return;
	}

	c_compiler_symresolver_register_symbol(process, node->struct_or_union.name, C_COMPILER_SYMBOL_TYPE_NODE, node);
}

void c_compiler_symresolver_build_for_node(c_compiler_process_t* process, c_compiler_node_t* node) {
    switch(node->type) {
        case C_COMPILER_NODE_TYPE_VARIABLE: {
            c_compiler_symresolver_build_for_variable_node(process, node);
        } break;
        case C_COMPILER_NODE_TYPE_FUNCTION: {
            c_compiler_symresolver_build_for_function_node(process, node);
        } break;
        case C_COMPILER_NODE_TYPE_STRUCT: {
            c_compiler_symresolver_build_for_structure_node(process, node);
        } break;
        case C_COMPILER_NODE_TYPE_UNION: {
            c_compiler_symresolver_build_for_union_node(process, node);
        } break;

        // other types cant become symbols
    }
}