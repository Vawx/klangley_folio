
#include "bt_directory.h"

#include "bt_ozz_from_file/bt_ozz_from_file.h"

void bt_ozz_load_skeleton(const bt_directory_t *dir) {
	bt_ozz_from_file_skeleton(bt_directory_path(dir));
}

void bt_ozz_load_animation(const bt_directory_t *dir) {
	bt_ozz_from_file_animation(bt_directory_path(dir));
}

