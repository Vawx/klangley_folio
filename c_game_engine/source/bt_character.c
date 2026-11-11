
#include "bt_character_shared_types.h"

#include "bt_math.h"
#include "bt_array.h"
#include "bt_assert.h"
#include "bt_ecs.h"
#include "bt_camera.h"

#include "bt_physics.h"
#include "bt_platform_entry_shared_types.h"

#define bt_character_plane_capacity				8
#define bt_character_jump_speed					6.5f
#define bt_character_max_speed      			5.5f
#define bt_character_sprint_speed_modifier     	2.5f
#define bt_character_min_speed					0.01f
#define bt_character_stop_speed					1.25f
#define bt_character_accelerate					12.f
#define bt_character_friction	    			1.f
#define bt_character_gravity     				9.81f

typedef struct bt_character_physics_plane_t {
	b3Pos point;
	b3ShapeId shape_id;
} bt_character_physics_plane_t;

typedef struct bt_character_t {
	u8 enabled;
	const bt_physics_character_mover_t *mover;

	bt_camera_t *camera;
} bt_character_t;

typedef struct bt_character_brain_t {
	// brain can handle more than 1 character. handy for "controllers"
	bt_array_t *characters; // bt_character_t
	const bt_int_uuid_t *id;

	// updated per frame as a directional request for movement (cleared at the end of each frame, after physics tick)
	// this also includes things like sprint, crouch, jump, etc..
	// "direction" in this case isnt in the cardinal sense (N,E,S,W) but in 
	// an "action" sense of "do an action, from my direciton"
	bt_character_move_direction frame_move_direction;
} bt_character_brain_t;

#define BT_CHARACTER_BRAIN_COUNT_MAX 512
#define BT_CHARACTER_BRAIN_CHARACTER_MAX 8

typedef struct bt_character_globals_t {
	bt_array_t *brains; // bt_character_brain_t
} bt_character_globals_t;

static bt_character_globals_t bt_character_globals;

// cahracter mover is void here
// make all the get set needed here

bt_bool_t bt_character_push_to_brain(bt_character_brain_t *brain, const bt_world_transform_t *starting_transform) {
	bt_bool_t result = {0};
	result.v = bt_true;
	bt_character_t *character = bt_array_next(brain->characters);
	bt_ecs_dynamic_transform_instance_t *instance = bt_ecs_dynamic_transform_generate_physics_body(brain->id, BT_ECS_DYANMIC_TRANSFORM_DRIVER_PHYSICS_CHARACTER, starting_transform);
	bt_physics_body_id_t *physics_body = bt_ecs_dynamic_transform_physics_body(instance);
	if(physics_body == NULL) {
		bt_memcpy(result.reason, "failed char phys body", 22);
		result.v = bt_false;
		return result;
	} 

	character->camera = bt_camera_make_new("debug_character");
	bt_camera_set_current(character->camera);

	character->mover = bt_physics_character_mover_init(brain->id, physics_body, starting_transform->p, starting_transform->r);
	
	bt_array_commit(brain->characters, character);
	return result;
}

const bt_character_brain_t *bt_character_init(const bt_int_uuid_t *id, const bt_world_transform_t *starting_transform) {
	if(bt_array_is_valid(bt_character_globals.brains) == bt_false) {
		bt_character_globals.brains = bt_array_make(BT_CHARACTER_BRAIN_COUNT_MAX, sizeof(bt_character_brain_t), BT_ARRAY_BUFFER_TYPE_GAME);
	}

	bt_character_brain_t *brain = bt_array_next(bt_character_globals.brains);
	brain->id = id;
	brain->characters = bt_array_make(BT_CHARACTER_BRAIN_CHARACTER_MAX, sizeof(bt_character_t), BT_ARRAY_BUFFER_TYPE_GAME);
	bt_bool_t push_result = bt_character_push_to_brain(brain, starting_transform);
	if(push_result.v == bt_false) {
		LOG_PANIC("failed to init character with reason %s", push_result.reason);
		return NULL;
	}
	bt_array_commit(bt_character_globals.brains, brain);
	return brain;
}

void bt_character_tick(bt_character_brain_t *brain) {
	for(u32 i = 0; i < bt_array_count(brain->characters); ++i) {
		bt_character_t *character = bt_array_at(brain->characters, i);		

		bt_bool fwd = (brain->frame_move_direction & BT_CHARACTER_MOVE_DIRECTION_FORWARD ) > 0 ? bt_true : bt_false;
		bt_bool bwd = (brain->frame_move_direction & BT_CHARACTER_MOVE_DIRECTION_BACKWARD) > 0 ? bt_true : bt_false;
		bt_bool rgt = (brain->frame_move_direction & BT_CHARACTER_MOVE_DIRECTION_RIGHT   ) > 0 ? bt_true : bt_false;
		bt_bool lft = (brain->frame_move_direction & BT_CHARACTER_MOVE_DIRECTION_LEFT    ) > 0 ? bt_true : bt_false;
		bt_bool jmp = (brain->frame_move_direction & BT_CHARACTER_MOVE_DIRECTION_JUMP    ) > 0 ? bt_true : bt_false;
		bt_bool spt = (brain->frame_move_direction & BT_CHARACTER_MOVE_DIRECTION_SPRINT  ) > 0 ? bt_true : bt_false;
		bt_bool crh = (brain->frame_move_direction & BT_CHARACTER_MOVE_DIRECTION_CROUCH  ) > 0 ? bt_true : bt_false;
		
		const bt_camera_t *camera = character->camera;

		for(u32 i = 0; i < bt_array_count(brain->characters); ++i) {
			bt_character_t *character = bt_array_at(brain->characters, i);
			
			bt_physics_character_mover_t *character_mover = character->mover;


			bt_v3_t cam_fwd = bt_camera_forward(camera);
			bt_v3_t cam_rgt = bt_camera_right(camera);

			bt_v2_t throttle = {0.0f, 0.0f};

			if (jmp) {
				// sets jump velocity and state
				bt_physics_character_mover_set_jump_velocity(character_mover, bt_character_jump_speed);
			} else {
				const bt_bool mover_on_ground = bt_physics_character_mover_on_ground(character_mover);
				bt_physics_character_mover_set_sprint(character_mover, mover_on_ground ? spt : bt_false);
			}

			// if in air? air controls? 
			if(fwd) {throttle.v2[0] += 1.f;}
			if(bwd) {throttle.v2[0] -= 1.f;}
			if(rgt) {throttle.v2[1] += 1.f;}
			if(lft) {throttle.v2[1] -= 1.f;}

			bt_physics_character_move_params_t move_params = {0};

			move_params.min_speed = bt_character_min_speed;
			move_params.max_speed = bt_character_max_speed;
			move_params.sprint_speed_modifier = bt_character_sprint_speed_modifier;
			move_params.stop_speed = bt_character_stop_speed;
			move_params.friction = bt_character_friction;
			move_params.acceleration = bt_character_accelerate;
			move_params.gravity = bt_character_gravity;
			move_params.jump_velocity = bt_character_jump_speed;

			bt_physics_character_move_state_t move_state = {0};
			glm_vec3_copy(cam_fwd.v3, move_state.forward.v3);
			glm_vec3_copy(cam_rgt.v3, move_state.right.v3);
			glm_vec2_copy(throttle.v2, move_state.throttle.v2);
			move_state.clip_velocity = bt_true;
			move_state.params = move_params;

			bt_physics_character_mover_solve_move(&move_state, character_mover);
		}

		bt_v3_t p = {0};
		bt_quat_t r = {0};
		bt_physics_character_body_world_space(character->mover, &p, &r);
				
		// todo: change this to some offset of the pogo length. 
		// character movement isnt exposed here, add in physics to get_phys_character_pogo_length - or something
		p.y += 64.f * BT_GFX_CONVERT_M_TO_CM;

		// move camera
		bt_camera_teleport(camera, p);

		// clear last directional request(s)
		brain->frame_move_direction = BT_CHARACTER_MOVE_DIRECTION_NONE;
	}
}

void bt_character_destroy(const bt_character_brain_t *character) {

}

void bt_character_move_directional(bt_character_brain_t *brain, bt_character_move_direction dir) {
	if(bt_array_count(brain->characters) == 0) {
		LOG_YELL("trying to move a brain that has no characters");
		return;
	}

	brain->frame_move_direction |= dir;	
}