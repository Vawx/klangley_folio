
#include "ufbx/ufbx.h"

#include "bt_ufbx_shared_types.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb/stb_image.h"

#include "bt_math.h"
#include "bt_array.h"
#include "bt_assert.h"
#include "bt_directory.h"
#include "bt_platform_gfx.h"

#define BT_UFBX_IMPORT_MAX_BONES        64
#define BT_UFBX_IMPORT_MAX_BLEND_SHAPES 64

static void bt_gfx_ufbx_to_glm_v2(ufbx_vec2 v, vec2 out) {
	out[0] = v.x;
	out[1] = v.y;
}

static void bt_gfx_ufbx_to_glm_v3(ufbx_vec3 v, vec3 out) {
	out[0] = v.x;
	out[1] = v.y;
	out[2] = v.z;
}

static void bt_gfx_ufbx_to_glm_quat(ufbx_quat v, quat out) {
	out[0] = v.x;
	out[1] = v.y;
	out[2] = v.z;
	out[3] = v.w;
}

static void bt_gfx_ufbx_to_glm_mat4(ufbx_matrix m, mat4 out) {
	out[0][0] = m.m00;
	out[0][1] = m.m01;
	out[0][2] = m.m02;
	out[0][3] = m.m03;

	out[1][0] = m.m10;
	out[1][1] = m.m11;
	out[1][2] = m.m12;
	out[1][3] = m.m13;

	out[2][0] = m.m20;
	out[2][1] = m.m21;
	out[2][2] = m.m22;
	out[2][3] = m.m23;

	out[3][0] = 0.f;
	out[3][1] = 0.f;
	out[3][2] = 0.f;
	out[3][3] = 1.f;
}

static bt_bool bt_gfx_ufbx_quat_equal(bt_quat_t *l, bt_quat_t *r) { 
	return (l->x == r->x) & (l->y == r->y) & (l->z == r->z) & (l->w == r->w); 
}

static u16 bt_ufbx_min_sz(u16 a, u16 b) { return a < b ? a : b; }
static u16 bt_ufbx_max_sz(u16 a, u16 b) { return b < a ? a : b; }
static u16 bt_ufbx_clamp_sz(u16 a, u16 min_a, u16 max_a) { return bt_ufbx_min_sz(bt_ufbx_max_sz(a, min_a), max_a); }

typedef struct bt_gfx_import_anim_node_t {
	r32 time_begin;
	r32 frame_rate;
	u16 num_frames;
	bt_quat_t const_rot;
	bt_v3_t const_pos;
	bt_v3_t const_scale;	
	bt_array_t *rot;   // bt_quat_t 
	bt_array_t *pos;   // bt_v3_t 
	bt_array_t *scale; // bt_v3_t 
} bt_gfx_import_anim_node_t;

typedef struct bt_gfx_import_anim_blend_channel_t {
	r32 const_weight;
	bt_array_t *weight; // r32
} bt_gfx_import_anim_blend_channel_t;

typedef struct bt_gfx_import_anim_t {
	r32 time_begin;
	r32 time_end;
	r32 framerate;
	u16 num_frames;

	r32 current_time;
	bt_bool looping;
	bt_bool playing;

	bt_array_t *nodes; // bt_gfx_import_anim_node_t
	bt_array_t *blend_channels; // bt_gfx_import_anim_blend_channel_t
} bt_gfx_import_anim_t;

typedef struct bt_gfx_import_node_t {
	bt_mat4_t geo_to_node;
	bt_mat4_t node_to_parent;
	bt_mat4_t node_to_world;
	bt_mat4_t geo_to_world;
	bt_mat4_t normal_to_world;
	s16 parent_idx;
} bt_gfx_import_node_t;

typedef enum bt_gfx_import_mesh_type {
	BT_GFX_IMPORT_MESH_TYPE_NONE,
	BT_GFX_IMPORT_MESH_TYPE_STATIC,
	BT_GFX_IMPORT_MESH_TYPE_SKELETAL,
} bt_gfx_import_mesh_type;

// these are transient, used for fbx -> mesh and collision data
// once to the GPU, this can go away
typedef struct bt_gfx_import_part_t {
	// vertice data for "general" meshes
	bt_array_t *vertices; // bt_vertex_static_t
	bt_array_t *collision_verts; // bt_v3_t
	bt_array_t *collision_triangles; // bt_triangle_t
	bt_array_t *indices; // u32

	// type of part (animated or static)
	bt_gfx_import_mesh_type type;

	// if this part is animated, the skin vertices are here
	bt_array_t *skin_vertices; // bt_vertex_skin_t

	// these are the literal and relative matrices from how fbx has 
	// interpreted them. 
	bt_gfx_import_node_t import_node_transforms;

	// this value is given back from UFBX when generating indices
	// from the vertex data. 
	u16 num_vertices;

	// idx for material, referenced in fbx node data
	s16 material_idx;
} bt_gfx_import_part_t;

typedef struct bt_gfx_import_mesh_t {
	// used animated or static - or otherwise. this is the mesh data
	bt_array_t *instance_node_indices; // u32
	bt_array_t *parts; // bt_gfx_import_part_t

	// animation 
	size_t num_bones;
	u32 bone_indices[BT_UFBX_IMPORT_MAX_BONES];
	bt_mat4_t bone_matrices[BT_UFBX_IMPORT_MAX_BONES];

	// animated vertices
	bt_array_t *mesh_skin_vertices; // bt_vertex_skin_t
} bt_gfx_import_mesh_t;

typedef struct bt_gfx_import_model_t {
	bt_array_t *mesh_list; // bt_gfx_import_mesh_t

	// technically, meshes can hold multiple parts
	// meaning, num_meshes != total_num_parts
	u16 total_num_parts;

	// anim data (stores: bone position, rotation, scale, per frame, per bone)
	bt_array_t *anim_data; // bt_gfx_import_anim_t

	// imported "scene" nodes. transforms relative to mesh vertices
	bt_array_t *import_nodes; // bt_gfx_import_node_t
	
	const bt_directory_t *dir;
	bool initialized;
} bt_gfx_import_model_t;

typedef struct bt_ufbx_globals_t {
	bt_array_t *import_models; // bt_gfx_import_model_t;
	bt_bool initialized;
} bt_ufbx_globals_t;

static bt_ufbx_globals_t bt_ufbx_globals;

static void bt_ufbx_import_try_load_fbx_material_texture(ufbx_scene *scene) {
	for (int i = 0; i < scene->materials.count; ++i) {
		ufbx_material *mat = scene->materials.data[i];
		for (int j = 0; j < mat->textures.count; ++j) {
			ufbx_material_texture *t = &mat->textures.data[j];

			if (t->texture->absolute_filename.length) {
				char *period = strstr(t->texture->absolute_filename.data, ".");
				char *name_start = period;
				while (*name_start != '\\' && *name_start != '/') {
					--name_start;
				};
				++name_start;

				// todo
				// name_start is file_name.				
			}
		}
	}
} 

// forward declare for import
static bt_gfx_import_anim_t *bt_ufbx_import_read_anim_stack(bt_gfx_import_anim_t *va, ufbx_anim_stack *stack, ufbx_scene *scene);

static bt_gfx_import_mesh_t *bt_gfx_import_read_mesh_anim(bt_gfx_import_mesh_t *vmesh, ufbx_anim_stack *anim_stack, ufbx_mesh *mesh, ufbx_scene *scene) {
	// Create the vertex buffers
	size_t num_blend_shapes = 0;
	ufbx_blend_channel *blend_channels[BT_UFBX_IMPORT_MAX_BLEND_SHAPES] = {0};
	size_t num_bones = 0;
	ufbx_skin_deformer *skin = NULL;

	if (mesh->skin_deformers.count > 0) {
		// Having multiple skin deformers attached at once is exceedingly rare so we can just
		// pick the first one without having to worry too much about it.
		skin = mesh->skin_deformers.data[0];

		// NOTE: A proper implementation would split meshes with too many bones to chunks but
		// for simplicity we're going to just pick the first `MAX_BONES` ones.
		for (size_t ci = 0; ci < skin->clusters.count; ci++) {
			ufbx_skin_cluster *cluster = skin->clusters.data[ci];

			// num bones increments below, it is what is being counted right here
			// not what the total count -- until its done.
			if (num_bones < BT_UFBX_IMPORT_MAX_BONES) {
				vmesh->bone_indices[num_bones] = (int32_t)cluster->bone_node->typed_id;
				bt_gfx_ufbx_to_glm_mat4(cluster->geometry_to_bone, vmesh->bone_matrices[num_bones].m);
				num_bones++;
			}
		}
		vmesh->num_bones = num_bones;

		// Pre-calculate the skinned vertex bones/weights for each vertex as they will probably
		// be shared by multiple indices.

		vmesh->mesh_skin_vertices = bt_array_make(mesh->num_vertices, sizeof(bt_vertex_skin_t), BT_ARRAY_BUFFER_TYPE_IMPORTER);

		for (size_t vi = 0; vi < mesh->num_vertices; vi++) {
			size_t num_weights = 0;
			float total_weight = 0.0f;
			float weights[4] = { 0.0f };
			uint8_t clusters[4] = { 0 };

			// `ufbx_skin_vertex` contains the offset and number of weights that deform the vertex
			// in a descending weight order so we can pick the first N weights to use and get a
			// reasonable approximation of the skinning.
			ufbx_skin_vertex vertex_weights = skin->vertices.data[vi];
			for (size_t wi = 0; wi < vertex_weights.num_weights; wi++) {
				if(num_weights >= 4) {
					LOG_TELL("out of vertex weights for mesh");
					break;
				}
				ufbx_skin_weight weight = skin->weights.data[vertex_weights.weight_begin + wi];

				// since this support is a fixed amount of bones up to `MAX_BONES` and the
				// first N ones we need to ignore weights with too high `cluster_index`.
				if (weight.cluster_index < BT_UFBX_IMPORT_MAX_BONES) {
					total_weight += (r32)weight.weight;
					clusters[num_weights] = (u8)weight.cluster_index;
					weights[num_weights] = (r32)weight.weight;
					num_weights++;
				}
			}

			// normalize and quantize the weights to 8 bits need to be a bit careful to make
			// sure the _quantized_ sum is normalized ie. all 8-bit values sum to 255

			if (total_weight > 0.0f) {
				bt_vertex_skin_t *skin_vertex = bt_array_next(vmesh->mesh_skin_vertices);
				uint32_t quantized_sum = 0;
				for (size_t i = 0; i < 4; i++) {
					uint8_t quantized_weight = (u8)((r32)weights[i] / total_weight * 255.0f);
					quantized_sum += quantized_weight;
					skin_vertex->bone_index[i] = clusters[i];
					skin_vertex->bone_weight[i] = quantized_weight;
				}
				skin_vertex->bone_weight[0] += 255 - quantized_sum;
				bt_array_commit(vmesh->mesh_skin_vertices, skin_vertex);
			}
		
			////////////////////////////			
			//// blend channels
			////////////////////////////

			// Fetch blend channels from all attached blend deformers.
			/*
			for (size_t di = 0; di < mesh->blend_deformers.count; di++) {
			ufbx_blend_deformer *deformer = mesh->blend_deformers.data[di];
			for (size_t ci = 0; ci < deformer->channels.count; ci++) {
			ufbx_blend_channel *chan = deformer->channels.data[ci];
			if (chan->keyframes.count == 0) continue;
			if (num_blend_shapes < BT_UFBX_IMPORT_MAX_BLEND_SHAPES) {
			blend_channels[num_blend_shapes] = chan;
			vmesh->blend_channel_indices[num_blend_shapes] = (int32_t)chan->typed_id;
			num_blend_shapes++;
			}
			}
			}
			if (num_blend_shapes > 0) {
			vmesh->blend_shape_image = pack_blend_channels_to_image(mesh, blend_channels, num_blend_shapes);
			vmesh->num_blend_shapes = num_blend_shapes;
			}
			*/
		}
		return vmesh;
	}
	return NULL;
}

static bt_gfx_import_mesh_t *bt_gfx_import_read_mesh(bt_gfx_import_mesh_t *vmesh, ufbx_mesh *mesh, ufbx_scene *scene) {
	// Count the number of needed parts and temporary buffers
	size_t max_parts = 0;
	size_t max_triangles = 0;

	// We need to render each material of the mesh in a separate part, so let's
	// count the number of parts and maximum number of triangles needed.
	for (size_t pi = 0; pi < mesh->material_parts.count; pi++) {
		ufbx_mesh_part *part = &mesh->material_parts.data[pi];
		if (part->num_triangles == 0) continue;
		max_parts += 1;
		max_triangles = bt_gfx_max(max_triangles, part->num_triangles);
	}

	// Temporary buffers
	size_t num_tri_indices = mesh->max_face_triangles * 3;

	vmesh->parts = bt_array_make(max_parts, sizeof(bt_gfx_import_part_t), BT_ARRAY_BUFFER_TYPE_IMPORTER);

	// In FBX files a single mesh can be instanced by multiple nodes. ufbx handles the connection
	// in two ways: (1) `ufbx_node.mesh/light/camera/etc` contains pointer to the data "attribute"
	// that node uses and (2) each element that can be connected to a node contains a list of
	// `ufbx_node*` instances eg. `ufbx_mesh.instances`.
	vmesh->instance_node_indices = bt_array_make(mesh->instances.count, sizeof(s32), BT_ARRAY_BUFFER_TYPE_IMPORTER);
	for (size_t i = 0; i < mesh->instances.count; i++) {
		bt_array_push(vmesh->instance_node_indices, &mesh->instances.data[i]->typed_id);
	}

	bt_gfx_import_mesh_t *import_mesh_as_anim = bt_gfx_import_read_mesh_anim(vmesh, scene->anim_stacks.data, mesh, scene);
	const bt_gfx_import_mesh_type mesh_type = import_mesh_as_anim ? BT_GFX_IMPORT_MESH_TYPE_SKELETAL : BT_GFX_IMPORT_MESH_TYPE_STATIC;
	vmesh = import_mesh_as_anim != NULL ? import_mesh_as_anim : vmesh;

	for(u32 pi = 0; pi < mesh->material_parts.count; ++pi) {
		ufbx_mesh_part *mesh_part = &mesh->material_parts.data[pi];
		if(mesh_part->num_triangles == 0) continue;

		bt_gfx_import_part_t *part = bt_array_at(vmesh->parts, pi);

		part->vertices = bt_array_make(max_triangles * 3, sizeof(bt_vertex_static_t), BT_ARRAY_BUFFER_TYPE_IMPORTER);

		part->material_idx = -1;
		u64 num_indices = 0;

		bt_gfx_ufbx_to_glm_mat4(mesh->instances.data[pi]->geometry_to_world, part->import_node_transforms.geo_to_world.m);
		bt_gfx_ufbx_to_glm_mat4(mesh->instances.data[pi]->geometry_to_node, part->import_node_transforms.geo_to_node.m);
		bt_gfx_ufbx_to_glm_mat4(mesh->instances.data[pi]->node_to_parent, part->import_node_transforms.node_to_parent.m);
		bt_gfx_ufbx_to_glm_mat4(mesh->instances.data[pi]->node_to_world, part->import_node_transforms.node_to_world.m);

		vec3 zero = {0.f, 0.f, 0.f};
		vec3 one = {1.f, 1.f, 1.f};
		
		size_t num_tris = 0;

		// set part type from parent
		part->type = mesh_type;

		// only want to generate collision for non animated meshes.
		if(part->type == BT_GFX_IMPORT_MESH_TYPE_STATIC) {

			// BT COLLISION GEN
			part->collision_verts = bt_array_make(mesh_part->num_faces * (mesh_part->num_triangles * 3), sizeof(bt_v3_t), BT_ARRAY_BUFFER_TYPE_IMPORTER);
			part->collision_triangles = bt_array_make(mesh_part->num_faces * mesh_part->num_triangles, sizeof(bt_triangle_t), BT_ARRAY_BUFFER_TYPE_IMPORTER);

			for(size_t fi = 0; fi < mesh_part->num_faces; ++fi) {
				ufbx_face face = mesh->faces.data[mesh_part->face_indices.data[fi]];
				u32 tri_indices_ptr[32] = {0};

				num_tris = ufbx_triangulate_face(tri_indices_ptr, num_tri_indices, mesh, face);
				for(size_t vi = 0; vi < num_tris * 3; vi += 3) {
					u32 i0 = tri_indices_ptr[vi + 0];
					u32 i1 = tri_indices_ptr[vi + 1];
					u32 i2 = tri_indices_ptr[vi + 2];

					ufbx_vec3 p0 = ufbx_get_vertex_vec3(&mesh->vertex_position, i0);
					ufbx_vec3 p1 = ufbx_get_vertex_vec3(&mesh->vertex_position, i1);
					ufbx_vec3 p2 = ufbx_get_vertex_vec3(&mesh->vertex_position, i2);

					// all vertex positions are scaled down from cm scale to meter scale
					// this helps align collision/physics with the rendering system, which is also in meter scale
					// IE: bring the import mesh scale into alignment with the physics world.
					bt_v3_t v0 = {bt_gfx_cm_to_m(p0.x), bt_gfx_cm_to_m(p0.y), bt_gfx_cm_to_m(p0.z)};
					bt_v3_t v1 = {bt_gfx_cm_to_m(p1.x), bt_gfx_cm_to_m(p1.y), bt_gfx_cm_to_m(p1.z)};
					bt_v3_t v2 = {bt_gfx_cm_to_m(p2.x), bt_gfx_cm_to_m(p2.y), bt_gfx_cm_to_m(p2.z)};

					// this FIRST
					u32 base = bt_array_count(part->collision_verts);

					// THEN this
					bt_array_push(part->collision_verts, &v0);
					bt_array_push(part->collision_verts, &v1);
					bt_array_push(part->collision_verts, &v2);

					bt_triangle_t tri = {base, base + 1, base + 2};
					bt_array_push(part->collision_triangles, &tri);
				}
			}
		}
		// -- BT COLLISION GEN

		if(part->type == BT_GFX_IMPORT_MESH_TYPE_SKELETAL) {
			part->skin_vertices = bt_array_make(max_triangles * 3, sizeof(bt_vertex_skin_t), BT_ARRAY_BUFFER_TYPE_IMPORTER);
		}

		// -- RENDERING MESH GEN	
		ufbx_vec2 default_uv = {0};
		for (size_t fi = 0; fi < mesh_part->num_faces; fi++) {
			ufbx_face face = mesh->faces.data[mesh_part->face_indices.data[fi]];

			u32 tri_indices_ptr[32] = {0};
			num_tris = ufbx_triangulate_face(tri_indices_ptr, num_tri_indices, mesh, face);

			for (size_t vi = 0; vi < num_tris * 3; vi++) {
				u32 ix = tri_indices_ptr[vi];
				u32 at = bt_array_count(part->vertices);
				bt_vertex_static_t vert = {0};

				ufbx_vec3 pos = ufbx_get_vertex_vec3(&mesh->vertex_position, ix);
				ufbx_vec3 normal = ufbx_get_vertex_vec3(&mesh->vertex_normal, ix);
				ufbx_vec2 uv = mesh->vertex_uv.exists ? ufbx_get_vertex_vec2(&mesh->vertex_uv, ix) : default_uv;
				ufbx_vec3 color = {0};
				if(mesh->vertex_color.exists) {
					color = ufbx_get_vertex_vec3(&mesh->vertex_color, ix);
				} else {
					color = (ufbx_vec3){1.f, 1.f, 1.f};
				}

				// if the original unit meters is already in CM, dont worry about the unit scale
				const r32 cm_t_m = BT_GFX_CONVERT_CM_TO_M;
				const r32 m_t_cm = BT_GFX_CONVERT_M_TO_CM;

				if(bt_nearly_eqf(scene->settings.original_unit_meters, cm_t_m, 0.001f) == bt_true) {
					vert.pos.x = pos.x;
					vert.pos.y = pos.y;
					vert.pos.z = pos.z;
				} else {
					// if its not 0.01 and not 1.0, reject it
					if(bt_nearly_eqf(scene->settings.original_unit_meters, m_t_cm, 0.001f) != bt_true) {
						LOG_PANIC("invalid fbx export unit size. expecting 1 meter (1.0) or 1 centimeter (0.01). got:[%d]", scene->settings.original_unit_meters);
						return NULL;
					}

					// original unit is in meters, shifting the unit scale down to cm, from meter
					vert.pos.x = bt_gfx_cm_to_m(pos.x);
					vert.pos.y = bt_gfx_cm_to_m(pos.y);
					vert.pos.z = bt_gfx_cm_to_m(pos.z);
				}

				vec3 norm = {(r32)normal.x, (r32)normal.y, (r32)normal.z};
				glm_vec3_normalize_to(norm, vert.norm.v3);

				bt_gfx_ufbx_to_glm_v2(uv, vert.uv.v2);
				vert.f_vertex_idx = (r32)mesh->vertex_indices.data[ix];

				bt_array_push(part->vertices, &vert);

				if(part->type == BT_GFX_IMPORT_MESH_TYPE_SKELETAL) {
					const u32 idx = mesh->vertex_indices.data[ix];
					const bt_vertex_skin_t *skin_vertex = bt_array_at(vmesh->mesh_skin_vertices, idx);
					bt_vertex_skin_t *part_skin_vertex = bt_array_next(part->skin_vertices);
					bt_memcpy(part_skin_vertex, skin_vertex, sizeof(bt_vertex_skin_t));
					bt_array_commit(part->skin_vertices, part_skin_vertex);
				}

				num_indices++;
			}
		}
		// -- RENDERING MESH GEN

		ufbx_vertex_stream streams[2];
		size_t num_streams = 1;

		streams[0].data = bt_array_ptr(part->vertices);
		streams[0].vertex_count = num_indices;
		streams[0].vertex_size = sizeof(bt_vertex_static_t);

		if (part->type == BT_GFX_IMPORT_MESH_TYPE_SKELETAL) {
			streams[1].data = bt_array_ptr(part->skin_vertices);
			streams[1].vertex_count = num_indices;
			streams[1].vertex_size = sizeof(bt_vertex_skin_t);
			num_streams = 2;
		}
		
		part->indices = bt_array_make(num_indices, sizeof(u32), BT_ARRAY_BUFFER_TYPE_IMPORTER);

		// local, todo: stop using memory like this
		u32 *indices = calloc(num_indices, sizeof(u32));

		ufbx_error error;
		part->num_vertices = ufbx_generate_indices(streams, num_streams, indices, num_indices, NULL, &error);
		if (error.type != UFBX_ERROR_NONE) {
			__debugbreak(); // error, "Failed to generate index buffer"
			exit(1);
		}

		bt_array_push_elements(part->indices, indices, num_indices);
		bt_array_push(vmesh->parts, part);

		bt_array_reset_walking_ptr(part->vertices);
		bt_array_move_walking_count(part->vertices, part->num_vertices);

		free(indices);
	}

	return vmesh;
}

static bt_gfx_import_node_t *bt_ufbx_import_read_node(bt_gfx_import_node_t *vnode, ufbx_node *node) {
	vnode->parent_idx = node->parent ? node->parent->typed_id : -1;
	bt_gfx_ufbx_to_glm_mat4(node->node_to_parent, vnode->node_to_parent.m); 
	bt_gfx_ufbx_to_glm_mat4(node->node_to_world, vnode->node_to_world.m); 
	bt_gfx_ufbx_to_glm_mat4(node->geometry_to_node, vnode->geo_to_node.m); 
	bt_gfx_ufbx_to_glm_mat4(node->geometry_to_world, vnode->geo_to_world.m); 
	bt_gfx_ufbx_to_glm_mat4(node->node_to_parent, vnode->normal_to_world.m); 

	ufbx_matrix mat_for_normals = ufbx_matrix_for_normals(&node->geometry_to_world);
	bt_gfx_ufbx_to_glm_mat4(mat_for_normals, vnode->normal_to_world.m);
	return vnode;
}

static bt_gfx_import_anim_node_t *bt_ufbx_import_read_node_anim(bt_gfx_import_anim_t *va, bt_gfx_import_anim_node_t *vna, ufbx_anim_stack *stack, ufbx_node *node) {
	vna->rot = bt_array_make(va->num_frames, sizeof(bt_quat_t), BT_ARRAY_BUFFER_TYPE_IMPORTER);
	vna->pos = bt_array_make(va->num_frames, sizeof(bt_v3_t), BT_ARRAY_BUFFER_TYPE_IMPORTER);
	vna->scale = bt_array_make(va->num_frames, sizeof(bt_v3_t), BT_ARRAY_BUFFER_TYPE_IMPORTER);

	bool const_rot = true, const_pos = true, const_scale = true;

	// sample the node transform evenly for anim duration
	for (u32 i = 0; i < va->num_frames; ++i) {
		r32 time = stack->time_begin + (r32)i / va->framerate;

		ufbx_transform transform = ufbx_evaluate_transform(stack->anim, node, time);
		bt_quat_t *q = bt_array_next(vna->rot);
		bt_gfx_ufbx_to_glm_quat(transform.rotation, q->q);
		bt_array_commit(vna->rot, q);

		bt_v3_t *p = bt_array_next(vna->pos);
		bt_gfx_ufbx_to_glm_v3(transform.translation, p->v3);
		bt_array_commit(vna->pos, p);

		bt_v3_t *s = bt_array_next(vna->scale);
		bt_gfx_ufbx_to_glm_v3(transform.scale, s->v3);
		bt_array_commit(vna->scale, s);

		if (i > 0) {
			// Negated quaternions are equivalent, but interpolating between ones of different
			// polarity takes a the longer path, so flip the quaternion if necessary.
			bt_quat_t *l = bt_array_at(vna->rot, i);
			bt_quat_t *r = bt_array_at(vna->rot, i - 1);
			const r32 dot = glm_quat_dot(l->q, r->q);

			if(dot < 0.f) {
				l->x = -l->x;
				l->y = -l->y;
				l->z = -l->z;
				l->w = -l->w;
			}
			bt_array_commit_idx(vna->rot, l, i);

			// Keep track of which channels are constant for the whole animation as an optimization

			if(!bt_gfx_ufbx_quat_equal(l, r)) const_rot = false;

			bt_v3_t *pl = bt_array_at(vna->pos, i - 1);
			bt_v3_t *pr = bt_array_at(vna->pos, i);
			if(!glm_vec3_eqv(pl->v3, pr->v3)) const_pos = false;

			bt_v3_t *sl = bt_array_at(vna->scale, i - 1);
			bt_v3_t *sr = bt_array_at(vna->scale, i);
			if(!glm_vec3_eqv(sl->v3, sr->v3)) const_scale = false;
		}
	}
	return vna;

	//if (const_rot) { vna->const_rot = vna->rot[0]; free(vna->rot); vna->rot = NULL; }
	//if (const_pos) { vna->const_pos = vna->pos[0]; free(vna->pos); vna->pos = NULL; }
	//if (const_scale) { vna->const_scale = vna->scale[0]; free(vna->scale); vna->scale = NULL; }
}

static bt_gfx_import_anim_blend_channel_t *bt_gfx_import_read_blend_channel_anim(bt_gfx_import_anim_t *va, bt_gfx_import_anim_blend_channel_t *vbca, ufbx_anim_stack *stack, ufbx_blend_channel *chan) {
	vbca->weight = bt_array_make(va->num_frames, sizeof(r32), BT_ARRAY_BUFFER_TYPE_IMPORTER);
	bool const_weight = true;

	// Sample the blend weight evenly for the whole animation stack duration
	for (size_t i = 0; i < va->num_frames; i++) {
		r32 *vbca_weight = bt_array_at(vbca->weight, i);

		r64 time = stack->time_begin + (r64)i / va->framerate;

		ufbx_real weight = ufbx_evaluate_blend_weight(stack->anim, chan, time);
		*vbca_weight = (r32)weight;

		// Keep track of which channels are constant for the whole animation as an optimization
		if (i > 0) {
			const r32 *weight_less_one = bt_array_at(vbca->weight, i - 1);
			if(*weight_less_one != *vbca_weight) {
				const_weight = false;
			}
		}

		bt_array_commit(vbca->weight, vbca_weight);
	}

	if (const_weight) { 
		vbca->const_weight = *bt_array_at(vbca->weight, 0); 		
		vbca->weight = NULL; 

		// optimiziation / todo: cleanup array as its now not needed as nothing it in changes
	} 
	return vbca;
}

static bt_gfx_import_anim_t *bt_ufbx_import_read_anim_stack(bt_gfx_import_anim_t *va, ufbx_anim_stack *stack, ufbx_scene *scene) {
	const r32 target_framerate = 30.0f;
	const u16 max_frames = 4096;

	// Sample the animation evenly at `target_framerate` if possible while limiting the maximum
	// number of frames to `max_frames` by potentially dropping FPS.
	r32 duration = (r32)stack->time_end - (r32)stack->time_begin;
	u16 num_frames = bt_ufbx_clamp_sz((u16)(duration * target_framerate), 2, max_frames);
	r32 framerate = (r32)(num_frames - 1) / duration;

	va->time_begin = (r32)stack->time_begin;
	va->time_end = (r32)stack->time_end;
	va->framerate = framerate;
	va->num_frames = num_frames;

	// Sample the animations of all nodes and blend channels in the stack
	va->nodes = bt_array_make(scene->nodes.count, sizeof(bt_gfx_import_anim_node_t), BT_ARRAY_BUFFER_TYPE_IMPORTER);
	for(u16 i = 0; i < scene->nodes.count; ++i) {
		ufbx_node *node = scene->nodes.data[i];
		bt_gfx_import_anim_node_t *next_node = bt_array_next(va->nodes);
		next_node = bt_ufbx_import_read_node_anim(va, next_node, stack, node);
		bt_array_commit(va->nodes, next_node);
		printf("");
	}

	va->blend_channels = bt_array_make(scene->blend_channels.count, sizeof(bt_gfx_import_anim_blend_channel_t), BT_ARRAY_BUFFER_TYPE_IMPORTER);
	for(u16 i = 0; i < scene->blend_channels.count; ++i) {
		ufbx_blend_channel *chan = scene->blend_channels.data[i];
		bt_gfx_import_anim_blend_channel_t *blend_channel = bt_array_at(va->blend_channels, i);
		bt_gfx_import_read_blend_channel_anim(va, blend_channel, stack, chan);
	}

	return va;
}

static bt_gfx_import_model_t *bt_ufbx_import_read_scene(bt_gfx_import_model_t *vs, ufbx_scene *scene) {

	// this will look at the scene and load any matching "in content" 
	// textures and if not loaded, will load them
	// this _does not_ assign anything to the bt meshes
	bt_ufbx_import_try_load_fbx_material_texture(scene);

	vs->mesh_list = bt_array_make(scene->meshes.count, sizeof(bt_gfx_import_mesh_t), BT_ARRAY_BUFFER_TYPE_IMPORTER);
	bt_array_move_walking_count(vs->mesh_list, scene->meshes.count);

	u32 count = bt_array_total_count(vs->mesh_list);
	for(u32 i = 0; i < count; i++) {
		bt_gfx_import_mesh_t *mesh = bt_array_at(vs->mesh_list, i);
		mesh = bt_gfx_import_read_mesh(mesh, scene->meshes.data[i], scene);
		const u32 count = bt_array_count(mesh->parts);
		vs->total_num_parts += count;

		if(bt_array_is_valid(mesh->parts)) {
			bt_array_commit_idx(vs->mesh_list, mesh, i);
		} else {
			static char buffer[255] = {0};
			bt_memcpy(&buffer[0], scene->metadata.filename.data, scene->metadata.filename.length);
			buffer[scene->metadata.filename.length - 1] = '\0';

			LOG_YELL("invalid part in fbx scene: [%s]", scene->metadata.filename.data);
		}
	}
	
	vs->anim_data = bt_array_make(scene->anim_stacks.count, sizeof(bt_gfx_import_anim_t), BT_ARRAY_BUFFER_TYPE_IMPORTER);
	for(u32 i = 0; i < scene->anim_stacks.count; ++i) {
		bt_gfx_import_anim_t *anim = bt_array_next(vs->anim_data);
		anim = bt_ufbx_import_read_anim_stack(anim, scene->anim_stacks.data[i], scene);
		bt_array_commit(vs->anim_data, anim);
		printf("");
	}

	vs->import_nodes = bt_array_make(scene->nodes.count, sizeof(bt_gfx_import_node_t), BT_ARRAY_BUFFER_TYPE_IMPORTER);
	for(u32 i = 0; i < scene->nodes.count; ++i) {
		bt_gfx_import_node_t *node = bt_array_next(vs->import_nodes);
		node = bt_ufbx_import_read_node(node, scene->nodes.data[i]);
		bt_array_commit(vs->import_nodes, node);
	}

	return vs;
}

static bt_gfx_import_model_t *bt_ufbx_import_fbx_scene(const char *path, const u8 path_len, const bt_int_uuid_t *id, const u8 *data, const u64 data_size) {
	ufbx_load_opts opts = {0};

	opts.load_external_files = true;
	opts.ignore_missing_external_files = true;
	opts.generate_missing_normals = true;

	// NOTE: We use this _only_ for computing the bounds of the scene!
	// The viewer contains a proper implementation of skinning as well.
	// You probably don't need this.
	opts.evaluate_skinning = true;

	// see bt_math.c for BT specifics coordinate system
	opts.target_axes.right = UFBX_COORDINATE_AXIS_POSITIVE_X;
	opts.target_axes.up    = UFBX_COORDINATE_AXIS_POSITIVE_Y;
	opts.target_axes.front = UFBX_COORDINATE_AXIS_POSITIVE_Z;
	opts.target_unit_meters = 1.f;

	const void *data_ptr = data;
	size_t size = data_size;

	ufbx_error error;
	ufbx_scene *scene = ufbx_load_memory(data_ptr, size, &opts, &error);
	if (!scene) {
		LOG_PANIC("unable to open fbx scene [%s]", path);
		return;
	}

	bt_gfx_import_model_t *import_model = bt_array_next(bt_ufbx_globals.import_models);
	import_model = bt_ufbx_import_read_scene(import_model, scene);
	import_model->initialized = true;
	import_model->dir = bt_directory_from_uuid(id, BT_DIRECTORY_SUB_FOLDER_MESH);
	bt_array_commit(bt_ufbx_globals.import_models, import_model);

	ufbx_free_scene(scene);
	return import_model;
}

bt_bool_t bt_ufbx_load_fbx(const bt_int_uuid_t *id, const u8 *data, const u64 data_size) {
	if(bt_ufbx_globals.initialized == bt_false) {
		bt_ufbx_globals.import_models = bt_array_make(32, sizeof(bt_gfx_import_model_t), BT_ARRAY_BUFFER_TYPE_IMPORTER);
		bt_ufbx_globals.initialized = bt_array_is_valid(bt_ufbx_globals.import_models);
		LOG_TELL("initializing UFBX");
	}

	bt_bool_t register_gpu_result = {0};
	register_gpu_result.v = bt_false;

	bt_directory_t *dir = bt_directory_from_uuid(id, BT_DIRECTORY_SUB_FOLDER_MESH);
	if(dir == NULL) {
		bt_memcpy(register_gpu_result.reason, "invalid dir", 12);
		return register_gpu_result;
	}

	// the "expected" call path is from platform_gfx but it doesnt _have_ to be.
	// quick check the dir just in case
	if(bt_directory_valid_quick(dir)) {
		// this stores the import in bt_ufbx_globals
		static bt_gfx_import_model_t *model = NULL;
		model = bt_ufbx_import_fbx_scene(bt_directory_path(dir), bt_directory_length(dir), id, data, data_size);

		// did what was imported work
		if(bt_array_is_valid(model->mesh_list)) {

			// set model dir ref
			model->dir = dir;

			// for each mesh, of this model
			u32 count = bt_array_count(model->mesh_list);
			for(u32 i = 0; i < count; ++i) {
				// get mesh
				bt_gfx_import_mesh_t *import_mesh = bt_array_at(model->mesh_list, i);

				// check data of mesh
				if(bt_array_is_valid(import_mesh->parts) && bt_array_is_valid(import_mesh->instance_node_indices)) {
					u32 part_count = bt_array_count(import_mesh->parts);
					for(u32 j = 0; j < part_count; ++j) {
						// get part
						bt_gfx_import_part_t *part = bt_array_at(import_mesh->parts, j);

						// collision triangles _will_ go to phys world but only when mesh is actively in scene
						// attached to an entity, as a mesh component
						bt_array_t *vertices = part->vertices;
						bt_array_t *indices = part->indices;
						bt_array_t *skinned = part->skin_vertices;

						const bt_platform_gfx_pass pass_to_use = skinned != NULL ? BT_PLATFORM_GFX_PASS_ANIMATED : BT_PLATFORM_GFX_PASS_STATIC;
						register_gpu_result = bt_platform_gfx_register_mesh_data_with_gpu(vertices, indices, skinned, part->num_vertices, pass_to_use, dir);
						if(register_gpu_result.v == bt_false) {
							LOG_YELL("failed to import fbx with reason: %s", register_gpu_result.reason);
							continue;
						}
					}
				}				
			}
			register_gpu_result.v = bt_true;
			return register_gpu_result;
		}

		bt_memcpy(register_gpu_result.reason, "invalid dir to load fbx", 23);
		return register_gpu_result;
	}
}

bt_bool_t bt_ufbx_collision_data(const bt_int_uuid_t *id, bt_array_t **collision_verts, bt_array_t **collision_triangles) {
	bt_bool_t result = {0};
	result.v = bt_false;

	const bt_directory_t *dir = bt_directory_from_uuid(id, BT_DIRECTORY_SUB_FOLDER_MESH);
	if(dir == NULL) {
		LOG_YELL("invalid directory for accessing collision data");
		bt_memcpy(result.reason, "invalid dir", 12);
		return result;
	}

	if(bt_directory_subfolder(dir) != BT_DIRECTORY_SUB_FOLDER_MESH) {
		LOG_YELL("invalid sub folder for accessing collision data %s", bt_directory_path(dir));
		bt_memcpy(result.reason, "invalid subdir", 15);
		return result;
	}

	for(u32 i = 0; i < bt_array_count(bt_ufbx_globals.import_models); ++i) {
		bt_gfx_import_model_t *model = bt_array_at(bt_ufbx_globals.import_models, i);
		model->dir = dir;
		if(bt_int_uuid_is_equal(bt_directory_uuid(model->dir), id) == bt_true) {
			// found the model

			// get the total size of all parts vert and tri collision data
			// so that collision_verts and collision_triangles are of 1 call
			// to physics "batched".

			u32 tris_count = 0;
			u32 verts_count = 0;

			// iterate the meshes in model
			for(u32 j = 0; j < bt_array_count(model->mesh_list); ++j) {
				bt_gfx_import_mesh_t *mesh = bt_array_at(model->mesh_list, j);

				// iterate the mesh pieces
				for(u32 k = 0; k < bt_array_count(mesh->parts); ++k) {
					bt_gfx_import_part_t *part = bt_array_at(mesh->parts, k);

					tris_count += bt_array_count(part->collision_triangles);
					verts_count += bt_array_count(part->collision_verts);
				}
			}

			// now allocate out arrays
			*collision_verts = bt_array_make(verts_count, sizeof(bt_v3_t), BT_ARRAY_BUFFER_TYPE_IMPORTER);
			*collision_triangles = bt_array_make(tris_count, sizeof(bt_triangle_t), BT_ARRAY_BUFFER_TYPE_IMPORTER);

			// with the sizes and arrays allocated
			// iterate mesh and parts _again_ to copy arrays to out arrays
			for(u32 j = 0; j < bt_array_count(model->mesh_list); ++j) {
				bt_gfx_import_mesh_t *mesh = bt_array_at(model->mesh_list, j);

				// iterate the mesh pieces
				for(u32 k = 0; k < bt_array_count(mesh->parts); ++k) {
					bt_gfx_import_part_t *part = bt_array_at(mesh->parts, k);

					u8 *verts_ptr = bt_array_ptr(part->collision_verts);
					u8 *tris_ptr = bt_array_ptr(part->collision_triangles);

					bt_array_push_elements(*collision_verts, verts_ptr, bt_array_count(part->collision_verts));
					bt_array_push_elements(*collision_triangles, tris_ptr, bt_array_count(part->collision_triangles));
				}
			}
			result.v = bt_true;
			return result;
		}
	}

	bt_memcpy(result.reason, "model not found", 16);
	return result;
}

const bt_gfx_import_model_t *bt_ufbx_find_import_model_from_id(const bt_int_uuid_t *id) {
	u32 count = bt_array_count(bt_ufbx_globals.import_models);
	for(u32 i = 0; i < count; ++i) {
		const bt_gfx_import_model_t *model = bt_array_at(bt_ufbx_globals.import_models, i);
		if(bt_int_uuid_is_equal(id, bt_directory_id(model->dir)) == bt_true) {
			return model;
		}
	}

	LOG_YELL("cannot find import model for id");
	return NULL;
}

bt_bool bt_ufbx_import_model_valid(const bt_gfx_import_model_t *model) {
	if(model != NULL) {
		if(model->initialized && bt_directory_valid_quick(model->dir) == bt_true) {
			return bt_true;
		}
	}
	return bt_false;
}

u32 bt_ufbx_import_model_mesh_count(const bt_gfx_import_model_t *model) {
	if(bt_ufbx_import_model_valid(model) == bt_true) {
		return bt_array_count(model->mesh_list);
	}
	LOG_YELL("invalid import model for getting model mesh count");
	return 0;
}

const bt_gfx_import_mesh_t *bt_ufbx_import_mesh_of_at(const bt_gfx_import_model_t *model, const u32 idx) {
	if(bt_ufbx_import_model_valid(model) == bt_true) {
		u32 count = bt_array_count(model->mesh_list);
		if(idx >= 0 && idx < count) {
			return bt_array_at(model->mesh_list, idx);
		}
	}
	LOG_YELL("cannot find import mesh of model. index out of range");
	return NULL;
}

const bt_array_t *bt_ufbx_import_collision_part_triangles(const bt_gfx_import_part_t *part) {
	if(bt_array_is_valid(part->collision_triangles) == bt_true) {
		return part->collision_triangles;
	}
	return NULL;
}

const bt_array_t *bt_ufbx_import_collision_part_vertices(const bt_gfx_import_part_t *part) {
	if(bt_array_is_valid(part->collision_verts) == bt_true) {
		return part->collision_verts;
	}
	return NULL;
}

const bt_gfx_import_part_t *bt_ufbx_import_part_of_at(const bt_gfx_import_mesh_t *mesh, const u32 idx) {
	if(bt_array_is_valid(mesh->parts) == bt_true) {
		u32 count = bt_array_count(mesh->parts);
		if(idx >= 0 && idx < count) {
			return bt_array_at(mesh->parts, idx);
		}
	}
	LOG_YELL("cannot find import part of mesh. index out of range");
	return NULL;
}

static void bt_ufbx_internal_mat_trs(bt_v3_t translation, bt_quat_t rotation, bt_v3_t scale, bt_mat4_t *out) {
	bt_quat_t q = {0};
	glm_quat_copy(rotation.q, q.q);

	const r32 xx = q.x * q.x, xy = q.x * q.y, xz = q.x * q.z, xw = q.x * q.w;
	const r32 yy = q.y * q.y, yz = q.y * q.z, yw = q.y * q.w;
	const r32 zz = q.z * q.z, zw = q.z * q.w;
	const r32 sx = 2.0f * scale.x, sy = 2.0f * scale.y, sz = 2.0f * scale.z;

	out->cx.x = sx * (-yy - zz + 0.5f);
	out->cx.y = sy * (-zw + xy);
	out->cx.z = sz * (+xz + yw);
	out->cx.w = translation.x;

	out->cy.x = sx * (+xy + zw);
	out->cy.y = sy * (-xx - zz + 0.5f);
	out->cy.z = sz * (-xw + yz);
	out->cy.w = translation.y;

	out->cz.x = sx * (-yw + xz);
	out->cz.y = sy * (+xw + yz);
	out->cz.z = sz * (-xx - yy + 0.5f);
	out->cz.w = translation.z;

	out->cw.x = 0.f;
	out->cw.y = 0.f;
	out->cw.z = 0.f;
	out->cw.w = 1.f;
}

static bt_gfx_import_model_t *bt_ufbx_import_internal_model_update_hierarchy(bt_gfx_import_model_t *model) {
	for(u32 i = 0; i < bt_array_count(model->import_nodes); ++i) {
		bt_gfx_import_node_t *node = bt_array_at(model->import_nodes, i);
		
		if(node->parent_idx >= 0) {
			bt_gfx_import_node_t *parent_node = bt_array_at(model->import_nodes, node->parent_idx);
			glm_mat4_mul(parent_node->node_to_world.m, node->node_to_parent.m, node->node_to_world.m);
		} else {
			glm_mat4_copy(node->node_to_parent.m, node->node_to_world.m);
		}

		glm_mat4_mul(node->node_to_world.m, node->geo_to_world.m, node->geo_to_world.m);
		
		bt_mat4_t inv_geo_world = {0};
		glm_mat4_identity(inv_geo_world.m);
		glm_mat4_inv_fast(node->geo_to_world.m, inv_geo_world.m);
		glm_mat4_transpose_to(inv_geo_world.m, node->normal_to_world.m);
		bt_array_commit_idx(model->import_nodes, node, i);
	}
	return model;
}

void bt_ufbx_import_model_update_animation(bt_gfx_import_model_t *model, r32 frame_duration) {	
	bt_gfx_import_anim_t *anim_data = bt_array_at(model->anim_data, 0);
	anim_data->current_time += sapp_frame_duration();
	if(anim_data->current_time >= anim_data->time_end && anim_data->looping == bt_false) {
		anim_data->playing = bt_false;
		return;
	}

	r32 frame_time = (frame_duration - anim_data->time_begin) * anim_data->framerate;
	u16 f0 = bt_ufbx_min_sz((u16)frame_time + 0, anim_data->num_frames - 1);
	u16 f1 = bt_ufbx_min_sz((u16)frame_time + 1, anim_data->num_frames - 1);
	r32 t = bt_gfx_minf(frame_time - (r32)f0, 1.f);

	// using anim_node and world node (tranforms), update anim
	for(u32 i = 0; i < bt_array_count(model->import_nodes); ++i) {
		bt_gfx_import_anim_node_t *anim_node = bt_array_at(anim_data->nodes, i);
		bt_gfx_import_node_t *node = bt_array_at(model->import_nodes, i);

		static bt_quat_t rot = {0};
		static bt_v3_t pos = {0};
		static bt_v3_t scale = {0};
		bt_memset(rot.q, 0, sizeof(rot.q));
		bt_memset(pos.v3, 0, sizeof(pos.v3));
		bt_memset(scale.v3, 0, sizeof(scale.v3));

		{ // rotation
			const bt_quat_t *min = bt_array_at(anim_data->nodes, f0);
			const bt_quat_t *max = bt_array_at(anim_data->nodes, f1);
			glm_quat_copy(anim_node->const_rot.q, rot.q);
			if(anim_node->rot) {
				glm_quat_lerp(min, max, t, rot.q);
			}
		}

		{ // position
			const bt_v3_t *min = bt_array_at(anim_data->nodes, f0);
			const bt_v3_t *max = bt_array_at(anim_data->nodes, f1);
			glm_vec3_copy(anim_node->const_pos.v3, pos.v3);
			if(anim_node->pos) {
				glm_quat_lerp(min, max, t, pos.v3);
			}
		}

		{ // scale
			const bt_v3_t *min = bt_array_at(anim_data->nodes, f0);
			const bt_v3_t *max = bt_array_at(anim_data->nodes, f1);
			glm_vec3_copy(anim_node->const_scale.v3, scale.v3);
			if(anim_node->pos) {
				glm_quat_lerp(min, max, t, scale.v3);
			}
		}

		bt_ufbx_internal_mat_trs(pos, rot, scale, &node->node_to_parent);
		bt_array_commit_idx(model->import_nodes, node, i);
	}

	// update hierarchy
	model = bt_ufbx_import_internal_model_update_hierarchy(model); 
}

mat4 *bt_ufbx_import_model_transform_bone_data(const bt_gfx_import_model_t *model_parent, const bt_gfx_import_mesh_t *mesh, u32 *out_count) {
	static mat4 bones[128] = {0};
	bt_memset(bones, 0, sizeof(mat4) * 128);

	*out_count = mesh->num_bones;
	for(u32 i = 0; i < mesh->num_bones; ++i) {
		bt_gfx_import_node_t *mesh_node = bt_array_at(model_parent->import_nodes, mesh->bone_indices[i]);
		glm_mat4_mul(mesh_node->node_to_world.m, mesh->bone_matrices[i].m, bones[i]);
	}
	return bones;
}

u32 bt_ufbx_number_of_parts_for(const bt_gfx_import_mesh_t *mesh) {
	if(mesh->parts != NULL) {
		return bt_array_count(mesh->parts);
	}
	return 0;
}

u16 bt_ufbx_skin_bones_in(const bt_gfx_import_mesh_t *mesh) {
	return mesh->num_bones;
}

const u32 *bt_ufbx_skin_bone_indices_for(const bt_gfx_import_mesh_t *mesh, u16 *out_indices_count) {
	*out_indices_count = mesh->num_bones;
	return &mesh->bone_indices;
}

const bt_mat4_t *bt_ubfx_skin_bone_matrices_for(const bt_gfx_import_mesh_t *mesh, u16 *out_bones_count) {
	*out_bones_count = mesh->num_bones;
	return &mesh->bone_matrices;
}

#include "ufbx/ufbx.c"

