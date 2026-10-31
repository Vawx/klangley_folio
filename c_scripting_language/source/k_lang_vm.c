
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

#include "k_lang_array.h"
#include "k_lang_lexical_types.h"
#include "k_lang_compiler_types.h"
#include "k_lang_op_codes.h"
#include "k_lang_assert.h"
#include "k_lang_vm_object.h"

/*
==================================================================
fwd declares
==================================================================
*/
static boolean k_lang_virtual_machine_internal_call(k_lang_script_object_t *closure_obj, u8 arg_count);

/*
==================================================================
struct representing a call frame for the virtual machine
@closure: closure object (holds function, scoped variables, etc)
@instruction_ptr: byte code instruction ptr
@slots: points to the virtual machine value stack. starts at the 
		first value the closure function can use. 
==================================================================
*/
typedef struct k_lang_virtual_machine_call_frame_t {
	k_lang_script_object_t* closure;
	u8 *instruction_pointer;
	k_lang_value_t *slots;
} k_lang_virtual_machine_call_frame_t;

/*
==================================================================
max stack size for the virtual machine to use when 
==================================================================
*/
#define K_LANG_VIRTUAL_MACHINE_STACK_SIZE_MAX 255

/*
==================================================================
fwd declare
==================================================================
*/
static void k_lang_virtual_machine_internal_push_value(k_lang_value_t val_template);
static const k_lang_value_t *k_lang_virtual_machine_internal_pop_value();

/*
==================================================================
utility for ops
==================================================================
*/
#define K_LANG_VIRTUAL_MACHINE_BINARY_OP(value_type, op) \
r64 b = k_lang_virtual_machine_internal_pop_value()->r_val; \
r64 a = k_lang_virtual_machine_internal_pop_value()->r_val; \
k_lang_virtual_machine_internal_push_value(value_type(a op b)); \

#define K_LANG_VIRTUAL_MACHINE_BOOL_VAL(value)   ((k_lang_value_t){K_LANG_VALUE_TYPE_BOOLEAN, {.b_val = value}})
#define K_LANG_VIRTUAL_MACHINE_NUMBER_VAL(value) ((k_lang_value_t){K_LANG_VALUE_TYPE_INT, {.i_val = value}})


/*
==================================================================
struct representing a virtual machine, which runs byte-code instructions
@code_blob: array of code blobs (instructions)
@instructions_ptr: current instruction pointer
@stack: active stack
@stack_top: pointer to the top of the stack
@call_frames: treated like a stack
==================================================================
*/
typedef struct k_lang_virtual_machine_t {
	k_lang_code_blob_t *code_blob;
	k_lang_array_handle_t *globals;
	u8 *instruction_ptr;
	k_lang_value_t stack[K_LANG_VIRTUAL_MACHINE_STACK_SIZE_MAX];
	k_lang_value_t *stack_top;
    
	k_lang_script_object_t *open_up_values;
	k_lang_virtual_machine_call_frame_t call_frames[K_LANG_VIRTUAL_MACHINE_STACK_SIZE_MAX];
	u8 call_frames_count;
} k_lang_virtual_machine_t;

/*
==================================================================
global instance of a virtual machine
==================================================================
*/
static k_lang_virtual_machine_t virtual_machine;

static void k_lang_virtual_machine_internal_push_value(k_lang_value_t val_template) {
	*virtual_machine.stack_top = val_template;
	virtual_machine.stack_top++;
}

static const k_lang_value_t *k_lang_virtual_machine_internal_pop_value() {
	virtual_machine.stack_top--;
	return virtual_machine.stack_top;
}

static K_LANG_RESULT k_lang_virtual_machine_internal_reset_stack() {
	virtual_machine.stack_top = virtual_machine.stack;
	return K_LANG_RESULT_OK;
}

static const k_lang_value_t *k_lang_virtual_machine_internal_peek(u16 distance) {
	return &virtual_machine.stack_top[-1 - distance];
}

static boolean k_lang_virtual_machine_internal_call_value(k_lang_value_t *value, const u8 arg_count) {
	if(value->script_obj == NULL) {
		LOG_PANIC("invalid script object for call");
		return k_false;
	}

	if(value->script_obj->closure.func_ptr->argument_count != arg_count) {
		LOG_PANIC("expected %d arguments for call. got %d", arg_count, value->script_obj->closure.func_ptr->argument_count);
		return k_false;
	}

	switch(value->script_obj->type) {
		case K_LANG_SCRIPT_OBJECT_BOUND_METHOD: {

		} break;
		case K_LANG_SCRIPT_OBJECT_TYPE_CLOSURE: {
			return k_lang_virtual_machine_internal_call(value->script_obj, arg_count);
		} break;
		case K_LANG_SCRIPT_OBJECT_TYPE_BOUND_FUNCTION: {

		} break;
		case K_LANG_SCRIPT_OBJECT_TYPE_NATIVE_FUNCTION: {

		} break;
	}
	return k_false;
}


static boolean k_lang_virtual_machine_internal_call(k_lang_script_object_t *closure_obj, u8 arg_count) {
    if(arg_count != closure_obj->closure.func_ptr->argument_count) {
        LOG_PANIC("expected %d arguements in function %s but got %d", arg_count, closure_obj->closure.func_ptr->lexeme->is_long ? closure_obj->closure.func_ptr->lexeme->ptr : &closure_obj->closure.func_ptr->lexeme->single, closure_obj->closure.func_ptr->argument_count);
        return k_false;
    }
    
    if(virtual_machine.call_frames_count == UINT8_MAX) {
        LOG_PANIC("out of call stack");
        return k_false;
    }
    
    k_lang_virtual_machine_call_frame_t *call_frame = &virtual_machine.call_frames[virtual_machine.call_frames_count++];
    call_frame->closure = closure_obj;
	call_frame->instruction_pointer = NULL;
	if(closure_obj->closure.func_ptr->blob != NULL) {
		call_frame->instruction_pointer = k_lang_array_ptr(closure_obj->closure.func_ptr->blob->instructions);
	}
    call_frame->slots = virtual_machine.stack_top - (arg_count + 1);
    return k_true;
}

static void k_lang_virtual_machine_internal_print_value(const k_lang_value_t *val) {
	switch(val->type) {
		case K_LANG_VALUE_TYPE_FLOAT: {
			LOG_TELL("%.6f", val->r_val);
		} break;
		case K_LANG_VALUE_TYPE_INT: {
			LOG_TELL("%d", val->i_val);
		} break;
		case K_LANG_VALUE_TYPE_STRING: {
			LOG_TELL("%s", val->s_val);
		} break;
		case K_LANG_VALUE_TYPE_ARR: {
			LOG_YELL("this is where arrays should be printed");
		} break;
		case K_LANG_VALUE_TYPE_BOOLEAN: {
			LOG_TELL("%s", val->b_val ? "true" : "false");
		} break;
		case K_LANG_VALUE_TYPE_NULL: {
			LOG_TELL("NULL");
		} break;		
	}
}

static boolean k_lang_virtual_machine_internal_value_falsey(const k_lang_value_t *val) {
	if(val->type == K_LANG_VALUE_TYPE_NULL) {
		return k_true;
	}
	if(val->type == K_LANG_VALUE_TYPE_BOOLEAN) {
		return val->b_val == k_false;
	}
	return k_false;
}

static boolean k_lang_virtual_machine_internal_values_equal(const k_lang_value_t *a, const k_lang_value_t *b) {
	if(a->type != b->type) {
		return k_false;
	}
    
	switch(a->type) {
		case K_LANG_VALUE_TYPE_FLOAT: {
			return a->r_val == b->r_val ? k_true : k_false;
		} break;
		case K_LANG_VALUE_TYPE_INT: {
			return a->i_val == b->i_val ? k_true : k_false;
		} break;
		case K_LANG_VALUE_TYPE_BOOLEAN: {
			return a->b_val == b->b_val ? k_true : k_false;
		} break;
		case K_LANG_VALUE_TYPE_NULL: {
			return k_true;
		} break;
	}
	return k_false;
}

static void k_lang_virtual_machine_internal_close_up_values(k_lang_value_t *last) {
	while(virtual_machine.open_up_values != NULL && virtual_machine.open_up_values->up_value.value_ref >= last) {
		k_lang_script_object_t *open_up_val = virtual_machine.open_up_values;
		if(open_up_val->type != K_LANG_SCRIPT_OBJECT_TYPE_UP_VALUE) {
			LOG_PANIC("non up value in virtual machine up values array");
		}

		open_up_val->up_value.abandend = *open_up_val->up_value.value_ref;
		open_up_val->up_value.value_ref = &open_up_val->up_value.abandend;

		virtual_machine.open_up_values = open_up_val->next;
	}
}

static K_LANG_RESULT k_lang_virtual_machine_internal_interpret_start() {
	k_lang_virtual_machine_call_frame_t *call_frame = &virtual_machine.call_frames[virtual_machine.call_frames_count - 1];

	for(;;) {
		switch(*call_frame->instruction_pointer++) {
			case K_LANG_OP_RETURN: {
				k_lang_value_t *result = k_lang_virtual_machine_internal_pop_value();
				k_lang_virtual_machine_internal_close_up_values(virtual_machine.open_up_values);

				--virtual_machine.call_frames_count;
				if(virtual_machine.call_frames_count == 0) {
					return K_LANG_RESULT_OK;
				}
			} break;
			case K_LANG_OP_NULL: {
				k_lang_value_t new_val = {.type = K_LANG_VALUE_TYPE_NULL};
				k_lang_virtual_machine_internal_push_value(new_val);				
			} break;
			case K_LANG_OP_NEGATIVE: {
				const k_lang_value_t *val = k_lang_virtual_machine_internal_pop_value();
				k_lang_value_t new_val = {.type = val->type, {.r_val = -val->r_val}};
				k_lang_virtual_machine_internal_push_value(new_val); \
			} break;
			case K_LANG_OP_TRUE: {
				k_lang_value_t new_val = {.type = K_LANG_VALUE_TYPE_BOOLEAN, {.b_val = k_true}};
				k_lang_virtual_machine_internal_push_value(new_val);
			} break;
			case K_LANG_OP_FALSE: {
				k_lang_value_t new_val = {.type = K_LANG_VALUE_TYPE_BOOLEAN, {.b_val = k_false}};
				k_lang_virtual_machine_internal_push_value(new_val);
			} break;
			case K_LANG_OP_ADD: {
				K_LANG_VIRTUAL_MACHINE_BINARY_OP(K_LANG_VIRTUAL_MACHINE_NUMBER_VAL, +);
			} break;
			case K_LANG_OP_SUB: {
				K_LANG_VIRTUAL_MACHINE_BINARY_OP(K_LANG_VIRTUAL_MACHINE_NUMBER_VAL, -);
			} break;
			case K_LANG_OP_MUL: {
				K_LANG_VIRTUAL_MACHINE_BINARY_OP(K_LANG_VIRTUAL_MACHINE_NUMBER_VAL, *);
			} break;
			case K_LANG_OP_DIV: {
				K_LANG_VIRTUAL_MACHINE_BINARY_OP(K_LANG_VIRTUAL_MACHINE_NUMBER_VAL, / );
			} break;
			case K_LANG_OP_PRINT: {
				const k_lang_value_t *val = k_lang_virtual_machine_internal_pop_value();
				k_lang_virtual_machine_internal_print_value(val);
			} break;
			case K_LANG_OP_DEFINED_GLOBAL: {
				k_lang_value_t *val = k_lang_array_next(virtual_machine.globals);
				//val->name.ptr = 
			} break;
			case K_LANG_OP_EQUAL: {
				const k_lang_value_t *b = k_lang_virtual_machine_internal_pop_value();
				const k_lang_value_t *a = k_lang_virtual_machine_internal_pop_value();
				const boolean eq = k_lang_virtual_machine_internal_values_equal(a, b);
				k_lang_value_t new_value = {.type = K_LANG_VALUE_TYPE_BOOLEAN, {.b_val = eq}};
				k_lang_virtual_machine_internal_push_value(new_value);
			} break;
			case K_LANG_OP_GREATER: {
				K_LANG_VIRTUAL_MACHINE_BINARY_OP(K_LANG_VIRTUAL_MACHINE_BOOL_VAL, > );
			} break;
			case K_LANG_OP_LESS: {
				K_LANG_VIRTUAL_MACHINE_BINARY_OP(K_LANG_VIRTUAL_MACHINE_BOOL_VAL, < );
			} break;
			case K_LANG_OP_NOT: {
				k_lang_virtual_machine_internal_push_value(K_LANG_VIRTUAL_MACHINE_BOOL_VAL(k_lang_virtual_machine_internal_value_falsey(k_lang_virtual_machine_internal_pop_value())));
			} break;
			case K_LANG_OP_CONSTANT: {
				k_lang_value_t *value = k_lang_array_at(call_frame->closure->closure.func_ptr->blob->constants, *call_frame->instruction_pointer);
				k_lang_virtual_machine_internal_push_value(*value);
			} break;
			case K_LANG_OP_CALL_0:
			case K_LANG_OP_CALL_1:
			case K_LANG_OP_CALL_2:
			case K_LANG_OP_CALL_3:
			case K_LANG_OP_CALL_4:
			case K_LANG_OP_CALL_5:
			case K_LANG_OP_CALL_6:
			case K_LANG_OP_CALL_7:
			case K_LANG_OP_CALL_8: {
				const u8 argument_count = *call_frame->instruction_pointer - K_LANG_OP_CALL_0;
				if(k_lang_virtual_machine_internal_call(k_lang_virtual_machine_internal_peek(argument_count)->script_obj, argument_count) == k_false) {
					LOG_PANIC("runtime error: invalid function call");
				}
				call_frame = &virtual_machine.call_frames[virtual_machine.call_frames_count - 1];
			} break;
			default: {

			} break;
		}
	}
}
    
void k_lang_virtual_machine_interpret_start(k_lang_script_object_t *func_obj) {
	k_lang_virtual_machine_internal_reset_stack();

	k_lang_value_t val = {0};
	val.type = K_LANG_VALUE_TYPE_OBJ;
	val.script_obj = func_obj;
	k_lang_virtual_machine_internal_push_value(val);

	k_lang_script_object_t *closure_object = k_lang_script_object_create(K_LANG_SCRIPT_OBJECT_TYPE_CLOSURE);
	closure_object = k_lang_script_object_init_closure(closure_object, func_obj);

	k_lang_virtual_machine_internal_pop_value();

	virtual_machine.globals = k_lang_array_create(UINT8_MAX, sizeof(char));
	virtual_machine.instruction_ptr = k_lang_array_ptr(func_obj->function.blob->instructions);
	virtual_machine.code_blob = closure_object->function.blob;
	virtual_machine.stack_top = virtual_machine.stack;

	val.type = K_LANG_VALUE_TYPE_CLOSURE;
	val.script_obj = closure_object;
	val.script_obj->previous = closure_object;

	k_lang_virtual_machine_internal_call_value(&val, 0);

    k_lang_virtual_machine_internal_interpret_start();
}