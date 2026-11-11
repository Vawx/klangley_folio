#include "bt_math.h"
#include "bt_array.h"
#include "bt_assert.h"
#include "bt_physics.h"
#include "bt_directory.h"

#include "bt_ecs_shared_types.h"

#define BT_ESC_ENTITY_COUNT_MAX           kilobytes(2) // 2048: total allocated entities
#define BT_ECS_COMPONENT_COUNT_MAX        kilobytes(6) // 6144: total allocated components (there is an assumption here that not all entities will have full components "BT_ECS_COMPONENTS_PER_ENTITY_MAX")
#define BT_ECS_COMPONENTS_PER_ENTITY_MAX  12 // max number of components each entity can have

#define BT_ESC_TRANSFORM_INSTANCE_MAX     BT_ESC_ENTITY_COUNT_MAX * 4

typedef struct bt_ecs_component_mesh_t {
	// holds directory ref to loaded / gpu bound asset
	bt_directory_t *ref;
} bt_ecs_component_mesh_t;

typedef struct bt_ecs_component_t {
	bt_ecs_component_type type;
	union {
		bt_ecs_component_mesh_t mesh;
	};

	// local offset from entity
	// if world_transform coord space is not specified, this component follows parent transform
	bt_world_transform_t offset; 

	// by default this is the entities transform this component is associated with
	// not by default. could be a physics object
	bt_world_transform_t *parent_transform;
} bt_ecs_component_t;

typedef struct bt_ecs_entity_t {
	// world position, rotation, and scale of entity
	bt_world_transform_t world_transform; 

	// this entities component list. variable amounts up to BT_ECS_COMPONENTS_PER_ENTITY_MAX
	// in regards to architecture: the components pointer is from the globals main "components" array
	// 
	bt_ecs_component_t *components;
	u8 components_count;
} bt_ecs_entity_t;

// the phrasing "dynamic" here doesnt mean in the sense of physics
// it means that this struct is dynamic in its use

typedef struct bt_ecs_dynamic_transform_t bt_ecs_dynamic_transform_t;
typedef void (*bt_ecs_dynamic_transform_callback_func)(bt_ecs_dynamic_transform_t *transform, bt_physics_body_id_t *phys_body);
struct bt_ecs_dynamic_transform_t {
	const bt_int_uuid_t *id;

	// the idea of this is lost a bit.
	// currently, its probably only nice for debugging, as its called
	// every render frame. not something to rely on, unless updated __todo__ so
	bt_ecs_dynamic_transform_callback_func func;
};

// because meshes can have many instances, this is a instance
// of one of those meshes (referenced by uuid/directory).
typedef struct bt_ecs_dynamic_transform_instance_t {
	// positional data for this instance
	// coord space determins local / world
	union {
		struct {
			bt_v3_t p;
			bt_quat_t r;
			bt_v3_t s;
			bt_world_transform_coordinate_space coord_space;
		};
		bt_world_transform_t t;
	};

	// origin directory
	const bt_int_uuid_t *id;

	// instance id for origin directory (idx of the number of used instances/copies of an asset)
	const u16 id_instance_ref;

	// this transform instance parent
	bt_ecs_dynamic_transform_t *dynamic_transform_parent;

	// this is the phys body ref (can be static, kinematic, dynamic, character, projectile, etc)
	const bt_physics_body_id_t *phys_body;

	// which type of physics body is this moving as?
	const bt_ecs_dynamic_transform_driver_t movement_type;
} bt_ecs_dynamic_transform_instance_t;

typedef struct bt_ecs_globals_t {
	bt_array_t *entities;                    // bt_ecs_entity_t
	bt_array_t *components;                  // bt_ecs_component_t
	bt_array_t *dynamic_transforms;          // bt_ecs_dynamic_transform_t
	bt_array_t *dynamic_transform_instances; // bt_ecs_dynamic_transform_instance_t
} bt_ecs_globals_t;

static bt_ecs_globals_t bt_ecs_globals;

bt_bool bt_ecs_init() {
	bt_ecs_globals.components = bt_array_make(BT_ECS_COMPONENT_COUNT_MAX, sizeof(bt_ecs_component_t), BT_ARRAY_BUFFER_TYPE_GAME);
	bt_ecs_globals.entities = bt_array_make(BT_ESC_ENTITY_COUNT_MAX, sizeof(bt_ecs_entity_t), BT_ARRAY_BUFFER_TYPE_GAME);

	// maybe this runs out in scenes of over 2048 total mesh objects
	// if seeing this, probably change 2048 to something bigger.
	bt_ecs_globals.dynamic_transforms = bt_array_make(BT_ESC_ENTITY_COUNT_MAX, sizeof(bt_ecs_dynamic_transform_t), BT_ARRAY_BUFFER_TYPE_GAME);

	// this is 4x the count of the dynamic transforms, leaning towards 4x instances per transform which is a _WILD GUESS_
	bt_ecs_globals.dynamic_transform_instances = bt_array_make(BT_ESC_TRANSFORM_INSTANCE_MAX, sizeof(bt_ecs_dynamic_transform_instance_t), BT_ARRAY_BUFFER_TYPE_GAME);

	if(bt_array_is_valid(bt_ecs_globals.components) == bt_false ||
	   bt_array_is_valid(bt_ecs_globals.entities) == bt_false ||
	   bt_array_is_valid(bt_ecs_globals.dynamic_transforms) == bt_false ||
	   bt_array_is_valid(bt_ecs_globals.dynamic_transform_instances) == bt_false) {
		LOG_PANIC("failed to initialize entities and/or components and/or dynamic transforms and/or dynamic transform instances!");
	}
	return bt_true;
}

void bt_ecs_dynamic_transform_set_location(bt_ecs_dynamic_transform_instance_t *transform, bt_v3_t *loc) {
	glm_vec3_copy(loc->v3, transform->p.v3);
}

void bt_ecs_dynamic_transform_set_scale(bt_ecs_dynamic_transform_instance_t *transform, bt_v3_t *scale) {
	glm_vec3_copy(scale->v3, transform->s.v3);
}

void bt_ecs_dynamic_transform_set_rotation(bt_ecs_dynamic_transform_instance_t *transform, bt_quat_t *rot) {
	glm_quat_copy(rot->q, transform->r.q);
}

static void bt_ecs_dynamic_transform_internal_physics_driven_callback(const bt_physics_body_id_t *phys_body_id, const bt_world_transform_t *transform) {

}

static void bt_ecs_dynamic_transform_internal_kinematic_driven_callback(const bt_physics_body_id_t *phys_body_id, const bt_world_transform_t *transform) {

}

static void bt_ecs_dynamic_transform_internal_character_driven_callback(const bt_physics_body_id_t *phys_body_id, const bt_world_transform_t *transform) {
}

void bt_ecs_dynamic_transform_physics_driven_callback(const bt_physics_body_id_t *phys_body_id, const bt_world_transform_t *transform, bt_ecs_dynamic_transform_driver_t driver_type) {
	switch(driver_type) {
		case BT_ECS_DYNAMIC_TRANSFORM_DRIVER_PHYSICS: {
			bt_ecs_dynamic_transform_internal_physics_driven_callback(phys_body_id, transform);
		} break;
		case BT_ECS_DYNAMIC_TRANSFORM_DRIVER_PHYSICS_KINEMATIC: {
			bt_ecs_dynamic_transform_internal_kinematic_driven_callback(phys_body_id, transform);
		} break;
		case BT_ECS_DYNAMIC_TRANSFORM_DRIVER_PHYSICS_STATIC: {
			// not sure of this use. this is going to be called on static "update"
		} break;
		case BT_ECS_DYANMIC_TRANSFORM_DRIVER_PHYSICS_CHARACTER: {
			bt_ecs_dynamic_transform_internal_character_driven_callback(phys_body_id, transform);
		} break;
	}
}

void bt_ecs_frame(r64 delta) {
	u16 instances_count = bt_array_count(bt_ecs_globals.dynamic_transform_instances);
	for(u32 i = 0; i < instances_count; ++i) {
		const bt_ecs_dynamic_transform_instance_t *inst = bt_array_at(bt_ecs_globals.dynamic_transform_instances, i);
		if(inst->phys_body == NULL) {
			continue;
		}
		
		const bt_physics_body_id_t *id = inst->phys_body;
		bt_world_transform_t transform = {0};
		if(b3Body_IsValid(id->b3) == false) {
			LOG_TELL("invalid physics body in physics_bodies list idx:[%d]", i);
			continue;
		}

		const b3BodyType body_type = b3Body_GetType(id->b3);

		bt_ecs_dynamic_transform_driver_t movement_type = {0};
		movement_type = inst->movement_type;
		switch(movement_type) {
			case BT_ECS_DYNAMIC_TRANSFORM_DRIVER_PHYSICS_STATIC: {
				if(body_type != b3_staticBody) {
					LOG_YELL("a non static mesh is flagged as static when trying to update its movement.");
				} else {
					bt_ecs_dynamic_transform_physics_driven_callback(id, &transform, BT_ECS_DYNAMIC_TRANSFORM_DRIVER_PHYSICS_STATIC);			
				}
				// no need to update anything on the static movement here
				// if static meshes do move, its from "editor" and will be handled there
				continue;
			};
			case BT_ECS_DYNAMIC_TRANSFORM_DRIVER_PHYSICS_KINEMATIC: {
				if(body_type != b3_kinematicBody) {
					LOG_YELL("a non kinematic mesh is flagged as kinematic when trying to update its movement.");
				} else {
					bt_ecs_dynamic_transform_physics_driven_callback(id, &transform, BT_ECS_DYNAMIC_TRANSFORM_DRIVER_PHYSICS_KINEMATIC);			
				}
			} break;
			case BT_ECS_DYNAMIC_TRANSFORM_DRIVER_PHYSICS: {
				if(body_type != b3_dynamicBody) {
					LOG_YELL("a non dyanmic mesh is flagged as dynamic when trying to update its movement.");
				} else {
					bt_ecs_dynamic_transform_physics_driven_callback(id, &transform, BT_ECS_DYNAMIC_TRANSFORM_DRIVER_PHYSICS);			
				}
			} break;
			case BT_ECS_DYANMIC_TRANSFORM_DRIVER_PHYSICS_CHARACTER: {
				if(body_type != b3_kinematicBody) {
					// characters are driven with "movers", which are kinematic shapes moving/adjusting through the world
					LOG_PANIC("a character is trying to update its movement but its body is not of a kinematic body.");
				} else {
					bt_ecs_dynamic_transform_physics_driven_callback(id, &transform, BT_ECS_DYANMIC_TRANSFORM_DRIVER_PHYSICS_CHARACTER);			
				}
				// character movement is updated elsewhere (look at bt_physics.c)
				continue;
			};
			case BT_ECS_DYANMIC_TRANSFORM_DRIVER_PHYSICS_PROJECTILE: {
				// todo
				LOG_PANIC("projectile movement not implemented");
			} break;
		}

		// this will update kinematic and dynamic physics objects
		// so their world transforms know of their updated
		// physics positions and rotations
		transform.p.b3v3 = b3Body_GetPosition(id->b3);
		transform.r.b3quat = b3Body_GetRotation(id->b3);
		glm_vec3_one(transform.s.v3);
				
		bt_ecs_dynamic_transform_set_location(inst, &transform.p);
		bt_ecs_dynamic_transform_set_rotation(inst, &transform.r);
	}
}

void bt_ecs_shutdown() {
	LOG_TELL("ecs shutting down");
}

static bt_ecs_dynamic_transform_instance_t *bt_ecs_dynamic_transform(const bt_int_uuid_t *id, bt_ecs_dynamic_transform_driver_t driver, const bt_world_transform_t *transform) {
	bt_bool result = bt_ecs_dynamic_transform_push(id, driver, transform);
	if(result == bt_true) {
		const bt_ecs_dynamic_transform_instance_t *last = bt_array_last(bt_ecs_globals.dynamic_transform_instances);
		return last;
	}
	return NULL;
}

const bt_ecs_dynamic_transform_instance_t *bt_ecs_dynamic_transform_generate_physics_body(const bt_int_uuid_t *id, bt_ecs_dynamic_transform_driver_t driver, const bt_world_transform_t *world_transform) {
	bt_ecs_dynamic_transform_instance_t *transform = bt_ecs_dynamic_transform(id, driver, world_transform);
	if(transform == NULL) {
		LOG_PANIC("failed to allocate transform for phys body");
		return;
	}
	
	if(driver == BT_ECS_DYNAMIC_TRANSFORM_DRIVER_PHYSICS_STATIC || driver == BT_ECS_DYNAMIC_TRANSFORM_DRIVER_PHYSICS_KINEMATIC) {
		transform->phys_body = bt_physics_generate_collision_for_uuid(transform->id);	
	} else if(driver == BT_ECS_DYNAMIC_TRANSFORM_DRIVER_PHYSICS) {
		// todo: not all shapes are spheres

		transform->phys_body = bt_physics_push_shape(BT_PHYSICS_BODY_TYPE_SPHERE, BT_PHYSICS_BODY_STATE_DYNAMIC, id);
		if(b3Body_IsValid(transform->phys_body->b3) == false) {
			LOG_YELL("failed to create physics shape as collision");
			return NULL;
		}
	} else if(driver == BT_ECS_DYANMIC_TRANSFORM_DRIVER_PHYSICS_CHARACTER) {
		b3ShapeId out_ignore = {0};
		transform->phys_body = bt_physics_push_character(world_transform);
	} else if(driver == BT_ECS_DYNAMIC_TRANSFORM_DRIVER_NONE) {
		LOG_TELL("getting dynamic transform for animated mesh");
	}
	return transform;
}

void bt_ecs_dynamic_transform_set_velocity(bt_ecs_dynamic_transform_instance_t *transform, bt_v3_t *velocity) {
	if(b3Body_IsValid(transform->phys_body->b3) == true) {
		b3Body_ApplyLinearImpulseToCenter(transform->phys_body->b3, velocity->b3v3, true);
	}
}

void bt_ecs_dynamic_transform_set_uuid(bt_ecs_dynamic_transform_instance_t *transform, const bt_int_uuid_t *id) {
	if(bt_int_uuid_is_valid(transform->id) == bt_true) {
		LOG_YELL("trying to set dynamic transform uuid but its already set");
		return;
	}

	if(bt_int_uuid_is_valid(id) == bt_true) {
		transform->id = id;
	}
}

const bt_physics_body_id_t *bt_ecs_dynamic_transform_physics_body(const bt_ecs_dynamic_transform_instance_t *instance) {
	if(b3Body_IsValid(instance->phys_body->b3) == true) {
		return instance->phys_body;
	}
	return  NULL;
}

void bt_ecs_dynamic_transform_set_coord_space(bt_ecs_dynamic_transform_instance_t *transform, bt_world_transform_coordinate_space coord_space) {
	transform->coord_space = coord_space;
}

bt_ecs_entity_t *bt_esc_entity_create() {
	bt_ecs_entity_t *result = bt_array_next(bt_ecs_globals.entities);
	result->components = (bt_ecs_component_t *)bt_array_next(bt_ecs_globals.components);
	if(bt_array_move_walking_count(bt_ecs_globals.components, BT_ECS_COMPONENTS_PER_ENTITY_MAX) == bt_false) {
		LOG_PANIC("cannot initialize entity with components!");
		return NULL;
	}

	bt_array_move_walking_count(bt_ecs_globals.components, BT_ECS_COMPONENTS_PER_ENTITY_MAX);
	result->components_count = 0;
	return result;
}

static bt_ecs_dynamic_transform_instance_t *bt_ecs_dynamic_transform_instance_push(const bt_ecs_dynamic_transform_t *dt, const bt_world_transform_t *transform, bt_ecs_dynamic_transform_driver_t driver) {
	bt_ecs_dynamic_transform_instance_t *dti = bt_array_next(bt_ecs_globals.dynamic_transform_instances);
	if(dti != NULL) {
		dti->id = dt->id;

		// update dti instance ref index value (the id of this dynamic instance, relative to the dynamic_transform parent)
		u16 *id_instance_ref_ptr = &dti->id_instance_ref;
		const u16 current_count = bt_int_uuid_instance_count(dti->id);
		bt_memcpy(id_instance_ref_ptr, &current_count, sizeof(u16));

		// increment the instance count of the uuid
		bt_int_uuid_increment_instance_count(dti->id);

		// coordinate space (world or local)
		dti->coord_space = transform->coord_space;

		// null init the phys body (if it is made, its after this)
		dti->phys_body = NULL;

		//what is driving this dynamic transform
		bt_ecs_dynamic_transform_driver_t *movement_type_ptr = &dti->movement_type;
		*movement_type_ptr = driver;

		glm_vec3_copy(transform->p.v3, dti->p.v3);
		glm_vec3_copy(transform->s.v3, dti->s.v3);
		glm_quat_copy(transform->r.q, dti->r.q);

		// set parent dynamic transform 
		dti->dynamic_transform_parent = dt;

		bt_array_commit(bt_ecs_globals.dynamic_transform_instances, dti);
	}
	return dti;
}

static bt_bool bt_ecs_dynamic_transform_push(const bt_int_uuid_t *id, bt_ecs_dynamic_transform_driver_t driver, const bt_world_transform_t *transform) {
	// see if the uuid matches any currently loaded dynamic_transforms
	const u32 dynamic_transform_count = bt_array_count(bt_ecs_globals.dynamic_transforms);
	for(u32 i = 0; i < dynamic_transform_count; ++i) {
		bt_ecs_dynamic_transform_t *dt = bt_array_at(bt_ecs_globals.dynamic_transforms, i);
		if(bt_int_uuid_is_equal(id, dt->id) == bt_true) {
			bt_ecs_dynamic_transform_instance_t *dti = bt_ecs_dynamic_transform_instance_push(dt, transform, driver);
			return dti != NULL;
		}
	}

	// couldnt find an existing dynamic_transform to add an instance to
	// get one and fill it out here
	
	// get next transform in array
	bt_ecs_dynamic_transform_t *dt = (bt_ecs_dynamic_transform_t *)bt_array_next(bt_ecs_globals.dynamic_transforms);

	// set its id
	dt->id = id;

	// NOTE: i dont know if there is an actual difference between kinematic
	// and dynamic movement, in regards to how b3 treats the values.
	// im guessing it doesnt and the seperation of PHYSICS and KINEMATIC isnt needed.
	// as velocity is velocity
	switch(driver) {
		case BT_ECS_DYNAMIC_TRANSFORM_DRIVER_PHYSICS: {
			// call to physics driven
			dt->func = bt_ecs_dynamic_transform_internal_physics_driven_callback;

			bt_array_commit(bt_ecs_globals.dynamic_transforms, dt);
		} break;
		case BT_ECS_DYNAMIC_TRANSFORM_DRIVER_PHYSICS_KINEMATIC: {
			// call to physics but kinematic driven		
			dt->func = bt_ecs_dynamic_transform_internal_kinematic_driven_callback;

			bt_array_commit(bt_ecs_globals.dynamic_transforms, dt);
		} break;
		case BT_ECS_DYNAMIC_TRANSFORM_DRIVER_PHYSICS_STATIC: {
			// this is a static transform. it doesnt need a callback
			// at this point, "dt" is just a bt_world_transform_t, which will be
			// _most_ of the entities in the scene/level.
			dt->func = NULL;

			bt_array_commit(bt_ecs_globals.dynamic_transforms, dt);
		} break;
		case BT_ECS_DYANMIC_TRANSFORM_DRIVER_PHYSICS_CHARACTER: {
			// call to character driven
			dt->func = bt_ecs_dynamic_transform_internal_character_driven_callback;
			bt_array_commit(bt_ecs_globals.dynamic_transforms, dt);
		} break;
		default:
		LOG_YELL("invalid driver for dynamic transform push");
		return bt_false;
	}

	// made a parent, now give it an instance.
	bt_ecs_dynamic_transform_instance_t *inst = bt_ecs_dynamic_transform_instance_push(dt, transform, driver);
	return inst != NULL;
}

bt_ecs_dynamic_transform_instance_t *bt_ecs_dynamic_transform_instance_from_uuid(const bt_int_uuid_t *id) {
	const u32 dynamic_transform_instance_count = bt_array_count(bt_ecs_globals.dynamic_transform_instances);
	for(u32 i = 0; i < dynamic_transform_instance_count; ++i) {
		bt_ecs_dynamic_transform_instance_t *dt = bt_array_at(bt_ecs_globals.dynamic_transform_instances, i);
		if(bt_int_uuid_is_equal(id, dt->id) == bt_true) {
			return dt;
		}
	}
	return NULL;
}

bt_bool_t bt_ecs_component_push(bt_ecs_entity_t *entity, bt_ecs_component_creation_params_t *params) {
	bt_ecs_component_t *component = (bt_ecs_component_t *)bt_array_next(bt_ecs_globals.components);

	bt_bool_t result = {0};
	result.v = bt_false;

	r32 len = glm_vec3_norm(entity->world_transform.s.v3);
	if(len <= 0.f) {
		// default world transform scale if scale is 0
		entity->world_transform.s.x = 1.f;
		entity->world_transform.s.y = 1.f;
		entity->world_transform.s.z = 1.f;
	}	

	component->type = params->type;
	component->parent_transform = &entity->world_transform;

	switch(component->type) {
		case BT_ECS_COMPONENT_TYPE_MESH: {
			bt_ecs_component_creation_mesh_t *mesh = &params->mesh;

			glm_vec3_copy(params->mesh.transform.p.v3, component->offset.p.v3);
			glm_quat_copy(params->mesh.transform.r.q, component->offset.r.q);
			glm_vec3_copy(params->mesh.transform.s.v3, component->offset.s.v3);

			switch(mesh->transform_rules) {
				case BT_ECS_COMPONENT_TRANSFORM_CREATION_RULES_NOT_SPECIFIED: {
					component->parent_transform->coord_space = BT_WORLD_TRANSFORM_COORDINATE_SPACE_LOCAL;
					result.v = bt_true;
				} break;
				case BT_ECS_COMPONENT_TRANSFORM_CREATION_RULES_LOCAL_SPACE: {
					component->parent_transform->coord_space = BT_WORLD_TRANSFORM_COORDINATE_SPACE_LOCAL;
					result.v = bt_true;
				} break;
				case BT_ECS_COMPONENT_TRANSFORM_CREATION_RULES_WORLD_SPACE: {
					component->parent_transform->coord_space = BT_WORLD_TRANSFORM_COORDINATE_SPACE_WORLD;
					result.v = bt_true;
				} break;
				default:
					bt_memcpy(result.reason, "invalid mesh transform_rules", 29);
			}

		} break;
		case 	BT_ECS_COMPONENT_TYPE_AUDIO: {

		} break;
		case 	BT_ECS_COMPONENT_TYPE_CHARACTER: {

		} break;
		default:
			bt_memcpy(result.reason, "invalid component type", 23);
	}

	return result;
}

bt_bool bt_ecs_entity_find_component(bt_ecs_entity_t *entity, bt_ecs_component_type comp_type, bt_array_t *out_comp_arr) {
	out_comp_arr = bt_array_make(BT_ECS_COMPONENTS_PER_ENTITY_MAX, sizeof(bt_ecs_component_t), BT_ARRAY_BUFFER_TYPE_GAME | BT_ARRAY_BUFFER_TYPE_FRAME);
	if(entity->components_count) {
		for(u32 i = 0; i < entity->components_count; ++i) {
			bt_ecs_component_t *comp = &entity->components[i];
			if(comp) {
				if(comp->type == comp_type) {
					bt_array_push(out_comp_arr, comp);
				}
			}
		}
		return bt_true;
	}
	LOG_TELL("trying to find components in an entity that has no components");
	return bt_false;
}

const bt_world_transform_t *bt_ecs_component_world_transform(bt_ecs_component_t *comp) {
	if(comp && comp->type > BT_ECS_COMPONENT_TYPE_NONE) {
		switch(comp->parent_transform->coord_space) {
			case BT_WORLD_TRANSFORM_COORDINATE_SPACE_NOT_SPECIFIED: 
			case BT_WORLD_TRANSFORM_COORDINATE_SPACE_WORLD: {
				return comp->parent_transform;
			};
			case BT_WORLD_TRANSFORM_COORDINATE_SPACE_LOCAL: {
				static bt_world_transform_t combined_result = {0};

				glm_vec3_add(comp->offset.p.v3, comp->parent_transform->p.v3, combined_result.p.v3);
				glm_vec3_add(comp->offset.s.v3, comp->parent_transform->s.v3, combined_result.s.v3);
				glm_quat_add(comp->offset.r.q, comp->parent_transform->r.q, combined_result.r.q);
				return &combined_result;
			};
			default: 
			LOG_YELL("invalid transform coordinate space for component!");
		}
		return comp->parent_transform;
	}
	return NULL;
}

const bt_world_transform_t *bt_ecs_entity_world_transform(bt_ecs_entity_t *ent) {
	return &ent->world_transform;
}

const bt_world_transform_t *bt_ecs_world_transform_from_instance(const bt_ecs_dynamic_transform_instance_t *dynamic_transform) {
	if(bt_int_uuid_is_valid(dynamic_transform->id)) {
		return &dynamic_transform->t;
	}
	LOG_YELL("cannot get transform for invalid transform instance");
	return NULL;
}

