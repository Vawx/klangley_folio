/* 
============================================================================================================
c_array.h - declaration of a general purpose array
written by kyle langley in 2026 as a portfolio piece, seeking employement
No "AI", "Agent" or other generative large-language models was used in any part of this code base
============================================================================================================ 
*/

#if !defined(_C_ARRAY_H_)
#define _C_ARRAY_H_

#include "c_compiler_int.h"

#include <stdio.h>

// default allocated account before needing resizing
#define C_COMPILER_ARRAY_RESERVERD_DEFAULT_COUNT 32

enum {
    C_ARRAY_FLAG_PEEK_DECREMENT = 0b00000001
};

/* 
============================
array data structure
@data: memory pointer that array holds
@p_index: pointer index
@r_index: read index
@m_index: end index
@count: count of elements in array
@flags: flags of the array
@e_size: element size (type size)
@saves: holds copies / saves of _this_ array
============================= 
*/
typedef struct c_array_t c_array_t;
struct c_array_t {
    void *data;
    u32 p_index;
    u32 r_index;
    u32 m_index;
    u32 count;
    u32 flags;
    u16 e_size;
    c_array_t *saves;
};

/* 
============================
creates an array
@e_size: expected size of array
@return: array of expected size or NULL if failed
============================= 
*/
c_array_t* c_array_create(u16 e_size);

/* 
============================
frees an array
@arr: array to free
@return: void
============================= 
*/
void c_array_free(c_array_t *arr);

/* 
============================
get the pointer in the array at index
@arr: array to look into
@index: index to seek
@return: void* of the index in the array or NULL if invalid
============================= 
*/
void *c_array_at(c_array_t *arr, u32 index);

/* 
============================
look at the pointer of the array at index 
@arr: array to look into
@index: index to look at in array
@return: void* of peek index, in array
============================= 
*/
void *c_array_peek_ptr_at(c_array_t *arr, u32 index);

/*
============================
peek into array without incrementing it
@arr: array to look at
@return: void* peek pointer
============================
*/
void *c_array_peek_no_increment(c_array_t *arr);


/*
============================
peek into array and incrementing it
@arr: array to look at
@return: void* peek pointer
============================
*/
void *c_array_peek(c_array_t *arr);

/*
============================
peek into array from index
@arr: array to look at
@index: index to look
@return: void* peek pointer or NULL if invalid
============================
*/
void *c_array_peek_at(c_array_t *arr, u32 index);

/*
============================
set array flag (increment/decrement state)
@arr: array to update
@flag: flag to set
@return: void
============================
*/
void c_array_set_flag(c_array_t *arr, u32 flag);

/*
============================
unset array flag (increment/decrement state)
@arr: array to update
@flag: flag to set
@return: void
============================
*/
void c_array_unset_flag(c_array_t *arr, u32 flag);

/*
============================
pops off last peek element of array
@arr: array to update
@flag: flag to set
@return: void
============================
*/
void c_array_pop_last_peek(c_array_t *arr);

/*
============================
peeks into array. use this one instead of "vector_peek" if the array is of pointers
@arr: array to update
@return: void *of the peek pointer in the array
============================
*/
void* c_array_peek_ptr(c_array_t *arr);

/*
============================
set which element index is the peek pointer for this array
@arr: array to update
@index: index to set
@return: void 
============================
*/
void c_array_set_peek_pointer(c_array_t *arr, u32 index);

/*
============================
set the peek pointer for this array to the end of the array
@arr: array to update
@return: void 
============================
*/
void c_array_set_peek_pointer_end(c_array_t *arr);

/*
============================
push an element into an array
@arr: array to update
@elem: void * to push
@return: void 
============================
*/
void c_array_push(c_array_t *arr, void *elem);

/*
============================
push an element into an array at index
@arr: array to update
@index: index to push to, within array, if possible
@ptr: value to push into array element
@return: void 
============================
*/
void c_array_push_at(c_array_t *arr, u32 index, void *ptr);

/*
============================
pop last element from array
@arr: array to update
@return: void 
============================
*/
void c_array_pop(c_array_t *arr);

/*
============================
pop last peek element from array
@arr: array to update
@return: void 
============================
*/
void c_array_peek_pop(c_array_t *arr);

/*
============================
last element of the array
@arr: array to look at
@return: void * of last element in array 
============================
*/
void *c_array_back(c_array_t *arr);

/*
============================
last element of the array
@arr: array to look at
@return: void * of last element in array 
============================
*/
void *c_array_back_or_null(c_array_t *arr);

/*
============================
last element of the array for pointer array
@arr: array to look at
@return: void * of last element in array 
============================
*/
void *c_array_back_ptr(c_array_t *arr);

/*
============================
last element of the array for array pointer
@arr: array to look at
@return: void * of last element in array or null
============================
*/
void *c_array_back_ptr_or_null(c_array_t *arr);

/*
============================
get vector data as char pointer
@arr: array to look at
@return: const char * 
============================
*/
const char *c_array_string(c_array_t *arr);

/*
============================
get if array is empty
@arr: array to look at
@return: true empty, false not empty
============================
*/
boolean c_array_empty(c_array_t* vector);

/*
============================
clear array 
@arr: array to clear
@return: void 
============================
*/
void c_array_clear(c_array_t* arr);

/*
============================
elements within array, accounting for type size of array
@arr: array to look
@return: array elements count
============================
*/
u32 c_array_count(c_array_t* arr);

/*
============================
fread io into array (load FILE to array)
@arr: array to fill
@amount: amount to add
@fp: FILE reference to loaded memory
@return: size read 
============================
*/
u32 c_array_fread(c_array_t* arr, u32 amount, FILE* fp);

/*
============================
returns pointer to the data of this array (direct pointer to array memory)
@arr: array to fill
@amount: amount to add
@fp: FILE reference to loaded memory
@return: size read 
============================
*/
void *c_array_data_ptr(c_array_t* arr);

/*
============================
insert one array into another at index of dst
@arr_dst: array to fill
@arr_src: array to use to fill
@dst_idx: idx in dst to fill from (starting point)
@return: -1 if failed otherwise, size of dst array now
============================
*/
u32 c_array_insert(c_array_t* arr_dst, c_array_t* arr_src, u32 dst_index);

/*
============================
removes element fromt he given address
@arr: array to pop element from
@address: pointer that is part of the array data pointer to pop off
@return: index that was poppped off
============================
*/
u32 c_array_pop_at_data_address(c_array_t* arr, void *address);

/*
============================
pop the first and only value found in array
@arr: array to pop element from
@val: pointer to look for in array
@return: index that was poppped off
============================
*/
u32 c_array_pop_value(c_array_t *arr, void *val);

/*
============================
pop the element at index, of array
@arr: array to pop element from
@index: index to pop, within array
@return: void
============================
*/
void c_array_pop_at(c_array_t *arr, u32 index);

/*
============================
decremeents peek pointer so next peek will point to last peek
@arr: array to edit
@return: void
============================
*/
void c_array_peek_back(c_array_t *arr);

/*
============================
returns current index of the array: the index that push() would push to
@arr: array to look
@return: index of array that is current
============================
*/
u32 c_array_current_index(c_array_t *arr);

/*
============================
saves the state of this array
@arr: array to save
@return: void
============================
*/
void c_array_save(c_array_t *arr);

/*
============================
restore the array state
@arr: array to restore
@return: void
============================
*/
void c_array_restore(c_array_t *arr);

/*
============================
purges last save state. this is like it never happened
@arr: array to purge save
@return: void
============================
*/
void c_array_save_purge(c_array_t *arr);

/*
============================
returns the element size per element in this array (type size)
@arr: array to look
@return: size
============================
*/
u32 c_array_element_size(c_array_t *arr);

/*
============================
clones the pass in array and copies all array data over. saves are ignored
@arr: array to close
@return: new array filled with arr data, minus the save data
============================
*/
c_array_t *c_array_clone(c_array_t *arr);

#endif

