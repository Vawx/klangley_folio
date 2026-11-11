#if !defined(_BT_PLATFORM_GFX_H_)
#define _BT_PLATFORM_GFX_H_

#include "sokol/sokol_gfx.h"
#include "bt_directory.h"

#include "bt_platform_gfx_shared_types.h"

typedef void bt_platform_gfx_render_request_t;

extern void bt_platform_gfx_init();
extern void bt_platform_gfx_frame(double dt);
extern void bt_platform_gfx_shutdown();

extern bt_bool_t bt_platform_gfx_try_load_fbx(const bt_directory_t *dir);
extern bt_bool_t bt_platform_gfx_register_mesh_data_with_gpu(bt_array_t *vertices, bt_array_t *indices, bt_array_t *skinned_vertices, u32 num_vertices, bt_platform_gfx_pass pass, bt_directory_t *dir);

// make a bt_platform_gfx_render_request_t
extern const bt_platform_gfx_render_request_t *bt_platform_gfx_render_request(bt_platform_gfx_pass pass, const bt_directory_t *uuid, const bt_world_transform_t *transform);

#endif