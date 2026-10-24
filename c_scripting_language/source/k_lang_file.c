
#include "k_lang_int.h"
#include "k_lang_array.h"

#include <stdio.h>

/*
==================================================================
max length of any one file path
==================================================================
*/
#define K_LANG_FILE_MAX_PATH_LEN 255

/*
==================================================================
the root directory of this project
==================================================================
*/
static char k_lang_file_internal_root_dir[K_LANG_FILE_MAX_PATH_LEN];

/*
==================================================================
the lenght of the root directory of this project
==================================================================
*/
static u8 k_lang_file_internal_root_dir_len;

/*
==================================================================
array to file_handles to be used
==================================================================
*/
static k_lang_array_handle_t *k_lang_file_internal_files = NULL;

/*
==================================================================
file type
@path: full path to file
@path_len: path length, in bytes
@source: array to the source code
==================================================================
*/
typedef struct k_lang_file_t {
	char path[K_LANG_FILE_MAX_PATH_LEN];
	u8 path_len;
	k_lang_array_handle_t *source;
} k_lang_file_t;

k_lang_file_t *k_lang_file_for(const char *script_name) {
	if(script_name != NULL) {
		const u8 len = strlen(script_name);

		k_lang_file_t *result = k_lang_array_next(k_lang_file_internal_files);
		u8 *ptr = result->path;
		memcpy(ptr, k_lang_file_internal_root_dir, k_lang_file_internal_root_dir_len);
		ptr += k_lang_file_internal_root_dir_len;
		memcpy(ptr, "/script/", 8);
		ptr += 8;
		memcpy(ptr, script_name, len);
		result->path_len = (ptr - result->path) + len;

		FILE *f = fopen(result->path, "rb");
		if(f != NULL) {
			fseek(f, 0, SEEK_END);
			const u64 src_len = ftell(f);
			fseek(f, 0, SEEK_SET);

			result->source = k_lang_array_create(src_len, sizeof(u8));
			u8 *src_ptr = k_lang_array_ptr(result->source);
			if(src_ptr == NULL) {
				// failed to create array from source 
				__debugbreak();
			}

			if(fread(src_ptr, sizeof(u8), src_len, f) != src_len) {
				// failed to read the whole file
				__debugbreak();
			}

			fclose(f);
			k_lang_array_seek_end(result->source);

			return result;
		}
	}
	return NULL;
}

const char *k_lang_file_path(const k_lang_file_t *handle) {
	if(handle != NULL) {
		return handle->path;
	}
	return NULL;
}

u64 k_lang_file_path_length(const k_lang_file_t *handle) {
	if(handle != NULL) {
		return handle->path_len;
	}
	return NULL;
}

const char *k_lang_file_source(const k_lang_file_t *handle) {
	if(handle != NULL) {
		const char *result = k_lang_array_ptr(handle->source);
		if(result != NULL) {
			return result;
		}
		__debugbreak(); // invalid array pointer
	}
	return NULL;
}

u64 k_lang_file_source_length(const k_lang_file_t *handle) {
	if(handle != NULL) {
		return k_lang_array_size_total(handle->source);
	}
	return 0;
}

void k_lang_file_set_root_directory(const char *root, const u8 len) {
	if(k_lang_file_internal_files != NULL) {
		__debugbreak(); // calling this twice isnt necessary
	}

	if(root != NULL && len > 0) {
		char *ptr = strstr(root, "\\build\\");
		if(ptr) {
			char *s = root;
			u8 c = 0;
			while(s++ != ptr) {
				char *internal_root_dir = (char *)k_lang_file_internal_root_dir;
				internal_root_dir[c] = root[c];
				++c;
			}

			k_lang_file_internal_root_dir_len = ptr - root;
		}

		for(u8 i = 0; i < len; ++i) {
			if(k_lang_file_internal_root_dir[i] == '\\') {
				((char*)(k_lang_file_internal_root_dir))[i] = '/';
			}
		}

		k_lang_file_internal_files = k_lang_array_create(kilobytes(1), sizeof(k_lang_file_t));
	}
}

const k_lang_array_handle_t *k_lang_file_source_as_arr(const k_lang_file_t *file) {
	const u64 src_len = k_lang_file_source_length(file);
	k_lang_array_handle_t *arr = k_lang_array_create(src_len, sizeof(char));
	u8 *dest_ptr = k_lang_array_ptr(arr);
	if(dest_ptr == NULL) {
		__debugbreak(); // unable to make array
	}

	char *src_ptr = k_lang_file_source(file);
	char *end_src_ptr = src_ptr + src_len;

	while(src_ptr != end_src_ptr) {
		*dest_ptr++ = *(u8*)src_ptr++;
	}

	k_lang_array_seek_end(arr);
	return arr;
}