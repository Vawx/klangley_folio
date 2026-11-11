/* date = August 5th 2026 10:33 pm */

#ifndef BT_ARRAY_H
#define BT_ARRAY_H

// NOTES:

// when using bt_array, do _not_ valid check at every case. valid check _when_ the data is to be manipulated on
// its not the end of the world and probably at the end of it all, not noticable. this is more of an understanding
// so the code base isnt flooded with "bt_array_is_valid" checks.

#include "bt_int.h"

// array handle
// typedef void bt_array_t;

typedef u32 bt_array_buffer_type;
enum {
    BT_ARRAY_BUFFER_TYPE_NONE     = 0,
    // main buffers
    BT_ARRAY_BUFFER_TYPE_GAME     = 1 << 1,
    BT_ARRAY_BUFFER_TYPE_EDITOR   = 1 << 2,
    BT_ARRAY_BUFFER_TYPE_IMPORTER = 1 << 3,
    // temp frame buffer | with main buffer type: BT_ARRAY_BUFFER_TYPE_GAME | BT_ARRAY_BUFFER_TYPE_FRAME for game frame buffer
    BT_ARRAY_BUFFER_TYPE_FRAME    = 1 << 4,

    // count
    BT_ARRAY_BUFFER_TYPE_COUNT    = 1 << 5,
};

// --------------------------------------
// TEMP TEMP TEMP
// (move back to .c)
// --------------------------------------
typedef struct bt_array_pointers_t {
    u8 *ptr;
    u8 *walking;
    u8 *end;
} bt_array_pointers_t;

typedef struct bt_array_t {
    u8 *ptr;
    u8 *walking;
    u8 *end;

    // does this array need to be cleaned up before being used again?
    bt_bool is_dirty;

    // is this array part of general "gameplay" memory or "editor" or "importer" memory
    bt_array_buffer_type buffer_array;

    u16 type_size;
} bt_array_t;

// --------------------------------------
// TEMP TEMP TEMP
// (move back to .c)
// --------------------------------------

// general "system" api
extern void bt_array_init();
extern void bt_array_frame();
extern void bt_array_shutdown();

// make a bt_array : type_size * count = byte_size
// @count: number of elements to allocate
// @type_size: how big is the expected type for this array.  
// @editor_buffer: is this request for the editor buffer. 
// return: an array that is sized count * type_size
extern bt_array_t *bt_array_make(u32 count, u16 type_size, bt_array_buffer_type buffer_type);

// DOES NOT FREE MEMORY
// this resets the array so what is written is cleared (not freed);
// this handy where the array is filled and needs to be reset before the next event / frame
// @arr: array to reset
// @keep_walking_position: dont adjust the walking pointer (handy for arrays that are constantly "full")
// return: true if successful : false if not
extern bt_bool bt_array_reset(bt_array_t *arr, bt_bool keep_walking_position);

// DOES NOT FREE MEMORY
// this resets the memory of the index passed in so that it is "null" or empty / has been cleared
// @arr: array to use
// @idx: array in idx to clear
// return: true if successful : false if not
extern bt_bool bt_array_clear_at(bt_array_t *arr, u32 idx);

// this moves the walking pointer (the ptr is used to know where in the array to write to) to the end.
// this effectively puts this array into a "lock", in the sense that it will no longer be able to add to the array memory.
// using bt_array_push and bt_array_get_next.
// -----------
// HOWEVER: there are 2 caviets and the reason why this function exists:
// 1) this allows the allocation to a size, a "lock" on that array, and then the ability to use bt_array_at() 
//    to access the memory. this is handy for filling arrays over a span of logic, finishing with bt_array_commit() to "secure" the memory
// 2) bt_array_push() and bt_array_next() _WILL NOT WORK_ after this is called. which, as probably gathered by the comments, 
//    this is as intended
// @arr: array to adjust
// return: true if succeeded
extern bt_bool bt_array_move_walking_ptr_to_last(bt_array_t *arr);

// frees this array and puts it back so it can be reused
// @arr: array to return (free.empty.dealloc.etc)
// return: true if succeeded
extern bt_bool bt_array_return(bt_array_t *arr);

// returns true if push successful
// @arr: array to push to
// @in: ptr to push. it is expected that this is 1 value of the same size as type_size, in the array
// return: true if succeeded
extern bt_bool bt_array_push(bt_array_t *arr, u8 *in); 

// returns true if commit successful
// @arr: array to commit
// @in: memory to commit to the array. this memory is validated against the array its trying to be added to.
// return: true if the commit succeeded
extern bt_bool bt_array_commit(bt_array_t *arr, u8 *in);

// commit a specific index of the array, usefull when paird with bt_array_get_next_available()
// @arr: array to commit to
// @in: memory to commit
// @idx: the index of the aray to commit
// return: true if successful : false if not
extern bt_bool bt_array_commit_idx(bt_array_t *arr, u8 *in, u16 idx);

// push elements (more than one)
// @arr: array to push to
// @in: ptr to push. this can be more than 1 value
// @count: number of elements (of size 'type_size') to add
// return: bt_true on successful : bt_false if not successful
extern bt_bool bt_array_push_elements(bt_array_t *arr, u8 *in, u16 count); 

// moves the array "walking" pointer by count (relative to type_size)
// @arr: array to alter
// @count: number of elements to move forward
// return: true if successfully moved
extern bt_bool bt_array_move_walking_count(bt_array_t *arr, u16 count);

// move walking pointer back to start of array
// @arr: array
// return: success
extern bt_bool bt_array_reset_walking_ptr(bt_array_t *arr);

// @arr: array to alter
// @size: number of bytes to move forward
extern void bt_array_move_walking_sized(bt_array_t *arr, u32 size);

// returns new length of array after pop
extern u32 bt_array_pop(bt_array_t *arr);

// how long (in bytes) this array is
extern u32 bt_array_length(bt_array_t *arr);

// how many elements are used in this array
extern u32 bt_array_count(bt_array_t *arr);

// type size of the array
extern u32 bt_array_type_size(bt_array_t *arr);

// how many elements are in the entire range of this array
extern u32 bt_array_total_count(bt_array_t *arr);

// ptr at idx, relative to arr->type_size. it is not advisable to ignore const
// @arr: array to look into
// @idx: index into the array: relative to type_size : result = &ptr[idx * type_size]
// return: ptr into the array at idx
extern const u8 *bt_array_at(bt_array_t *arr, u32 idx);

// gets the next memory block in this array.
// it is _expected_ that the memory given is used as it should be as a chunk in an array
// it is also _expected_ that the following pattern is used:
// 1) bt_array_t *arr = bt_array_make(count, type_size);
// 2) bt_my_cool_type_t *t = (bt_my_cool_type_t*)bt_array_next(arr);
// 3) run_the_amazing_function_that_manipulates_t(t);
// 4) bt_array_commit(arr, t); <-- important. without this, the memory for "t" can and probably will be written over.
// @arr: array to get next from
// return: ptr to the next free element in the array
extern const u8 *bt_array_next(bt_array_t *arr);

// gets next available chunk of memory in this array.
// handy for "active" but smaller arrays that get added to and removed from at different times
// and out of order.
// THIS IS USED THE SAME WAY AS: bt_array_next but with the alteration that _any_ one of the
// array elements can be given as a result. so it also gives the index that pointer is 
// associated to in the array, so bt_array_commit_idx() can write the memory.
// @arr: array to try and get next available memory block for this array, based on its type size;
// @out_idx: written to, the index that is of the next available portion of this array
// return: a pointer to a free array element _OR_ NULL if no empty space.
extern const u8 *bt_array_next_available(bt_array_t *arr, u16 *out_idx);

// gets the start ptr of this array as read only. it is not advisable to ignore const
// @arr: array to get ptr from
// return: the start ptr from array
extern const u8 *bt_array_ptr_read_only(bt_array_t *arr);

// [ you can break memory with this. ]
// gets the start pointer of this array as read-write.
// @arr: array to get ptr mem from
// return: the start ptr of this array
extern u8 *bt_array_ptr(bt_array_t *arr);

// get last element of array
extern const u8 *bt_array_last(bt_array_t *arr);

// is this array valid?
// @arr: array to check against.
extern bt_bool bt_array_is_valid(bt_array_t *arr);

// marks this array dirty. this means this array will not be usable in the same context again.
// it will get recycled
extern void bt_array_mark_dirty(bt_array_t *arr);

// returns the buffer type used for this array as a printable string
extern const char *bt_array_buffer_type_as_string(bt_array_t *arr);

// memset
// @ptr: memory to set
// @v: value to set ptr
// @size: size to write, in bytes
extern u8 *bt_memset(u8 *ptr, u8 v, u64 size);

// memcpy
// @dest: destination pointer
// @src: source pointer
// @size: size to copy, in bytes
extern void bt_memcpy(u8 *dest, u8 *src, u64 size);

// memcmp
// @a: left side ptr
// @b: right side ptr
// @c: size to check, in bytes
extern bt_bool bt_memcmp(u8 *a, u8 *b, u64 size);

// strlen
// @str: str to get len from
extern u16 bt_strlen(u8 *str);

// strcmp
// @lstr: left side string
// @rstr: right side string
// return: returns true if equal and false if not
extern bt_bool bt_strcmp(u8 *lstr, u8 *rstr);

// substr
// @source: source string
// @sub: sub string
// return: u8 pointer to the _end_ of the substring, in the source string. return_ptr - sub_len = sub_str_start
extern u8 *bt_substr(u8 *source, u8 *sub);

#endif //BT_ARRAY_H
