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

#ifndef KLANG_ARRAY_H
#define KLANG_ARRAY_H

#include "klang_platform_flags.h"

/*
==================================================================
array handle to pass back and forth between code using the array and
the array system itself.
==================================================================
*/
typedef void k_lang_array_handle_t;

/*
==================================================================
creates an array
@count: element count
@type_size: size of the element type
return: k_lang_array_handle_t, used to access the array and its 
members.
==================================================================
*/
extern k_lang_array_handle_t *k_lang_array_create(const u32 count, const u16 type_size);

/*
==================================================================
commits an open ended (no bounds) array. this _MUST_ happen
for the array to be "generally used". as in, until the array
is committed using size(), count(), etc _will assert_
using next() will _NOT_ assert
@arr: the array to commit (must have been opened first)
@count: number of elements this array is using
return: updated arr
==================================================================
*/
extern const k_lang_array_handle_t *k_lang_array_commit_open_ended(const k_lang_array_handle_t *arr, const u32 count);

/*
==================================================================
creates an array with no bounds. if the bounds are not closed and the
array is used, it will assert. k_lang_array_commit_open_ended(arr, count)
will close the array, making it usable
@count: element count
@type_size: size of the element type
return: k_lang_array_handle_t, used to access the array and its 
members.
==================================================================
*/
extern k_lang_array_handle_t *k_lang_array_create_open_ended(const u16 type_size);

/*
==================================================================
get the array size, in total
@arr_handle: array to get from
return: how much memory, in bytes, this array has reserved. "ptr" to "end"
==================================================================
*/
extern u64 k_lang_array_size_total(const k_lang_array_handle_t *arr_handle);

/*
==================================================================
get the array size, as used
@arr_handle: array to get from
return: how much memory, in bytes, this array has used of its 
reserved amount. "ptr" to "walking"
==================================================================
*/
extern u64 k_lang_array_size(const k_lang_array_handle_t *arr_handle);

/*
==================================================================
get the array count, in total
@arr_handle: array to get from
return: how many elements are in this array from "ptr" to "end"
==================================================================
*/
extern u32 k_lang_array_count_total(const k_lang_array_handle_t *arr_handle);

/*
==================================================================
get the array count, as used
@arr_handle: array to get from
return: how many elements are in this array from "ptr" to "walking"
==================================================================
*/
extern u32 k_lang_array_count(const k_lang_array_handle_t *arr_handle);

/*
==================================================================
get array element at index, if possible
@arr: array to get from
@idx: idx in array to get
return: void * to the array ptr index
==================================================================
*/
extern const void *k_lang_array_at(const k_lang_array_handle_t *arr_handle, const u32 idx);

/*
==================================================================
get the type size of the array
@arr_handle: to check
return: size, in bytes, of the element type
==================================================================
*/
extern u16 k_lang_array_type_size(const k_lang_array_handle_t *arr_handle);

/*
==================================================================
return the ptr of the array, const
@arr_handle: handel to get from
return: const * of the arr_handle "ptr" member
==================================================================
*/
extern const void *k_lang_array_ptr_const(const k_lang_array_handle_t *arr_handle);

/*
==================================================================
return the ptr of the array, read-write

@arr_handle: handel to get from
return: const * of the arr_handle "ptr". this is direct memory
access. overflow is accounted for in the array system and will
be handled but curruption is still possible.
return: * of the arr_handle "ptr" member
==================================================================
*/
extern void *k_lang_array_ptr(const k_lang_array_handle_t *arr_handle);

/*
==================================================================
get next available ptr in array. whatever is done with this memory, 
when its committed, its enforced to its type size. however, writing over 
the memory and past the length of the array is undefined behavior
and will result in such. any memory written past this element
will not be preserved. use k_lang_array_commit to preserve/save/push
the memory back in the array, after handling this function.

@arr_handle: handle to get next element from
return: u8 * of the next element
==================================================================
*/
extern void *k_lang_array_next(const k_lang_array_handle_t *arr_handle);

/*
==================================================================
commit the ptr into the array. this allows for getting memory, 
using that memory, and deciding if its valid or not, before 
asking for perminant array changes. memory before commit is
transient. it will be deleted/used by something else. do not 
use array_next as a "frame" buffer.

it is enforced that the ptr being passed into this function is
the same as "walking" requested by array_next

@arr_handle: handle to the array
@ptr: ptr to commit.
return: k_true succeeded. logging tells why if k_false
==================================================================
*/
extern boolean k_lang_array_commit(const k_lang_array_handle_t *arr_handle, void *ptr);

/*
==================================================================
moves the walking pointer back one element / type_size
@arr_handle: array to pop 
return: const * to the now last element
==================================================================
*/
extern const void *k_lang_array_pop(const k_lang_array_handle_t *arr_handle);

/*
==================================================================
moves the walking pointer back "count" number of elements / type_size
@arr_handle: to pop count on
@count: number of elements to pop. 0 is ignored. 1 calls k_lang_array_pop
return: const * of the new last element in the array
==================================================================
*/
extern const void *k_lang_array_pop_count(const k_lang_array_handle_t *arr_handle, u32 count);

/*
==================================================================
pushes ptr to the end of the array and increments the array by 1
@arr_handle: array to push to
@ptr: value to push
return: void
==================================================================
*/
extern void k_lang_array_push(const k_lang_array_handle_t *arr_handle, void *ptr);

/*
==================================================================
sets the array walking pointer to the end
@arr_handle: to set
return: void
==================================================================
*/
extern void k_lang_array_seek_end(const k_lang_array_handle_t *arr_handle);

/*
==================================================================
sets the array walking pointer to the start
@arr_handle: to set
return: void
==================================================================
*/
extern void k_lang_array_seek_start(const k_lang_array_handle_t *arr_handle);

/*
==================================================================
gets the walking pointer of the array
@arr_handle: array handle
return: ptr to walking of arr_handle
==================================================================
*/
extern const void *k_lang_array_walking(const k_lang_array_handle_t *arr_handle);

#endif //KLANG_ARRAY_H
