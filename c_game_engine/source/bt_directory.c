
#include "bt_directory_shared_types.h"

#include "bt_assert.h"
#include "bt_version.h"
#include "bt_profile.h"
#include "bt_ufbx.h"

#include "bt_audio.h"

#define SOKOL_FETCH_IMPL
#include "sokol/sokol_fetch.h"

typedef struct bt_directory_local_string_t {
	const char *ptr;
	const u8 len;
} bt_directory_local_string_t;

const bt_directory_local_string_t sub_directories_str[BT_DIRECTORY_SUB_FOLDER_COUNT] = {
	{"/../../none/", 13},
	{"/content/mesh/", 14},
	{"/content/audio/", 15},
	{"/content/texture/", 17},
	{"/content/animation/", 19},
	{"/content/shader/", 16},
	{"/source/", 8},
	{"/build/", 7},
	{"/include/", 9},
	{"/lib/", 5},
};

typedef struct bt_directory_t {
	char path[BT_DIRECTORY_DEFAULT_LENGTH];
	u8 len;
	// careful not to mess with id
	bt_int_uuid_t id;
	bt_directory_sub_folder sub_folder;
	u8 loaded;
} bt_directory_t;

// i have no clue what this should be
#define BT_DIRECTORY_STORAGE_COUNT_MAX 128

// holds the sub folders stored directories
typedef struct bt_directory_router_entry_t {
	bt_directory_sub_folder sub_folder;
	bt_array_t *dirs; // bt_directory_t
} bt_directory_router_entry_t;

#define BT_DIRECTORY_COMPLETED_LOADING_FUNC_CALLBACK_COUNT 32

typedef struct bt_directory_globals_t {
	// the idea here is that all valid requested directories 
	// get stored. this gives a foundation for all "downstream"
	// actions. as in, requesting the same static mesh or texture
	// from many different points in code wont result in a foundational
	// memory or logical issue. it is also nice for debugging
	bt_directory_router_entry_t router[BT_DIRECTORY_SUB_FOLDER_COUNT];

	// project root dir (wherever on disc this exe is running from) like: "C:/bt/"
	const char root_directory_str[BT_DIRECTORY_DEFAULT_LENGTH];
	const u8 root_directory_len;

	bt_directory_async_loading_completed loaded_completed_func_ptrs[BT_DIRECTORY_COMPLETED_LOADING_FUNC_CALLBACK_COUNT];
	u8 loaded_completed_func_ptrs_idx; 
} bt_directory_globals_t;

static bt_directory_globals_t bt_directory_globals;

#if defined(BT_WINDOWS)
static void bt_directory_changed() {
	#pragma error("not implemented!")
	// https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-readdirectorychangesw
	// ^^ read above to explain below

	/*
	BOOL ReadDirectoryChangesW(
	[in]                HANDLE                          hDirectory,
	[out]               LPVOID                          lpBuffer,
	[in]                DWORD                           nBufferLength,
	[in]                BOOL                            bWatchSubtree,
	[in]                DWORD                           dwNotifyFilter,
	[out, optional]     LPDWORD                         lpBytesReturned,
	[in, out, optional] LPOVERLAPPED                    lpOverlapped,
	[in, optional]      LPOVERLAPPED_COMPLETION_ROUTINE lpCompletionRoutine
	);
	*/
}
#elif defined(BT_LINUX)
static void bt_directory_changed() {
	#pragma error("not implemented!")

	/*
	Linux provides a lightweight native event system called inotify.
	Initialize a monitoring instance using inotify_init().
	Watch your specific file using inotify_add_watch(fd, "path/to/file", IN_MODIFY).
	Call read() on the instance file descriptor; the execution blocks cleanly without wasting CPU power until a change occurs
	*/
}
#else
	#pragma error("not implemented")
#endif

static void bt_directory_internal_fetch_log(const char *tag, u32 log_level, u32 log_item_id, const char *message_or_null, u32 line_nr, const char *filename_or_null, void *user_data) {
	LOG_YELL("directory error %s", message_or_null != NULL ? message_or_null : "none");
}

bt_directory_t bt_directory_from(const char *dir, u32 dir_len) {
	bt_directory_t result = {0};
	if(dir_len > 0 && dir != NULL) {
		bt_memcpy(result.path, dir, dir_len);
		result.len = dir_len;
		result.loaded = false;
		result.id.uuid = 0;
	}
	return result;
}

const char *bt_directory_path(bt_directory_t *path) {
	if(bt_directory_valid_quick(path)) {
		return path->path;
	}
	// fill the result with error
	static const char invalid_path[13] = "invalid path";
	return invalid_path;
}

const u8 bt_directory_length(bt_directory_t *path) {
	if(bt_directory_valid_quick(path)) {
		return path->len;
	}
	return 0;
}

const bt_int_uuid_t *bt_directory_id(bt_directory_t *path) {
	if(bt_directory_valid_quick(path)) {
		return &path->id;
	}
	return NULL;
}

const bt_directory_t *bt_directory_from_uuid(const bt_int_uuid_t *in, bt_directory_sub_folder sub_folder) {
	if(sub_folder <= BT_DIRECTORY_SUB_FOLDER_NONE || sub_folder >= BT_DIRECTORY_SUB_FOLDER_COUNT) {
		// TODO: change this to look at all routers before deciding if its not found.
		// say "sub folder none" is a general "look in all"?
		// change "NONE" to "ANY"?
		LOG_YELL("cannot find uuid for directory set as subfolder 'none'");
		return NULL;
	}

	if(sub_folder != BT_DIRECTORY_SUB_FOLDER_ANY) {
		bt_directory_router_entry_t *router_entry = &bt_directory_globals.router[sub_folder];
		for(u32 i = 0; i < bt_array_count(router_entry->dirs); ++i) {
			bt_directory_t *dir = bt_array_at(router_entry->dirs, i);
			if(bt_int_uuid_is_equal(&dir->id, in) == bt_true) {
				return dir;
			}
		}
	} else {
		for(u16 i = 0; i < BT_DIRECTORY_SUB_FOLDER_COUNT; ++i) {
			bt_directory_router_entry_t *router_entry = &bt_directory_globals.router[i];
			for(u16 j = 0; j < bt_array_count(router_entry->dirs); ++j) {
				bt_directory_t *dir = bt_array_at(router_entry->dirs, j);
				if(bt_int_uuid_is_equal(&dir->id, &in->uuid4) == bt_true) {
					return dir;
				}
			}
		}
	}

	LOG_YELL("cannot find directory for uuid");
	return NULL;
}

void bt_directory_set_loaded_callback(bt_directory_async_loading_completed completed_func_ptr) {
	if(completed_func_ptr != NULL) {
		bt_directory_globals.loaded_completed_func_ptrs[bt_directory_globals.loaded_completed_func_ptrs_idx++] = completed_func_ptr;
	}
}

const bt_directory_sub_folder bt_directory_subfolder(bt_directory_t *path) {
	if(bt_directory_valid_quick(path)) {
		return path->sub_folder;
	}
	return BT_DIRECTORY_SUB_FOLDER_NONE;
}

const u8 bt_directory_loaded(bt_directory_t *path) {
	if(bt_directory_valid_quick(path)) {
		return path->loaded;
	}
	return 0;
}

bt_bool_t bt_directory_init(const char *root_dir, const u8 root_dir_len) {
	bt_bool_t result = {0};
	result.v = bt_false;
	if(root_dir == NULL || root_dir_len <= 0) {
		bt_memcpy(result.reason, "invalid root dir", 17);
		return result;
	}

	bt_debug_profiler_begin("bt_directory_init");

	if(root_dir != NULL && root_dir_len > 0) {
		bt_memcpy(bt_directory_globals.root_directory_str, root_dir, root_dir_len);
		u8 *rlen = &bt_directory_globals.root_directory_len;
		 *rlen = root_dir_len;

		result.v = bt_true;	
		
		// fill dirs
		for(u32 i = 0; i < BT_DIRECTORY_SUB_FOLDER_COUNT; ++i) {
			bt_directory_router_entry_t *entry = &bt_directory_globals.router[i];
			entry->sub_folder = (bt_directory_sub_folder)i;

			const u16 dir_size = sizeof(bt_directory_t);
			entry->dirs = bt_array_make(BT_DIRECTORY_STORAGE_COUNT_MAX, dir_size, BT_ARRAY_BUFFER_TYPE_GAME);
			for(int j = 0; j < BT_DIRECTORY_STORAGE_COUNT_MAX; ++j) {
				bt_directory_t *dir = (bt_directory_t*)bt_array_next(entry->dirs);
				bt_memset(dir->path, 0, BT_DIRECTORY_DEFAULT_LENGTH);
				dir->sub_folder = entry->sub_folder;
				dir->len = 0;
				dir->loaded = bt_false;

				// ALL DIRECTORY UUIDS ARE GENERATED AT INIT - THEY ARE PERSISTANT (the same seed is used each launch. the seed is based on version)
				// this has been verified by printing all directory uuids through many sessions and checking against each
				dir->id = bt_int_uuid_make();

				bt_array_commit(entry->dirs, dir);
			}
		
			// reset the dirs walking pointer
			// so when they are being assigned, bt_array_next continues to work as expected.
			bt_array_reset_walking_ptr(bt_directory_globals.router[i].dirs);
		}

		// setup
		sfetch_setup(&(sfetch_desc_t){ .logger.func = bt_directory_internal_fetch_log });

		LOG_TELL("directory initialization done. uuids assigned for version %s", bt_version_get_as_string());
		return result;
	}
	bt_memcpy(result.reason, "invalid root directory", 23);
	bt_debug_profiler_end("bt_directory_init", bt_true);
	return result;
}

void bt_directory_frame() {
	sfetch_dowork();
}

void bt_directory_shutdown() {
	sfetch_shutdown();
}

bt_directory_t *bt_directory_for(const char *file_name, bt_directory_sub_folder sub_folder) {
	bt_debug_profiler_begin("bt_directory_for");

	if(sub_folder == BT_DIRECTORY_SUB_FOLDER_NONE) {
		LOG_YELL("invalid sub_directory for %s!", file_name);

		bt_debug_profiler_end("bt_directory_for", bt_false);
		return NULL;
	}

	const u8 file_name_len = bt_strlen(file_name);
	if(file_name_len == 0) {
		LOG_YELL("invalid directory for %s!", file_name);
		return NULL;
	}

	// pull router memory from array
	bt_directory_router_entry_t *sub_folder_entry = &bt_directory_globals.router[sub_folder];

	// if its of the wrong subfolder, alert
	if(sub_folder_entry->sub_folder != sub_folder) {
		LOG_PANIC("sub folder entry has incorrect or invalid sub_folder type! this is bad.");

		bt_debug_profiler_end("bt_directory_for", bt_false);
		return NULL;
	}

	// go through directories of sub_folder_entry
	for(int i = 0; i < BT_DIRECTORY_STORAGE_COUNT_MAX; ++i) {
		bt_directory_t *dir = (bt_directory_t *)bt_array_at(bt_directory_globals.router[sub_folder].dirs, i);

		// does the dir have the file_name in it
		if(bt_substr(dir->path, file_name) != NULL) {
			//LOG_TELL("asking for the same directory twice. returning what is stored: [%s]", file_name);
			bt_debug_profiler_end("bt_directory_for", bt_false);
			return dir;
		}
	}
		 
	// pull "next" dir from array
	bt_directory_t *result = bt_array_next(sub_folder_entry->dirs);
	
	// copy root directory for project
	bt_memcpy(result->path, bt_directory_globals.root_directory_str, bt_directory_globals.root_directory_len);
	result->len = bt_directory_globals.root_directory_len;

	// add the subfolder
	bt_memcpy(&result->path[result->len], sub_directories_str[sub_folder].ptr, sub_directories_str[sub_folder].len);
	result->len += sub_directories_str[sub_folder].len;

	// add the file name
	bt_memcpy(&result->path[result->len], file_name, file_name_len);
	result->len += file_name_len;

	// starts not loaded
	result->loaded = bt_false;

	// if the file name has gone over
	if(file_name_len > BT_DIRECTORY_DEFAULT_LENGTH) {
		LOG_PANIC("directory length out of valid directory length, which is currently set to [%d] characters", BT_DIRECTORY_DEFAULT_LENGTH);
	}

	result->sub_folder = sub_folder;
	bt_array_commit(sub_folder_entry->dirs, result);

	bt_debug_profiler_end("bt_directory_for", bt_true);
	return result;
}

bt_bool bt_directory_valid_quick(bt_directory_t *dir) {
	if(dir->len > 0 && dir->path[0] != '\0') {
		return bt_true;
	}
	return bt_false;
}

bt_bool bt_directory_valid(bt_directory_t *dir) {
	if(bt_directory_valid_quick(dir)) {
		for(int i = 0; i < BT_DIRECTORY_SUB_FOLDER_COUNT; ++i) {
			if(bt_substr(dir, sub_directories_str[i].ptr) != NULL) {
				return bt_true;
			}
		}
	}
	return bt_false;
}

static void bt_directory_call_loaded_binds(const bt_int_uuid_t *id) {
	for(u32 i = 0; i < bt_directory_globals.loaded_completed_func_ptrs_idx; ++i) {
		bt_directory_async_loading_completed func = bt_directory_globals.loaded_completed_func_ptrs[i];
		if(func) {
			func(id);
		}
	}
}

static void bt_directory_load_async_response_callback(const sfetch_response_t *response) {
	bt_directory_t *dir_copy = (bt_directory_t *)response->user_data;

	bt_directory_t *dir = bt_directory_from_uuid(bt_directory_id(dir_copy), bt_directory_subfolder(dir_copy));
	if(bt_directory_valid_quick(dir)) {
		if (response->finished) {
			if (response->failed) {
				LOG_YELL("failed to async load asset %s", dir->path);
				return;
			}
		}

		if(response->fetched) {
			switch(dir->sub_folder) {
				case BT_DIRECTORY_SUB_FOLDER_MESH: {
					// see bt_ufbx
					bt_bool_t loaded = bt_ufbx_load_fbx(&dir->id, response->data.ptr, response->data.size);
					if(loaded.v == bt_false) {
						LOG_YELL("failed to load ufbx file with error: %s", loaded.reason);
						return;
					}

					LOG_TELL("loaded mesh asset %s", dir->path);
					dir->loaded = bt_true;
					
					bt_array_push(bt_directory_globals.router[dir->sub_folder].dirs, dir);
					bt_directory_call_loaded_binds(bt_directory_id(dir));
				} break;
				case BT_DIRECTORY_SUB_FOLDER_AUDIO: {
					// see bt_audio
					bt_bool_t loaded = bt_audio_load_wav(&dir->id, response->data.ptr, response->data.size);
					if(loaded.v == bt_false) {
						LOG_YELL("failed to load audio wav file with error: %s", loaded.reason);
						return;
					}

					LOG_TELL("loaded audio asset %s", dir->path);
					dir->loaded = true;

					bt_array_push(bt_directory_globals.router[dir->sub_folder].dirs, dir);

					const bt_int_uuid_t *aud_dir_id = bt_directory_id(dir);
					bt_directory_call_loaded_binds(aud_dir_id);
				} break;
				case BT_DIRECTORY_SUB_FOLDER_TEXTURE: {

				} break;
				case BT_DIRECTORY_SUB_FOLDER_ANIMATION: {

				} break;
				case BT_DIRECTORY_SUB_FOLDER_SHADER: {

				} break;
				case BT_DIRECTORY_SUB_FOLDER_SOURCE: {

				} break;
				case BT_DIRECTORY_SUB_FOLDER_BUILD: {

				} break;
				case BT_DIRECTORY_SUB_FOLDER_INCLUDE: {

				} break;
				case BT_DIRECTORY_SUB_FOLDER_LIB: {

				} break;
			}
		}
	}
}

static void bt_directory_load_async(bt_directory_t *dir) {
	// importer memory is for loaded disk assets. game memory stores the runtime memory
	// think about getting file size prior to loaded (only for editor importing really. once assets are in place, all that data will be in the file header).
	// todo: maybe dirs hold file headers?
	bt_array_t *t = bt_array_make(megabytes(25), sizeof(u8), BT_ARRAY_BUFFER_TYPE_IMPORTER); 

	sfetch_handle_t handle = sfetch_send(&(sfetch_request_t) {
		.path = dir->path,
		.callback = bt_directory_load_async_response_callback,
		.user_data = SFETCH_RANGE(*dir),
		.buffer = {
			.ptr = bt_array_ptr(t),
			.size = megabytes(25)
		},
	});	

	if(sfetch_handle_valid(handle) == 0) {
		LOG_YELL("invalid fetch handle made for %s", dir->path);
	} 
}

bt_bool_t bt_directory_load(bt_directory_t *dir, bt_bool async) {
	bt_bool_t result = {0};
	result.v = bt_false;

	if(dir->loaded) {
		// already loaded.
		result.v = bt_true;
		return result;
	}

	if(bt_directory_valid_quick(dir)) {
		if(async) {
			bt_directory_load_async(dir);
			result.v = bt_true;
			return result;
		} else {

		}
	}

	return result;
}

bt_bool bt_directory_is_of_sub_folder(bt_directory_t *dir, bt_directory_sub_folder folder) {
	// quick valid
	if(bt_directory_valid_quick(dir)) {
		// check for sub string
		for(int i = 0; i < BT_DIRECTORY_SUB_FOLDER_COUNT; ++i) {
			if(bt_substr(dir, sub_directories_str[i].ptr) != NULL) {
				bt_directory_sub_folder r = (bt_directory_sub_folder)i;

				// found sub string, check if of same sub_folder
				if(r == folder) {
					return bt_true;
				}
			}
		}
		LOG_YELL("tried looking for sub_folder type for directory but it was not found. dir is: %s", dir->path);
	}
	// not valid or found
	return bt_false;
}

bt_bool_t bt_directory_copy_directory(bt_directory_t *dest, bt_directory_t *src) {
	bt_bool_t result = {0};
	result.v = bt_false;
	bt_memcpy(result.reason, "not implemented", 16);
}

const bt_int_uuid_t *bt_directory_uuid(const bt_directory_t *dir) {
	if(bt_directory_valid_quick(dir)) {
		return &dir->id;
	}
	return NULL;
}

const u8 *bt_directory_asset_loaded_memory(const bt_directory_t *dir) {
	if(bt_directory_valid_quick(dir) == bt_true) {
		if(dir->loaded) {
			switch(dir->sub_folder) {
				case BT_DIRECTORY_SUB_FOLDER_AUDIO: {
					return bt_audio_wav_ptr(&dir->id);
				};
				case BT_DIRECTORY_SUB_FOLDER_MESH: {
					
				};
			}
		}
	}
}