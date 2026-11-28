#ifndef NODEBENCH_PHYSICS_PHYSICS_H
#define NODEBENCH_PHYSICS_PHYSICS_H

#include "resource/resource.h"
#include "scene/scene.h"

#define NB_PHYSICS_MAX_EVENTS 64

typedef struct nb_physics_world_t nb_physics_world_t;

typedef struct {
	entity_id_t left;
	entity_id_t right;
} nb_physics_contact_t;

typedef struct {
	nb_physics_contact_t events[NB_PHYSICS_MAX_EVENTS];
	int count;
} nb_physics_events_t;

typedef struct {
	entity_id_t entity;
	float distance;
	vec3_t point;
} nb_physics_raycast_t;

nb_physics_world_t* nb_physics_world_create(void);
void nb_physics_world_destroy(nb_physics_world_t* world);
int nb_physics_world_build(nb_physics_world_t* world, scene_t* scene, resource_store_t* resources);
void nb_physics_world_step(nb_physics_world_t* world, scene_t* scene, float dt, nb_physics_events_t* events);
int nb_physics_world_raycast(nb_physics_world_t* world, vec3_t origin, vec3_t direction, float max_distance, nb_physics_raycast_t* hit);
int nb_physics_body_apply_impulse(nb_physics_world_t* world, entity_id_t id, vec3_t impulse);
int nb_physics_body_set_velocity(nb_physics_world_t* world, entity_id_t id, vec3_t velocity);
int nb_physics_character_set_velocity(nb_physics_world_t* world, entity_id_t id, vec3_t velocity);
int nb_physics_character_move(nb_physics_world_t* world, entity_id_t id, vec3_t velocity, float dt);

#endif
