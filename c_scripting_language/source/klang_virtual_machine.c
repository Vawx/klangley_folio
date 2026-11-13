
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

#include "klang_array.h"
#include "klang_opcodes.h"
#include "klang_lexical_types.h"
#include "klang_compiler_types.h"
#include "klang_debug.h"

#include "klang_platform_flags.h"

#include <stdio.h>
/*
==================================================================
max number of blobs the virtual machine can have at any time.
this is treated like a stack with push->pop as needed
==================================================================
*/
#define K_VIRTUAL_MACHINE_BLOB_COUNT 64

/*
==================================================================
stack size for values in the interpreting virtual machine
==================================================================
*/
#define K_VIRTUAL_MACHINE_STACK_COUNT 255

/*
==================================================================
the pace as which the vm updates (executes)
==================================================================
*/
#define K_VIRTUAL_MACHINE_TARGET_HZ (1.f/30.f)


/*
==================================================================
struct defining a global variable
@lexeme: original definition by name (variable name)
@value_ptr: global value ptr 
==================================================================
*/
typedef struct k_virtual_machine_global_entry_t {
	k_token_string_t lexeme;
	k_value_t value;
} k_virtual_machine_global_entry_t;

/*
==================================================================
global instance vm
@global_blobs: this holds _all_ active (or available) global blobs 
to be executed on. as an example, a blob might be a whole script
or maybe just 1 function. its just a list of instructions and some 
variables.
@blob_stack: this is the active stack of blobs being activated on.
this can grow and shrink depending on the calls being executed.
as an exmaple, a function call find its blob, pushes it to the stack,
and then returns its value when down. including things like
func_a() {func_b(); func_c();}
@blob: the current blob on top of the blob stack
@globals: this is an array handle to keep track of the current blobs variables.
@globals_start: blob relative start of globals (available to active instruction set)
@globals_end: blob relative end of globals (available to active instruction set);
@instruction_ptr: the current instruction set being processed (expected to end with OP_RETURN)
@instruction_ptr_end: instructions are kept in linear memory across all blobs. this enforces boundaries
@thread_handle: thread handle to vm looop
@mutex_handle: mutex to lock and unlock vm loop / push blob
@thread_id: id of the thread created
@stack: stack of values
@stack_ptr: where the stack is currently at
@running: true if the vm is looping
==================================================================
*/
typedef struct k_virtual_machine_t {
	k_lang_array_handle_t *blob_globals; // k_code_blob_t
	k_lang_array_handle_t *blob_stack; // k_code_blob_t
	k_code_blob_t *blob;			

	k_lang_array_handle_t *globals; // k_virtual_machine_global_entry_t
	k_virtual_machine_global_entry_t *globals_start;
	k_virtual_machine_global_entry_t *globals_end;

	u8 *instruction_ptr;
	u8 *instruction_end_ptr;

	void *thread_handle;
	void *mutex_handle;
	u32 thread_id;

	k_value_t stack[K_VIRTUAL_MACHINE_STACK_COUNT];
	k_value_t *stack_ptr;

	boolean running;
} k_virtual_machine_t;

/*
==================================================================
internal vm object
==================================================================
*/
static k_virtual_machine_t k_internal_virtual_machine;

/*
==================================================================
pushes value to vm stack
@value_template: non instanced value to push (and make instanced
return: void
==================================================================
*/
static void k_virtual_machine_push_value(k_value_t value_template) {
	*k_internal_virtual_machine.stack_ptr = value_template;
	k_internal_virtual_machine.stack_ptr++;
}

/*
==================================================================
pops the lasts value off the stack and 
return: const value ptr of the popped stack pointer
==================================================================
*/
static const k_value_t *k_virtual_machine_pop_value() {
	if(k_internal_virtual_machine.stack_ptr - 1 < k_internal_virtual_machine.stack) {
		__debugbreak(); // popping from a stack that is already empty
	}
	k_internal_virtual_machine.stack_ptr--;
	return k_internal_virtual_machine.stack_ptr;
}

/*
==================================================================
peeks into the stack to see values
@offset: how far into the stack to look (this is down the stack, top -> bottom)
return: const value ptr of the peeked value
==================================================================
*/
static const k_value_t *k_virtual_machine_peek_value(u8 offset) {
	return &k_internal_virtual_machine.stack_ptr[-1 - offset];
}

/*
==================================================================
resets vm stack
==================================================================
*/
static void k_virtual_machine_reset_stack() {
	k_internal_virtual_machine.stack_ptr = k_internal_virtual_machine.stack;
}

/*
==================================================================
utility to check two values against each other.
@a: left side value
@b: right side value
return: 
	   -1 if a is greater than b. 
		0 if a and b are equal. 
		1 if a is less than b
==================================================================
*/
static s8 k_virtual_machine_values_compare(const k_value_t *a, const k_value_t *b) {
	if(a->type != b->type) {
		return k_false;
	}

	switch(a->type) {
		case K_VALUE_TYPE_NUMBER: {
			if(a->r_val == b->r_val) {
				return 0;
			}
			if(a->r_val < b->r_val) {
				return 1;
			}
			return -1;
		} break;
		case K_VALUE_TYPE_BOOLEAN: {
			return a->b_val == b->b_val ? k_true : k_false;
		} break;
	}
	return k_false;
}

static void k_virtual_machine_set_blob(k_code_blob_t *blob, u8 offset);

static boolean k_compiler_call(k_compiler_function_t *func, u8 offset) {
	k_virtual_machine_set_blob(func->blob, offset);
}

static boolean k_compiler_call_value(k_value_t *value, u8 idx, u8 offset) {
	switch(value->f_val.type) {
		case K_FUNCTION_TYPE_FUNCTION: {

		} break;
		case K_FUNCTION_TYPE_SCRIPT: {
			return k_compiler_call(&value->f_val, offset);
		} break;
		case K_FUNCTION_TYPE_INITIALIZER: {

		} break;
		case K_FUNCTION_TYPE_TOP_LEVEL: {

		} break;
	}
}

static void k_virtual_machine_set_blob(k_code_blob_t *blob, u8 offset) {

	u16 starting_idx = k_lang_array_count(k_internal_virtual_machine.globals);
	for(u8 i = 0; i < k_lang_array_count(blob->variables); ++i) {
		k_value_t *value = k_lang_array_at(blob->variables, i);
		k_virtual_machine_global_entry_t *global = k_lang_array_next(k_internal_virtual_machine.globals);
		u8 *len = &value->lexeme.len;
		*len = strlen(value->lexeme.ptr);
		memcpy(global->lexeme.ptr, value->lexeme.ptr, value->lexeme.len);
		global->value.type = value->type;
		switch(value->type) {
			case K_VALUE_TYPE_NUMBER: {
				global->value.r_val = value->r_val;
			} break;
			case K_VALUE_TYPE_STRING: {
				global->value.s_val = value->s_val;
			} break;
			case K_VALUE_TYPE_ARRAY: {

			} break;
			case K_VALUE_TYPE_FUNCTION: {
				global->value.f_val = value->f_val;
			} break;
			case K_VALUE_TYPE_BOOLEAN: {
				global->value.b_val = value->b_val;
			} break;
			case K_VALUE_TYPE_IDENTIFIER: {

			} break;
		}

		k_lang_array_commit(k_internal_virtual_machine.globals, global);
		
	}

	
	u16 ending_index = k_lang_array_count(k_internal_virtual_machine.globals);
	k_internal_virtual_machine.globals_start = k_lang_array_at(k_internal_virtual_machine.globals, starting_idx);
	k_internal_virtual_machine.globals_end = k_lang_array_at(k_internal_virtual_machine.globals, ending_index);

	if(k_internal_virtual_machine.blob != NULL) {
		k_internal_virtual_machine.blob->instruction_idx += ending_index;
	}

	k_internal_virtual_machine.blob = k_lang_array_push(k_internal_virtual_machine.blob_stack, blob);
	k_internal_virtual_machine.instruction_ptr = (u8*)k_lang_array_ptr(k_internal_virtual_machine.blob->instructions) + k_internal_virtual_machine.blob->instruction_idx;
	k_internal_virtual_machine.instruction_ptr += offset;
	k_internal_virtual_machine.instruction_end_ptr = k_internal_virtual_machine.instruction_ptr + (k_lang_array_count(k_internal_virtual_machine.blob->instructions) - offset);
	printf("");
}

static void k_virtual_machine_pop_instruction_blob() {
	if(k_internal_virtual_machine.blob == NULL) {
		__debugbreak(); // pop nothing
		return;
	}

	const u32 offset = k_internal_virtual_machine.instruction_ptr - k_lang_array_ptr(k_internal_virtual_machine.blob->instructions);
	k_internal_virtual_machine.blob->instruction_idx = offset;
	k_internal_virtual_machine.blob = k_lang_array_pop(k_internal_virtual_machine.blob_stack);
	k_internal_virtual_machine.instruction_ptr = (u8*)k_lang_array_ptr(k_internal_virtual_machine.blob->instructions) + k_internal_virtual_machine.blob->instruction_idx;
	k_internal_virtual_machine.instruction_end_ptr = k_internal_virtual_machine.instruction_ptr + (k_lang_array_count(k_internal_virtual_machine.blob->instructions));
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
	k_virtual_machine_reset_stack();

	for(;;) {
		printf("%s\n", k_opcodes_to_str(*k_internal_virtual_machine.instruction_ptr));
		u8 *instruction = k_internal_virtual_machine.instruction_ptr++;
		if(instruction > k_internal_virtual_machine.instruction_end_ptr) {
			__debugbreak(); // out of range instruction. missing return?
		}

		const u8 inst = *instruction;
		switch(inst) {

			case K_OP_RETURN: {

				const u8 blob_stack_size = k_lang_array_count(k_internal_virtual_machine.blob_stack);

				// ran out of blobs on the stack. clean up and return
				if(blob_stack_size == 0) {
					// reset globals 
					k_lang_array_seek_start(k_internal_virtual_machine.globals);

					// and stack
					k_lang_array_seek_start(k_internal_virtual_machine.blob_stack);

					// and blob globals
					k_lang_array_seek_start(k_internal_virtual_machine.blob_globals);

					return K_LANG_RESULT_OK;
				}

				k_value_t *return_value = k_lang_array_at(k_internal_virtual_machine.globals, inst);
				if(return_value->type != K_VALUE_TYPE_NULL && return_value->type == K_VALUE_TYPE_NONE) {
					k_virtual_machine_push_value(*return_value);
				}
				k_virtual_machine_pop_instruction_blob();
			} break;
			case K_OP_ADD: {
				k_value_t *peek_b = k_virtual_machine_peek_value(0);
				k_value_t *peek_a = k_virtual_machine_peek_value(1);
				k_value_t template = {.type = peek_a->type};

				if(peek_a->type == K_VALUE_TYPE_STRING) {
					k_value_t *b = k_virtual_machine_pop_value();
					k_value_t *a = k_virtual_machine_pop_value();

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
				} else if(peek_a->type == K_VALUE_TYPE_NUMBER) {
					k_value_t *b = k_virtual_machine_pop_value();
					k_value_t *a = k_virtual_machine_pop_value();
					template.r_val = a->r_val + b->r_val;
				}
				k_virtual_machine_push_value(template);
			} break;
			case K_OP_SUB: {
				k_value_t *peek_b = k_virtual_machine_peek_value(0);
				k_value_t *peek_a = k_virtual_machine_peek_value(1);
				k_value_t template = {.type = peek_a->type};

				if(peek_a->type == K_VALUE_TYPE_NUMBER) {
					k_value_t *b = k_virtual_machine_pop_value();
					k_value_t *a = k_virtual_machine_pop_value();
					template.r_val = a->r_val - b->r_val;
				}
				k_virtual_machine_push_value(template);
			} break;
			case K_OP_MUL: {
				k_value_t *peek_b = k_virtual_machine_peek_value(0);
				k_value_t *peek_a = k_virtual_machine_peek_value(1);
				k_value_t template = {.type = peek_a->type};

				if(peek_a->type == K_VALUE_TYPE_NUMBER) {
					k_value_t *b = k_virtual_machine_pop_value();
					k_value_t *a = k_virtual_machine_pop_value();
					template.r_val = a->r_val * b->r_val;
				}
				k_virtual_machine_push_value(template);
			} break;
			case K_OP_DIV: {
				k_value_t *peek_b = k_virtual_machine_peek_value(0);
				k_value_t *peek_a = k_virtual_machine_peek_value(1);
				k_value_t template = {.type = peek_a->type};

				if(peek_a->type == K_VALUE_TYPE_NUMBER) {
					k_value_t *b = k_virtual_machine_pop_value();
					k_value_t *a = k_virtual_machine_pop_value();
					template.r_val = a->r_val / b->r_val;
				}
				k_virtual_machine_push_value(template);
			} break;
			case K_OP_MOD: {
				k_value_t *peek_b = k_virtual_machine_peek_value(0);
				k_value_t *peek_a = k_virtual_machine_peek_value(1);
				k_value_t template = {.type = peek_a->type};

				if(peek_a->type == K_VALUE_TYPE_NUMBER) {
					k_value_t *b = k_virtual_machine_pop_value();
					k_value_t *a = k_virtual_machine_pop_value();
					template.r_val = (r64)((u64)a->r_val % (u64)b->r_val);
				}
				k_virtual_machine_push_value(template);
			} break;
			case K_OP_EQ: {
				k_value_t template = {.type = K_VALUE_TYPE_BOOLEAN};
				k_value_t *b = k_virtual_machine_pop_value();
				k_value_t *a = k_virtual_machine_pop_value();
				template.b_val = k_virtual_machine_values_compare(a, b);
				k_virtual_machine_push_value(template);
			} break;
			case K_OP_PRINT: {
				k_value_t *value = k_virtual_machine_pop_value();
				k_debug_print_value(value);
			} break;
			case K_OP_GET_VALUE: {
				k_code_blob_t *blob = k_internal_virtual_machine.blob;
				k_value_t *value_ident = k_lang_array_at(blob->variables, *instruction++);

				k_virtual_machine_global_entry_t *global_value = NULL;

				boolean found = k_false;
				for(u8 i = 0; i < k_lang_array_count(k_internal_virtual_machine.globals); ++i) {
					global_value = k_lang_array_at(k_internal_virtual_machine.globals, i);

					if(strcmp(value_ident->lexeme.ptr, global_value->lexeme.ptr) == 0) {
						found = k_true;
						break;
					}
				}

				if(found == k_true) {
					k_virtual_machine_push_value(global_value->value);
				} else {
					__debugbreak(); // unknown value
				}
			} break;
			case K_OP_DECLARE_FUNCTION: {
			u8 *end = instruction++;
			if(*end != K_OP_DECLARE_FUNCTION_FINISHED) {
				do {
					++end;
				} while(*end != K_OP_DECLARE_FUNCTION_FINISHED);
				++end;
			}

			k_code_blob_t *blob = k_internal_virtual_machine.blob;
			k_value_t *func_entry = k_lang_array_at(blob->variables, *end);

			k_virtual_machine_global_entry_t *func_global = NULL;

			boolean found = k_false;
			for(u8 i = 0; i < k_lang_array_count(k_internal_virtual_machine.globals); ++i) {
				func_global = k_lang_array_at(k_internal_virtual_machine.globals, i);
				if(strcmp(func_global->lexeme.ptr, func_entry->lexeme.ptr) == 0) {
					memcpy(&func_global->value, func_entry, sizeof(k_value_t));
					found = k_true;
					break;
				}
			}

			if(found == k_false) {
				__debugbreak();
			}
			k_internal_virtual_machine.instruction_ptr = end;
		} break;
			case K_OP_DEFINE_VALUE: {
				*instruction++;
				k_value_t *value_ident = k_lang_array_at(k_internal_virtual_machine.blob->variables, *instruction++);
				k_value_t *value = k_virtual_machine_peek_value(0);

				boolean found = k_false;
				for(u8 i = 0; i < k_lang_array_count(k_internal_virtual_machine.globals); ++i) {
					k_virtual_machine_global_entry_t *global_value = k_lang_array_at(k_internal_virtual_machine.globals, i);

					if(strcmp(value_ident->lexeme.ptr, global_value->lexeme.ptr) == 0) {
						memcpy(&global_value->value, value, sizeof(k_value_t));
						found = k_true;
						break;
					}
				}

				if(found == k_false) {
					__debugbreak(); // unknown global value
				}
				k_virtual_machine_pop_value();
			} break;
			case K_OP_SET_VALUE: {
				k_value_t *value_ident = k_lang_array_at(k_internal_virtual_machine.blob->variables, *instruction++);
				k_value_t *value = k_virtual_machine_peek_value(0);

				k_virtual_machine_global_entry_t *global_value = NULL;

				boolean found = k_false;
				for(u8 i = 0; i < k_lang_array_count(k_internal_virtual_machine.globals); ++i) {
					global_value = k_lang_array_at(k_internal_virtual_machine.globals, i);
					if(global_value == NULL) {
						continue;
					}

					if(strcmp(value_ident->s_val.ptr, global_value->lexeme.ptr) == 0) {
						found = k_true;
						break;
					}
				}

				if(found == k_false) {
					__debugbreak(); // unknown global value
				}

				memcpy(&global_value->value, value, sizeof(k_value_t));
			} break;
			case K_OP_CONSTANT_VALUE: {
				*instruction++;
				k_virtual_machine_global_entry_t *value = k_lang_array_at(k_internal_virtual_machine.globals, *instruction++);
				k_virtual_machine_push_value(value->value);
			} break;
			case K_OP_POP: {
				k_virtual_machine_pop_value();
			} break;
			case K_OP_FUNCTION: {
				printf("");
			} break;
			case K_OP_SET_RETURN_TYPE: {
				k_virtual_machine_global_entry_t *type_val = k_lang_array_at(k_internal_virtual_machine.globals, *instruction++);
				k_virtual_machine_push_value(type_val->value);
			} break;
			case K_OP_CALL_0: {
				*instruction++;
				u8 argc = *instruction++;
				k_virtual_machine_global_entry_t *entry = k_internal_virtual_machine.globals_start + *instruction++;

				k_value_t return_template = {0};
				if(k_compiler_call_value(&entry->value, argc, 1) == k_false) {
					switch(entry->value.f_val.return_type) {
						case K_VALUE_TYPE_NONE: {
							return_template.type = K_TOKEN_TYPE_VOID;
						} break;
						case K_VALUE_TYPE_NUMBER: {
							return_template.type = K_TOKEN_TYPE_NUMBER;
							//return_template.r_val = 
						} break;
						case K_VALUE_TYPE_STRING: {

						} break;
						case K_VALUE_TYPE_ARRAY: {

						} break;
						case K_VALUE_TYPE_FUNCTION: {

						} break;
						case K_VALUE_TYPE_BOOLEAN: {

						} break;
						case K_VALUE_TYPE_IDENTIFIER: {

						} break;
					}
				}

				printf("");
			} break;
			default: {
				__debugbreak(); // invalid instruction
			}	
		}
	}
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
	while(k_internal_virtual_machine.running == k_true) {
		k_code_blob_t *next = k_internal_virtual_machine.blob;
		if(next != NULL && next->instructions != NULL) {
			// thread lock
			DWORD result = WaitForSingleObject(k_internal_virtual_machine.mutex_handle, INFINITE);
			
			K_LANG_RESULT interpret_result = k_virtual_machine_interpret(next);
			if(interpret_result != K_LANG_RESULT_OK) {
				__debugbreak(); // failed to interpret blob
			}

			k_internal_virtual_machine.blob = NULL;

			// thread release
			ReleaseMutex(k_internal_virtual_machine.mutex_handle);

			// TODO above isnt zero cost, fix this to be 
			// time took - target_hz * 1000  
			// if this value is still more than target_hz * 1000
			// there was a performance issue
			Sleep(K_VIRTUAL_MACHINE_TARGET_HZ * 1000);
		}
	}

	CloseHandle(k_internal_virtual_machine.mutex_handle);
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
	if(k_internal_virtual_machine.blob == NULL) {
		k_internal_virtual_machine.globals = k_lang_array_create(K_VIRTUAL_MACHINE_STACK_COUNT, sizeof(k_virtual_machine_global_entry_t));
		k_internal_virtual_machine.blob_stack = k_lang_array_create(K_VIRTUAL_MACHINE_BLOB_COUNT, sizeof(k_code_blob_t));
		k_internal_virtual_machine.blob_globals = k_lang_array_create(K_VIRTUAL_MACHINE_BLOB_COUNT, sizeof(k_code_blob_t));


		if(k_lang_get_platform() == K_LANG_PLATFORM_FLAG_IS_WINDOWS) {

			k_internal_virtual_machine.mutex_handle = CreateMutex(NULL, FALSE, NULL);
			if(k_internal_virtual_machine.mutex_handle == NULL) {
				__debugbreak(); // invalid thread mutex
			}

			k_internal_virtual_machine.thread_handle = CreateThread(NULL, 0, k_virtual_machine_loop, NULL, 0, &k_internal_virtual_machine.thread_id);
			if(k_internal_virtual_machine.thread_handle == NULL) {
				__debugbreak(); // invalid thread handle
			}

			k_internal_virtual_machine.running = k_true;
			CloseHandle(k_internal_virtual_machine.thread_handle);
		} else {
			__debugbreak(); // impl platform
		}
	}
}

/*
==================================================================
push a blob into the vm to be interpreted. this kicks off a 
@blob: to interepret
return: void
==================================================================
*/
void k_virtual_machine_push_blob(void *blob) {
	if(k_lang_get_platform() == K_LANG_PLATFORM_FLAG_IS_WINDOWS) {
		DWORD result = WaitForSingleObject(k_internal_virtual_machine.mutex_handle, INFINITE);
		if(k_internal_virtual_machine.blob == NULL) {
			k_virtual_machine_set_blob((k_code_blob_t *)blob, 0);
		}
		ReleaseMutex(k_internal_virtual_machine.mutex_handle);
	}
}


