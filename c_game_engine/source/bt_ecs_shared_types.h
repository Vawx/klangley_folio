#if !defined(_BT_ECS_SHARED_TYPES_H_)
#define _BT_ECS_SHARED_TYPES_H_

#include "bt_physics_shared_types.h"

typedef enum bt_ecs_component_type {
	BT_ECS_COMPONENT_TYPE_NONE,
	BT_ECS_COMPONENT_TYPE_MESH,
	BT_ECS_COMPONENT_TYPE_AUDIO,
	BT_ECS_COMPONENT_TYPE_CHARACTER,

	BT_ECS_COMPONENT_TYPE_COUNT
} bt_ecs_component_type;

typedef enum bt_ecs_component_transform_creation_rules {
	// this is to set this component to "just follow" its entity.
	BT_ECS_COMPONENT_TRANSFORM_CREATION_RULES_NOT_SPECIFIED,
	// default "offset" from entity based transform
	BT_ECS_COMPONENT_TRANSFORM_CREATION_RULES_LOCAL_SPACE, 
	// ignores entity and puts this component at the transform, in world space
	BT_ECS_COMPONENT_TRANSFORM_CREATION_RULES_WORLD_SPACE,
} bt_ecs_component_transform_creation_rules;

typedef enum bt_ecs_component_collision_creation_rules {
	BT_ECS_COMPONENT_COLLISION_CREATION_NO_COLLISION,
	BT_ECS_COMPONENT_COLLISION_CREATION_USE_GEOMETRY,
	BT_ECS_COMPONENT_COLLISION_CREATION_USE_PHYSICS_SHAPE,
	BT_ECS_COMPONENT_COLLISION_CREATION_IS_TRIGGER,
} bt_ecs_component_collision_creation_rules;

typedef void (*bt_ecs_component_trigger_response_func)(bt_physics_ray_hit_info_t *hit_info);													   

typedef struct bt_ecs_component_collision_creation_t {
	bt_ecs_component_collision_creation_rules creation_rules;
	union {
		// physics shape: created by physics system (not an imported mesh)
		struct physics_shape {
			bt_physics_body_type shape_type;
			union {
				struct {
					r32 sphere_rad; // sphere
				};
				struct {
					bt_v3_t box_dim; // box
				};
				struct {
					r32 cap_rad;
					r32 cap_half_height; // capsule / cylinder
				};
			};
		};

		// trigger
		bt_ecs_component_trigger_response_func trigger_response_func;
	};
} bt_ecs_component_collision_creation_t;

typedef struct bt_ecs_component_creation_mesh_t {
	// directory / asset refence 
	const bt_directory_t *ref;

	// how is this component attached or associated to its owning entity
	bt_ecs_component_transform_creation_rules transform_rules;

	// the component transform. used based on the transform rules.
	bt_world_transform_t transform;

	// how to create collision for this mesh
	bt_ecs_component_collision_creation_t collision_creation;
} bt_ecs_component_creation_mesh_t;

typedef struct bt_ecs_component_creation_params_t {
	bt_ecs_component_type type;
	union {
		// mesh creation
		bt_ecs_component_creation_mesh_t mesh;
	};
} bt_ecs_component_creation_params_t;

typedef enum bt_ecs_dynamic_transform_driver_t {
	BT_ECS_DYNAMIC_TRANSFORM_DRIVER_NONE,
	BT_ECS_DYNAMIC_TRANSFORM_DRIVER_PHYSICS,
	BT_ECS_DYNAMIC_TRANSFORM_DRIVER_PHYSICS_KINEMATIC,
	BT_ECS_DYNAMIC_TRANSFORM_DRIVER_PHYSICS_STATIC,
	BT_ECS_DYANMIC_TRANSFORM_DRIVER_PHYSICS_CHARACTER,
	BT_ECS_DYANMIC_TRANSFORM_DRIVER_PHYSICS_PROJECTILE,
} bt_ecs_dynamic_transform_driver_t;

#endif

