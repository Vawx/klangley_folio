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

#include "k_lang_assert.h"
#include "k_lang_compiler_types.h"
/*
==================================================================
struct representing a collection of virtual machine script objects
@script_objects: allocated array of script objects
==================================================================
*/
typedef struct k_lang_vm_object_handle_t {
	k_lang_array_handle_t *script_objects; //k_lang_script_object_t
} k_lang_vm_object_handle_t;

/*
==================================================================
global instance to handle vm script objects
==================================================================
*/
static k_lang_vm_object_handle_t vm_objects_handle;

static void k_lang_script_object_internal_check_object_type(k_lang_script_object_t *src_obj, K_LANG_SCRIPT_OBJECT_TYPE type) {
	if(src_obj->type != type) {
		LOG_PANIC("trying to use a sript object of type %d but expected %d", src_obj->type, type);
	}
}

k_lang_script_object_t *k_lang_script_object_create(K_LANG_SCRIPT_OBJECT_TYPE type) {
	if(K_LANG_SCRIPT_OBJECT_TYPE_NONE == type) {
		LOG_YELL("invalid script object type %g", type);
		return NULL;
	}

	if(vm_objects_handle.script_objects == NULL) {
		vm_objects_handle.script_objects = k_lang_array_create(kilobytes(1), sizeof(k_lang_script_object_t));
	}

	const u16 current_script_objects_count = k_lang_array_count(vm_objects_handle.script_objects);
	const u16 count = current_script_objects_count - 1 > 0 ? current_script_objects_count - 1 : 0;
	k_lang_script_object_t *next = k_lang_array_next(vm_objects_handle.script_objects);
	k_lang_script_object_t *last = NULL;
	if(count > 0) {
		last = k_lang_array_at(vm_objects_handle.script_objects, count);
		last->next = next;
	}
	next->type = type;
	next->previous = last;
	k_lang_array_commit(vm_objects_handle.script_objects, next);
	return next;
}

k_lang_script_object_t *k_lang_script_object_init_bound_function(k_lang_script_object_t *src_obj, k_lang_value_t *reciever, k_lang_script_object_t *closure_obj)  {
	if(src_obj == NULL) {
		LOG_PANIC("must have valid script object to bind to");
		return NULL;
	}

	k_lang_script_object_internal_check_object_type(src_obj, K_LANG_SCRIPT_OBJECT_TYPE_BOUND_FUNCTION);

	src_obj->bound_function.closure = &closure_obj->closure;
	src_obj->bound_function.reciever = reciever;
	return src_obj;
}

k_lang_script_object_t *k_lang_script_object_init_closure(k_lang_script_object_t *src_obj, k_lang_script_object_t *function_object) {
	if(src_obj == NULL) {
		LOG_PANIC("must have valid script object to use as closure");
		return NULL;
	}

	k_lang_script_object_internal_check_object_type(src_obj, K_LANG_SCRIPT_OBJECT_TYPE_CLOSURE);

	if(function_object->function.argument_count > 0 && function_object->function.argument_count < 8) {
		src_obj->closure.up_values = k_lang_array_create(function_object->function.argument_count, sizeof(k_lang_script_object_t *));
	}
	src_obj->closure.func_ptr = &function_object->function;
	return src_obj;
}

k_lang_script_object_t *k_lang_script_object_init_function(k_lang_script_object_t *src_obj) {
	if(src_obj == NULL) {
		LOG_PANIC("must have valid script object to bind function to");
		return NULL;
	}

	k_lang_script_object_internal_check_object_type(src_obj, K_LANG_SCRIPT_OBJECT_TYPE_FUNCTION);

	src_obj->function.argument_count = 0;
	src_obj->function.up_value_count = 0;
	src_obj->function.lexeme = NULL;
	return src_obj;
}

k_lang_script_object_t *k_lang_script_object_init_native_function(k_lang_script_object_t *src_obj, k_lang_script_object_t *function_object) {
	if(src_obj == NULL) {
		LOG_PANIC("must have valid script object to bind native function to");
		return NULL;
	}

	k_lang_script_object_internal_check_object_type(src_obj, K_LANG_SCRIPT_OBJECT_TYPE_NATIVE_FUNCTION);

	src_obj->native_function.func_ptr = function_object->native_function.func_ptr;
	return src_obj;
}

k_lang_script_object_t *k_lang_script_object_init_string_const(k_lang_script_object_t *src_obj, const char *str, const u32 len) {
	if(src_obj == NULL) {
		LOG_PANIC("must have valid script object to init string const");
		return NULL;
	}

	k_lang_script_object_internal_check_object_type(src_obj, K_LANG_SCRIPT_OBJECT_TYPE_STRING_CONST);

	src_obj->string.is_const = k_true;
	u32 *len_cnst = &src_obj->string.len_const;
	*len_cnst = len;	
	src_obj->string.ptr_const = str;
	return src_obj;
}

k_lang_script_object_t *k_lang_script_object_init_string(k_lang_script_object_t *src_obj, char *str, u32 len) {
	if(src_obj == NULL) {
		LOG_PANIC("must have valid script object to init string");
		return NULL;
	}

	k_lang_script_object_internal_check_object_type(src_obj, K_LANG_SCRIPT_OBJECT_TYPE_STRING);

	src_obj->string.is_const = k_false;
	src_obj->string.ptr = str;
	src_obj->string.len = len;
	return src_obj;
}

k_lang_script_object_t *k_lang_script_object_init_string_copy(k_lang_script_object_t *src_obj, char *str, u32 len) {
	if(src_obj == NULL) {
		LOG_PANIC("must have valid script object to copy string to");
		return NULL;
	}

	k_lang_script_object_internal_check_object_type(src_obj, K_LANG_SCRIPT_OBJECT_TYPE_STRING);

	src_obj->string.is_const = k_false;
	src_obj->string.ptr = str;
	src_obj->string.len = len;
	return src_obj;
}

k_lang_script_object_t *k_lang_script_object_init_up_value(k_lang_script_object_t *src_obj, k_lang_value_t *val) {
	if(src_obj == NULL) {
		LOG_PANIC("must have valid script object to associate with up value");
		return NULL;
	}

	k_lang_script_object_internal_check_object_type(src_obj, K_LANG_SCRIPT_OBJECT_TYPE_UP_VALUE);

	src_obj->up_value.value_ref = val;
	src_obj->up_value.abandend.type = K_LANG_VALUE_TYPE_NONE;
	src_obj->up_value.next = NULL;
	src_obj->up_value.prev = NULL;
	return src_obj;
}