
#include "bt_math.h"
#include "bt_array.h"
#include "bt_assert.h"
#include "bt_camera_shared_types.h"

typedef struct bt_camera_t {
	bt_mat4_t view; // current "look_at" view. 
	bt_mat4_t view_inv; // view, inverted
	bt_mat4_t projection; // current "projection matrix" for our camera and near/far depth clips
	bt_v3_t pos; // unconverted world space. this shares the same value as what physics uses for world pos, rot, scale
	bt_v3_t forward; // normalized direction this viewpoint is facing, in world space. this negative is the backward direction
	bt_v3_t right; // normalized direction that is the right angle to forward. this negative is the left direction
	bt_v3_t up; // normalized direction that is facing up from the camera direction;
	r32 yaw; // this is the "whole" value the camera is facing on the yaw plane. this is not goverened or restricted, just converted to radians
	r32 pitch; // this is the "whole" value the camera is facing on the pitch plane. this is not govered or restricted, just converted to radians
	r32 distance; // this is an arbitrary "look ahead" distance that is used when figuring out a direction to look.

	r32 movement_speed;
	const char *name;
} bt_camera_t;

#define BT_CAMERA_MAX_COUNT 16
typedef struct bt_camera_coordinator_t {
	bt_camera_t cameras[BT_CAMERA_MAX_COUNT];
	u8 cameras_idx;
	u8 active_camera;

	bt_v3_t world_up;
	bt_v3_t world_right;
	bt_v3_t world_forward;
	bt_bool waiting_for_world_coordinates;

} bt_camera_coordinator_t;

static bt_camera_coordinator_t bt_camera;

// takes in a world transform in v3, quat, scale and makes a mat4 "model" matrix from it
static void bt_camera_internal_mat4_transform(vec3 in_pos, quat in_rot, vec3 in_scale, mat4 out) {
	vec3 pos_cm;
	glm_vec3_copy(in_pos, pos_cm);

	vec3 rot = { in_rot[0], in_rot[1], in_rot[2] };

	mat4 model_translate;
	glm_mat4_identity(model_translate);
	glm_translate_to(model_translate, pos_cm, model_translate);

	mat4 model_rotate;
	glm_mat4_identity(model_rotate);
	glm_quat_mat4(in_rot, model_rotate);

	mat4 model_scale;
	glm_mat4_identity(model_scale);
	glm_scale_to(model_scale, in_scale, model_scale);

	mat4 tr;
	glm_mat4_mul(model_translate, model_rotate, tr);
	glm_mat4_mul(tr, model_scale, out);
}

static void bt_update_current_camera() {
	bt_camera_t *current = &bt_camera.cameras[bt_camera.active_camera];

	bt_mat4_t transform = {0};
	glm_mat4_identity(transform.m);

	r32 len = glm_vec3_norm(current->forward.v3);
	bt_quat_t rot = {0};
	glm_quatv(rot.q, len, current->forward.v3);

	bt_v3_t scale = {0};
	scale.x = 1.f;
	scale.y = 1.f;
	scale.z = 1.f;

	bt_camera_internal_mat4_transform(current->pos.v3, rot.q, scale.v3, transform.m);
}

static void bt_update_render_data(bt_camera_t *camera) {
	camera->forward.x = cos(glm_rad(camera->yaw)) * cos(glm_rad(camera->pitch));
	camera->forward.y = sin(glm_rad(camera->pitch));
	camera->forward.z = sin(glm_rad(camera->yaw)) * cos(glm_rad(camera->pitch));
	glm_normalize(camera->forward.v3);

	glm_vec3_cross(camera->forward.v3, (vec3) { 0.f, 1.f, 0.f }, camera->right.v3);
	glm_normalize(camera->right.v3);

	glm_vec3_cross(camera->right.v3, camera->forward.v3, camera->up.v3);
	glm_normalize(camera->up.v3);

	vec3 camera_dir_offset = { 0 };
	vec3 camera_target = { 0 };
	glm_vec3_scale(camera->forward.v3, camera->distance, camera_dir_offset);

	glm_vec3_copy(camera->pos.v3, camera_target);
	glm_vec3_add(camera_target, camera_dir_offset, camera_target);

	glm_lookat(camera->pos.v3, camera_target, camera->up.v3, camera->view.m);

	// keep the view inverted
	glm_mat4_inv(camera->view.m, camera->view_inv.m);

	r32 fov = glm_rad(70.f);
	r32 aspect = (r32)sapp_width() / (r32)sapp_height();

	glm_perspective(fov, aspect, 0.01, 1000.f, camera->projection.m); // 1cm to 1000m (1 km) view range 
}

static void bt_camera_internal_frame(const r64 delta) {
	bt_update_current_camera();
	bt_update_render_data(&bt_camera.cameras[bt_camera.active_camera]);
}

void bt_pos_rot_scale_to_mat4(bt_v3_t in_pos, bt_quat_t in_rot, bt_v3_t in_scale, bt_mat4_t *out) {
	vec3 pos_cm;
	glm_vec3_copy(in_pos.v3, pos_cm);

	mat4 model_translate;
	glm_mat4_identity(model_translate);
	glm_translate_to(model_translate, pos_cm, model_translate);

	mat4 model_rotate;
	glm_mat4_identity(model_rotate);
	glm_quat_mat4(in_rot.q, model_rotate);

	mat4 model_scale;
	glm_mat4_identity(model_scale);
	glm_scale_to(model_scale, in_scale.v3, model_scale);

	mat4 tr;
	glm_mat4_mul(model_translate, model_rotate, tr);
	glm_mat4_mul(tr, model_scale, out);
}

void bt_camera_transform_to_mat4(bt_world_transform_t *in_transform, bt_mat4_t *out) {
	bt_pos_rot_scale_to_mat4(in_transform->p, in_transform->r, in_transform->s, out);
}

const void bt_camera_coordinator_init() {
	if(bt_camera.waiting_for_world_coordinates == bt_false) {
		glm_vec3_zero(bt_camera.world_up.v3);
		glm_vec3_zero(bt_camera.world_right.v3);
		glm_vec3_zero(bt_camera.world_forward.v3);
		bt_camera.waiting_for_world_coordinates = bt_true;

		// init cameras with some default values for movement and rendering
		for(u32 i = 0; i < BT_CAMERA_MAX_COUNT; ++i) {
			bt_camera.cameras[i].distance = 1024.f;
			bt_camera.cameras[i].movement_speed = 5.f;
			bt_camera.cameras[i].name = NULL;
		}

		bt_camera.active_camera = 0;
		bt_camera.cameras[bt_camera.cameras_idx].name = "default_camera";
		++bt_camera.cameras_idx;
	}
}

void bt_camera_set_camera_world_coordinates(bt_v3_t up, bt_v3_t right, bt_v3_t forward) {
	if(bt_camera.waiting_for_world_coordinates == bt_true) {
		glm_vec3_copy(up.v3, bt_camera.world_up.v3);
		glm_vec3_copy(right.v3, bt_camera.world_right.v3);
		glm_vec3_copy(forward.v3, bt_camera.world_forward.v3);
		bt_camera.waiting_for_world_coordinates = bt_false;
		return;
	}
	LOG_YELL("trying to initialize camera world coordinates but the camera system has not been initialized. call bt_camera_coordinator_init() first.");
}

const bt_v3_t bt_camera_pos(bt_camera_t *camera) {
	bt_v3_t result = {0};
	glm_vec3_copy(camera->pos.v3, result.v3);
	return result;
}

const r32 bt_camera_yaw(bt_camera_t *camera) {
	return camera->yaw;
}

const r32 bt_camera_pitch(bt_camera_t *camera) {
	return camera->pitch;
}

const bt_v3_t bt_camera_forward(bt_camera_t *camera) {
	bt_v3_t result = {0};
	glm_vec3_copy(camera->forward.v3, result.v3);
	return result;
}

const bt_v3_t bt_camera_right(bt_camera_t *camera) {
	bt_v3_t result = {0};
	glm_vec3_copy(camera->right.v3, result.v3);
	return result;
}

const bt_v3_t bt_camera_up(bt_camera_t *camera) {
	bt_v3_t result = {0};
	glm_vec3_copy(camera->up.v3, result.v3);
	return result;
}

const bt_mat4_t bt_camera_view(bt_camera_t *camera) {
	bt_mat4_t result = {0};
	glm_mat4_copy(camera->view.m, result.m);
	return result;
}

const bt_mat4_t bt_camera_view_inv(bt_camera_t *camera) {
	bt_mat4_t result = {0};
	glm_mat4_copy(camera->view_inv.m, result.m);
	return result;
}

const bt_mat4_t bt_camera_projection(bt_camera_t *camera) {
	bt_mat4_t result = {0};
	glm_mat4_copy(camera->projection.m, result.m);
	return result;
}

void bt_camera_set_move_speed(bt_camera_t *camera, r32 speed) {
	if(speed < 0.f) {
		LOG_YELL("invalid speed %.2f for camera!", speed);
		return;
	}
	if(camera && camera->movement_speed != speed) {
		camera->movement_speed = speed;
	}
}

static void bt_camera_set_target(bt_camera_t *camera, bt_v3_t target) {
	bt_v3_t cam_pos = {0};
	glm_vec3_copy(camera->pos.v3, cam_pos.v3);
	bt_v3_t dir = {0};
	glm_vec3_sub(target.v3, cam_pos.v3, dir.v3);
	glm_vec3_normalize(dir.v3);

	glm_vec3_copy(dir.v3, camera->forward.v3);

	// todo, this needs to store the new yaw and pitch of the found forward in the camera
	__debugbreak();
}

void bt_camera_set_yaw(bt_camera_t *camera, r32 y) {
	camera->yaw = y;
}

void bt_camera_set_pitch(bt_camera_t *camera, r32 p) {
	camera->pitch = p;
}

void bt_camera_teleport(bt_camera_t *camera, bt_v3_t new_position) {
	glm_vec3_copy(new_position.v3, camera->pos.v3);
}

void bt_camera_move_along(bt_camera_movement_direction movement_direction) {
	__debugbreak(); // implement
}

const bt_camera_t *bt_camera_current() {
	return &bt_camera.cameras[bt_camera.active_camera];
}

const bt_camera_t *bt_camera_make_new(const char *name) {
	if(bt_camera.cameras_idx >= BT_CAMERA_MAX_COUNT) {
		LOG_PANIC("out of cameras");
		return NULL;
	}

	bt_camera_t *camera = &bt_camera.cameras[bt_camera.cameras_idx];
	camera->name = name;
	++bt_camera.cameras_idx;
	return camera;
}

const bt_camera_t *bt_camera_find(const char *name, s32 *out_idx) {
	*out_idx = -1;
	for(u32 i = 0; i < bt_camera.cameras_idx; ++i) {
		if(bt_strcmp(name, bt_camera.cameras[i].name) == bt_true) {
			*out_idx = i;
			return &bt_camera.cameras[i];
		}
	}
	return NULL;
}

void bt_camera_set_current(const bt_camera_t *camera) {
	s32 found_idx = 0;
	const bt_camera_t *found_camera = bt_camera_find(camera->name, &found_idx);
	if(found_camera == NULL || found_idx == -1) {
		LOG_YELL("failed to set camera %s as current", camera->name);
		return;
	}
	bt_camera.active_camera = found_idx;
}

void bt_camera_frame(r64 delta) {
	bt_camera_internal_frame(delta);
}

