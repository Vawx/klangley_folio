
// note:
// this serves as an example "entry point" for the 'bt app' structure
// this app template idea sits between base C 'engine' code and Odin 'tools/app/game' code
// ie: start here to get an app opening and then start using Odin + any extra support functions written in C
// none of the base engine layer C will be exposed directly to Odin. this is the point to start doing that.

#include "bt_platform_entry.h"
#include "bt_ecs.h"
#include "bt_profile.h"
#include "bt_platform_gfx.h"
#include "bt_physics.h"
#include "bt_assert.h"
#include "bt_platform_gfx_shared_types.h"
#include "bt_character.h"
#include "bt_camera.h"
#include "bt_platform_entry_shared_types.h"
#include "bt_audio.h"
#include "bt_imgui.h"
#include "bt_ozz.h"

static bt_physics_body_id_t *sphere;

static bt_ecs_entity_t *character;
static bt_ecs_entity_t *ball;
static bt_ecs_entity_t *world;

static const bt_character_brain_t *brain;

void bt_test_callback_loaded_asset(const bt_int_uuid_t *id) {
	const bt_directory_t *loaded_directory = bt_directory_from_uuid(id, BT_DIRECTORY_SUB_FOLDER_ANY);
	if(bt_directory_loaded(loaded_directory) == bt_false) {
		LOG_YELL("cannot load asset. something went wrong %s", bt_directory_path(loaded_directory));
		return;
	}

	const bt_directory_t *dir = bt_directory_for("animation_test.fbx", BT_DIRECTORY_SUB_FOLDER_MESH);
	if(bt_int_uuid_is_equal(id, bt_directory_id(dir)) == bt_true) {
		static bt_world_transform_t starting = {0};
		starting.p.x = 5.f;
		starting.p.y = 15.2f;
		starting.p.z = 5.f;
		glm_vec3_one(starting.s.v3);
		starting.coord_space = BT_WORLD_TRANSFORM_COORDINATE_SPACE_WORLD;
		brain = bt_character_init(bt_directory_id(dir), &starting);

		character = bt_esc_entity_create();
		static bt_ecs_component_creation_params_t creation_rules = {0};
		creation_rules.mesh.collision_creation.shape_type = BT_PHYSICS_BODY_TYPE_CHARACTER;
		creation_rules.mesh.ref = dir;
		bt_bool_t result = bt_directory_load(creation_rules.mesh.ref, bt_true);
		if(result.v == bt_false) {
			LOG_YELL("failed to load directory with error: %s", result.reason);
			return;
		}

		creation_rules.mesh.collision_creation.creation_rules = BT_ECS_COMPONENT_COLLISION_CREATION_USE_PHYSICS_SHAPE;
		// mesh components are used for physics objects because physics objects
		// use static / dynamic meshes as visuals.
		creation_rules.type = BT_ECS_COMPONENT_TYPE_MESH;
		creation_rules.mesh.transform.p.y = starting.p.y;
		creation_rules.mesh.transform.p.x = starting.p.x;
		creation_rules.mesh.transform.p.z = starting.p.z;
		creation_rules.mesh.transform_rules = BT_ECS_COMPONENT_TRANSFORM_CREATION_RULES_WORLD_SPACE;
		result = bt_ecs_component_push(character, &creation_rules);
		if(result.v == bt_false) {
			LOG_PANIC("invalid component push with error %s", result.reason);
			return;
		}		

		//const bt_world_transform_t *transform = bt_ecs_entity_world_transform(character);
		//bt_platform_gfx_render_request_t *req = bt_platform_gfx_render_request(BT_PLATFORM_GFX_PASS_ANIMATED, dir, transform);

	} else {
		const bt_directory_t *dir_ref = bt_directory_from_uuid(id, BT_DIRECTORY_SUB_FOLDER_ANY);
		if(dir_ref == NULL) return;

		if(bt_directory_subfolder(dir_ref) == BT_DIRECTORY_SUB_FOLDER_MESH) {
			u8 *sphere_test = bt_substr(bt_directory_path(dir_ref), "st_1m_sphere");
			if(sphere_test) {
				const bt_world_transform_t *transform = bt_ecs_entity_world_transform(ball);
				bt_platform_gfx_render_request_t *req = bt_platform_gfx_render_request(BT_PLATFORM_GFX_PASS_DYNAMIC, dir_ref, transform);
			} else {
				const char *pv = bt_directory_path(dir_ref);
				if(bt_substr(pv, "Standing Idle 03") != NULL) {
					//const bt_world_transform_t *transform = bt_ecs_entity_world_transform(world);
					//bt_platform_gfx_render_request_t *req = bt_platform_gfx_render_request(BT_PLATFORM_GFX_PASS_ANIMATED, dir_ref, transform);

					//bt_ecs_dynamic_transform_instance_t *inst = bt_ecs_dynamic_transform_instance_from_uuid(bt_directory_id(dir_ref));
					//static bt_v3_t test_loc = {.x = 5.f, .y = 10.f, .z = 0.f};
					//bt_ecs_dynamic_transform_set_location(inst, &test_loc);

				} else {
					const bt_world_transform_t *transform = bt_ecs_entity_world_transform(world);
					bt_platform_gfx_render_request_t *req = bt_platform_gfx_render_request(BT_PLATFORM_GFX_PASS_STATIC, dir_ref, transform);
				}
			}
		} else {
			/*
			const bt_directory_t *tt = bt_directory_for("bt_test_audio.wav", BT_DIRECTORY_SUB_FOLDER_AUDIO);
			bt_v3_t loc = {.x = 0, .y = 5, .z = 0};
			const bt_int_uuid_t *aid = bt_directory_id(tt);
			const bt_audio_wav_instance_t *instance = bt_audio_play(aid, loc, BT_AUDIO_CHANNEL_GAME);
			if(instance == NULL) {
				__debugbreak();
			}
			*/
		}
	}
}

void bt_platform_entry_init() {
	bt_directory_set_loaded_callback(bt_test_callback_loaded_asset);

	bt_directory_t *dir = bt_directory_for("take_001.ozz", BT_DIRECTORY_SUB_FOLDER_ANIMATION);
	bt_ozz_load_skeleton(bt_directory_path(dir));

	world = bt_esc_entity_create();
	static bt_ecs_component_creation_params_t creation_rules = {0};
	creation_rules.mesh.collision_creation.sphere_rad = 0.5f;
	creation_rules.mesh.collision_creation.shape_type = BT_PHYSICS_BODY_TYPE_SPHERE;
	creation_rules.mesh.ref = bt_directory_for("bruce_entry_building.fbx", BT_DIRECTORY_SUB_FOLDER_MESH);
	bt_bool_t result = bt_directory_load(creation_rules.mesh.ref, bt_true);
	if(result.v == bt_false) {
		LOG_YELL("failed to load directory with error: %s", result.reason);
		return;
	}

	creation_rules.mesh.collision_creation.creation_rules = BT_ECS_COMPONENT_COLLISION_CREATION_USE_PHYSICS_SHAPE;
	// mesh components are used for physics objects because physics objects
	// use static / dynamic meshes as visuals.
	creation_rules.type = BT_ECS_COMPONENT_TYPE_MESH;
	creation_rules.mesh.transform.p.y = 100.f;
	creation_rules.mesh.transform.p.x = 10.f;
	creation_rules.mesh.transform_rules = BT_ECS_COMPONENT_TRANSFORM_CREATION_RULES_WORLD_SPACE;
	result = bt_ecs_component_push(world, &creation_rules);
	if(result.v == bt_false) {
		LOG_PANIC("invalid component push with error %s", result.reason);
		return;
	}

	sphere = NULL;

	bt_memset(&creation_rules, 0, sizeof(bt_ecs_component_creation_params_t));
	creation_rules.mesh.transform.p.y = 5.f;
	creation_rules.mesh.transform.p.x = 5.f;

	creation_rules.mesh.ref = bt_directory_for("animation_test.fbx", BT_DIRECTORY_SUB_FOLDER_MESH);
	bt_bool_t character_result = bt_directory_load(creation_rules.mesh.ref, bt_true);
	if(character_result.v == bt_false) {
		__debugbreak();
	}

	bt_directory_t *audio_dir = bt_directory_for("bt_test_audio.wav", BT_DIRECTORY_SUB_FOLDER_AUDIO);
	bt_bool_t audio_loaded_result = bt_directory_load(audio_dir, bt_true);
	if(audio_loaded_result.v == bt_false) {
		__debugbreak();
	}

	//const bt_imgui_window_t *window = bt_imgui_make_window((bt_v2_t){.x = 0.f, .y = 0.f}, (bt_v2_t){.x = 256, .y = 256}, "testing window");
	//const bt_imgui_widget_t *widget = bt_imgui_make_widget(window, (bt_v2_t){.x = 128, .y = 128 }, BT_IMGUI_WIDGET_TYPE_TEXT_SHOW);
}

void bt_platform_entry_frame(double dt) {	
	if(brain != NULL) {
		if(bt_key_held(BT_KEY_W))				{bt_character_move_directional(brain, BT_CHARACTER_MOVE_DIRECTION_FORWARD);}
		if(bt_key_held(BT_KEY_A))				{bt_character_move_directional(brain, BT_CHARACTER_MOVE_DIRECTION_LEFT);}
		if(bt_key_held(BT_KEY_S))				{bt_character_move_directional(brain, BT_CHARACTER_MOVE_DIRECTION_BACKWARD);}
		if(bt_key_held(BT_KEY_D))				{bt_character_move_directional(brain, BT_CHARACTER_MOVE_DIRECTION_RIGHT);}
		if(bt_key_held(BT_KEY_LEFT_SHIFT))		{bt_character_move_directional(brain, BT_CHARACTER_MOVE_DIRECTION_SPRINT);}
		if(bt_key_pressed(BT_KEY_SPACE))		{bt_character_move_directional(brain, BT_CHARACTER_MOVE_DIRECTION_JUMP);}

		bt_camera_t *camera = bt_camera_current();
		bt_v3_t cam_fwd = bt_camera_forward(camera);
		bt_v3_t cam_rgt = bt_camera_right(camera);

		//sapp_lock_mouse(bt_false);
		r32 y = 0.f;
		r32 p = 0.f;
		bt_platform_yaw_pitch_from_mouse_movement(&y, &p);

		const r32 current_yaw = bt_camera_yaw(camera);
		const r32 current_pitch = bt_camera_pitch(camera);

		bt_camera_set_yaw(camera, current_yaw + y);
		bt_camera_set_pitch(camera, current_pitch + p);
		sapp_lock_mouse(bt_true);			

		bt_character_tick(brain);
	}

	if(bt_key_pressed(BT_KEY_K)) {
		if(sphere != NULL) {
			b3Body_Disable(sphere->b3);
			sphere = NULL;
		}

		ball = bt_esc_entity_create();
		static bt_ecs_component_creation_params_t creation_rules = {0};
		creation_rules.mesh.collision_creation.sphere_rad = 0.5f;
		creation_rules.mesh.collision_creation.shape_type = BT_PHYSICS_BODY_TYPE_SPHERE;
		creation_rules.mesh.ref = bt_directory_for("st_1m_sphere.fbx", BT_DIRECTORY_SUB_FOLDER_MESH);
		bt_bool_t result = bt_directory_load(creation_rules.mesh.ref, bt_true);
		if(result.v == bt_false) {
			LOG_YELL("failed to load directory with error: %s", result.reason);
			return;
		}

		creation_rules.mesh.collision_creation.creation_rules = BT_ECS_COMPONENT_COLLISION_CREATION_USE_PHYSICS_SHAPE;
		// mesh components are used for physics objects because physics objects
		// use static / dynamic meshes as visuals.
		creation_rules.type = BT_ECS_COMPONENT_TYPE_MESH;
		creation_rules.mesh.transform.p.y = 100.f;
		creation_rules.mesh.transform.p.x = 10.f;
		creation_rules.mesh.transform_rules = BT_ECS_COMPONENT_TRANSFORM_CREATION_RULES_WORLD_SPACE;
		result = bt_ecs_component_push(ball, &creation_rules);
		if(result.v == bt_false) {
			LOG_PANIC("invalid component push with error %s", result.reason);
			return;
		}		

		LOG_TELL("New ball!");

	}

	static bt_bool flip = bt_false;
	if(bt_key_pressed('J')) {
		if(flip == bt_false) {
			bt_physics_start_recording();
			LOG_YELL("starting physics recording");
		} else {
			bt_physics_stop_recording();
			LOG_YELL("stopping physics recording");
		}
		flip = !flip;
	}
}

void bt_platform_entry_shutdown() {
}