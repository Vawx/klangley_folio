#if !defined(_BT_OZZ_FROM_FILE_H_)
#define _BT_OZZ_FROM_FILE_H_

#ifdef __cplusplus 
#define PLUSPLUS
#endif

#include "../bt_int.h"

#if defined(PLUSPLUS)
extern "C" {
	extern bt_bool_t bt_ozz_from_file_skeleton(const char *path);
	extern bt_bool_t bt_ozz_from_file_animation(const char *path);
}
#else 
	extern bt_bool_t bt_ozz_from_file_skeleton(const char *path);
	extern bt_bool_t bt_ozz_from_file_animation(const char *path);
#endif

#endif

