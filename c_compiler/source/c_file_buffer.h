/* 
============================================================================================================
c_file_buffer.h - declaration of buffer used in storing and processing source files
written by kyle langley in 2026 as a portfolio piece, seeking employement
No "AI", "Agent" or other generative large-language models was used in any part of this code base
============================================================================================================ 
*/

#if !defined(_C_BUFFER_H_)
#define _C_BUFFER_H_

#include "c_compiler_int.h"

#include <stddef.h>

#define C_BUFFER_REALLOC_AMOUNT 2048

/* 
============================
buffer data structure specific to storing source file text
@data: memory pointer of array
@r_index: read index
@len: count of buffer 
@m_size: buffer size
============================= 
*/
typedef struct c_source_file_buffer_t {
    char *data;    
    s32 r_index;
    s32 len;
    s32 m_size;
} c_source_file_buffer_t;

/* 
============================
create a buffer
@return: pointer to buffer
============================= 
*/
c_source_file_buffer_t *c_source_file_buffer_create();

/* 
============================
read the next character in buffer
@buffer: buffer to read from
@return: next characteter in buffer
============================= 
*/
char c_source_file_buffer_read(c_source_file_buffer_t *buffer);

/* 
============================
peek next character in buffer
@buffer: buffer to peek at
@return: nexted peeked character in buffer
============================= 
*/
char c_source_file_buffer_peek(c_source_file_buffer_t *buffer);

/* 
============================
extend buffer by size
@buffer: buffer to extend in size
@size: size to extend
@return: void
============================= 
*/
void c_source_file_buffer_extend(c_source_file_buffer_t *buffer, u32 size);

/* 
============================
printf implmentation for file buffer
@buffer: buffer to printf
@fmt: format of string
@...: variadics param for format
@return: void
============================= 
*/
void c_source_file_buffer_printf(c_source_file_buffer_t *buffer, const char* fmt, ...);

/* 
============================
printf implmentation for file buffer with no null terminator
@buffer: buffer to printf
@fmt: format of string
@...: variadics param for format
@return: void
============================= 
*/
void c_source_file_buffer_printf_no_terminator(c_source_file_buffer_t *buffer, const char* fmt, ...);

/* 
============================
write character to buffer
@buffer: buffer to write to
@c: character to write in
@return: void
============================= 
*/
void c_source_file_buffer_write(c_source_file_buffer_t *buffer, char c);

/* 
============================
get the buffer pointer
@buffer: buffer to get ptr from
@return: void * of the buffer memory
============================= 
*/
void *c_source_file_buffer_ptr(c_source_file_buffer_t *buffer);

/* 
============================
free the buffer of stored memory
@buffer: buffer to free
@return: void
============================= 
*/
void c_source_file_buffer_free(c_source_file_buffer_t *buffer);

#endif

