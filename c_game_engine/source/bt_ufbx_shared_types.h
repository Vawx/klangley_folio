#if !defined(_BT_UFBX_SHARED_TYPES_H_)
#define _BT_UFBX_SHARED_TYPES_H_

#include "bt_array.h"

typedef struct bt_gfx_import_collision_pair_t {
	bt_array_t *vertices; // bt_v3_t
	bt_array_t *tris;     // bt_triangle_t
} bt_gfx_import_collision_pair_t;

#endif


