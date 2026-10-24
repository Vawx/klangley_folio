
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

#include "c_file_buffer.h"

#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>

// this is used when a variable is parsed
// long strings maybe bad?
#define C_FILE_BUFFER_ASSUMED_MAX_VARIABLE_LENGTH 2048

c_source_file_buffer_t *c_source_file_buffer_create() {
    c_source_file_buffer_t *buf = C_COMPILER_ALLOC(sizeof(c_source_file_buffer_t), 1);
    buf->data = C_COMPILER_ALLOC(C_BUFFER_REALLOC_AMOUNT, 1);
    buf->len = 0;
    buf->m_size = C_BUFFER_REALLOC_AMOUNT;
    return buf;
}

void c_source_file_buffer_extend(c_source_file_buffer_t *buffer, u32 size) {
    buffer->data = realloc(buffer->data, buffer->m_size + size);
    buffer->m_size += size;
}

void c_source_file_buffer_printf(c_source_file_buffer_t *buffer, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    s32 index = buffer->len;
    
    c_source_file_buffer_extend(buffer, C_FILE_BUFFER_ASSUMED_MAX_VARIABLE_LENGTH);
    s32 actual_len = vsnprintf(&buffer->data[index], C_FILE_BUFFER_ASSUMED_MAX_VARIABLE_LENGTH, fmt, args);
    buffer->len += actual_len;
    va_end(args);
}

void c_source_file_buffer_printf_no_terminator(c_source_file_buffer_t *buffer, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    s32 index = buffer->len;
    c_source_file_buffer_extend(buffer, C_FILE_BUFFER_ASSUMED_MAX_VARIABLE_LENGTH);
    s32 actual_len = vsnprintf(&buffer->data[index], C_FILE_BUFFER_ASSUMED_MAX_VARIABLE_LENGTH, fmt, args);
    buffer->len += actual_len-1;
    va_end(args);
}

void c_source_file_buffer_write(c_source_file_buffer_t *buffer, char c) {
    u16 size = sizeof(char);
    if (buffer->m_size <= (buffer->len + size)) {
        size += C_BUFFER_REALLOC_AMOUNT;
        c_source_file_buffer_extend(buffer, size);
    }
    buffer->data[buffer->len] = c;
    ++buffer->len;
}

void *c_source_file_buffer_ptr(c_source_file_buffer_t *buffer) {
    return buffer->data;
}

char c_source_file_buffer_read(c_source_file_buffer_t *buffer) {
    if (buffer->r_index >= buffer->len) {
        return -1;
    }
    char c = buffer->data[buffer->r_index];
    ++buffer->r_index;
    return c;
}

char c_source_file_buffer_peek(c_source_file_buffer_t *buffer) {
    if (buffer->r_index >= buffer->len) {
        return -1;
    }
    char c = buffer->data[buffer->r_index];
    return c;
}

void c_source_file_buffer_free(c_source_file_buffer_t *buffer) {
    C_COMPILER_FREE(buffer->data);
    C_COMPILER_FREE(buffer);
}