
#if !defined(_BT_PHYSICS_H_)
#define _BT_PHYSICS_H_

#include "bt_math.h"

#include "bt_physics_shared_types.h"

typedef void bt_physics_character_mover_t;
typedef void bt_phys_plane_extra_t;

extern bt_bool bt_physics_init(bt_v3_t world_forward, bt_v3_t world_right, bt_v3_t world_up);
extern bt_bool bt_physics_step(r32 dt);

extern void bt_physics_start_recording();
extern void bt_physics_stop_recording();

extern const bt_physics_body_id_t *bt_physics_push_shape(bt_physics_body_type shape, bt_physics_body_state state, u8 *outer);
extern const bt_physics_body_id_t *bt_physics_push_joint(const bt_physics_body_id_t *a, const bt_physics_body_id_t *b, bt_physics_joint_type type);
extern const bt_physics_body_id_t *bt_physics_push_collision_triangles(bt_array_t *verts, bt_array_t *triangles);
extern const bt_physics_body_id_t *bt_physics_push_character(const bt_world_transform_t *starting_transform);

extern bt_bool bt_physics_can_body_a_see_body_b(bt_physics_body_id_t *a, bt_physics_body_id_t *b);

extern bt_v3_t bt_physics_get_body_location(bt_physics_body_id_t *id);
extern bt_quat_t bt_physics_get_body_rotation(bt_physics_body_id_t *id);

extern void bt_physics_add_impulse_to_body(bt_physics_body_id_t *id, bt_v3_t impulse);
extern void bt_physics_impulse_at_location(bt_v3_t location, bt_v3_t impulse, r32 radius, u64 collision_mask);

extern bt_physics_body_id_t *bt_physics_generate_collision_for_uuid(const bt_int_uuid_t *id);

extern void bt_physics_character_mover_solve_move(const bt_physics_character_move_state_t *move_state, bt_physics_character_mover_t *in_character_mover);

extern void bt_physics_character_mover_set_velocity(bt_physics_character_mover_t *mover, const bt_v3_t vel);
extern void bt_physics_character_mover_set_jump_velocity(bt_physics_character_mover_t *mover, const r32 v);
extern void bt_physics_character_mover_set_on_ground(bt_physics_character_mover_t *mover, bt_bool on_ground);
extern const bt_bool bt_physics_character_mover_on_ground(bt_physics_character_mover_t *mover);
extern void bt_physics_character_mover_set_sprint(bt_physics_character_mover_t *mover, bt_bool sprinting);
extern bt_v3_t bt_physics_character_mover_velocity(bt_physics_character_mover_t *mover);
extern bt_v3_t bt_physics_character_mover_velocity(bt_physics_character_mover_t *mover);
extern void bt_physics_character_body_world_space(bt_physics_character_mover_t *mover, bt_v3_t *pos, bt_quat_t *rot);

extern bt_physics_character_mover_t *bt_physics_character_mover_init(const bt_int_uuid_t *transform_id, const bt_physics_body_id_t *id, bt_v3_t location, bt_quat_t rotation);

#endif



