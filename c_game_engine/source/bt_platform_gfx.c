
// bt
#include "bt_math.h"
#include "bt_platform_flags.h"
#include "bt_directory.h"
#include "bt_ufbx.h"
#include "bt_assert.h"
#include "bt_profile.h"
#include "bt_camera.h"
#include "bt_ecs.h"
#include "bt_physics.h"
#include "bt_imgui.h"

#include "bt_platform_gfx_shared_types.h"

// sokol
#include "sokol/sokol_gfx.h"
#include "sokol/sokol_app.h"
#define SOKOL_IMPL
#include "sokol/sokol_glue.h"
#include "sokol/sokol_log.h"

// sokol-shdc generated shader headers
#include "bt_mesh_pass.gen.h"
#include "bt_collision_debug_pass.gen.h"

// stb
#include "stb/stb_sprintf.h"
#include "stb/stb_image.h"

#define BT_PLATFORM_GFX_RENDER_MESH_START_COUNT 2048

#define BT_PLATFORM_GFX_RENDER_MESH_FRAME_LIMIT 512 // complete arbitrary

typedef struct bt_gfx_render_mesh_t {
	// bindings hold a handful of things, including:
	// sg_buffer (array) for indicies. sg_buffer.size / sizeof(u16) should be "count" : for rendering
	// sg_buffer (array) for vertices. can have up to 8. not sure how indices interact with this
	// sg_view for texture.
	// sg_samplers for gpu texture;
	sg_bindings bindings;

	// this pointer is to one of the loaded directories (see bt_directory.c)
	bt_int_uuid_t *uuid;

	// number of indices for this mesh
	u32 indices_count;
} bt_gfx_render_mesh_t;

typedef struct bt_gfx_texture_ref_t {
	bt_directory_t *dir;
	sg_sampler sampler;
	sg_view view;
} bt_gfx_texture_ref_t;

typedef struct bt_platform_gfx_render_request_t {
	bt_platform_gfx_pass pass;
	const bt_int_uuid_t *uuid;
	bt_ecs_dynamic_transform_instance_t *transform;

	const bt_gfx_render_mesh_t *render_mesh;
	u32 render_mesh_count;
} bt_platform_gfx_render_request_t;

typedef struct bt_gfx_globals_t {
	sg_pass_action pass_action; // global pass action for "default" passes
	sg_pipeline mesh_pip; // this is the "main" pass, where we render out mesh data and "materials"
	sg_pipeline animation_pip; // this is used to render animated mesh / skeletons
	sg_pipeline debug_pip; // this is used to render debug information, like collision rendered as lines

	u8 debug_camera;

	bt_gfx_texture_ref_t default_texture_ref;

	// this holds all the mesh bindings that have been sent to the gpu
	// regardless if they are actually being rendering, or not
	bt_array_t *render_meshes; // bt_gfx_render_mesh_t

	// this holds all the requests to render for the frame
	bt_array_t *render_requests; // bt_platform_gfx_render_request_t
} bt_gfx_globals_t;

static bt_gfx_globals_t bt_gfx_globals;

static void bt_platform_internal_gfx_start_frame() {
	sg_pass pass = { 0 };
	pass.swapchain = sglue_swapchain();
	pass.action.colors[0].load_action = SG_LOADACTION_CLEAR;
	pass.action.colors[0].clear_value.r = 121.f / 255.f; 
	pass.action.colors[0].clear_value.g = 164.f / 255.f;
	pass.action.colors[0].clear_value.b = 177.f / 255.f;
	pass.action.colors[0].clear_value.a = 1.f;
	sg_begin_pass(&pass);
}

static void bt_platform_internal_gfx_start_static_pass() {
	sg_apply_pipeline(bt_gfx_globals.mesh_pip);
}

static void bt_platform_internal_gfx_start_dynamic_pass() {
	bt_platform_internal_gfx_start_static_pass();
	// todo: dynamic pass
	// the idea here is that with moving physics objects, if they need to be
	// shown through walls, flying through the air, etc..
	// this gives the option to do things like that
	//
	// quest item glows?
	// interact glows
	// keys
	// cards
	// on and on
}

static void bt_platform_internal_gfx_start_animation_pass() {
	sg_apply_pipeline(bt_gfx_globals.animation_pip);
}

static void bt_platform_internal_gfx_start_debug_pass() {

}

static void bt_platform_internal_gfx_frame(r64 dt) {
	mesh_vertex_ubo_t vertex_ubo = {0};
	vertex_dir_light_bo_t dir_light_params = {0};
	collision_debug_vs_params_t debug_vs_params = {0};
	collision_debug_fs_params_t debug_fs_params = {0};

	vec3 dir_light_direction = {-0.2f, -0.4f, 0.1f};
	vec3 dir_light_ambient = {1.f, 1.f, 1.f};
	vec3 dir_light_diffuse = {1.f, 1.f, 1.f};

	glm_vec3_copy(dir_light_direction, dir_light_params.light_direction);
	glm_vec3_copy(dir_light_ambient, dir_light_params.light_ambient);
	glm_vec3_copy(dir_light_diffuse, dir_light_params.light_diffuse);

	sg_range r = {&dir_light_params, sizeof(dir_light_params)};

	bt_camera_t *default_view = bt_camera_current();
	bt_mat4_t view = bt_camera_view(default_view);
	bt_mat4_t projection = bt_camera_projection(default_view);

	sg_view last_view = {0};
	mesh_vertex_ubo_t mesh_ubo = {0};

	glm_mat4_copy(view.m, mesh_ubo.view);
	glm_mat4_copy(projection.p, mesh_ubo.projection);

	for(u32 pass_idx = BT_PLATFORM_GFX_PASS_STATIC; pass_idx < BT_PLATFORM_GFX_PASS_COUNT; ++pass_idx) {
		bt_platform_gfx_pass current_pass = (bt_platform_gfx_pass)pass_idx;

		// get camera pos (world space) from view matrix
		mesh_ubo.camera_pos[0] = mesh_ubo.view[3][0]; // x 
		mesh_ubo.camera_pos[1] = mesh_ubo.view[3][1]; // y 
		mesh_ubo.camera_pos[2] = mesh_ubo.view[3][2]; // z 

		// static "identity" world transforms, scale, and rotation
		sg_range rr = {&mesh_ubo, sizeof(mesh_ubo)};

		glm_mat4_identity(mesh_ubo.model);
		u32 count = bt_array_count(bt_gfx_globals.render_requests);
		for(u32 i = 0; i < count; ++i) {
			bt_platform_gfx_render_request_t *req = bt_array_at(bt_gfx_globals.render_requests, i);
			if(req->pass != current_pass) {
				continue;
			}

			if(bt_int_uuid_is_valid(req->uuid) == bt_false) {
				continue;
			}

			const bt_world_transform_t *transform = req->transform;
			if(transform == NULL) {
				LOG_YELL("trying to render from a transfrom that is NULL");
				continue;
			}


			// awkward naming but this is just a call on "camera" to get the
			// render matrix for "transform". IE: its matrix math in "camera"
			bt_camera_transform_to_mat4(transform, &mesh_ubo.model);
			
			// model matrix
			glm_mat4_identity(mesh_ubo.model);

			const bt_world_transform_t *instance_world_transform = bt_ecs_world_transform_from_instance(req->transform);
			mat4 model_mat_copy = {0};
			glm_mat4_identity(model_mat_copy);
			bt_camera_transform_to_mat4(instance_world_transform, model_mat_copy);
			glm_mat4_copy(model_mat_copy, mesh_ubo.model);

			switch(req->pass) {
				case BT_PLATFORM_GFX_PASS_NONE: {
					bt_directory_t *dir = bt_directory_from_uuid(req->uuid, BT_DIRECTORY_SUB_FOLDER_ANY);
					LOG_YELL("render request %s is set to PASS_NONE. this is invalid", bt_directory_path(dir));
					continue;
				} break;
				case BT_PLATFORM_GFX_PASS_STATIC: {
					bt_platform_internal_gfx_start_static_pass();			
					sg_apply_uniforms(UB_vertex_dir_light_bo, &r);
					sg_apply_uniforms(UB_mesh_vertex_ubo, &rr);
				} break;
				case BT_PLATFORM_GFX_PASS_DYNAMIC: {
					bt_platform_internal_gfx_start_dynamic_pass();
					sg_apply_uniforms(UB_vertex_dir_light_bo, &r);
					sg_apply_uniforms(UB_mesh_vertex_ubo, &rr);					
				} break;
				case BT_PLATFORM_GFX_PASS_ANIMATED: {
					/*
					bt_platform_internal_gfx_start_animation_pass();
					sg_apply_uniforms(UB_vertex_dir_light_bo, &r);
					sg_apply_uniforms(UB_mesh_vertex_ubo, &rr);		
					const bt_gfx_import_model_t *model = bt_ufbx_find_import_model_from_id(req->uuid);
					if(bt_ufbx_import_model_valid(model) == bt_true) {
						bt_ufbx_import_model_update_animation(model, sapp_frame_duration());

						for(u32 anim_mesh_idx = 0; anim_mesh_idx < req->render_mesh_count; ++anim_mesh_idx) {
							// note: here is an assumption here, that anim_mesh_idx is in the same order
							// in render mesh as it is in mesh order of the model.
							const bt_gfx_import_mesh_t *mesh = bt_ufbx_import_mesh_of_at(model, anim_mesh_idx);

							static skin_vertex_ubo_t skin_ubo = {0};

							u32 bones_count = 0;
							mat4 *bone_data = bt_ufbx_import_model_transform_bone_data(model, mesh, &bones_count);
							for(u32 bd = 0; bd < bones_count; ++bd) {
								glm_mat4_copy(bone_data[bd], skin_ubo.bones[bd]);
							}

							static sg_range skin_uniform_range = {&skin_ubo, sizeof(skin_ubo)};
							sg_apply_uniforms(UB_skin_vertex_ubo, &skin_uniform_range);		
							
							sg_apply_bindings(&req->render_mesh[anim_mesh_idx].bindings);
							sg_draw(0, req->render_mesh[anim_mesh_idx].indices_count, 1);
						}						
					}
					return;
					*/
				} break;
				case BT_PLATFORM_GFX_PASS_DEBUG: {
					bt_platform_internal_gfx_start_debug_pass();
				} break;
			}	

			for(u32 j = 0; j < req->render_mesh_count; ++j) {
				static sg_bindings bindings = {0};
				bt_memset(&bindings, 0, sizeof(sg_bindings));

				bindings.vertex_buffers[0] = req->render_mesh[j].bindings.vertex_buffers[0];
				bindings.index_buffer = req->render_mesh[j].bindings.index_buffer;

				bindings.views[VIEW_lit_texture] = bt_gfx_globals.default_texture_ref.view;
				bindings.samplers[SMP_lit_sampler] = bt_gfx_globals.default_texture_ref.sampler;

				sg_apply_bindings(&bindings);
				sg_draw(0, req->render_mesh[j].indices_count, 1);
			}
		}
	}

	/*
	const u32 count = bt_array_count(bt_gfx_globals.render_meshes);
	for(u32 i = 0; i < count; ++i) {
		static sg_bindings bindings = {0};
		bt_memset(&bindings, 0, sizeof(sg_bindings));

		bt_gfx_render_mesh_t *render_mesh = (bt_gfx_render_mesh_t *)bt_array_at(bt_gfx_globals.render_meshes, i);
		if(render_mesh->bindings.vertex_buffers[0].id == 0) continue;
		
		if(render_mesh->parent_component == NULL) {			
			LOG_YELL("trying to render a mesh but the parent component is null");
			return;
		}

		bt_ecs_component_t *comp = render_mesh->parent_component;
		const bt_world_transform_t *transform = bt_ecs_get_component_world_transform(comp);

		bt_mat4_t model = {0};
		glm_mat4_identity(model.m);
		bt_camera_transform_to_mat4(transform, &model);

		glm_mat4_copy(&model, mesh_ubo.model);

		// static "identity" world transforms, scale, and rotation
		sg_range rr = {&mesh_ubo, sizeof(mesh_ubo)};
		sg_apply_uniforms(UB_mesh_vertex_ubo, &rr);

		bindings.vertex_buffers[0] = render_mesh->bindings.vertex_buffers[0];
		bindings.index_buffer = render_mesh->bindings.index_buffer;

		bindings.views[VIEW_lit_texture] = bt_gfx_globals.default_texture_ref.view;
		bindings.samplers[SMP_lit_sampler] = bt_gfx_globals.default_texture_ref.sampler;

		sg_apply_bindings (&bindings);
		sg_draw (0, render_mesh->indices_count, 1);
	}
	*/
}

static void bt_platform_internal_gfx_end_frame() {
	sg_end_pass();
	sg_commit();
}

static bt_bool_t bt_platform_gfx_load_texture(bt_directory_t *dir, bt_gfx_texture_ref_t *ref, const char *label) {
	bt_bool_t result = {0};
	result.v = bt_false;
		
	if(!label || label[0] == '\0') {
		bt_memcpy(result.reason, "invalid texture label", 22);
		return result;
	}

	const char *sampler_decs_text	= "%s-sampler";
	const char *img_desc_text		= "%s-texture";
	const char *view_desc_text		= "%s-view";

	static char text[255] = {0};
	stbsp_sprintf(text, sampler_decs_text, label);
	static sg_sampler_desc sampler_desc = {0};
	sampler_desc.label = text;
	sampler_desc.min_filter = SG_FILTER_NEAREST;
	sampler_desc.mag_filter = SG_FILTER_NEAREST;
	sampler_desc.mipmap_filter = SG_FILTER_NEAREST;
	ref->sampler = sg_make_sampler(&sampler_desc);

	static sg_image image = {0};
	image = sg_alloc_image();

	static u32 x = 0;
	static u32 y = 0;
	static u32 n = 0;

	static u8 *data = NULL;
	data = NULL;
	data = (u8 *)stbi_load(bt_directory_path(dir), &x, &y, &n, 4);

	if(data == NULL || (x == 0 || y == 0 || n < 3)) {
		bt_memcpy(result.reason, "load texture is NULL", 21);
		return result;
	}

	static sg_image_desc img_desc = {0};
	img_desc.width = x;
	img_desc.height = y;
	img_desc.data.mip_levels[0].ptr = data;
	img_desc.data.mip_levels[0].size = x * y * 4;

	// forcing 4 channels with load
	// keep consistant with density/size here

	// todo: mip maps and texture scaling
	float full = 1.f;
	img_desc.data.mip_levels[0].size = (x * full) * (y * full) * 4;
	bt_memset(text, 0, 255);
	stbsp_sprintf(text, img_desc_text, label);
	img_desc.label = text;

	sg_init_image(image, &img_desc);

	bt_memset(text, 0, 255);
	stbsp_sprintf(text, view_desc_text, label);
	static sg_view_desc view_desc = {0};
	view_desc.texture.image = image;
	view_desc.label = text;
	view_desc.texture.mip_levels.base = 0;
	view_desc.texture.mip_levels.count = 1;
	ref->view = sg_make_view(&view_desc);

	result.v = bt_true;
	if(ref->view.id == 0 || ref->sampler.id == 0) {
		bt_memcpy(result.reason, "failed to make texture ids", 27);
		result.v = bt_false;
	}
		
	return result;
}

void bt_platform_gfx_init() {
	sg_desc int_desc = {0};
	int_desc.environment = sglue_environment();
	int_desc.logger.func = slog_func;
	sg_setup(&int_desc);

	// static render pass (no dynamics)
	sg_pipeline_desc desc = {0};
	desc.layout.attrs[ATTR_static_lit_a_position].format = SG_VERTEXFORMAT_FLOAT3;
	desc.layout.attrs[ATTR_static_lit_a_normal].format = SG_VERTEXFORMAT_FLOAT3;
	desc.layout.attrs[ATTR_static_lit_a_uv].format = SG_VERTEXFORMAT_FLOAT2;
	desc.layout.attrs[ATTR_static_lit_a_vertex_index].format = SG_VERTEXFORMAT_FLOAT;

	sg_shader shd = sg_make_shader(static_lit_shader_desc(sg_query_backend()));
	desc.shader = shd;
	desc.index_type = SG_INDEXTYPE_UINT32;
	desc.cull_mode = SG_CULLMODE_BACK;
	desc.face_winding = SG_FACEWINDING_CCW; // looks like the fbx import needs counter-clock-wise
	desc.depth.compare = SG_COMPAREFUNC_LESS_EQUAL;
	desc.depth.write_enabled = true;
	desc.label = "bt_default_pass";

	bt_gfx_globals.mesh_pip = sg_make_pipeline(&desc);

	// anim pass
	sg_pipeline_desc anim_desc = {0};
	anim_desc.layout.attrs[ATTR_skinned_lit_a_position].format = SG_VERTEXFORMAT_FLOAT3;
	anim_desc.layout.attrs[ATTR_skinned_lit_a_normal].format = SG_VERTEXFORMAT_FLOAT3;
	anim_desc.layout.attrs[ATTR_skinned_lit_a_uv].format = SG_VERTEXFORMAT_FLOAT2;
	anim_desc.layout.attrs[ATTR_skinned_lit_a_vertex_index].format = SG_VERTEXFORMAT_FLOAT;
	anim_desc.layout.attrs[ATTR_skinned_lit_a_bone_indices].format = SG_VERTEXFORMAT_BYTE4;
	anim_desc.layout.attrs[ATTR_skinned_lit_a_bone_weights].format = SG_VERTEXFORMAT_UBYTE4N;

	sg_shader animated_shd = sg_make_shader(skinned_lit_shader_desc(sg_query_backend()));
	anim_desc.shader = animated_shd;
	anim_desc.index_type = SG_INDEXTYPE_UINT32;
	anim_desc.cull_mode = SG_CULLMODE_BACK;
	anim_desc.face_winding = SG_FACEWINDING_CCW; // looks like the fbx import needs counter-clock-wise
	anim_desc.cull_mode = SG_CULLMODE_BACK;
	anim_desc.depth.compare = SG_COMPAREFUNC_LESS_EQUAL;
	anim_desc.depth.write_enabled = true;
	anim_desc.label = "bt_animated_pass";

	bt_gfx_globals.animation_pip = sg_make_pipeline(&anim_desc);	

	// debug lines pass
	sg_pipeline_desc debug_desc = {0};
	debug_desc.layout.attrs[ATTR_collision_debug_in_position].format = SG_VERTEXFORMAT_FLOAT3;

	sg_shader debug_shd = sg_make_shader(collision_debug_shader_desc(sg_query_backend()));
	debug_desc.shader = debug_shd;

	debug_desc.colors[0].blend.enabled = true;
	debug_desc.colors[0].blend.src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA;
	debug_desc.colors[0].blend.dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;

	debug_desc.colors[0].blend.src_factor_alpha = SG_BLENDFACTOR_ONE;
	debug_desc.colors[0].blend.dst_factor_alpha = SG_BLENDFACTOR_ZERO;

	debug_desc.index_type = SG_INDEXTYPE_NONE;
	debug_desc.cull_mode = SG_CULLMODE_NONE;
	debug_desc.face_winding = SG_FACEWINDING_CCW; // looks like the fbx import needs counter-clock-wise
	debug_desc.depth.compare = SG_COMPAREFUNC_LESS_EQUAL;
	debug_desc.primitive_type = SG_PRIMITIVETYPE_LINES;
	debug_desc.index_type = SG_INDEXTYPE_NONE;
	debug_desc.label = "bt_debug_col_pass";

	bt_gfx_globals.debug_pip = sg_make_pipeline(&debug_desc);	

	bt_directory_t *default_texture = bt_directory_for("default.png", BT_DIRECTORY_SUB_FOLDER_TEXTURE);
	bt_bool_t b = bt_platform_gfx_load_texture(default_texture, &bt_gfx_globals.default_texture_ref, "default");
	if(b.v == bt_false) {
		LOG_PANIC("failed to create default texture!");
	}

	bt_gfx_globals.render_meshes = bt_array_make(BT_PLATFORM_GFX_RENDER_MESH_START_COUNT, sizeof(bt_gfx_render_mesh_t), BT_ARRAY_BUFFER_TYPE_GAME);
	if(bt_array_is_valid(bt_gfx_globals.render_meshes) == bt_false) {
		LOG_PANIC("failed to initialize render meshes");
	}	

	bt_gfx_globals.render_requests = bt_array_make(BT_PLATFORM_GFX_RENDER_MESH_FRAME_LIMIT, sizeof(bt_platform_gfx_render_request_t), BT_ARRAY_BUFFER_TYPE_GAME);
	if(bt_array_is_valid(bt_gfx_globals.render_requests) == bt_false) {
		LOG_PANIC("failed to initialize render requests");
	}

	// init camera system
	BT_GFX_WORLD_COORDINATE_CONSTANTS
	bt_camera_coordinator_init();
	bt_camera_set_camera_world_coordinates(bt_world_up, bt_world_right, bt_world_forward);

	bt_v3_t cam_pos = {-3, 3, -3};
	bt_camera_teleport (bt_camera_current(), cam_pos);

	#if BT_PLATFORM_EDITOR
	bt_imgui_init();
	#endif
}

static bt_gfx_render_mesh_t *bt_platform_gfx_gpu_register_import_object_animated(bt_array_t *vertices, bt_array_t *indices, bt_array_t *skinned_vertices, u32 num_vertices, bt_directory_t *dir) {
	// array of vertices objects 
	// array of indices objects

	// render mesh is of type: bt_vertex_static_t
	if(vertices->type_size != sizeof(bt_vertex_static_t)) {
		LOG_PANIC("invalid vertices array. vertices array has type size of unknown type. expected sizeof(bt_vertex_static_t)");
		return;
	}

	// animation vertices are of type: bt_vertex_skin_t
	if(skinned_vertices->type_size != sizeof(bt_vertex_skin_t)) {
		LOG_PANIC("invalid skinned array. skinned array has type size of unknown type. expected sizeof(bt_vertex_skin_t)");
		return;
	}

	if(bt_array_is_valid(vertices)) {
		bt_gfx_render_mesh_t mesh = {0};

		sg_buffer_desc vertex_desc = {0};
		vertex_desc.size = bt_array_type_size(vertices) * bt_array_count(vertices);
		vertex_desc.data.ptr = bt_array_ptr(vertices);
		vertex_desc.data.size = bt_array_type_size(vertices) * num_vertices;

		sg_buffer_desc indice_desc = {0};
		indice_desc.usage.index_buffer = true;
		indice_desc.size = bt_array_type_size(indices) * bt_array_count(indices);
		indice_desc.data.ptr = bt_array_ptr(indices);
		indice_desc.data.size = bt_array_type_size(indices) * bt_array_count(indices);
				
		bt_gfx_render_mesh_t *next_mesh = bt_array_next(bt_gfx_globals.render_meshes);
		if(next_mesh == NULL) {
			LOG_YELL("unable to get next in render meshes. out of space");
			return NULL;
		}

		// gpu buffers
		next_mesh->bindings.index_buffer = sg_make_buffer(&indice_desc);
		next_mesh->bindings.vertex_buffers[0] = sg_make_buffer(&vertex_desc);

		// skinned data, if any
		if(skinned_vertices != NULL) {
			sg_buffer_desc skin_desc = {0};
			const u32 vert_count = bt_array_count(vertices);
			const u16 skin_type_size = bt_array_type_size(skinned_vertices);
			skin_desc.size = vert_count * skin_type_size;
			skin_desc.usage.vertex_buffer = true;
			skin_desc.data.ptr = bt_array_ptr(skinned_vertices);
			skin_desc.data.size = num_vertices * bt_array_type_size(skinned_vertices);
			
			next_mesh->bindings.vertex_buffers[1] = sg_make_buffer(&skin_desc);
		}

		// gpu texture sampler
		next_mesh->bindings.samplers[SMP_lit_sampler] = bt_gfx_globals.default_texture_ref.sampler; // (sg_sampler) { texture_gpu_refs[part->material_idx].sampler_id.id };
		next_mesh->bindings.views[VIEW_lit_texture] = bt_gfx_globals.default_texture_ref.view;      // (sg_view) { texture_gpu_refs[part->material_idx].gpu_id.id };

		// this pairs this mesh with the directory it came from
		next_mesh->uuid = bt_directory_id(dir);

		// keep indices count for rendering call
		next_mesh->indices_count = bt_array_count(indices);

		// commit to array
		bt_array_commit(bt_gfx_globals.render_meshes, next_mesh);	

		return next_mesh;
	}
	return NULL;
}

static bt_gfx_render_mesh_t *bt_platform_gfx_gpu_register_import_object(bt_array_t *vertices, bt_array_t *indices, bt_directory_t *dir) {
	// array of vertices objects 
	// array of indices objects

	bt_gfx_render_mesh_t *next_mesh = NULL;
	if(bt_array_is_valid(vertices) && bt_array_is_valid(indices)) {
		next_mesh = (bt_gfx_render_mesh_t *)bt_array_next(bt_gfx_globals.render_meshes);
		if(next_mesh == NULL) {
			LOG_YELL("unable to get next in render meshes. out of space");
			return NULL;
		}

		bt_gfx_render_mesh_t mesh = {0};
		sg_buffer_desc indice_desc = {0};
		indice_desc.usage.index_buffer = true;
		indice_desc.size = bt_array_length(indices);
		indice_desc.data.ptr = bt_array_ptr(indices);
		indice_desc.data.size = bt_array_length(indices);

		sg_buffer_desc vertex_desc = {0};
		vertex_desc.size = bt_array_length(vertices);
		vertex_desc.data.ptr = bt_array_ptr(vertices);
		vertex_desc.data.size = bt_array_length(vertices);

		next_mesh->bindings.index_buffer = sg_make_buffer(&indice_desc);
		next_mesh->bindings.vertex_buffers[0] = sg_make_buffer(&vertex_desc);

		next_mesh->bindings.samplers[SMP_lit_sampler] = bt_gfx_globals.default_texture_ref.sampler; // (sg_sampler) { texture_gpu_refs[part->material_idx].sampler_id.id };
		next_mesh->bindings.views[VIEW_lit_texture] = bt_gfx_globals.default_texture_ref.view;      // (sg_view) { texture_gpu_refs[part->material_idx].gpu_id.id };

		// this pairs this mesh with the directory it came from
		next_mesh->uuid = bt_directory_id(dir);

		// keep indices count for rendering call
		next_mesh->indices_count = bt_array_count(indices);

		// commit
		bt_array_commit(bt_gfx_globals.render_meshes, next_mesh);	
	}
	return next_mesh;
}

bt_bool_t bt_platform_gfx_register_mesh_data_with_gpu(bt_array_t *vertices, bt_array_t *indices, bt_array_t *skinned_vertices, u32 num_vertices, bt_platform_gfx_pass pass, bt_directory_t *dir) {
	bt_bool_t result = {0};
	
	if(pass == BT_PLATFORM_GFX_PASS_STATIC) {
		bt_gfx_render_mesh_t *nmesh = bt_platform_gfx_gpu_register_import_object(vertices, indices, dir);
		if(nmesh == NULL) {
			result.v = bt_false;
			LOG_PANIC("failed to register %s with gpu.", bt_directory_path(dir));
			return result;
		}
		result.v = bt_true;
	}
	
	// if the pass coming in is animated, need to register the "skin_parts"
	if(pass == BT_PLATFORM_GFX_PASS_ANIMATED) {
		bt_gfx_render_mesh_t *nmesh = bt_platform_gfx_gpu_register_import_object_animated(vertices, indices, skinned_vertices, num_vertices, dir);
		if(nmesh == NULL) {
			result.v = bt_false;
			LOG_PANIC("failed to register %s with gpu.", bt_directory_path(dir));
			return result;
		}
		result.v = bt_true;
	}

	return result;
}

bt_platform_gfx_render_request_t *bt_platform_gfx_render_request(bt_platform_gfx_pass pass, const bt_directory_t *dir, const bt_world_transform_t *transform) {
	if(bt_directory_valid_quick(dir) == bt_false) {
		LOG_YELL("cannot load invalid directory for gfx render request! %s", bt_directory_path(dir));
		return NULL;
	}

	bt_gfx_render_mesh_t *start_render_mesh = NULL;
	bt_gfx_render_mesh_t *render_mesh = NULL;
	u32 render_mesh_count = 0;
	for(s32 i = 0; i < bt_array_count(bt_gfx_globals.render_meshes); ++i) {
		render_mesh = bt_array_at(bt_gfx_globals.render_meshes, i);
		if(bt_int_uuid_is_equal(bt_directory_uuid(dir), render_mesh->uuid) == bt_true) {
			++render_mesh_count;
			if(start_render_mesh == NULL) {
				start_render_mesh = render_mesh;
			}
		}
		render_mesh = NULL;
	}

	if(render_mesh_count == 0) {
		LOG_YELL("cannot find render mesh for render request %s", bt_directory_path(dir));
		return NULL;
	}

	// todo : care about pass
	// todo : care about transform driver type

	// get request ptr
	bt_platform_gfx_render_request_t *req = bt_array_next(bt_gfx_globals.render_requests);
	if(req == NULL) {
		LOG_PANIC("out of render requests");
		return NULL;
	}

	req->uuid = bt_directory_uuid(dir);

	// reference to gpu mesh data
	req->render_mesh = start_render_mesh;
	req->render_mesh_count = render_mesh_count;

	// set phys body
	req->pass = pass;
	switch(req->pass) {
		case BT_PLATFORM_GFX_PASS_STATIC: {
			// transform driver type: [BT_ECS_DYNAMIC_TRANSFORM_DRIVER_PHYSICS_STATIC]
			req->transform = bt_ecs_dynamic_transform_generate_physics_body(req->uuid, BT_ECS_DYNAMIC_TRANSFORM_DRIVER_PHYSICS_STATIC, transform);			
		} break;
		case BT_PLATFORM_GFX_PASS_DYNAMIC: {
			req->transform = bt_ecs_dynamic_transform_generate_physics_body(req->uuid, BT_ECS_DYNAMIC_TRANSFORM_DRIVER_PHYSICS, transform);
		} break;
		case BT_PLATFORM_GFX_PASS_ANIMATED: {
			req->transform = bt_ecs_dynamic_transform_generate_physics_body(req->uuid, BT_ECS_DYANMIC_TRANSFORM_DRIVER_PHYSICS_CHARACTER, transform);
		} break;
	}

	if(req->transform == NULL) {
		__debugbreak();
	}

	// set its dir id
	bt_ecs_dynamic_transform_set_uuid(req->transform, bt_directory_id(dir));

	// set its transform data
	bt_ecs_dynamic_transform_set_coord_space(req->transform, transform->coord_space);
	bt_ecs_dynamic_transform_set_location(req->transform, &transform->p);
	bt_ecs_dynamic_transform_set_scale(req->transform, &transform->s);
	bt_ecs_dynamic_transform_set_rotation(req->transform, &transform->r);

	// commit (success) to render req
	bt_array_commit(bt_gfx_globals.render_requests, req);
	return req;
}

bt_bool_t bt_platform_gfx_try_load_fbx(bt_directory_t *dir) {
	bt_debug_profiler_begin("load fbx");
	
	bt_bool_t result = {0};
	if(bt_directory_is_of_sub_folder(dir, BT_DIRECTORY_SUB_FOLDER_MESH)) {
		if(bt_directory_loaded(dir) == bt_false) {
			result = bt_directory_load(dir, bt_true);
		}
	} else {
		result.v = bt_false;
		bt_memcpy(result.reason, "invalid directory for fbx", 25);
	}

	bt_debug_profiler_end("load fbx", bt_true);
	return result;
}

void bt_platform_gfx_frame(r64 dt) {
	bt_debug_profiler_begin("gfx frame");
	
	// camera frame
	bt_camera_frame(dt);

	// render
	bt_platform_internal_gfx_start_frame();
	bt_platform_internal_gfx_frame(dt);

	#if BT_PLATFORM_EDITOR
	bt_imgui_frame(dt);
	#endif

	bt_platform_internal_gfx_end_frame();

	bt_debug_profiler_end("gfx frame", bt_false);
}

void bt_platform_gfx_shutdown() {

}
