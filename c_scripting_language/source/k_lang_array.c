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

#include "k_lang_platform_flags.h"

/*
==================================================================
struct representing a typed array. not traditionally typed,
done with type_size;
@ptr: start of array memory
@walking: where the current element is, as the array is getting filled.
		  walking can be the same as "ptr" or "end" but never lower or higher than either
@end: the end of the array memory
@type_size: size of the element in the array.
@requested_next_waiting_for_commit: this flag allows the array to understand if the walking pointer might be "floating" (asked for but not submitted, yet)
==================================================================
*/
typedef struct k_lang_array_t {
	u8 *ptr;
	u8 *walking;
	u8 *end;
	u16 type_size;
	boolean requested_next_waiting_for_commit;
} k_lang_array_t;

/*
==================================================================
private members to the array object
contains global buffers
@global_memory_pointer: this is the global allocation of memory
	to be used with arrays.
@global_memory_pointer_walking: this is where the global allocation
	of memory is current at. walking - ptr = used. end - walking = left.
@global_memory_pointer_end: end of the global allocation
@global_array_memory_size: integer for total size allocated.
	could also be global_memory_pointer_end - global_memory_pointer
==================================================================
*/
typedef struct k_lang_array_private_t {
	u8 *global_memory_pointer;
	u8 *global_memory_pointer_walking;
	u8 *global_memory_pointer_end;

	k_lang_array_t *arrays;
	k_lang_array_t *arrays_walking;
	k_lang_array_t *arrays_end;

	u64 global_array_memory_size;
} k_lang_array_private_t;

/*
==================================================================
how much memory is allocated to the global memory pointer
==================================================================
*/
#define K_LANG_ARRAY_PRIVATE_GLOBAL_MEMORY_BUFFER_ALLOCATION_SIZE megabytes(128)

/*
==================================================================
how many arrays to allocate at starup
==================================================================
*/
#define K_LANG_ARRAY_PRIVATE_ARRAYS_INITIAL_COUNT kilobytes(1)

/*
==================================================================
global memory object for arrays
==================================================================
*/
static k_lang_array_private_t *k_lang_array_private() {
	static k_lang_array_private_t arr_private = {0};
	if(arr_private.global_memory_pointer == NULL) {
		arr_private.global_memory_pointer = k_lang_platform_memory_alloc(K_LANG_ARRAY_PRIVATE_GLOBAL_MEMORY_BUFFER_ALLOCATION_SIZE);
		arr_private.global_memory_pointer_walking = arr_private.global_memory_pointer;
		arr_private.global_memory_pointer_end = arr_private.global_memory_pointer + K_LANG_ARRAY_PRIVATE_GLOBAL_MEMORY_BUFFER_ALLOCATION_SIZE;
		arr_private.global_array_memory_size = K_LANG_ARRAY_PRIVATE_GLOBAL_MEMORY_BUFFER_ALLOCATION_SIZE;

		arr_private.arrays = (k_lang_array_t *)k_lang_platform_memory_alloc(K_LANG_ARRAY_PRIVATE_ARRAYS_INITIAL_COUNT * sizeof(k_lang_array_t *));
		arr_private.arrays_walking = arr_private.arrays;
		arr_private.arrays_end = arr_private.arrays + K_LANG_ARRAY_PRIVATE_ARRAYS_INITIAL_COUNT * sizeof(k_lang_array_t *);
	}
	return &arr_private;
}

static boolean k_lang_array_internal_is_arr_valid(const k_lang_array_t *arr) {
	if(arr && arr->ptr) {
		if(!arr->walking || !arr->end || arr->type_size <= 0) {
			return k_false;
		}
	}
	return k_true;
}

k_lang_array_t *k_lang_array_create(const u32 count, const u16 type_size) {
	k_lang_array_private_t *arr_private = k_lang_array_private();
	if(arr_private->arrays_walking < arr_private->arrays_end) {
		k_lang_array_t *arr = arr_private->arrays_walking++; // take and then increment arrays walking count
		arr->ptr = arr_private->global_memory_pointer_walking;
		arr->walking = arr->ptr;
		arr->end = arr->ptr + count * type_size;
		arr->type_size = type_size;
		arr->requested_next_waiting_for_commit = k_false;

		arr_private->global_memory_pointer_walking += count * type_size;
		if((arr_private->global_memory_pointer_walking - arr_private->global_memory_pointer) < count * type_size) {
			__debugbreak(); // out of global memory
		}

		return arr;
	} else {
		__debugbreak(); // todo: implement way(s) of either finding dirty arrays that can be reused or realloc to new size
	}
	return NULL;
}

u64 k_lang_array_size_total(const k_lang_array_t *arr_handle) {
	if(k_lang_array_internal_is_arr_valid(arr_handle) == k_true) {
		return arr_handle->end - arr_handle->ptr;
	}
	return 0;
}

u64 k_lang_array_size(const k_lang_array_t *arr_handle) {
	if(k_lang_array_internal_is_arr_valid(arr_handle) == k_true) {
		return arr_handle->walking - arr_handle->ptr;
	}
	return 0;
}

u32 k_lang_array_count_total(const k_lang_array_t *arr_handle) {
	u64 size = k_lang_array_size_total(arr_handle);
	if(size > 0) {
		return size / arr_handle->type_size;
	}
	return 0;
}

u32 k_lang_array_count(const k_lang_array_t *arr_handle) {
	u64 size = k_lang_array_size(arr_handle);
	if(size > 0) {
		return size / arr_handle->type_size;
	}
	return 0;
}

u16 k_lang_array_type_size(const k_lang_array_t *arr_handle) {
	if(k_lang_array_internal_is_arr_valid(arr_handle) == k_true) {
		return arr_handle->type_size;
	}
	return 0;
}

const void *k_lang_array_ptr_const(const k_lang_array_t *arr_handle) {
	if(k_lang_array_internal_is_arr_valid(arr_handle) == k_true) {
		return arr_handle->ptr;
	}
	return NULL;
}

void *k_lang_array_ptr(const k_lang_array_t *arr_handle) {
	if(k_lang_array_internal_is_arr_valid(arr_handle) == k_true) {
		return arr_handle->ptr;
	}
	return NULL;
}

static boolean k_lang_array_internal_has_room(const k_lang_array_t *arr) {
	const u16 current_count = k_lang_array_count(arr);
	const u16 total_count = k_lang_array_count_total(arr);
	return current_count < total_count;
}

void *k_lang_array_next(const k_lang_array_t *arr_handle) {
	const boolean is_valid = k_lang_array_internal_is_arr_valid(arr_handle) == k_true;
	const boolean has_room = k_lang_array_internal_has_room(arr_handle) == k_true;
	if(is_valid && has_room) {
		// store result off from walking
		void *result = arr_handle->walking;

		// let array know its being used
		((k_lang_array_t *)arr_handle)->requested_next_waiting_for_commit = k_true;
		return result;
	}
	return NULL;
}

boolean k_lang_array_commit(const k_lang_array_t *arr_handle, void *ptr) {
	if(k_lang_array_internal_is_arr_valid(arr_handle) == k_true) {
		if(ptr != arr_handle->walking) {
			__debugbreak(); // invalid pointer trying to be set as array element
			return k_false;
		}
		((k_lang_array_t *)arr_handle)->walking += arr_handle->type_size;
		((k_lang_array_t *)arr_handle)->requested_next_waiting_for_commit = k_false;
		return k_true;
	}
	return k_false;
}

const void *k_lang_array_pop(const k_lang_array_t *arr_handle) {
	if(k_lang_array_internal_is_arr_valid(arr_handle) == k_true) {
		((k_lang_array_t *)arr_handle)->walking -= arr_handle->type_size;
		return arr_handle->walking;
	}
	return NULL;
}

const void *k_lang_array_pop_count(const k_lang_array_t *arr_handle, u32 count) {
	if(k_lang_array_internal_is_arr_valid(arr_handle) == k_true) {
		const u32 expect_pop_count = arr_handle->type_size * count;
		if(arr_handle->walking - (expect_pop_count * arr_handle->type_size) < arr_handle->ptr) {
			__debugbreak(); // cant walk back that far. would be before start of array
			return NULL;
		}

		((k_lang_array_t *)arr_handle)->walking -= expect_pop_count;
		return arr_handle->walking;
	}
	return NULL;
}

void k_lang_array_seek_end(const k_lang_array_t *arr_handle) {
	if(k_lang_array_internal_is_arr_valid(arr_handle) == k_true) {
		((k_lang_array_t *)arr_handle)->walking = arr_handle->end;
	}
}

void k_lang_array_seek_start(const k_lang_array_t *arr_handle) {
	if(k_lang_array_internal_is_arr_valid(arr_handle) == k_true) {
		((k_lang_array_t *)arr_handle)->walking = arr_handle->ptr;
	}
}