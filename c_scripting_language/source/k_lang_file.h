#if !defined(_K_LANG_FILE_H_)
#define _K_LANG_FILE_H_

#include "k_lang_int.h"
#include "k_lang_array.h"

/*
==================================================================
handle to a file
==================================================================
*/
typedef void k_lang_file_handle_t;

/*
==================================================================
get a file object for file_path
@script_name: const char of the script name to make a file for
return: file handle to the script
==================================================================
*/
extern k_lang_file_handle_t *k_lang_file_for(const char *script_name);

/*
==================================================================
get the file path as const char
@handle: handle to get path from
return: const char * of the file
==================================================================
*/
extern const char *k_lang_file_path(const k_lang_file_handle_t *handle);

/*
==================================================================
get the file path character array length
@handle: dir handle
return: length of path, in bytes
==================================================================
*/
extern u64 k_lang_file_path_length(const k_lang_file_handle_t *handle);

/*
==================================================================
get the file source ptr
@handle: dir handle
return: const char * of the loaded 
==================================================================
*/
extern const char *k_lang_file_source(const k_lang_file_handle_t *handle);

/*
==================================================================
get the file source character array length
@handle: dir handle
return: length of the source
==================================================================
*/
extern u64 k_lang_file_source_length(const k_lang_file_handle_t *handle);

/*
==================================================================
set the root directory for files to use
@root: string of root directory
@len: length of string
return: void
==================================================================
*/
extern void k_lang_file_set_root_directory(const char *root, const u8 len);

/*
==================================================================
get the source as an array
@file: file to get source from
return: array handle to the new array filled with source file
==================================================================
*/
extern const k_lang_array_handle_t *k_lang_file_source_as_arr(const k_lang_file_handle_t *file);

#endif


