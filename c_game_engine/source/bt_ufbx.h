#if !defined(_BT_UFBX_H_)
#define _BT_UFBX_H_

#include "bt_int_shared_types.h"
#include "bt_ufbx_shared_types.h"
#include "bt_math.h"

typedef void bt_gfx_import_model_t;
typedef void bt_gfx_import_mesh_t;
typedef void bt_gfx_import_part_t;
typedef void bt_gfx_import_anim_t;

// tries to load a fbx file from disc
// @id: uuid of directory to load from (must be of sub_folder "mesh")
// @data: loaded data for the fbx
// @data_size: size of data for fbx
// return: true if successful : false + reason if false
extern bt_bool_t bt_ufbx_load_fbx(const bt_int_uuid_t *id, const u8 *data, const u64 data_size);

// tries to get the collision data from ufbx loaded file.
// @id: uuid of the directory that has loaded this mesh
// @collision_verts: "bt_v3_t" typed array of vertices for collision
// @collision_triangles: "s32" typed array of indices for collision
// return: true if successfully found and returned collision data : false + reason if false
extern bt_bool_t bt_ufbx_collision_data(const bt_int_uuid_t *id, /* bt_v3_t */ bt_array_t **collision_verts, /* s32 */ bt_array_t **collision_triangles);

extern const bt_gfx_import_model_t *bt_ufbx_find_import_model_from_id(const bt_int_uuid_t *id);
extern bt_bool bt_ufbx_import_model_valid(const bt_gfx_import_model_t *model);
extern u32 bt_ufbx_import_model_mesh_count(const bt_gfx_import_model_t *model);
extern const bt_gfx_import_mesh_t *bt_ufbx_import_mesh_of_at(const bt_gfx_import_model_t *model, const u32 idx);
extern const bt_gfx_import_part_t *bt_ufbx_import_part_of_at(const bt_gfx_import_part_t *model, const u32 idx);
extern void bt_ufbx_import_model_update_animation(bt_gfx_import_model_t *model, const r32 frame_duration);
extern mat4 *bt_ufbx_import_model_transform_bone_data(bt_gfx_import_model_t *model_parent, bt_gfx_import_mesh_t *mesh, u32 *out_count);

extern const bt_array_t *bt_ufbx_import_collision_part_triangles(const bt_gfx_import_part_t *part);
extern const bt_array_t *bt_ufbx_import_collision_part_vertices(const bt_gfx_import_part_t *part);

extern u32 bt_ufbx_number_of_parts_for(const bt_gfx_import_mesh_t *mesh);

extern u16 bt_ufbx_skin_bones_in(const bt_gfx_import_mesh_t *mesh);

// out_count expected to be 0 - BT_UFBX_IMPORT_MAX_BONES
extern const u32 *bt_ufbx_skin_bone_indices_for(const bt_gfx_import_mesh_t *mesh, u16 *out_indices_count); 

// out_bones_count expected to be 0 - BT_UFBX_IMPORT_MAX_BONES
extern const bt_mat4_t *bt_ubfx_skin_bone_matrices_for(const bt_gfx_import_mesh_t *mesh, u16 *out_bones_count);


#endif

