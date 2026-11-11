#if !defined(_BT_PHYSICS_SHARED_TYPES_H_)
#define _BT_PHYSICS_SHARED_TYPES_H_

// holds reference to a physics body
// this type is unioned to share this id with box3d
typedef struct bt_physics_body_id_t {
	union {
		// map the same structure as b3
		struct {
			s32 index1;
			u16 world0;
			u16 generation;
		};

		// actual b3 body id
		b3BodyId b3;
	};
} bt_physics_body_id_t;

typedef enum bt_physics_body_type {
	BT_PHYSICS_BODY_TYPE_NONE,
	BT_PHYSICS_BODY_TYPE_SPHERE,
	BT_PHYSICS_BODY_TYPE_CUBE,
	BT_PHYSICS_BODY_TYPE_CYLINDER,
	BT_PHYSICS_BODY_TYPE_CHARACTER,
} bt_physics_body_type;

typedef enum bt_physics_body_state {
	// no state, default state: sign that body isnt valid
	BT_PHYSICS_BODY_STATE_NONE,
	// body is in physics world but does not move by dynamic or kinematic forces. its position and rotation can be updated forcefully.
	// has no mass or velocity
	BT_PHYSICS_BODY_STATE_STATIC, 
	// body is in physics world and is affected by applied forces but does not react to dynamic forces: can set velocity and moved by solver
	// has no mass
	BT_PHYSICS_BODY_STATE_KINEMATIC,
	// body is in physics world and responds to all forces. can also be moved by solver
	// has mass
	BT_PHYSICS_BODY_STATE_DYNAMIC,
} bt_physics_body_state;

typedef enum bt_physics_joint_type {
	// default state: sign of not valid
	BT_PHYSICS_JOINT_TYPE_NONE,
	// locks two bodies together by distance
	BT_PHYSICS_JOINT_TYPE_DISTANCE, 
	// connects two bodies together "rigidly". provides springs to mimic soft-body simulation
	BT_PHYSICS_JOINT_TYPE_WELD, 
	// controls the relative position and velocity between two bodies
	BT_PHYSICS_JOINT_TYPE_MOTOR, 
	// allows body_b to slide along x-axis of frame (body?) a.
	BT_PHYSICS_JOINT_TYPE_PRISMATIC,
	// a point on body_a is fixed to a point on body_b. allows rotation around z-axis
	BT_PHYSICS_JOINT_TYPE_REVOLUTE, 
	// a point on body_a is fixed to a point on body_b. allows rotation about the shared point.
	BT_PHYSICS_JOINT_TYPE_SPHERICLE, 
} bt_physics_joint_type;

// COLLISION DEFINES
// these are the collision channels. box3d gives 64 or 128 of them, i dont remember. (todo: check box3d for this size).
// either case, there is enough.
#define BT_PHYSICS_COLLISION_CHANNEL_NONE            (1ull << 0)
#define BT_PHYSICS_COLLISION_CHANNEL_STATIC          (1ull << 1)
#define BT_PHYSICS_COLLISION_CHANNEL_DYNAMIC         (1ull << 2)
#define BT_PHYSICS_COLLISION_CHANNEL_CHARACTER       (1ull << 3)
#define BT_PHYSICS_COLLISION_CHANNEL_WEAPON_TRACE    (1ull << 4)
#define BT_PHYSICS_COLLISION_CHANNEL_GIZMO           (1ull << 5)

#define BT_PHYSICS_COLLISION_ALL_BUT_CHARACTER 		BT_PHYSICS_COLLISION_CHANNEL_STATIC | BT_PHYSICS_COLLISION_CHANNEL_DYNAMIC | BT_PHYSICS_COLLISION_CHANNEL_WEAPON_TRACE
#define BT_PHYSICS_COLLISION_ALL_GAMEPLAY           BT_PHYSICS_COLLISION_CHANNEL_STATIC | BT_PHYSICS_COLLISION_CHANNEL_DYNAMIC | BT_PHYSICS_COLLISION_CHANNEL_CHARACTER | BT_PHYSICS_COLLISION_CHANNEL_WEAPON_TRACE
// -- COLLISION DEFINES

typedef struct bt_physics_ray_hit_info_t {
	// where the ray started
	bt_v3_t origin;

	// direction the ray started
	bt_v3_t translation;

	// where the ray hit, in world space
	bt_v3_t hit_location;

	// the physics hit body the ray collided with
	bt_physics_body_id_t *hit_shape;

	// the ray filter, given before the ray is sent
	b3QueryFilter filter;

	// did this ray hit anything? 
	bt_bool hit;
} bt_physics_ray_hit_info_t;

typedef struct bt_physics_character_move_params_t {
	// min speed to use in move
	r32 min_speed;

	// max speed to use in move
	r32 max_speed;

	// how "fast" braking happens
	r32 stop_speed;

	// how much friction does this charactert_mover have with its surface
	r32 friction;

	// how quickly does this mover accelerate when moving from stand-still
	r32 acceleration;

	// the modifier applied to max_speed, when sprinting
	r32 sprint_speed_modifier;

	// what is the gravity effect on this charactert_mover
	// by default, characters are not rigid bodies. 
	// they move with a pogo as their 'legs'
	// gravity is needed because of that. it is also nice that this can change
	r32 gravity;

	// how much vertical (y) inertia to apply on jump
	r32 jump_velocity;
} bt_physics_character_move_params_t;

typedef struct bt_physics_character_move_state_t {
	// forward direction of character_mover
	bt_v3_t forward;

	// right direction of character_mover
	bt_v3_t right;

	// the requested move params movement direction request
	bt_v2_t throttle;

	// should clip velocity
	bt_bool clip_velocity;

	// movement params
	bt_physics_character_move_params_t params;
} bt_physics_character_move_state_t;

#endif