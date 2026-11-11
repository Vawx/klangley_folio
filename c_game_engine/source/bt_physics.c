
#include "bt_math.h"
#include "bt_array.h"
#include "bt_assert.h"
#include "bt_profile.h"
#include "bt_platform_gfx.h"
#include "bt_ecs.h"

#include "bt_ufbx.h"

#include "bt_physics_shared_types.h"

#define BT_PHYSICS_B3_DEFAULT_STEP_COUNT 4
#define BT_PHYSICS_MAX_PHYSICS_BODIES 512
#define BT_PHYSICS_MAX_PHYSICS_JOINTS 512

typedef struct bt_physics_joint_t {
	bt_physics_body_id_t *body_a;
	bt_physics_body_id_t *body_b;
	bt_physics_body_id_t *id;
} bt_physics_joint_t;

typedef struct bt_physics_joint_instance_t {
	bt_physics_joint_type type;
	union {
		bt_physics_joint_t joint;
	};
} bt_physics_joint_instance_t;

typedef struct bt_physics_attachment_transform_t {
	union {
		struct {
			bt_v3_t p;
			bt_quat_t r;
			bt_v3_t s;
		};
		bt_world_transform_t t;
	};
	bt_physics_body_id_t phys_body_id;
} bt_world_attachment_transform_t;

typedef float (*bt_ray_cast_result_func)(bt_physics_ray_hit_info_t *ray_hit_info);

typedef struct bt_physics_body_instance_t {
	bt_world_attachment_transform_t attachment_transform;
	// pointer to a component on an entity this physics body is leading (this is like "outer")
	// if this is NULL, this instance isnt valid
	u8 *component; 
} bt_physics_body_instance_t;

typedef struct bt_phys_plane_extra_t {
	b3Pos point;
	b3ShapeId shape_id;
} bt_phys_plane_extra_t;

#define max_tasks           64
#define max_threads         64
#define profile_capacity    512

#define plane_capacity		8

typedef struct bt_physics_character_mover_t {
	const bt_ecs_dynamic_transform_instance_t *transform;
	bt_v3_t velocity;
	b3Capsule capsule;
	b3CollisionPlane planes[plane_capacity];
	bt_phys_plane_extra_t plane_extras[plane_capacity];
	s32 plane_count;
	s32 total_iterations;
	r32 pogo_velocity;
	bt_bool on_ground;
	bt_bool jump;
	bt_bool sprint;

	const bt_physics_body_id_t *capsule_body;

	// jump evaluation
	r32 z_delta;

	// transient
	b3ShapeId ignore_shape_ids[5];
	int ignore_count;
} bt_physics_character_mover_t;

#define BT_PHYSICS_CHARACTERS_COUNT_MAX 128

typedef struct bt_physics_globals_t {
	// this is _most_ of the middle ground between b3 and bt
	// as in, these body instances hold the link between the bt_entity and b3 physics system(s)
	bt_array_t *physics_bodies; // bt_physics_body_instance_t
	bt_array_t *physics_joints; // bt_physics_joint_instance_t

	bt_array_t *character_movers; //bt_physics_character_mover_t
	
	b3WorldId world_id;

	vec3 mouse_point;
	b3BodyId mouse_body_id;
	b3JointId mouse_joint_id;
	r32 mouse_fraction;
	r32 mouse_force_scale;
	r32 launch_speed_scale;
	s32 step_count;
	s32 text_line;
	s32 text_increment;
	s32 triangle_index;
	u64 user_material_id;

	vec3 origin;

	// active recording, or null when not recording
	struct b3Recording *recording;
	s32 record_start_step;

	b3Profile profiles[profile_capacity];
	s32 current_profile_index;
	s32 profile_read_index;
	s32 profile_write_index;

	vec2 mouse_last;
	vec2 mouse_delta;
	bt_bool did_step;
	bt_bool step_while_paused;
	bt_bool have_mouse_last;

	bt_v3_t world_forward;
	bt_v3_t world_up;
	bt_v3_t world_right;

	int single_step;


} bt_physics_globals_t;

static bt_physics_globals_t bt_physics_globals;

static bt_bool bt_physics_copy_b3_to_bt(b3BodyId *b3, bt_physics_body_id_t *bt) {
	bt_memcpy(bt, b3, sizeof(bt_physics_body_id_t));
}

// Static ground box at the origin, drawn with the procedural grid material
bt_physics_body_id_t bt_phys_add_ground_box(r32 extent) {
	static bt_physics_body_id_t bt_ground_id = {0};
	LOG_YELL("ignoring ground box!");
	return bt_ground_id;

	/*
	b3BodyDef body_def = b3DefaultBodyDef();
	body_def.name = "debug_ground";
	body_def.position = (b3Vec3){0.0f, -1.0f, 0.0f};
	b3BodyId ground_id = b3CreateBody(bt_physics_globals.world_id, &body_def);

	b3ShapeDef shape_def = b3DefaultShapeDef();
	shape_def.filter = (b3Filter){BT_PHYSICS_COLLISION_CHANNEL_STATIC, BT_PHYSICS_COLLISION_ALL_GAMEPLAY, 0};
	b3BoxHull hull = b3MakeBoxHull(extent, 0.5f, extent);
	b3ShapeId shape_id = b3CreateHullShape(ground_id, &shape_def, &hull.base);

	// draw the ground with the procedural grid material: this is in box3d debug adapter
	// SetGroundShape( shapeId );

	if(bt_physics_copy_b3_to_bt(&ground_id, &bt_ground_id) == bt_false) {
		LOG_YELL("unable to add debug ground");
	}
	return bt_ground_id;
	*/
}

static bt_bool bt_physics_create_world(b3Capacity *capacity) {
	if (B3_IS_NON_NULL(bt_physics_globals.world_id)) {
		b3DestroyWorld(bt_physics_globals.world_id);
		return bt_false;
	}

	// initialize mouse picks to empty
	bt_physics_globals.mouse_body_id = (b3BodyId){0};
	bt_physics_globals.mouse_joint_id = (b3JointId){0};
	glm_vec3_zero(bt_physics_globals.mouse_point);

	b3WorldDef world_def = b3DefaultWorldDef();
	world_def.workerCount = 1;
	world_def.enableSleep = true;
	world_def.gravity = (b3Vec3){0.f, -9.81f, 0.f};
	if (capacity != NULL) {
		world_def.capacity = *capacity;
	}
	bt_physics_globals.world_id = b3CreateWorld(&world_def);

	b3World_SetContactRecycleDistance(bt_physics_globals.world_id, 0.05f);

	bt_phys_add_ground_box(20.f);
	return bt_true;
}

bt_bool bt_physics_init(bt_v3_t world_forward, bt_v3_t world_right, bt_v3_t world_up) {
	bt_debug_profiler_begin("bt_physics_init");

	glm_vec3_copy(world_forward.v3, bt_physics_globals.world_forward.v3);
	glm_vec3_copy(world_up.v3, bt_physics_globals.world_up.v3);
	glm_vec3_copy(world_right.v3, bt_physics_globals.world_right.v3);

	bt_physics_globals.world_id = b3_nullWorldId;

	bt_physics_globals.recording = NULL;
	bt_physics_globals.record_start_step = 0;

	bt_physics_globals.mouse_body_id;
	bt_physics_globals.mouse_joint_id;
	bt_physics_globals.mouse_fraction = 0.0f;
	bt_physics_globals.mouse_force_scale = 100.0f;

	bt_physics_globals.text_line = 0;
	bt_physics_globals.text_increment = 22;
	bt_physics_globals.step_count = 0;
	bt_physics_globals.user_material_id = 0;

	// memset was failing on bt_phys_world.profiles
	// says mem set was defined different signature C2040 
	// not sure why :shrug:
	bt_memset(&bt_physics_globals.profiles[0], 0, sizeof(bt_physics_globals.profiles));

	bt_physics_globals.current_profile_index = 0;
	bt_physics_globals.profile_read_index = 0;
	bt_physics_globals.profile_write_index = 0;

	bt_physics_globals.step_while_paused = true;
	bt_physics_globals.did_step = bt_false;

	bt_physics_globals.have_mouse_last = bt_false;
	glm_vec2_zero(bt_physics_globals.mouse_last);
	glm_vec2_zero(bt_physics_globals.mouse_delta);
	bt_physics_globals.launch_speed_scale = 5.0f;

	b3Capacity capacity = {0};
	bt_physics_create_world(&capacity);

	b3World_EnableSleeping(bt_physics_globals.world_id, true);
	b3World_EnableWarmStarting(bt_physics_globals.world_id, true);
	b3World_EnableContinuous(bt_physics_globals.world_id, true);

	bt_physics_globals.physics_bodies = bt_array_make(BT_PHYSICS_MAX_PHYSICS_BODIES, sizeof(bt_physics_body_instance_t), BT_ARRAY_BUFFER_TYPE_GAME);
	bt_physics_globals.physics_joints = bt_array_make(BT_PHYSICS_MAX_PHYSICS_JOINTS, sizeof(bt_physics_body_instance_t), BT_ARRAY_BUFFER_TYPE_GAME);
	bt_physics_globals.character_movers = bt_array_make(BT_PHYSICS_CHARACTERS_COUNT_MAX, sizeof(bt_physics_character_mover_t), BT_ARRAY_BUFFER_TYPE_GAME);

	if(bt_array_is_valid(bt_physics_globals.physics_bodies) == bt_false ||
	   bt_array_is_valid(bt_physics_globals.physics_joints) == bt_false ||
	   bt_array_is_valid(bt_physics_globals.character_movers) == bt_false) {
		LOG_PANIC("failed to initialize bt_physics");		
	}

	bt_debug_profiler_end("bt_physics_init", bt_true);
}

bt_bool bt_physics_step(r32 dt) {
	if(dt < 0.f || dt > 0.25f) {
		return bt_false;
	}
	float width = sapp_widthf() * sapp_dpi_scale();
	float height = sapp_heightf() * sapp_dpi_scale();

	if (width <= 0 || height <= 0) {
		// this happens on startup
		return false;
	}

	bt_physics_globals.did_step = bt_false;

	bt_debug_profiler_begin("bt_physics_step");

	float time_step = 1.f / BT_PLATFORM_GFX_TARGET_FRAMES_PER_SECOND;
	if (bt_physics_globals.single_step > 0) {
		bt_physics_globals.single_step = b3MaxInt(0, bt_physics_globals.single_step - 1);
	}

	if(time_step > 0.0f || bt_physics_globals.step_while_paused) {
		// HANDLE CHARACTERS
		// HANDLE CHARACTERS
		// HANDLE CHARACTERS

		for(u32 i = 0; i < bt_array_count(bt_physics_globals.character_movers); ++i) {
			bt_character_tick(bt_array_at(bt_physics_globals.character_movers, i));
		}
		
		// world phys step
		b3World_Step(bt_physics_globals.world_id, time_step, BT_PHYSICS_B3_DEFAULT_STEP_COUNT);
		++bt_physics_globals.step_count;

		bt_debug_profiler_end("bt_physics_step", bt_false);
		return bt_true;
	}
	bt_debug_profiler_end("bt_physics_step", bt_false);
	return bt_false;
}

static bool bt_physics_character_mover_filter_callback(b3ShapeId shape_id, void *context) {
	bt_physics_character_mover_t *self = (bt_physics_character_mover_t*)context;
	for (int i = 0; i < self->ignore_count; ++i) {
		if (B3_ID_EQUALS(shape_id, self->ignore_shape_ids[i])) {
			return bt_false;
		}
	}
	return true;
}

static bool bt_physics_character_plane_result_func(b3ShapeId shape_id, const b3PlaneResult *plane_results, int plane_count, void *context) {
	if (bt_physics_character_mover_filter_callback(shape_id, context) == bt_false) {
		// ignore these planes but continue looking for more
		return true;
	}

	bt_physics_character_mover_t *self = (bt_physics_character_mover_t*)(context);
	float max_push = FLT_MAX;
	bool clip_velocity = true;

	max_push = 0.01f; // some defaults found in the source for "friendly character"
	clip_velocity = bt_false;

	for (int i = 0; i < plane_count && self->plane_count < plane_capacity; ++i) {
		assert(b3IsValidPlane(plane_results[i].plane));
		self->planes[self->plane_count].plane = plane_results[i].plane;
		self->planes[self->plane_count].pushLimit = max_push;
		self->planes[self->plane_count].push = 0.0f;
		self->planes[self->plane_count].clipVelocity = clip_velocity;

		const bt_world_transform_t *world_transform = bt_ecs_world_transform_from_instance(self->transform);
		self->plane_extras[self->plane_count].point = b3OffsetPos(world_transform->p.b3pos, plane_results[i].point);
		self->plane_extras[self->plane_count].shape_id = shape_id;
		self->plane_count += 1;
	}

	return true;
}

// figure out all the mover steps from the other example.
// input it setting velocity and all that but it doesnt appear to be "ticking" when not moving
// as in, its floating and looking strange.

void bt_physics_character_mover_solve_move(const bt_physics_character_move_state_t *move_state, bt_physics_character_mover_t *in_character_mover) {
	if(b3Body_IsValid(in_character_mover->capsule_body->b3) == false) {
		return;
	}

	// this _could_ be part of a optimization where farther away AI tick less, so their move would need to scale with thier delta.
	// which it currently does not.
	const r64 time_step_const = 1.f / BT_PLATFORM_GFX_TARGET_FRAMES_PER_SECOND;

	// friction
	r32 speed = glm_vec3_length(in_character_mover->velocity.v3);
	if (speed < move_state->params.min_speed) {
		in_character_mover->velocity.v3[0] = 0.0f;
		in_character_mover->velocity.v3[1] = 0.0f;
	} else {
		// linear damping above stopSpeed and fixed reduction below stopSpeed
		r32 control = speed < move_state->params.stop_speed ? move_state->params.stop_speed : speed;
		// friction has units of 1/time (time_step_const)
		r32 drop = control * move_state->params.friction * time_step_const;
		r32 new_speed = b3MaxFloat(0.01f, speed - drop);
		glm_vec3_scale(in_character_mover->velocity.v3, new_speed / speed, in_character_mover->velocity.v3);
	}

	r32 max_speed = in_character_mover->sprint ? move_state->params.sprint_speed_modifier * move_state->params.max_speed : move_state->params.max_speed;

	r32 forward_scale = max_speed * move_state->throttle.x;
	r32 right_scale = max_speed * move_state->throttle.y;

	bt_v3_t forward_vel = {0};
	bt_v3_t right_vel = {0};
	bt_v3_t velocity = {0};

	glm_vec3_scale(move_state->forward.v3, forward_scale, forward_vel.v3);
	glm_vec3_scale(move_state->right.v3, right_scale, right_vel.v3);

	glm_vec3_add(forward_vel.v3, right_vel.v3, velocity.v3);

	// maxSpeed * throttle.x * forward + maxSpeed * throttle.y * right
	b3Vec3 desired_velocity = (b3Vec3) { velocity.x, velocity.y, velocity.z };

	r32 desired_speed;
	b3Vec3 desired_direction = b3GetLengthAndNormalize(&desired_speed, desired_velocity);

	if (desired_speed > max_speed) {
		glm_vec3_scale(velocity.v3, max_speed / desired_speed, velocity.v3);
		desired_velocity = (b3Vec3) { velocity.x, velocity.y, velocity.z };
		desired_speed = max_speed;
	}

	if (in_character_mover->on_ground && !in_character_mover->jump) {
		in_character_mover->velocity.y = 0.0f;
	}

	// Accelerate
	r32 current_speed = b3Dot((b3Vec3) { in_character_mover->velocity.x, in_character_mover->velocity.y, in_character_mover->velocity.z }, desired_direction);
	r32 add_speed = desired_speed - current_speed;
	if(add_speed > 0.0f) {
		r32 accel_speed = move_state->params.acceleration * max_speed * time_step_const;
		if(accel_speed > add_speed) {
			accel_speed = add_speed;
		}

		bt_v3_t dir_cpy = {0};
		dir_cpy.x = desired_direction.x;
		dir_cpy.y = desired_direction.y;
		dir_cpy.z = desired_direction.z;

		bt_v3_t dir_scaled = {0};
		glm_vec3_scale(dir_cpy.v3, accel_speed, dir_scaled.v3);
		glm_vec3_add(in_character_mover->velocity.v3, dir_scaled.v3, in_character_mover->velocity.v3);
	}

	in_character_mover->velocity.y -= move_state->params.gravity * time_step_const;

	// check jump apex and set jump false
	// on_ground resolves from "pogo world static picker"
	if(in_character_mover->jump == bt_true) {
		if(in_character_mover->velocity.y <= in_character_mover->z_delta) {
			in_character_mover->jump = bt_false;
		}
		in_character_mover->z_delta = in_character_mover->velocity.y;
	}

	r32 pogo_rest_length = in_character_mover->capsule.radius * 1.05f;
	r32 ray_length = pogo_rest_length;

	const bt_world_transform_t *wt = bt_ecs_world_transform_from_instance(in_character_mover->transform);
	b3Pos ray_origin = (b3Pos){wt->p.x, wt->p.y + in_character_mover->capsule.center1.y * 2.f, wt->p.z};
	b3Vec3 ray_translation = (b3Vec3){0.f, 1.f * -ray_length, 0.f};

	// pogo just wants to look for world static
	b3QueryFilter filter = {.categoryBits = BT_PHYSICS_COLLISION_CHANNEL_STATIC, .maskBits = BT_PHYSICS_COLLISION_CHANNEL_CHARACTER, .id = 0, .name = "pogo world static picker"};
	b3RayResult ray_result = b3World_CastRayClosest(bt_physics_globals.world_id, ray_origin, ray_translation, filter);

	if(ray_result.hit == false) {
		in_character_mover->on_ground = bt_false;
		in_character_mover->pogo_velocity = 0.0f;

		//DrawLine( ray_origin, b3OffsetPos( ray_origin, ray_translation ), MakeColor( b3_colorGray ) );
	} else {		
		r32 pogo_current_length = ray_result.fraction * ray_length;
		in_character_mover->on_ground = bt_true;

		r32 zeta = 1.7f;
		r32 hertz = 5.0f;
		r32 omega = 3.0f * B3_PI * hertz;
		r32 omega_h = omega * time_step_const;

		r32 length_delta = pogo_current_length - pogo_rest_length;
		r32 spring_force = omega * omega_h;
		spring_force = spring_force * length_delta;
		r32 numerator = in_character_mover->pogo_velocity - spring_force;
		r32 damping = 2.0f * zeta;
		damping = damping * omega_h;
		r32 stiffness = omega_h * omega_h;
		r32 denominator = 1.0f + damping;
		denominator = denominator + stiffness;
		in_character_mover->pogo_velocity = numerator / denominator;

		/* used to convert whats above	*/
		in_character_mover->pogo_velocity = (in_character_mover->pogo_velocity - omega * omega_h * (pogo_current_length - pogo_rest_length)) / (1.f + 2.f * zeta * omega_h + omega_h * omega_h);
	}

	vec3 velocity_delta = {0};
	vec3 pogo_delta = {0};
	vec3 temp = {0};
	vec3 target = {0};

	// velocity_delta = velocity * time_step
	glm_vec3_scale(in_character_mover->velocity.v3, time_step_const, velocity_delta);

	// pogo_delta = axis_y * (pogo_velocity * time_step)
	vec3 up = { 0.f, 1.f, 0.f };
	glm_vec3_scale(up, in_character_mover->pogo_velocity * time_step_const, pogo_delta);

	// temp = position + velocity_delta
	const bt_world_transform_t *character_transform = bt_ecs_world_transform_from_instance(in_character_mover->transform);
	bt_v3_t tp = {0};
	tp.x = character_transform->p.x;
	tp.y = character_transform->p.y;
	tp.z = character_transform->p.z;

	glm_vec3_add(tp.v3, velocity_delta, temp);

	// new_position = temp + pogo_delta
	glm_vec3_add(temp, pogo_delta, target);

	// ignore characters
	b3QueryFilter mover_filter = {.categoryBits = 1, .maskBits = BT_PHYSICS_COLLISION_CHANNEL_CHARACTER, .id = 1, .name = "character_mover: mover filter"};
	b3QueryFilter cast_filter = {.categoryBits = 1, .maskBits = BT_PHYSICS_COLLISION_CHANNEL_CHARACTER, .id = 2, .name = "character_mover: mover cast"};

	in_character_mover->total_iterations = 0;
	r32 tolerance = 0.01f;

	for (int iteration = 0; iteration < 5; ++iteration) {
		in_character_mover->plane_count = 0;

		b3Capsule mover;
		mover.center1 = in_character_mover->capsule.center1;
		mover.center2 = in_character_mover->capsule.center2;
		mover.radius = in_character_mover->capsule.radius;
		b3World_CollideMover(bt_physics_globals.world_id, character_transform->p.b3v3, &mover, mover_filter, bt_physics_character_plane_result_func, in_character_mover);

		vec3 target_delta = {0};
		glm_vec3_sub(target, tp.v3, target_delta);

		b3Vec3 target_delta_vec = (b3Vec3){target_delta[0], target_delta[1], target_delta[2]};
		b3PlaneSolverResult result = {0};
		result = b3SolvePlanes(target_delta_vec, in_character_mover->planes, in_character_mover->plane_count);

		in_character_mover->total_iterations += result.iterationCount;

		b3Vec3 delta = result.delta;
		vec3 ddelta;
		ddelta[0] = delta.x;
		ddelta[1] = delta.y;
		ddelta[2] = delta.z;

		r32 fraction = b3World_CastMover(bt_physics_globals.world_id, character_transform->p.b3v3, &mover, delta, cast_filter, bt_physics_character_mover_filter_callback, in_character_mover);
		glm_vec3_scale(ddelta, fraction, ddelta);

		glm_vec3_add(tp.v3, ddelta, tp.v3);
		bt_ecs_dynamic_transform_set_location(in_character_mover->transform, &tp);

		if (b3LengthSquared((b3Vec3){ddelta[0], ddelta[1], ddelta[2]}) < tolerance * tolerance) {
			break;
		}
	}

	b3Pos step_pos = character_transform->p.b3pos;
	b3Quat rot = b3Body_GetRotation(in_character_mover->capsule_body->b3);
	b3Body_SetTransform(in_character_mover->capsule_body->b3, step_pos, rot);
	b3Body_SetLinearVelocity(in_character_mover->capsule_body->b3, (b3Vec3){0.f, 0.f, 0.f});
	b3Body_SetAngularVelocity(in_character_mover->capsule_body->b3, (b3Vec3){0.f, 0.f, 0.f});

	for (int i = 0; i < in_character_mover->plane_count; ++i) {
		b3BodyId body_id = b3Shape_GetBody(in_character_mover->plane_extras[i].shape_id);
		b3BodyType body_type = b3Body_GetType(body_id);
		if (body_type != b3_dynamicBody) {
			continue;
		}

		b3Pos point = in_character_mover->plane_extras[i].point;
		b3Vec3 normal = b3Neg(in_character_mover->planes[i].plane.normal);

		r32 inv_mass_a = 0.0f;
		r32 inv_mass_b = b3Body_GetInverseMass(body_id);
		b3Matrix3 inv_ib = b3Body_GetWorldInverseRotationalInertia(body_id);

		b3Pos pB = b3Body_GetWorldCenterOfMass(body_id);
		b3Vec3 rB = b3SubPos(point, pB);

		b3Vec3 rnB = b3Cross(rB, normal);
		r32 k_normal = inv_mass_a + inv_mass_b + b3Dot(rnB, b3MulMV(inv_ib, rnB));
		r32 normal_mass = k_normal > 0.0f ? 1.0f / k_normal : 0.0f;

		b3Vec3 vB = b3Body_GetLinearVelocity(body_id);
		b3Vec3 omegaB = b3Body_GetAngularVelocity(body_id);
		b3Vec3 vrB = b3Add(vB, b3Cross(omegaB, rB));

		b3Vec3 vel_cpy;
		vel_cpy.x = in_character_mover->velocity.x;
		vel_cpy.y = in_character_mover->velocity.y;
		vel_cpy.z = in_character_mover->velocity.z;

		r32 vn = b3Dot(b3Sub(vrB, vel_cpy), normal);
		r32 impulse = b3MaxFloat(-normal_mass * vn, 0.0f);

		b3Vec3 P = b3MulSV(impulse, normal);
		b3Vec3 vv = b3MulSub(vel_cpy, inv_mass_a, P);
		in_character_mover->velocity.x = vv.x;
		in_character_mover->velocity.y = vv.y;
		in_character_mover->velocity.z = vv.z;

		b3Body_ApplyLinearImpulse(body_id, P, point, true);
	}

	if (move_state->clip_velocity) {
		// Using the velocity clipper can avoid picking up velocity from depenetration.
		// This allows the mover to avoid velocity from soft collision depenetration.

		bt_v3_t vel_cpy = {0};
		glm_vec3_copy(in_character_mover->velocity.v3, vel_cpy.v3);
		b3Vec3 clip_vector = b3ClipVector(vel_cpy.b3v3, in_character_mover->planes, in_character_mover->plane_count);

		in_character_mover->velocity.x = clip_vector.x;
		in_character_mover->velocity.y = clip_vector.y;
		in_character_mover->velocity.z = clip_vector.z;

	} else if (time_step_const > 0.0f) {
		vec3 char_transform_pos = {0};
		char_transform_pos[0] = character_transform->p.x;
		char_transform_pos[1] = character_transform->p.y;
		char_transform_pos[2] = character_transform->p.z;

		// Using the position delta is more holistic and intuitive in some cases.
		vec3 currp_to_startp;
		glm_vec3_sub(char_transform_pos, tp.v3, currp_to_startp);
		glm_vec3_scale(currp_to_startp, 1.f / time_step_const, currp_to_startp);

		glm_vec3_copy(currp_to_startp, in_character_mover->velocity.v3);
	}
}

void bt_physics_get_model_matrix_for_body(bt_physics_body_id_t *id) {
	if(b3Body_IsValid(id->b3)) {

	}
}

void bt_physics_start_recording() {
	if (bt_physics_globals.recording != NULL)	{
		return;
	}

	// snapshot the live world as the seed, so recording can begin at any step boundary.
	bt_physics_globals.recording = b3CreateRecording( 0 );
	b3World_StartRecording(bt_physics_globals.world_id, bt_physics_globals.recording);
	bt_physics_globals.record_start_step = bt_physics_globals.step_count;
}

void bt_physics_stop_recording() {
	if (bt_physics_globals.recording == NULL) {
		return;
	}

	b3World_StopRecording(bt_physics_globals.world_id);
	b3SaveRecordingToFile(bt_physics_globals.recording, "recording.b3rec"); // FYI: this is put in the root directory for the project not the build directory
	b3DestroyRecording(bt_physics_globals.recording);
	bt_physics_globals.recording = NULL;
}

bt_physics_body_id_t *bt_physics_push_shape(bt_physics_body_type shape, bt_physics_body_state state, u8 *outer) {
	if(bt_array_is_valid(bt_physics_globals.physics_bodies) == bt_false) {
		LOG_PANIC("physics globals bodies is empty!");
		return NULL;
	}
	if(bt_array_is_valid(bt_physics_globals.physics_joints) == bt_false) {
		LOG_PANIC("physics globals bodies is empty!");
		return NULL;
	}
	
	b3BodyDef bodyDef = b3DefaultBodyDef();
	b3ShapeDef shapeDef = b3DefaultShapeDef();
	shapeDef.baseMaterial.friction = 0.75f;
	shapeDef.baseMaterial.restitution = 0.1f;
	shapeDef.baseMaterial.rollingResistance = 0.05f;

	switch(shape) {
		case BT_PHYSICS_BODY_TYPE_SPHERE: {
			shapeDef.filter = (b3Filter){ BT_PHYSICS_COLLISION_CHANNEL_STATIC, BT_PHYSICS_COLLISION_ALL_BUT_CHARACTER, 0};
			b3Sphere sphere = { b3Vec3_zero, 1.f };
			bodyDef.type = b3_dynamicBody;
			bodyDef.position = (b3Pos){0.f, 10.f, 0.f};

			b3BodyId b3_id = b3CreateBody(bt_physics_globals.world_id, &bodyDef);
			bt_physics_body_instance_t *inst = bt_array_next(bt_physics_globals.physics_bodies);
			b3ShapeId b3_shape_id = b3CreateSphereShape(b3_id, &shapeDef, &sphere);
			
			bt_physics_copy_b3_to_bt(&b3_id, &inst->attachment_transform.phys_body_id);
			inst->component = outer;

			const b3BodyType body_type = b3Body_GetType(b3_id);

			bt_array_commit(bt_physics_globals.physics_bodies, inst);
			return &inst->attachment_transform.phys_body_id;
		} break;
		case BT_PHYSICS_BODY_TYPE_CUBE: {
			
		} break;
		case BT_PHYSICS_BODY_TYPE_CYLINDER: {

		} break;
	}
	
	return NULL;
}

const bt_physics_body_id_t *bt_physics_push_joint(const bt_physics_body_id_t *a, const bt_physics_body_id_t *b, bt_physics_joint_type type) {

	LOG_PANIC("not implemented");
	return NULL;
}

const bt_physics_body_id_t *bt_physics_push_collision_triangles(bt_array_t *verts, bt_array_t *triangles) {
	if(bt_array_is_valid(verts) == bt_false || bt_array_is_valid(triangles) == bt_false) {
		LOG_YELL("unable to push collision triangles to physics. verts and/or triangles are invalid arrays");
		return NULL;
	}

	// mesh from buffers
	b3MeshDef mesh = {
		/// Triangle vertices
		.vertices = bt_array_ptr(verts),
		.indices = bt_array_ptr(triangles),
		.vertexCount = bt_array_count(verts) + 1,
		.triangleCount = bt_array_count(triangles) + 1,
		.weldVertices = true,
		.weldTolerance = 0.002f,
	};

	// default material: todo EXPOSE THIS (probably)
	b3SurfaceMaterial def_mat = {
		.friction = 0.85f,
		.restitution = 0.1f,
	};

	b3CompoundMeshDef mesh_def = {0};
	mesh_def.meshData = b3CreateMesh(&mesh, NULL, 0);
	mesh_def.transform = b3Transform_identity;
	mesh_def.materials = &def_mat;
	mesh_def.materialCount = 1;
	mesh_def.scale = (b3Vec3) { 1.f, 1.f, 1.f };

	b3CompoundDef def = { 0 };
	def.capsuleCount = 0;
	def.hullCount = 0;
	def.meshes = &mesh_def;
	def.meshCount = 1;
	def.sphereCount = 0;
	
	b3CompoundData* compound = b3CreateCompound(&def);

	// pull id from buffer
	bt_physics_body_id_t *new_id = bt_array_next(bt_physics_globals.physics_bodies);

	b3BodyDef body_def = b3DefaultBodyDef();
	body_def.position = (b3Pos) { 0.f, 0.f, 0.f };
	new_id->b3 = b3CreateBody(bt_physics_globals.world_id, &body_def);
	if(b3Body_IsValid(new_id->b3) == false) {
		LOG_YELL("failed to make collision body!");
		return NULL;
	}

	b3ShapeDef shape_def = b3DefaultShapeDef();
	b3CreateCompoundShape(new_id->b3, &shape_def, compound);
	
	// commit back to buffer
	bt_array_commit(bt_physics_globals.physics_bodies, new_id);
	return new_id;
}                           

const bt_physics_body_id_t *bt_physics_push_character(const bt_world_transform_t *starting_transform) {
	bt_physics_body_id_t *new_id = bt_array_next(bt_physics_globals.physics_bodies);
	if(new_id == NULL) {
		LOG_PANIC("out of physics bodies");
		return NULL;
	}
	
	b3BodyDef body_def = b3DefaultBodyDef();

	// this is _NOT_ the height of the character. the character is driven with "movers" and a "pogo" trace.
	// the actual height of the player is whatever this ends up as (entity.root_transform.pos - camera.pos).length()
	// can choose to ignore all but the y (up) axis and get rid of the length() function call and just do: absf(entity.root_transform.pos.y - camera.pos.y)
	b3Capsule capsule_size = {  { 0.f, 0.35f, 0.f  }, { 0.f, -0.35f, 0.f }, 0.15f };
	
	// can interact with the dynamic world but is _NOT_ driven by it
	// check out the mover func to see more how that works.
	body_def.type = b3_kinematicBody;
	body_def.position = starting_transform->p.b3v3;

	b3ShapeDef shape_def = b3DefaultShapeDef();
	shape_def.baseMaterial.friction = 0.f;
	shape_def.baseMaterial.restitution = 1.f;

	new_id->b3 = b3CreateBody(bt_physics_globals.world_id, &body_def);

	// ignored shape, relative to this phys_body
	// out_ignore = b3CreateCapsuleShape(new_id->b3, &shape_def, &capsule_size);
	return new_id;
}

bt_v3_t bt_physics_get_body_location(bt_physics_body_id_t *id) {
	bt_v3_t pos = {0};
	pos.b3pos = b3Body_GetPosition(id->b3);
	return pos;
}

bt_quat_t bt_physics_get_body_rotation(bt_physics_body_id_t *id) {
	bt_quat_t rot = {0};
	glm_quat_identity(rot.q);	
	rot.b3quat = b3Body_GetRotation(id->b3);
	return rot;
}

void bt_physics_add_impulse_to_body(bt_physics_body_id_t *id, bt_v3_t impulse) {
	b3Body_ApplyLinearImpulseToCenter(id->b3, impulse.b3v3, 0 /* wake */);
}

void bt_physics_impulse_at_location(bt_v3_t location, bt_v3_t impulse, r32 radius, u64 collision_mask) {
	static b3ExplosionDef explosion_def = {0};
	explosion_def = b3DefaultExplosionDef();
	explosion_def.maskBits = collision_mask;
	explosion_def.radius = radius;
	explosion_def.position = location.b3v3;

	b3World_Explode(bt_physics_globals.world_id, &explosion_def);
}

bt_bool bt_physics_can_body_a_see_body_b(bt_physics_body_id_t *a, bt_physics_body_id_t *b) {
	if(a != b) {
		__debugbreak(); // todo
	}
	return bt_false;
}

bt_physics_body_id_t *bt_physics_generate_collision_for_uuid(const bt_int_uuid_t *id) {
	const bt_gfx_import_model_t *import = bt_ufbx_find_import_model_from_id(id);
	const u32 count = bt_ufbx_import_model_mesh_count(import);

	if(count == 0) {
		LOG_YELL("cannot generate collision for uuid. no import model / mesh found");
		return;
	}

	bt_array_t *frame_import_buffer = bt_array_make(count, sizeof(bt_gfx_import_collision_pair_t), BT_ARRAY_BUFFER_TYPE_EDITOR | BT_ARRAY_BUFFER_TYPE_FRAME);
	const u8 *start = bt_array_ptr(frame_import_buffer);

	bt_gfx_import_collision_pair_t *collision_pair_start = start;
	bt_gfx_import_collision_pair_t *collision_pair_walking = collision_pair_start;
	for(u32 i = 0; i < count; ++i) {
		const bt_gfx_import_mesh_t *mesh = bt_ufbx_import_mesh_of_at(import, i);
		const u32 part_count = bt_ufbx_number_of_parts_for(mesh);
		for(u32 j = 0; j < part_count; ++j) {
			const bt_gfx_import_part_t *part = bt_ufbx_import_part_of_at(mesh, j);
			
			bt_gfx_import_collision_pair_t *ptr = collision_pair_walking;
			ptr->tris = bt_ufbx_import_collision_part_triangles(part);
			ptr->vertices = bt_ufbx_import_collision_part_vertices(part);
			++collision_pair_walking;
		}
	}
	
	const u32 filled_count = collision_pair_walking - collision_pair_start;
	if(filled_count == 0) {
		LOG_YELL("found no collision data for id %s", bt_int_uuid_to_string(id));
		return;
	}

	if(filled_count < count) {
		LOG_YELL("found partial collision data for id %s", bt_int_uuid_to_string(id));
		// if this doenst result in crashes, id rather have the log and missing collision
		// than a return false here
	}
	
	u32 success_count = 0;
	b3CompoundMeshDef *mesh_def_start = collision_pair_walking;
	for(u32 i = 0; i < filled_count; ++i) {
		const bt_gfx_import_collision_pair_t *import_pair = &collision_pair_start[i];

		bt_v3_t *verts = bt_array_ptr(import_pair->vertices);
		bt_triangle_t *tris = bt_array_ptr(import_pair->tris);

		const u32 vcount = bt_array_count(import_pair->vertices);
		const u32 tcount = bt_array_count(import_pair->tris);

		// triangle vertices
		b3MeshDef mesh = {
			.vertices = verts,
			.indices = tris,
			.vertexCount = vcount,
			.triangleCount = tcount,
			.weldVertices = true,
			.weldTolerance = 0.002f,
		};

		static b3SurfaceMaterial def_mat = {
			.friction = 0.6f,
			.restitution = 0.15f,
		};

		b3CompoundMeshDef *mesh_def = &mesh_def_start[success_count];
		mesh_def->meshData = b3CreateMesh(&mesh, NULL, 0);
		if(mesh_def->meshData == NULL) {
			bt_directory_t *dir = bt_directory_from_uuid(id, BT_DIRECTORY_SUB_FOLDER_MESH);
			LOG_YELL("failed to generate mesh data from import dir:[%s] idx[%d]", bt_directory_path(dir), i);
			continue;
		}
		mesh_def->transform = b3Transform_identity;
		mesh_def->materials = &def_mat;
		mesh_def->materialCount = 1;
		mesh_def->scale = (b3Vec3) { 1.f, 1.f, 1.f };
		++success_count;
	}

	b3CompoundDef def = { 0 };
	def.capsuleCount = 0;
	def.hullCount = 0;
	def.meshes = mesh_def_start;
	def.meshCount = filled_count;
	def.sphereCount = 0;

	b3CompoundData* compound = b3CreateCompound(&def);

	b3BodyDef bodyDef = b3DefaultBodyDef();
	bodyDef.position = (b3Pos) { 0.f, 0.f, 0.f };
	bt_physics_body_id_t *body_id = bt_array_next(bt_physics_globals.physics_bodies);

	body_id->b3 = b3CreateBody(bt_physics_globals.world_id, &bodyDef);
	b3ShapeDef shapeDef = b3DefaultShapeDef();
	b3CreateCompoundShape(body_id->b3, &shapeDef, compound);

	if(success_count < filled_count) {
		LOG_YELL("filled collision for mesh but its missing some elements. success count for build collision mesh: [%d] and expected amount: [%d]", success_count, filled_count);
	}

	if(b3Body_IsValid(body_id->b3) == false) {
		LOG_PANIC("failed to create physics object for mesh!");
	}

	bt_array_commit(bt_physics_globals.physics_bodies, body_id);
	return body_id;
}

void bt_physics_character_mover_set_velocity(bt_physics_character_mover_t *mover, const bt_v3_t vel) {
	glm_vec3_copy(vel.v3, mover->velocity.v3);
}

void bt_physics_character_mover_set_jump_velocity(bt_physics_character_mover_t *mover, const r32 v) {
	if(mover->jump == bt_false && mover->on_ground == bt_true) {
		mover->velocity.y = v;
		mover->jump = bt_true;
		mover->on_ground = bt_false;
	}
}

void bt_physics_character_mover_set_on_ground(bt_physics_character_mover_t *mover, bt_bool on_ground) {
	mover->on_ground = on_ground;
	if(mover->on_ground && mover->jump) {
		mover->jump = bt_false;
	}
}

const bt_bool bt_physics_character_mover_on_ground(bt_physics_character_mover_t *mover) {
	return mover->on_ground;
}

void bt_physics_character_mover_set_sprint(bt_physics_character_mover_t *mover, bt_bool sprinting) {
	mover->sprint = sprinting;
}

bt_v3_t bt_physics_character_mover_velocity(bt_physics_character_mover_t *mover) {
	static bt_v3_t result = {0};
	glm_vec3_zero(result.v3);
	glm_vec3_copy(mover->velocity.v3, result.v3);
	return result;
}

void bt_physics_character_body_world_space(bt_physics_character_mover_t *mover, bt_v3_t *pos, bt_quat_t *rot) {
	if(b3Body_IsValid(mover->capsule_body->b3)) {
		 pos->b3pos = b3Body_GetPosition(mover->capsule_body->b3);
		 rot->b3quat = b3Body_GetRotation(mover->capsule_body->b3);
	}
}

const bt_physics_character_mover_t *bt_physics_character_mover_init(const bt_int_uuid_t *transform_id, const bt_physics_body_id_t *id, bt_v3_t location, bt_quat_t rotation) {
	bt_physics_character_mover_t *next = bt_array_next(bt_physics_globals.character_movers);

	const bt_ecs_dynamic_transform_instance_t *transform_instance = bt_ecs_dynamic_transform_instance_from_uuid(transform_id);
	if(transform_instance == NULL) {
		LOG_PANIC("trying to initialize a character mover with an invalid transform id. in this case, the transform id is of the dynamic world transform instance in ECS");
		return NULL;
	}

	bt_ecs_dynamic_transform_set_location(next, &location);
	bt_ecs_dynamic_transform_set_rotation(next, &rotation);

	next->capsule = (b3Capsule){(b3Vec3) { 0.0f, -0.5f, 0.0f }, (b3Vec3) { 0.0f, 0.5f, 0.0f }, 0.5f};
	next->plane_count = 0;
	next->total_iterations = 0;
	next->pogo_velocity = 0.0f;
	next->on_ground = bt_false;
	next->sprint = bt_false;
	bt_memset(next->ignore_shape_ids, 0, sizeof(next->ignore_shape_ids));
	next->ignore_count = 0; 

	const bt_world_transform_t *world_transform = bt_ecs_world_transform_from_instance(transform_instance);

	next->transform = transform_instance;
	next->capsule_body = bt_ecs_dynamic_transform_physics_body(transform_instance);
	b3Body_SetTransform(next->capsule_body->b3, location.b3pos, b3Quat_identity);

	bt_array_commit(bt_physics_globals.character_movers, next);
	return next;
}

