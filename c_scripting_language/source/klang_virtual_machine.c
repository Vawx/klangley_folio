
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
@blob: instruction set and data 
@thread_handle: thread handle to vm looop
@mutex_handle: mutex to lock and unlock vm loop / push blob
@thread_id: id of the thread created
@stack: stack of values
@stack_ptr: where the stack is currently at
@running: true if the vm is looping
==================================================================
*/
typedef struct k_virtual_machine_t {
	k_code_blob_t *blob; //  
	k_lang_array_handle_t *globals; // k_lang_virtual_machine_global_entry_t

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

/*
==================================================================
the main interpret loop. this is run _per_ blob. so the blob
needs to hold everything required to be interpreted
@blob: to use
return: result of ok or error
==================================================================
*/
static K_LANG_RESULT k_virtual_machine_interpret(k_code_blob_t *blob) {
	k_virtual_machine_reset_stack();

	for(u8 i = 0; i < k_lang_array_count(blob->variables); ++i) {
		k_value_t *value = k_lang_array_at(blob->variables, i);
		if(value->type == K_VALUE_TYPE_IDENTIFIER) {
			k_virtual_machine_global_entry_t *global = k_lang_array_next(k_internal_virtual_machine.globals);
			u8 *len = &value->lexeme.len;
			*len = strlen(value->lexeme.ptr);
			memcpy(global->lexeme.ptr, value->lexeme.ptr, value->lexeme.len);
			k_lang_array_commit(k_internal_virtual_machine.globals, global);
		}
	}

	u8 *inst = k_lang_array_ptr(blob->instructions);

	for(;;) {
		switch(*inst++) {
			case K_OP_RETURN: {
				return K_LANG_RESULT_OK;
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
				k_value_t *value_ident = k_lang_array_at(blob->variables, *inst++);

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
			case K_OP_DEFINE_FUNCTION: {
				k_value_t *value_ident = k_lang_array_at(k_internal_virtual_machine.blob->variables, *inst++);
				k_value_t *return_type = k_virtual_machine_pop_value();

				k_virtual_machine_global_entry_t *global_value = NULL;

				boolean found = k_false;
				for(u8 i = 0; i < k_lang_array_count(k_internal_virtual_machine.globals); ++i) {
					global_value = k_lang_array_at(k_internal_virtual_machine.globals, i);

					if(strcmp(value_ident->lexeme.ptr, global_value->lexeme.ptr) == 0) {
						memcpy(&global_value->value, value_ident, sizeof(k_value_t));
						found = k_true;
						break;
					}
				}

				// at this point the function and return type are known and saved in globals
				// when called is the next thing:
				// the whole "size" of the instruction list (where the function starts to where it ends).

				printf("");
			} break;
			case K_OP_DEFINE_VALUE: {
				k_value_t *value_ident = k_lang_array_at(k_internal_virtual_machine.blob->variables, *inst++);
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
				k_value_t *value_ident = k_lang_array_at(blob->variables, *inst++);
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
				k_value_t *value = k_lang_array_at(blob->variables, *inst++);
				k_virtual_machine_push_value(*value);
			} break;
			case K_OP_POP: {
				k_virtual_machine_pop_value();
			} break;
			case K_OP_FUNCTION: {
				printf("");
			} break;
			case K_OP_SET_RETURN_TYPE: {
				k_value_t *type_val = k_lang_array_at(blob->variables, *inst++);
				k_virtual_machine_push_value(*type_val);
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
push a blob into the vm to be interpreted
@blob: to interepret
return: void
==================================================================
*/
void k_virtual_machine_push_blob(void *blob) {
	if(k_lang_get_platform() == K_LANG_PLATFORM_FLAG_IS_WINDOWS) {
		DWORD result = WaitForSingleObject(k_internal_virtual_machine.mutex_handle, INFINITE);
		if(k_internal_virtual_machine.blob == NULL) {
			k_internal_virtual_machine.blob = (k_code_blob_t*)blob;
		}
		ReleaseMutex(k_internal_virtual_machine.mutex_handle);
	}
}


