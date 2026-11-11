#if !defined(_BT_DIRECTORY_SHARED_TYPES_H_)
#define _BT_DIRECTORY_SHARED_TYPES_H_

#include "bt_int.h"
#include "bt_array.h"

// i dont really want to support "long" file paths unless i have to
#define BT_DIRECTORY_DEFAULT_LENGTH 255

typedef enum bt_directory_sub_folder {
	BT_DIRECTORY_SUB_FOLDER_NONE,		// root:/build/
	BT_DIRECTORY_SUB_FOLDER_MESH,		// root:/content/mesh/
	BT_DIRECTORY_SUB_FOLDER_AUDIO,		// root:/content/audio
	BT_DIRECTORY_SUB_FOLDER_TEXTURE,	// root:/content/texture/
	BT_DIRECTORY_SUB_FOLDER_ANIMATION,  // root:/content/animation/
	BT_DIRECTORY_SUB_FOLDER_SHADER,		// root:/content/shader/
	BT_DIRECTORY_SUB_FOLDER_SOURCE,		// root:/source/
	BT_DIRECTORY_SUB_FOLDER_BUILD,		// root:/build/
	BT_DIRECTORY_SUB_FOLDER_INCLUDE,	// root:/include/      
	BT_DIRECTORY_SUB_FOLDER_LIB,		// root:/lib/
	BT_DIRECTORY_SUB_FOLDER_ANY,        // any one of the above (but none)

	BT_DIRECTORY_SUB_FOLDER_COUNT,		// ALWAYS LAST
} bt_directory_sub_folder;

typedef void (*bt_directory_async_loading_completed)(const bt_int_uuid_t *id);

#endif

