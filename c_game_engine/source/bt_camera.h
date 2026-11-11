#if !defined(_BT_CAMERA_H_)
#define _BT_CAMERA_H_

#include "bt_math.h"

#include "bt_camera_shared_types.h"

typedef void bt_camera_t;

// init camera coordinator
// camera coordinator is an utility that allows for saved
// and quick swaping cameras. ideally, this is an editor feature
// but theres nothing to say otherwise
extern const void bt_camera_coordinator_init();

// set world coords for this camera (so it knows forward, up, and right)
extern void bt_camera_set_camera_world_coordinates(bt_v3_t up, bt_v3_t right, bt_v3_t forward);

// get camera position in world space
extern const bt_v3_t bt_camera_pos(bt_camera_t *camera);

// get camera forward direction, as normalized vector
extern const bt_v3_t bt_camera_forward(bt_camera_t *camera);

// get the camera right direction, as a normalized vector
extern const bt_v3_t bt_camera_right(bt_camera_t *camera);

// get the camera up direction, as a normalized vector
extern const bt_v3_t bt_camera_up(bt_camera_t *camera);

// get camera yaw
const r32 bt_camera_yaw(bt_camera_t *camera);

// get camera pitch
const r32 bt_camera_pitch(bt_camera_t *camera);

// get the camera view matrix
extern const bt_mat4_t bt_camera_view(bt_camera_t *camera);

// get the camera view matrix inverted (used for getting world space from screen space)
extern const bt_mat4_t bt_camera_view_inv(bt_camera_t *camera);

// get the camera projection matrix
extern const bt_mat4_t bt_camera_projection(bt_camera_t *camera);

// set camera move speed, this is multiplied by delta time so you can think of "speed" as cm a second
extern void bt_camera_set_move_speed(bt_camera_t *camera, r32 speed);

// set the yaw of the camera
extern void bt_camera_set_yaw(bt_camera_t *camera, r32 y);

// set the pitch of the camera
extern void bt_camera_set_pitch(bt_camera_t *camera, r32 p);

// teleport / move the camera to a new position
extern void bt_camera_teleport(bt_camera_t *camera, bt_v3_t new_position);

// moves the camera in the direction of movement_direction, using camera speed as its delta (speed is multiplied by frame time)
extern void bt_camera_move_along(bt_camera_movement_direction movement_direction);

// gets the current active camera
extern const bt_camera_t *bt_camera_current();

// makes and returns a new camera (does NOT mark it as current)
extern const bt_camera_t *bt_camera_make_new(const char *name);

// sets the argument camera as current
extern void bt_camera_set_current(const bt_camera_t *camera);

// attempts to find camera by name
extern const bt_camera_t *bt_camera_find(const char *name);

// called per frame to update camera(s)
extern void bt_camera_frame(r64 delta);

// get the model matrix from pos. rot. scale
extern void bt_camera_pos_rot_scale_to_mat4(bt_v3_t in_pos, bt_quat_t in_rot, bt_v3_t in_scale, bt_mat4_t *out);

// get the model matrix from transform
extern void bt_camera_transform_to_mat4(bt_world_transform_t *in_transform, bt_mat4_t *out);

#endif

