#if !defined(_BT_DIRECTORY_H_)
#define _BT_DIRECTORY_H_

#include "bt_directory_shared_types.h"

typedef void bt_directory_t;

// gets the directory path
extern const char *bt_directory_path(bt_directory_t *path);

// gets the length of the directory path
extern const u8 bt_directory_length(bt_directory_t *path);

// gets the directory uuid
extern const bt_int_uuid_t *bt_directory_id(bt_directory_t *path);

// gets the directory sub_folder
extern const bt_directory_sub_folder bt_directory_subfolder(bt_directory_t *path);

// gets if the directory has already been loaded
extern const u8 bt_directory_loaded(bt_directory_t *path);

// to initialize the bt_directory system
extern bt_bool_t bt_directory_init(const char *root_dir, const u8 root_dir_len);

// converts a filename and folder flag into a string to be used as a directory
// these are _NOT PERMINENT_ do not rely on anymore than a few per frame
// the _expected_ use case is 
// bt_directory_t *my_dir = bt_directory_for("asset.fbx", BT_DIRECTORY_SUB_FOLDER_MESH);
// bt_fbx_something_t *my_fbx = bt_fbx_from_dir(my_dir);
// --
// IF you hold onto "my_dir" and expect it to work, it is very likely it wont. this is
// especially true if using many bt_directory_t per frame.
extern bt_directory_t *bt_directory_for(const char *file_name, bt_directory_sub_folder sub_folder);

// A UUID IS __NOT__ GENERATED FOR THIS DIRECTORY
// THIS IS USED FOR RUNTIME DIRECTORY GENERATION _OUTSIDE_ OF THE 
// CONTENT SPACE. a good example is "root path", generated from wherever
// the project is stored: (C:/coolguy/bt/) - (K:/storage/code/bt/) - etc.
// takes a in string and converts it to a directory
// @dir: string of directory
// @dir_len: length of string of directory, in bytes
// return: directory ref (not part of globals router)
extern bt_directory_t bt_directory_from(const char *dir, u32 dir_len);

// quick check to see if directory contains valid data
extern bt_bool bt_directory_valid_quick(bt_directory_t *dir);

// more exhaustive check against the directory and
// other "project" sub directories. 
// this _should_ be used with the _expectation_ that this directory
// type is internal and _for_ the bt project this is in
extern bt_bool bt_directory_valid(bt_directory_t *dir);

// tries to load directory asset
// @dir: directory to load
// @async: loading is async or sync
// return: true if successful, false + reason if not
extern bt_bool_t bt_directory_load(bt_directory_t *dir, bt_bool async);

// quick check to see if directory is "quick" valid and has a path that is of "folder"
// @dir: dir to check
// @folder: sub_folder type to check
// return: true if directory is of folder or false if not
extern bt_bool bt_directory_is_of_sub_folder(bt_directory_t *dir, bt_directory_sub_folder folder);

// copy src to dest. 
extern bt_bool_t bt_directory_copy_directory(bt_directory_t *dest, bt_directory_t *src);

// get the uuid of the directory, if possible
extern const bt_int_uuid_t *bt_directory_uuid(const bt_directory_t *dir);

// get a directory based on a uuid
extern const bt_directory_t *bt_directory_from_uuid(const bt_int_uuid_t *id, bt_directory_sub_folder sub_folder);

// tries to get the memory for this directory. 
extern const u8 *bt_directory_asset_loaded_memory(const bt_directory_t *dir);

extern void bt_directory_set_loaded_callback(bt_directory_async_loading_completed completed_func_ptr);

extern void bt_directory_frame();
extern void bt_directory_shutdown();


#endif