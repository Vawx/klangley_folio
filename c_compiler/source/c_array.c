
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

#include "c_array.h"
#include "c_assert.h"

#include <stdlib.h>
#include <string.h>

#pragma message("C_ARRAY")

static boolean c_array_in_bounds_for_at(c_array_t *arr, u32 index) {
    return (index >= 0 && index < arr->r_index);
}

static boolean c_array_in_bounds_for_pop(c_array_t *arr, u32 index) {
    return (index >= 0 && index < arr->m_index);
}

static void c_array_assert_bounds_for_pop(c_array_t *arr, u32 index) {
    boolean result = c_array_in_bounds_for_pop(arr, index);
    c_assert(result == c_true);
}

c_array_t *c_array_create_no_saves(u32 e_size) {
    c_array_t *arr = C_COMPILER_ALLOC(sizeof(c_array_t), 1);
    arr->data = malloc(e_size * C_COMPILER_ARRAY_RESERVERD_DEFAULT_COUNT);
    arr->m_index = C_COMPILER_ARRAY_RESERVERD_DEFAULT_COUNT;
    arr->r_index = 0;
    arr->p_index = 0;
    arr->e_size = e_size;
    arr->count = 0;
    return arr;
}

u32 c_array_total_size(c_array_t *arr) {
    return arr->count * arr->e_size;
}

u32 c_array_element_size(c_array_t *arr) {
    return arr->e_size;
}

c_array_t *c_array_clone(c_array_t *arr) {
    void *new_data_address = C_COMPILER_ALLOC(arr->e_size, arr->count + C_COMPILER_ARRAY_RESERVERD_DEFAULT_COUNT);
    memcpy(new_data_address, arr->data, c_array_total_size(arr));
    c_array_t *new_vec = C_COMPILER_ALLOC(sizeof(c_array_t), 1);
    memcpy(new_vec, arr, sizeof(c_array_t));
    new_vec->data = new_data_address;

    // saves are not cloned with c_array_clone
    c_assert_fix_if(arr->saves == NULL, arr->saves, NULL);
    return new_vec;
}

c_array_t *c_array_create(u16 e_size) {
    c_array_t *vec = c_array_create_no_saves(e_size);
    vec->saves = c_array_create_no_saves(sizeof(c_array_t));
    return vec;
}

void c_array_free(c_array_t *arr) {
    C_COMPILER_FREE(arr->data);
    C_COMPILER_FREE(arr);
}

u32 c_array_current_index(c_array_t *arr) {
    return arr->r_index;
}

void c_array_resize_for_index(c_array_t *arr, u32 start_index, u32 total_elements) {
    if (start_index + total_elements < arr->m_index)     {
        // nothing to resize
        return;
    }

    arr->data = realloc(arr->data, ((start_index + total_elements + C_COMPILER_ARRAY_RESERVERD_DEFAULT_COUNT) * arr->e_size));
    c_assert(arr->data != NULL);
    arr->m_index = start_index + total_elements;
}

void c_array_resize_for(c_array_t *arr, u32 total_elements) {
    c_array_resize_for_index(arr, arr->r_index, total_elements);
}

void c_array_resize(c_array_t *arr) {
    // zero elements to see if already overflowed the index
    c_array_resize_for(arr, 0);
}

void *c_array_at(c_array_t *arr, u32 index) {
    return (void*)((u8*)arr->data + (index * arr->e_size));
}

void c_array_set_peek_pointer(c_array_t *arr, u32 index) {
    arr->p_index = index;
}

void c_array_set_peek_pointer_end(c_array_t *arr) {
    c_array_set_peek_pointer(arr, arr->r_index - 1);
}

void *c_array_peek_at(c_array_t *arr, u32 index) {
    if (!c_array_in_bounds_for_at(arr, index))  {
        return NULL;
    }

    void *ptr = c_array_at(arr, index);
    return ptr;
}

void *c_array_peek_no_increment(c_array_t *arr) {
    if (!c_array_in_bounds_for_at(arr, arr->p_index)) {
        return NULL;
    }

    void *ptr = c_array_at(arr, arr->p_index);
    return ptr;
}

void c_array_peek_back(c_array_t *arr) {
    --arr->p_index;
}

void *c_array_peek(c_array_t *arr) {
    void *ptr = c_array_peek_no_increment(arr);
    if(!ptr) {
        return NULL;
    }

    if(arr->flags & C_ARRAY_FLAG_PEEK_DECREMENT) {
        --arr->p_index;
    } else {
        ++arr->p_index;
    }

    return ptr;
}

void c_array_set_flag(c_array_t *arr, u32 flag) {
    arr->flags |= flag;
}

void c_array_unset_flag(c_array_t *arr, u32 flag) {
    arr->flags &= ~flag;
}

void *c_array_peek_ptr(c_array_t *arr) {
    void **ptr = c_array_peek(arr);
    if (!ptr) {
        return NULL;
    }
    return *ptr;
}

void *c_array_peek_ptr_at(c_array_t *arr, u32 index) {
    if (index < 0 || index > arr->count) {
        return NULL;
    }

    void **ptr = c_array_at(arr, index);
    if (!ptr) {
        return NULL;
    }

    return *ptr;
}

void *c_array_back_ptr(c_array_t *arr) {
    void **ptr = c_array_back(arr);
    if (!ptr) {
        return NULL;
    }
    return *ptr;
}

void c_array_save(c_array_t *arr) {
    // save the state of this vector to its self
    c_array_t tmp_vec = *arr;
    // not allowed to modify the saves so set it to NULL the save stack.
    tmp_vec.saves = NULL;
    c_array_push(arr->saves, &tmp_vec);
}

void c_array_restore(c_array_t *arr) {
    c_array_t save_vec = *((c_array_t *)(c_array_back(arr->saves)));
    save_vec.saves = arr->saves;
    *arr = save_vec;
    c_array_pop(arr->saves);
}

void c_array_save_purge(c_array_t *arr) {
    c_array_pop(arr->saves);
}

void c_array_pop_last_peek(c_array_t *arr) {
    c_assert(arr->p_index >= 1);
    c_array_pop_at(arr, arr->p_index-1);
}

void c_array_push(c_array_t *arr, void *elem) {
    void *ptr = c_array_at(arr, arr->r_index);
    memcpy(ptr, elem, arr->e_size);

    ++arr->r_index;
    ++arr->count;

    if (arr->r_index >= arr->m_index) {
        c_array_resize(arr);
    }
}

u32 c_array_fread(c_array_t *arr, u32 amount, FILE *fp) {
    s32 read_amount = (s32)fread(arr->data, 1, 1, fp);
    while (read_amount) {
        c_array_push(arr, &read_amount);
        read_amount = (s32)fread(arr->data, 1, 1, fp);
    }
    return 0;
}

const char *c_array_string(c_array_t *vec) {
    return vec->data;
}

void *c_array_data_end(c_array_t *arr) {
    return (void*)((u8*)arr->data + arr->r_index * arr->e_size);
}

s32 c_array_elements_left(c_array_t *arr, u32 index) {
    return arr->count - index;
}

u32 c_array_elements_until_end(c_array_t *arr, u32 index) {
    return arr->count - index;
}

void c_array_shift_right_in_bounds_no_increment(c_array_t *arr, u32 index, u32 amount) {
    c_array_resize_for_index(arr, index, amount);
    u32 eindex = (index + amount);
    s32 bytes_to_move = c_array_elements_until_end(arr, index) * arr->e_size;
    memcpy(c_array_at(arr, eindex), c_array_at(arr, index), bytes_to_move);
    memset(c_array_at(arr, index), 0x00, amount * arr->e_size);
}

void c_array_shift_right_in_bounds(c_array_t *arr, u32 index, u32 amount) {
    c_array_shift_right_in_bounds_no_increment(arr, index, amount);
    arr->r_index += amount;
    arr->count += amount;
}

void c_array_stretch(c_array_t *arr, u32 index) {
    if(index < arr->r_index) {
        return;
    }

    c_array_resize_for_index(arr, index, 0);
    arr->count = index;
    arr->r_index = index;
}

u32 c_array_pop_value(c_array_t *arr, void *val) {
    u32 old_pp = arr->p_index;
    c_array_set_peek_pointer(arr, 0);
    void* ptr = c_array_peek_ptr(arr);
    u32 index = 0;
    while(ptr) {
        if (ptr == val) {
            c_array_pop_at(arr, index);
            break;
        }
        ptr = c_array_peek_ptr(arr);
        ++index;
    }
    c_array_set_peek_pointer(arr, old_pp);
    return index;
}

u32 c_array_pop_at_data_address(c_array_t *arr, void *address) {
    u8 *taddress = (u8*)address;
    u8 *tdata = (u8*)arr->data;
    u32 index = (u32)((taddress - tdata) / arr->e_size);
    c_array_pop_at(arr, index);
    return index;
}

void c_array_shift_right(c_array_t *arr, u32 index, u32 amount) {
    if (index < arr->r_index) {
        c_array_shift_right_in_bounds(arr, index, amount);
        return;
    }

    // dont shift anything as its out of bounds
    // lets increase / stretch size the vector up to index + amount
    c_array_stretch(arr, index + amount);
    c_array_shift_right_in_bounds_no_increment(arr, index, amount);
}

void c_array_pop_at(c_array_t *arr, u32 index) {
    void *dst_pos = c_array_at(arr, index);
    void *next_element_pos = (void*)((u8*)dst_pos + arr->e_size);
    void *end_pos = c_array_data_end(arr);
    s32 total = (s32)((u8*)end_pos - (u8*)next_element_pos);
    memcpy(dst_pos, next_element_pos, total);
    arr->count -= 1;
    arr->r_index -= 1;
}

void c_array_peek_pop(c_array_t *arr) {
    // popping at a peek is an akward one as its needed to shift all the elements to the left
    // this will also invalidate any pointers pointing directly to this array ptr
    c_array_pop_at(arr, arr->p_index);
}

void c_array_push_multiple_at(c_array_t *arr, u32 dst_index, void *ptr, u32 total) {
    c_array_shift_right(arr, dst_index, total);
    void *dst_ptr = c_array_at(arr, dst_index);
    s32 total_bytes = total * arr->e_size;
    memcpy(dst_ptr, ptr, total_bytes);
}

void c_array_push_at(c_array_t *arr, u32 index, void *ptr) {
    c_array_shift_right(arr, index, 1);

    void *data_ptr = c_array_at(arr, index);
    memcpy(data_ptr, ptr, arr->e_size);
}

u32 c_array_insert(c_array_t *c_array_dst, c_array_t *c_array_src, u32 dst_index) {
    if (c_array_dst->e_size != c_array_src->e_size) {
        return -1;
    }

    c_array_push_multiple_at(c_array_dst, dst_index, c_array_at(c_array_src, 0), c_array_count(c_array_src));
    return 0;
}

void c_array_pop(c_array_t *arr) {
    // only decrement the index, no need to free memory. the next push will overwrite it.
    arr->r_index -= 1;
    arr->count -= 1;
    c_array_assert_bounds_for_pop(arr, arr->r_index);
}

void *c_array_data_ptr(c_array_t *arr) {
    return arr->data;
}

boolean c_array_empty(c_array_t *arr) {
    return c_array_count(arr) == 0;
}

void c_array_clear(c_array_t *arr) {
    while (c_array_count(arr)) {
        c_array_pop(arr);
    }
}

void *c_array_back_or_null(c_array_t *arr) {
    if (!c_array_in_bounds_for_at(arr, arr->r_index - 1)) {
        return NULL;
    }
    return c_array_at(arr, arr->r_index - 1);
}

void *c_array_back_ptr_or_null(c_array_t *arr) {
    void **ptr = c_array_back_or_null(arr);
    if (ptr) {
        return *ptr;
    }
    return NULL;
}

void *c_array_back(c_array_t *arr) {
    c_array_assert_bounds_for_pop(arr, arr->r_index - 1);
    return c_array_at(arr, arr->r_index - 1);
}

u32 c_array_count(c_array_t *arr) {
    return arr->count;
}
