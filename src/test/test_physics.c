#include <math.h>
#include <stdio.h>
#include <string.h>

#include "physics/physics.h"
#include "scene/scene.h"

static int test_close(float a, float b) {
	return fabsf(a - b) < 0.001f;
}

static int test_euler_nonuniform_scale(void) {
	mat4_t translation;
	mat4_t rotate_y;
	mat4_t rotate_x;
	mat4_t rotate_z;
	mat4_t scale;
	mat4_t matrix;

	mat4_translate(&translation, 1.0f, 2.0f, 3.0f);
	mat4_rotate_y(&rotate_y, 0.3f);
	mat4_rotate_x(&rotate_x, -0.28f);
	mat4_rotate_z(&rotate_z, 0.2f);
	mat4_identity(&scale);
	scale.m[0] = 3.6f;
	scale.m[5] = 0.4f;
	scale.m[10] = 2.4f;

	mat4_multiply(&matrix, &translation, &rotate_y);
	mat4_multiply(&matrix, &matrix, &rotate_x);
	mat4_multiply(&matrix, &matrix, &rotate_z);
	mat4_multiply(&matrix, &matrix, &scale);

	vec3_t euler = mat4_to_euler(&matrix);
	return test_close(euler.x, -0.28f) && test_close(euler.y, 0.3f) && test_close(euler.z, 0.2f);
}

static entity_id_t test_add_body_with_transform(scene_t* scene, vec3_t position, vec3_t rotation, vec3_t scale, body_t body, collider_t collider) {
	entity_id_t id = scene_create_entity(scene);
	if (id == NB_ENTITY_INVALID) {
		return NB_ENTITY_INVALID;
	}

	transform_t transform;
	memset(&transform, 0, sizeof(transform));
	transform.position = position;
	transform.rotation = rotation;
	transform.scale = scale;
	if (!scene_add_transform(scene, id, transform) || !scene_add_collider(scene, id, collider) || !scene_add_body(scene, id, body)) {
		return NB_ENTITY_INVALID;
	}

	return id;
}

static entity_id_t test_add_body(scene_t* scene, vec3_t position, body_t body, collider_t collider) {
	return test_add_body_with_transform(scene, position, (vec3_t){ 0.0f, 0.0f, 0.0f }, (vec3_t){ 1.0f, 1.0f, 1.0f }, body, collider);
}

int main(void) {
	nb_physics_world_t* world = nb_physics_world_create();
	if (!world) {
		return 1;
	}

	scene_t scene;
	scene_init(&scene);

	body_t ground_body;
	ground_body.kind = NB_BODY_STATIC;
	ground_body.mass = 1.0f;
	ground_body.friction = 0.5f;
	ground_body.restitution = 0.0f;

	collider_t ground_collider;
	memset(&ground_collider, 0, sizeof(ground_collider));
	ground_collider.shape = NB_COLLIDER_AABB;
	ground_collider.extents = (vec3_t){ 20.0f, 1.0f, 20.0f };
	ground_collider.height = 1.0f;
	ground_collider.mesh = NB_RESOURCE_INVALID_ID;

	entity_id_t ground = test_add_body(&scene, (vec3_t){ 0.0f, 0.0f, 0.0f }, ground_body, ground_collider);

	collider_t ramp_collider;
	memset(&ramp_collider, 0, sizeof(ramp_collider));
	ramp_collider.shape = NB_COLLIDER_AABB;
	ramp_collider.extents = (vec3_t){ 0.5f, 0.5f, 0.5f };
	ramp_collider.height = 1.0f;
	ramp_collider.mesh = NB_RESOURCE_INVALID_ID;

	entity_id_t ramp = test_add_body_with_transform(&scene, (vec3_t){ 20.0f, 0.0f, 0.0f }, (vec3_t){ -0.28f, 0.0f, 0.0f }, (vec3_t){ 3.6f, 0.4f, 2.4f }, ground_body, ramp_collider);

	body_t rigid_body;
	rigid_body.kind = NB_BODY_RIGID;
	rigid_body.mass = 1.0f;
	rigid_body.friction = 0.5f;
	rigid_body.restitution = 0.0f;

	collider_t sphere_collider;
	memset(&sphere_collider, 0, sizeof(sphere_collider));
	sphere_collider.shape = NB_COLLIDER_SPHERE;
	sphere_collider.radius = 0.5f;
	sphere_collider.height = 1.0f;
	sphere_collider.mesh = NB_RESOURCE_INVALID_ID;

	entity_id_t sphere = test_add_body(&scene, (vec3_t){ 0.0f, 5.0f, 0.0f }, rigid_body, sphere_collider);

	body_t character_body;
	character_body.kind = NB_BODY_CHARACTER;
	character_body.mass = 1.0f;
	character_body.friction = 0.0f;
	character_body.restitution = 0.0f;

	collider_t capsule_collider;
	memset(&capsule_collider, 0, sizeof(capsule_collider));
	capsule_collider.shape = NB_COLLIDER_CAPSULE;
	capsule_collider.radius = 0.5f;
	capsule_collider.height = 1.8f;
	capsule_collider.mesh = NB_RESOURCE_INVALID_ID;

	entity_id_t character = test_add_body(&scene, (vec3_t){ 3.0f, 5.0f, 0.0f }, character_body, capsule_collider);
	if (ground == NB_ENTITY_INVALID || ramp == NB_ENTITY_INVALID || sphere == NB_ENTITY_INVALID || character == NB_ENTITY_INVALID) {
		nb_physics_world_destroy(world);
		scene_shutdown(&scene);
		return 1;
	}

	if (!nb_physics_world_build(world, &scene, NULL)) {
		nb_physics_world_destroy(world);
		scene_shutdown(&scene);
		return 1;
	}

	nb_physics_events_t events;
	for (int i = 0; i < 120; i++) {
		nb_physics_world_step(world, &scene, 1.0f / 60.0f, &events);
		nb_physics_character_move(world, character, (vec3_t){ 0.0f, -1.0f, 0.0f }, 1.0f / 60.0f);
	}

	node_t* sphere_node = scene_get_node(&scene, sphere);
	node_t* character_node = scene_get_node(&scene, character);
	node_t* ramp_node = scene_get_node(&scene, ramp);
	if (!sphere_node || !character_node || !ramp_node) {
		nb_physics_world_destroy(world);
		scene_shutdown(&scene);
		return 1;
	}

	int ok = test_euler_nonuniform_scale();
	ok = ok && test_close(ramp_node->transform.rotation.x, -0.28f);
	ok = ok && test_close(ramp_node->transform.rotation.y, 0.0f);
	ok = ok && test_close(ramp_node->transform.rotation.z, 0.0f);
	ok = ok && sphere_node->world_position.y < 3.0f && sphere_node->world_position.y > 0.0f;
	ok = ok && character_node->world_position.y < 5.0f;
	ok = ok && isfinite(sphere_node->world_position.y);
	ok = ok && isfinite(character_node->world_position.y);

	nb_physics_raycast_t hit;
	ok = ok && nb_physics_world_raycast(world, (vec3_t){ 10.0f, 10.0f, 10.0f }, (vec3_t){ 0.0f, -1.0f, 0.0f }, 20.0f, &hit);
	ok = ok && hit.entity == ground;
	ok = ok && fabsf(hit.point.y - 1.0f) < 0.05f;

	nb_physics_world_destroy(world);
	scene_shutdown(&scene);

	if (!ok) {
		return 1;
	}

	printf("physics test ok\n");

	return 0;
}
