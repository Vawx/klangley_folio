#if !defined(_BT_ECS_H_)
#define _BT_ECS_H_

#include "bt_math.h"
#include "bt_array.h"
#include "bt_directory.h"

#include "bt_ecs_shared_types.h"

typedef void bt_ecs_entity_t;
typedef void bt_ecs_component_t;
typedef void bt_ecs_dynamic_transform_instance_t;

// general app interface
extern bt_bool bt_ecs_init();
extern void bt_ecs_frame(r64 delta);
extern void bt_ecs_shutdown();

// get an empty entity
extern bt_ecs_entity_t *bt_esc_entity_create();

// push component to entity, of params type and rules
extern bt_bool_t bt_ecs_component_push(bt_ecs_entity_t *entity, bt_ecs_component_creation_params_t *params);

// get all of the components on entity, of component type
// this memory is _temporary_. it will not last more than a frame
extern bt_bool bt_ecs_entity_find_component(bt_ecs_entity_t *entity, bt_ecs_component_type comp_type, bt_array_t *out_comp_arr);

// returns the current world transform for component
extern const bt_world_transform_t *bt_ecs_component_world_transform(bt_ecs_component_t *comp);

// returns current world transform for entity.
extern const bt_world_transform_t *bt_ecs_entity_world_transform(bt_ecs_entity_t *ent);

// gets the world positional transform baseed on the dynamic transform instance
extern const bt_world_transform_t *bt_ecs_world_transform_from_instance(const bt_ecs_dynamic_transform_instance_t *dynamic_transform);

// sets dyanmic transform instance position, in world space (CM)
extern void bt_ecs_dynamic_transform_set_location(bt_ecs_dynamic_transform_instance_t *transform, bt_v3_t *loc);

// sets dyanmic transform instance scale, in world space (CM)
extern void bt_ecs_dynamic_transform_set_scale(bt_ecs_dynamic_transform_instance_t *transform, bt_v3_t *scale);

// sets dyanmic transform instance rotation, in world space (quat - x,y,z,w)
extern void bt_ecs_dynamic_transform_set_rotation(bt_ecs_dynamic_transform_instance_t *transform, bt_quat_t *rot);

// sets dynamic transform instance velocity, in world space (meters/s)
extern void bt_ecs_dynamic_transform_set_velocity(bt_ecs_dynamic_transform_instance_t *transform, bt_v3_t *velocity);

// this generates a physics body based on the dynamic transform driver
const bt_ecs_dynamic_transform_instance_t *bt_ecs_dynamic_transform_generate_physics_body(const bt_int_uuid_t *id, bt_ecs_dynamic_transform_driver_t driver, const bt_world_transform_t *world_transform);

// set the coordinate space to be used for the dynamic transform instance
extern void bt_ecs_dynamic_transform_set_coord_space(bt_ecs_dynamic_transform_instance_t *transform, bt_world_transform_coordinate_space coord_space);

// set the uuid for the dynamic transform instance (this probabably shouldnt be exposed here as an extern but this is one of those awkward "core" dependancy things).
extern void bt_ecs_dynamic_transform_set_uuid(bt_ecs_dynamic_transform_instance_t *transform, const bt_int_uuid_t *id);

// gets the physics body for the dynamic transform instance
extern const bt_physics_body_id_t *bt_ecs_dynamic_transform_physics_body(bt_ecs_dynamic_transform_instance_t *instance);

// returns the dynamic transform instance from uuid, if possible. NULL if otherwise
extern bt_ecs_dynamic_transform_instance_t *bt_ecs_dynamic_transform_instance_from_uuid(const bt_int_uuid_t *id);

// callback from external systems (ecs) to call that a phys body of a driver type at world transform has been updated.
extern void bt_ecs_dynamic_transform_physics_driven_callback(const bt_physics_body_id_t *phys_body_id, const bt_world_transform_t *transform, bt_ecs_dynamic_transform_driver_t driver_type);

#endif


