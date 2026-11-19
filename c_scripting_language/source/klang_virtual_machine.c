
/*
====================================================================================================================================
written in 2026 by kyle langley as a portfolio piece, exploring language design, interpreters, and compilers

Copyright <2026> <KYLE LANGLEY>
Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files
(the “Software”), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge,
publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so,
subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED,
INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.
====================================================================================================================================
*/

#include "klang_platform_flags.h"
#include "klang_array.h"
#include "klang_opcodes.h"
#include "klang_lexical_types.h"
#include "klang_compiler_types.h"

#include "klang_debug.h"

#include <stdio.h>

/*
==================================================================
a completely arbitrary number for stack depth when dealing with blobs.
this means nested calls. func a() { b(c(d())); } 
==================================================================
*/
#define K_VIRTUAL_MACHINE_BLOB_STACK_DEPTH 8

/*
==================================================================
vm stack size for ongoing operations
==================================================================
*/
#define K_VIRTUAL_MACHINE_STACK_SIZE 128

/*
==================================================================
at which hrz the vm updates
==================================================================
*/
#define K_VIRTUAL_MACHINE_TARGET_HZ (1.f/30.f)

/*
==================================================================
a completely arbitrary number of instruct value objects to allocate
==================================================================
*/
#define K_VIRTUAL_MACHINE_EXECUTION_OBJECT_ALLOCATION_COUNT kilobytes(1)

/*
==================================================================
a completely arbitrary number values the interpreter holds
==================================================================
*/
#define K_VIRTUAL_MACHINE_EXECUTION_VALUES_ALLOCATION_COUNT kilobytes(1)

/*
==================================================================
instruction and value iterators. this data comes from the compiler
k_code_blob_t
@instructions: range and walking ptr for u8 instructions
@values: range and walking ptr for value 
@ident: ident for this instruction set (could be things like function name)
@last: helps keep track of scope and scoped calls
==================================================================
*/
typedef struct k_instruction_value_set_t k_instruction_value_set_t;
struct k_instruction_value_set_t {
	const k_lang_array_handle_t *instructions;	// u8
	const k_lang_array_handle_t *values;		// k_value_t
	const k_lang_array_handle_t *arguments;		// k_value_t
	k_token_string_t ident;

	const k_instruction_value_set_t *last;
};

/*
==================================================================
pairs a variable name with its value, example: (num x = 4)
@name: name of the value
@value: value of the value
==================================================================
*/
typedef struct k_named_value_pair_t {
	k_token_string_t name;
	k_value_t value;
} k_named_value_pair_t;

/*
==================================================================
vm object
@loaded_instruction_values: _all_ loaded instructions and values for 
the execution of the vm.
@inst_val_stack: this is the _singular_ instruction_value set that is
'currently' being executed on. 
@stack: active stack used to store and update values in specific 
operations.

@mutex_handle:
@thread_handle:
@thread_id

@running: 
==================================================================
*/
typedef struct k_virtual_machine_t {
	const k_lang_array_handle_t *loaded_instruction_values; // k_instruction_value_set_t (all loaded instruction + value sets)
	const k_lang_array_handle_t *inst_val_stack;			// k_instruction_value_set_t (vm stack for operating on instruction / value sets)
	const k_lang_array_handle_t *stack;						// u8 (vm stack to store instructions or ids/idx)
	const k_lang_array_handle_t *value_stack;				// k_value_t (vm stack to store values that are being operated on, like +, -, *, / etc)
	const k_lang_array_handle_t *name_value_pairs;			// k_named_value_pair_t (keeps track of names and their values, like (num x = 4). keep x and keep 4

	void *mutex_handle;
	void *thread_handle;
	u64 thread_id;

	boolean running;
} k_virtual_machine_t;

/*
==================================================================
virtual machine static object
==================================================================
*/
static k_virtual_machine_t k_virtual_machine;

/*
==================================================================
push a value to the execution stack
@value: to push
return: void
==================================================================
*/
static void k_virtual_machine_push_to_instruction_stack(const u8 *idx) {
	k_lang_array_push(k_virtual_machine.stack, idx);
}

/*
==================================================================
pops a value from the execution stack
@value: to pop
return: value popped from the stack
==================================================================
*/
static const u8 *k_virtual_machine_pop_from_stack() {
	return k_lang_array_pop(k_virtual_machine.stack);
}	

/*
==================================================================
push  a inst_val set to the stack
@value: to push
return: void
==================================================================
*/
static void k_virtual_machine_push_instruction_value_set(const k_instruction_value_set_t *ivs) {
	k_lang_array_push(k_virtual_machine.inst_val_stack, ivs);
}

/*
==================================================================
pops a inst_val set from the stack
@value: to pop
return: value popped from the stack
==================================================================
*/
static const k_instruction_value_set_t *k_virtual_machine_pop_instruction_value_set() {
	k_instruction_value_set_t *popped = k_lang_array_pop(k_virtual_machine.inst_val_stack);
	k_lang_array_seek_start(popped->instructions);
	return popped;
}

/*
==================================================================
peek a inst_val set from the stack
@value: to peek
return: value popped from the stack
==================================================================
*/
static const k_instruction_value_set_t *k_virtual_machine_peek_instruction_value_set(const u8 offset) {
	const k_instruction_value_set_t *walking = k_lang_array_walking(k_virtual_machine.inst_val_stack);
	return &walking[-offset];
}

/*
==================================================================
pushes a value to the value statck
@value: to push
return: value popped from the stack
==================================================================
*/
static void k_virtual_machine_push_value_stack(const k_value_t template) {
	k_lang_array_push(k_virtual_machine.value_stack, &template);
}

/*
==================================================================
pop a value from the value statck
return: value popped from the stack
==================================================================
*/
static const k_value_t *k_virtual_machine_pop_value_stack() {
	const k_value_t *result = k_lang_array_pop(k_virtual_machine.value_stack);
	return result;
}

/*
==================================================================
peek a value from the value statck
return: value popped from the stack
==================================================================
*/
static const k_value_t *k_virtual_machine_peek_value_stack(const u8 offset) {
	const k_value_t *walking = k_lang_array_walking(k_virtual_machine.value_stack);
	return &walking[-offset];
}

/*
==================================================================
advances the instruction range
return: u8 of next instruction to operate on
==================================================================
*/
static const u8 k_virtual_machine_next_instruction() {
	k_instruction_value_set_t *set = k_lang_array_walking(k_virtual_machine.inst_val_stack);
	if(set == NULL || set->instructions == NULL) {
		__debugbreak(); // invalid stack / set
	}

	u8 *inst_ptr = k_lang_array_next(set->instructions);
	if(inst_ptr == NULL) {
		const k_instruction_value_set_t *pop_set = k_virtual_machine_pop_instruction_value_set();
		if(pop_set == NULL || !(pop_set->instructions != NULL && pop_set->values != NULL && pop_set->ident.len > 0)) {
			return K_OP_EOF;
		} 
		return k_virtual_machine_next_instruction();
	} else {
		k_lang_array_commit(set->instructions, inst_ptr);
		return *inst_ptr;
	}
	return K_OP_EOF;
}

/*
==================================================================
tries to get the value from the value_idx
@value_idx: index into values
return: value or NULL if not found
==================================================================
*/
static const k_value_t *k_virtual_machine_get_value_idx(u8 value_idx) {
	const k_instruction_value_set_t *inst_value = k_lang_array_walking(k_virtual_machine.inst_val_stack);
	if(inst_value && inst_value->ident.len != 0) {
		const k_value_t *look = k_lang_array_at(inst_value->values, value_idx);
		if(look != NULL && look->type != K_TOKEN_VALUE_TYPE_NONE) { 
			return look;
		}
	}
	__debugbreak(); // invalid value index
	return NULL;
}

/*
==================================================================
the main interpret loop. this is run _per_ blob. so the blob
needs to hold everything required to be interpreted
@blob: to use
return: result of ok or error
==================================================================
*/
static K_LANG_RESULT k_virtual_machine_interpret() {	
	//printf("start execution\n");
	for(;;) {
		const u8 inst = k_virtual_machine_next_instruction();
		k_instruction_value_set_t *walking_ptr = k_lang_array_walking(k_virtual_machine.inst_val_stack);
		//printf("<instruction:%d> <inst_val_count:%d> <values in inst_val:%d\n", inst, k_lang_array_count(k_virtual_machine.inst_val_stack), k_lang_array_count(t->values));
 		switch(inst) {
			case K_OP_IMPLEMENT: {
				const u8 next = k_virtual_machine_next_instruction();
				const k_value_t *value = k_virtual_machine_get_value_idx(next);
				printf("=== Implements: %s ===\n", value->lexeme.ptr);
			} break;
			case K_OP_RETURN: {
				const u8 return_flag = k_virtual_machine_next_instruction();
				if(return_flag == K_OP_RETURN_DEFAULT_TRUE) {
					if(walking_ptr->last != NULL) {
						k_lang_array_seek_start(walking_ptr->instructions);
						k_virtual_machine_pop_instruction_value_set();
						walking_ptr->last = NULL;
					}
				} else {
					return K_LANG_RESULT_OK;
				}
			} break;
			case K_OP_PRINT: {
				const k_value_t *value = k_virtual_machine_pop_value_stack();
				k_debug_print_value(value);
				printf("");
			} break;
			case K_OP_LITERAL: { // (4, "test", 1.25, etc) defines literal
				const u8 id = k_virtual_machine_next_instruction();
				const k_value_t *value = k_virtual_machine_get_value_idx(id);
				k_virtual_machine_push_value_stack(*value);
			} break;
			case K_OP_DEFINE: {  // (x, my_var, etc)		defines ident
				const u8 id = k_virtual_machine_next_instruction();
				const k_value_t *value = k_virtual_machine_get_value_idx(id);
				k_named_value_pair_t *pair = k_lang_array_next(k_virtual_machine.name_value_pairs);
				memcpy(&pair->name, &value->lexeme, sizeof(k_token_string_t));
				k_value_t *peeked = k_virtual_machine_pop_value_stack();
				memcpy(&pair->value, peeked, sizeof(k_value_t));
				k_lang_array_commit(k_virtual_machine.name_value_pairs, pair);
			} break;
			case K_OP_GET: { // (= x, = my_var, etc)	gets ident value
				const u8 idx = k_virtual_machine_next_instruction();
				const k_value_t *value_ident = k_virtual_machine_get_value_idx(idx);

				k_named_value_pair_t *pair = NULL;
				const u8 count = k_lang_array_count(k_virtual_machine.name_value_pairs);
				for(u8 i = 0; i < count; ++i) {
					pair = k_lang_array_at(k_virtual_machine.name_value_pairs, i);
					printf("%s %s\n", pair->name.ptr, value_ident->lexeme.ptr);
					if(strcmp(pair->name.ptr, value_ident->lexeme.ptr) == 0) {
						break;
					}
					pair = NULL;
				}

				if(pair == NULL) {
					__debugbreak(); // nothing to set with this ident (undefined var)
				}

				k_virtual_machine_push_value_stack(pair->value);
			} break;
			case K_OP_SET: { // (x =, my_var =, etc)   sets ident value
				const u8 idx = k_virtual_machine_next_instruction();
				const k_value_t *ident = k_virtual_machine_get_value_idx(idx);

				k_named_value_pair_t *pair = NULL;
				const u8 arr_count = k_lang_array_count(k_virtual_machine.name_value_pairs);
				for(u8 i = 0; i < arr_count; ++i) {
					pair = k_lang_array_at(k_virtual_machine.name_value_pairs, i);
					if(strcmp(pair->name.ptr, ident->lexeme.ptr) == 0) {
						break;
					}
				}

				if(pair == NULL) {
					__debugbreak(); // nothing to set with this ident (undefined var)
				}

				k_value_t *new_value = k_virtual_machine_pop_value_stack();
				memcpy(&pair->value, new_value, sizeof(k_value_t));
			} break;
			case K_OP_ADD: {
				k_value_t *b = k_virtual_machine_pop_value_stack();
				k_value_t *a = k_virtual_machine_pop_value_stack();
				k_value_t template = {.type = a->type};

				if(a->type == K_TOKEN_VALUE_TYPE_STRING) {
					const u16 a_len = (u16)strlen(a->s_val.ptr);
					const u16 b_len = (u16)strlen(b->s_val.ptr);
					const u16 new_str_len = a_len + b_len;
					template.s_val.len = new_str_len;
					k_lang_array_handle_t *handle = k_lang_array_create(new_str_len, sizeof(unsigned char));
					unsigned char *ptr = k_lang_array_ptr(handle);
					unsigned char *temp_ptr = ptr;
					memcpy(temp_ptr, a->s_val.ptr, a_len);
					temp_ptr += a_len;
					memcpy(temp_ptr, b->s_val.ptr, b_len);
				} else if(a->type == K_TOKEN_VALUE_TYPE_NUMBER) {
					template.r_val = a->r_val + b->r_val;
				}
				k_virtual_machine_push_value_stack(template);
			} break;
			case K_OP_SUB: {
				k_value_t *b = k_virtual_machine_pop_value_stack();
				k_value_t *a = k_virtual_machine_pop_value_stack();
				k_value_t template = {.type = a->type};

				if(a->type == K_TOKEN_VALUE_TYPE_NUMBER) {
					template.r_val = a->r_val - b->r_val;
				}
				k_virtual_machine_push_value_stack(template);
			} break;
			case K_OP_MUL: {
				k_value_t *b = k_virtual_machine_pop_value_stack();
				k_value_t *a = k_virtual_machine_pop_value_stack();
				k_value_t template = {.type = a->type};

				if(a->type != K_TOKEN_VALUE_TYPE_NUMBER) {
					__debugbreak(); // not a number
				}
				template.r_val = a->r_val * b->r_val;
				k_virtual_machine_push_value_stack(template);
			} break;
			case K_OP_DIV: {
				k_value_t *b = k_virtual_machine_pop_value_stack();
				k_value_t *a = k_virtual_machine_pop_value_stack();
				k_value_t template = {.type = a->type};

				if(a->type == K_TOKEN_VALUE_TYPE_NUMBER) {
					template.r_val = a->r_val / b->r_val;
				}
				k_virtual_machine_push_value_stack(template);
			} break;
			case K_OP_MOD: {
				k_value_t *b = k_virtual_machine_pop_value_stack();
				k_value_t *a = k_virtual_machine_pop_value_stack();
				k_value_t template = {.type = a->type};

				if(a->type == K_TOKEN_VALUE_TYPE_NUMBER) {
					k_value_t *b = k_virtual_machine_pop_from_stack();
					k_value_t *a = k_virtual_machine_pop_from_stack();
					template.r_val = (r64)((u64)a->r_val % (u64)b->r_val);
				}
				k_virtual_machine_push_value_stack(template);
			} break;
			case K_OP_DECLARE_FUNCTION: {
				const u8 return_type_idx = k_virtual_machine_next_instruction();
				const u8 func_ident_idx = k_virtual_machine_next_instruction();

				k_value_t *return_type = k_virtual_machine_get_value_idx(return_type_idx);
				k_value_t *func_ident = k_virtual_machine_get_value_idx(func_ident_idx);

				k_instruction_value_set_t *v = NULL;
				for(u8 i = 0; i < k_lang_array_count(k_virtual_machine.loaded_instruction_values); ++i) {
					v = k_lang_array_at(k_virtual_machine.loaded_instruction_values, i);
					if(strcmp(v->ident.ptr, func_ident->lexeme.ptr) == 0) {
						break;
					}
				}

				if(v == NULL) {
					__debugbreak(); // unknown instruction set for function name
				}				
			} break;
			case K_OP_CALL: {
				const u8 argument_count = k_virtual_machine_next_instruction();		
				const u8 ident_idx = k_virtual_machine_next_instruction();		
				const k_value_t *value = k_virtual_machine_get_value_idx(ident_idx);

				if(argument_count > 0) {
					k_instruction_value_set_t *set = k_lang_array_walking(k_virtual_machine.inst_val_stack);
					if(set->arguments == NULL) {
						set->arguments = k_lang_array_create(argument_count, sizeof(k_value_t));
						for(u8 i = 0; i < argument_count; ++i) {
							k_lang_array_push(set->arguments, k_virtual_machine_peek_value_stack(i));
						}
					}
				}
				
				for(u8 i = 0; i < k_lang_array_count(k_virtual_machine.loaded_instruction_values); ++i) {
					const k_instruction_value_set_t *inst_value_stack = k_lang_array_at(k_virtual_machine.loaded_instruction_values, i);
					if(strcmp(inst_value_stack->ident.ptr, value->lexeme.ptr) == 0) {
						k_virtual_machine_push_instruction_value_set(inst_value_stack);
						break;
					}
				}
			} break;
			case K_OP_POP: {
				k_virtual_machine_pop_from_stack();
			} break;
			case K_OP_EOF: {
				return K_LANG_RESULT_WARNING;
			} break;
			case K_OP_UNKNOWN: {
				__debugbreak();
			} break;
			default: {
				__debugbreak(); // unknown instruction
			}
		}
	}

	return K_LANG_RESULT_OK;
}

/*
==================================================================
WIN32 threaded loop
where the vm lives and executes
==================================================================
*/
#if defined(K_LANG_WIN32)
/*
==================================================================
core vm loop.
==================================================================
*/
static DWORD WINAPI k_virtual_machine_loop(LPVOID p_param) {
	while(k_virtual_machine.running == k_true) {
		// thread lock
		DWORD result = WaitForSingleObject(k_virtual_machine.mutex_handle, INFINITE);
		
		K_LANG_RESULT interpret_result = k_virtual_machine_interpret();
		if(interpret_result != K_LANG_RESULT_OK) {
			//__debugbreak(); // failed to interpret blob
		}
		k_virtual_machine.running = k_false;

		// thread release
		ReleaseMutex(k_virtual_machine.mutex_handle);


		Sleep(K_VIRTUAL_MACHINE_TARGET_HZ * 1000);		
	}

	CloseHandle(k_virtual_machine.mutex_handle);
	return 0;
}
#else
static void k_virtual_machine_loop() {
	__debugbreak(); // impl
}
#endif

/*
==================================================================
init the virtual machine
==================================================================
*/
void k_virtual_machine_init() {
	if(k_virtual_machine.loaded_instruction_values == NULL) {
		k_virtual_machine.loaded_instruction_values = k_lang_array_create(K_VIRTUAL_MACHINE_EXECUTION_OBJECT_ALLOCATION_COUNT, sizeof(k_instruction_value_set_t));

		if(k_lang_get_platform() == K_LANG_PLATFORM_FLAG_IS_WINDOWS) {
			k_virtual_machine.mutex_handle = CreateMutex(NULL, FALSE, NULL);
			if(k_virtual_machine.mutex_handle == NULL) {
				__debugbreak(); // invalid thread mutex
			}

			CloseHandle(k_virtual_machine.thread_handle);
		} else {
			__debugbreak(); // impl platform
		}
	} else {
		__debugbreak(); // calling the vm out of order or redundantly
	}
}

/*
==================================================================
push a blob into the vm to be interpreted. this kicks off a 
@blob: to interepret
return: void
==================================================================
*/
void k_virtual_machine_init_blob(void *blob) {
	if(k_lang_get_platform() == K_LANG_PLATFORM_FLAG_IS_WINDOWS) {
		DWORD result = WaitForSingleObject(k_virtual_machine.mutex_handle, INFINITE);

		k_code_blob_t *code_blob = (k_code_blob_t *)blob;

		// setup vm with proper blob data.
		k_instruction_value_set_t *inst_val = k_lang_array_next(k_virtual_machine.loaded_instruction_values);

		// copy instructions
		const u16 num_instructions = k_lang_array_count(code_blob->instructions);
		inst_val->instructions = k_lang_array_create(num_instructions, sizeof(u8));
		for(u16 i = 0; i < num_instructions; ++i) {
			u8 *inst = k_lang_array_next(inst_val->instructions);
			const u8 *blob_inst = k_lang_array_at(code_blob->instructions, i);
			*inst = *blob_inst;
			k_lang_array_commit(inst_val->instructions, inst);
		}
		k_lang_array_seek_start(inst_val->instructions);

		// copy values
		const u8 num_values = k_lang_array_count(code_blob->values);
		inst_val->values = k_lang_array_create(num_values, sizeof(k_value_t));			
		for(u8 i = 0; i < num_values; ++i) {
			k_value_t *val = k_lang_array_next(inst_val->values);
			k_value_t *blob_val = k_lang_array_at(code_blob->values, i);
			memcpy(val, blob_val, sizeof(k_value_t));
			k_lang_array_commit(inst_val->values, val);
		}
		//k_lang_array_seek_end(inst_val->values);
		memcpy(&inst_val->ident, &code_blob->ident, sizeof(k_token_string_t));

		// commit the blob data
		k_lang_array_commit(k_virtual_machine.loaded_instruction_values, inst_val);

		ReleaseMutex(k_virtual_machine.mutex_handle);
	}
}

/*
==================================================================
after init and blobs pushed, called to start the main vm loop
return: void
==================================================================
*/
void k_virtual_machine_start() {
	// init stack pointer
	k_virtual_machine.stack = k_lang_array_create(K_VIRTUAL_MACHINE_BLOB_STACK_DEPTH, sizeof(u8));

	// init value stack 
	k_virtual_machine.value_stack = k_lang_array_create(32, sizeof(k_value_t));

	// init named values
	k_virtual_machine.name_value_pairs = k_lang_array_create(128, sizeof(k_named_value_pair_t));

	// set first instruction / value set
	k_virtual_machine.inst_val_stack = k_lang_array_create(K_VIRTUAL_MACHINE_STACK_SIZE, sizeof(k_instruction_value_set_t));
	k_instruction_value_set_t *first_set = k_lang_array_ptr(k_virtual_machine.loaded_instruction_values);
	k_virtual_machine_push_instruction_value_set(first_set);

	// set running
	k_virtual_machine.running = k_true;

	// start thread
	k_virtual_machine.thread_handle = CreateThread(NULL, 0, k_virtual_machine_loop, NULL, 0, &k_virtual_machine.thread_id);
	if(k_virtual_machine.thread_handle == NULL) {
		__debugbreak(); // invalid thread handle
	}
}

