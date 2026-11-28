#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "joltc.h"

extern "C" {
#include "core/math.h"
#include "physics/physics.h"
}

#define NB_JOLT_MAX_BODIES 4096
#define NB_JOLT_MAX_RECORDS 4096
#define NB_JOLT_OBJECT_LAYER 0
#define NB_JOLT_BROAD_PHASE_LAYER 0

typedef struct {
	JPH_BodyID body_id;
	JPH_CharacterVirtual* character;
	JPH_Shape* shape;
	entity_id_t entity;
	body_kind_t kind;
	vec3_t last_position;
	vec3_t last_rotation;
	vec3_t velocity;
	int has_body;
} nb_jolt_record_t;

struct nb_physics_world_t {
	JPH_PhysicsSystem* system;
	JPH_BodyInterface* bodies;
	JPH_JobSystem* jobs;
	JPH_TempAllocator* temp_allocator;
	JPH_ContactListener* listener;
	JPH_BroadPhaseLayerInterface* broad_phase_layers;
	JPH_ObjectLayerPairFilter* pair_filter;
	JPH_ObjectVsBroadPhaseLayerFilter* broad_phase_filter;
	nb_jolt_record_t records[NB_JOLT_MAX_RECORDS];
	int record_count;
	unsigned int revision;
	scene_t* scene;
	resource_store_t* resources;
	nb_physics_events_t pending;
};

static int nb_jolt_initialized = 0;

static void nb_jolt_push_contact(nb_physics_world_t* world, entity_id_t left, entity_id_t right) {
	if (!world || left == NB_ENTITY_INVALID || right == NB_ENTITY_INVALID || left == right) {
		return;
	}

	for (int i = 0; i < world->pending.count; i++) {
		nb_physics_contact_t* event = &world->pending.events[i];
		if ((event->left == left && event->right == right) || (event->left == right && event->right == left)) {
			return;
		}
	}

	if (world->pending.count >= NB_PHYSICS_MAX_EVENTS) {
		return;
	}

	world->pending.events[world->pending.count].left = left;
	world->pending.events[world->pending.count].right = right;
	world->pending.count++;
}

static JPH_ValidateResult nb_jolt_on_validate(void* user_data, const JPH_Body* body1, const JPH_Body* body2, const JPH_RVec3* base_offset, const JPH_CollideShapeResult* collision_result) {
	(void)body1;
	(void)body2;
	(void)base_offset;
	(void)collision_result;
	(void)user_data;

	return JPH_ValidateResult_AcceptAllContactsForThisBodyPair;
}

static void nb_jolt_on_contact_added(void* user_data, const JPH_Body* body1, const JPH_Body* body2, const JPH_ContactManifold* manifold, JPH_ContactSettings* settings) {
	(void)manifold;
	(void)settings;

	nb_physics_world_t* world = (nb_physics_world_t*)user_data;
	if (!world) {
		return;
	}

	entity_id_t left = (entity_id_t)JPH_Body_GetUserData(const_cast<JPH_Body*>(body1));
	entity_id_t right = (entity_id_t)JPH_Body_GetUserData(const_cast<JPH_Body*>(body2));
	nb_jolt_push_contact(world, left, right);
}

static void nb_jolt_on_contact_persisted(void* user_data, const JPH_Body* body1, const JPH_Body* body2, const JPH_ContactManifold* manifold, JPH_ContactSettings* settings) {
	(void)manifold;
	(void)settings;

	nb_physics_world_t* world = (nb_physics_world_t*)user_data;
	if (!world) {
		return;
	}

	entity_id_t left = (entity_id_t)JPH_Body_GetUserData(const_cast<JPH_Body*>(body1));
	entity_id_t right = (entity_id_t)JPH_Body_GetUserData(const_cast<JPH_Body*>(body2));
	nb_jolt_push_contact(world, left, right);
}

static void nb_jolt_on_contact_removed(void* user_data, const JPH_SubShapeIDPair* sub_shape_pair) {
	(void)user_data;
	(void)sub_shape_pair;
}

static const JPH_ContactListener_Procs nb_jolt_contact_procs = {
	nb_jolt_on_validate,
	nb_jolt_on_contact_added,
	nb_jolt_on_contact_persisted,
	nb_jolt_on_contact_removed
};

static void nb_jolt_global_init(void) {
	if (nb_jolt_initialized) {
		return;
	}

	JPH_RegisterDefaultAllocator();
	JPH_CreateFactory();
	JPH_RegisterTypes();
	JPH_ContactListener_SetProcs(&nb_jolt_contact_procs);
	nb_jolt_initialized = 1;
}

static JPH_Quat nb_jolt_quat_from_euler(vec3_t rotation) {
	float half_y = rotation.y * 0.5f;
	float half_x = rotation.x * 0.5f;
	float half_z = rotation.z * 0.5f;

	JPH_Quat qy = { 0.0f, sinf(half_y), 0.0f, cosf(half_y) };
	JPH_Quat qx = { sinf(half_x), 0.0f, 0.0f, cosf(half_x) };
	JPH_Quat qz = { 0.0f, 0.0f, sinf(half_z), cosf(half_z) };

	JPH_Quat qyx;
	qyx.w = qy.w * qx.w - qy.x * qx.x - qy.y * qx.y - qy.z * qx.z;
	qyx.x = qy.w * qx.x + qy.x * qx.w + qy.y * qx.z - qy.z * qx.y;
	qyx.y = qy.w * qx.y - qy.x * qx.z + qy.y * qx.w + qy.z * qx.x;
	qyx.z = qy.w * qx.z + qy.x * qx.y - qy.y * qx.x + qy.z * qx.w;

	JPH_Quat result;
	result.w = qyx.w * qz.w - qyx.x * qz.x - qyx.y * qz.y - qyx.z * qz.z;
	result.x = qyx.w * qz.x + qyx.x * qz.w + qyx.y * qz.z - qyx.z * qz.y;
	result.y = qyx.w * qz.y - qyx.x * qz.z + qyx.y * qz.w + qyx.z * qz.x;
	result.z = qyx.w * qz.z + qyx.x * qz.y - qyx.y * qz.x + qyx.z * qz.w;

	return result;
}

static vec3_t nb_jolt_world_scale(const mat4_t* matrix) {
	vec3_t scale;
	scale.x = sqrtf(matrix->m[0] * matrix->m[0] + matrix->m[1] * matrix->m[1] + matrix->m[2] * matrix->m[2]);
	scale.y = sqrtf(matrix->m[4] * matrix->m[4] + matrix->m[5] * matrix->m[5] + matrix->m[6] * matrix->m[6]);
	scale.z = sqrtf(matrix->m[8] * matrix->m[8] + matrix->m[9] * matrix->m[9] + matrix->m[10] * matrix->m[10]);

	if (scale.x < 0.000001f) { scale.x = 1.0f; }
	if (scale.y < 0.000001f) { scale.y = 1.0f; }
	if (scale.z < 0.000001f) { scale.z = 1.0f; }

	return scale;
}

static JPH_Shape* nb_jolt_create_shape(nb_physics_world_t* world, const node_t* node, const collider_t* collider) {
	vec3_t scale = nb_jolt_world_scale(&node->world_matrix);
	JPH_ShapeSettings* settings = NULL;
	JPH_Shape* shape = NULL;

	if (collider->shape == NB_COLLIDER_SPHERE) {
		float radius = collider->radius * fmaxf(fmaxf(scale.x, scale.y), scale.z);
		JPH_SphereShapeSettings* sphere_settings = JPH_SphereShapeSettings_Create(radius);
		settings = (JPH_ShapeSettings*)sphere_settings;
		shape = (JPH_Shape*)JPH_SphereShapeSettings_CreateShape(sphere_settings);
	}

	else if (collider->shape == NB_COLLIDER_CAPSULE) {
		float radius = collider->radius * fmaxf(scale.x, scale.z);
		float half_height = collider->height * 0.5f * scale.y;
		if (half_height < radius) {
			half_height = radius;
		}
		JPH_CapsuleShapeSettings* capsule_settings = JPH_CapsuleShapeSettings_Create(half_height, radius);
		settings = (JPH_ShapeSettings*)capsule_settings;
		shape = (JPH_Shape*)JPH_CapsuleShapeSettings_CreateShape(capsule_settings);
	}

	else if (collider->shape == NB_COLLIDER_MESH && world->resources) {
		mesh_t* mesh = resource_get_mesh(world->resources, collider->mesh);
		if (!mesh || mesh->vertex_count <= 0 || mesh->triangle_count <= 0) {
			return NULL;
		}

		JPH_Vec3* vertices = (JPH_Vec3*)malloc((size_t)mesh->vertex_count * sizeof(*vertices));
		JPH_IndexedTriangle* triangles = (JPH_IndexedTriangle*)malloc((size_t)mesh->triangle_count * sizeof(*triangles));
		if (!vertices || !triangles) {
			free(vertices);
			free(triangles);
			return NULL;
		}

		for (int i = 0; i < mesh->vertex_count; i++) {
			vertices[i].x = mesh->vertices[i].position.x * scale.x;
			vertices[i].y = mesh->vertices[i].position.y * scale.y;
			vertices[i].z = mesh->vertices[i].position.z * scale.z;
		}

		for (int i = 0; i < mesh->triangle_count; i++) {
			triangles[i].i1 = (uint32_t)mesh->triangles[i].a;
			triangles[i].i2 = (uint32_t)mesh->triangles[i].b;
			triangles[i].i3 = (uint32_t)mesh->triangles[i].c;
			triangles[i].materialIndex = 0;
			triangles[i].userData = 0;
		}

		JPH_MeshShapeSettings* mesh_settings = JPH_MeshShapeSettings_Create2(vertices, (uint32_t)mesh->vertex_count, triangles, (uint32_t)mesh->triangle_count);
		settings = (JPH_ShapeSettings*)mesh_settings;
		shape = (JPH_Shape*)JPH_MeshShapeSettings_CreateShape(mesh_settings);
		free(vertices);
		free(triangles);
	}

	else {
		JPH_Vec3 half_extents;
		half_extents.x = collider->extents.x * scale.x;
		half_extents.y = collider->extents.y * scale.y;
		half_extents.z = collider->extents.z * scale.z;
		JPH_BoxShapeSettings* box_settings = JPH_BoxShapeSettings_Create(&half_extents, 0.0f);
		settings = (JPH_ShapeSettings*)box_settings;
		shape = (JPH_Shape*)JPH_BoxShapeSettings_CreateShape(box_settings);
	}

	if (settings) {
		JPH_ShapeSettings_Destroy(settings);
	}

	return shape;
}

static nb_jolt_record_t* nb_jolt_find_record(nb_physics_world_t* world, entity_id_t entity) {
	if (!world || entity == NB_ENTITY_INVALID) {
		return NULL;
	}

	for (int i = 0; i < world->record_count; i++) {
		if (world->records[i].entity == entity) {
			return &world->records[i];
		}
	}

	return NULL;
}

static void nb_jolt_clear_records(nb_physics_world_t* world) {
	if (!world) {
		return;
	}

	for (int i = 0; i < world->record_count; i++) {
		nb_jolt_record_t* record = &world->records[i];
		if (record->has_body && world->bodies) {
			JPH_BodyInterface_RemoveAndDestroyBody(world->bodies, record->body_id);
		}

		if (record->character) {
			JPH_CharacterVirtual_Destroy(record->character);
		}

		if (record->shape) {
			JPH_Shape_Destroy(record->shape);
		}
	}

	memset(world->records, 0, sizeof(world->records));
	world->record_count = 0;
}

nb_physics_world_t* nb_physics_world_create(void) {
	nb_jolt_global_init();

	nb_physics_world_t* world = (nb_physics_world_t*)calloc(1, sizeof(*world));
	if (!world) {
		return NULL;
	}

	world->broad_phase_layers = JPH_BroadPhaseLayerInterfaceTable_Create(1, 1);
	world->pair_filter = JPH_ObjectLayerPairFilterTable_Create(1);
	if (!world->broad_phase_layers || !world->pair_filter) {
		nb_physics_world_destroy(world);
		return NULL;
	}

	JPH_BroadPhaseLayerInterfaceTable_MapObjectToBroadPhaseLayer(world->broad_phase_layers, NB_JOLT_OBJECT_LAYER, NB_JOLT_BROAD_PHASE_LAYER);
	JPH_ObjectLayerPairFilterTable_EnableCollision(world->pair_filter, NB_JOLT_OBJECT_LAYER, NB_JOLT_OBJECT_LAYER);
	world->broad_phase_filter = JPH_ObjectVsBroadPhaseLayerFilterTable_Create(world->broad_phase_layers, 1, world->pair_filter, 1);
	if (!world->broad_phase_filter) {
		nb_physics_world_destroy(world);
		return NULL;
	}

	JPH_PhysicsSystemSettings settings;
	memset(&settings, 0, sizeof(settings));
	settings.maxBodies = NB_JOLT_MAX_BODIES;
	settings.numBodyMutexes = 0;
	settings.maxBodyPairs = 65536;
	settings.maxContactConstraints = 10240;
	settings.broadPhaseLayerInterface = world->broad_phase_layers;
	settings.objectLayerPairFilter = world->pair_filter;
	settings.objectVsBroadPhaseLayerFilter = world->broad_phase_filter;

	world->system = JPH_PhysicsSystem_Create(&settings);
	if (!world->system) {
		nb_physics_world_destroy(world);
		return NULL;
	}

	world->bodies = JPH_PhysicsSystem_GetBodyInterface(world->system);
	world->jobs = JPH_JobSystemThreadPool_Create(NULL);
	world->temp_allocator = JPH_TempAllocatorMalloc_Create();
	world->listener = JPH_ContactListener_Create(world);
	JPH_PhysicsSystem_SetContactListener(world->system, world->listener);

	JPH_Vec3 gravity = { 0.0f, -9.81f, 0.0f };
	JPH_PhysicsSystem_SetGravity(world->system, &gravity);

	if (!world->bodies || !world->jobs || !world->temp_allocator || !world->listener) {
		nb_physics_world_destroy(world);
		return NULL;
	}

	return world;
}

void nb_physics_world_destroy(nb_physics_world_t* world) {
	if (!world) {
		return;
	}

	nb_jolt_clear_records(world);

	if (world->listener) {
		JPH_ContactListener_Destroy(world->listener);
	}

	if (world->temp_allocator) {
		JPH_TempAllocator_Destroy(world->temp_allocator);
	}

	if (world->jobs) {
		JPH_JobSystem_Destroy(world->jobs);
	}

	if (world->system) {
		JPH_PhysicsSystem_Destroy(world->system);
	}

	else {
		if (world->broad_phase_filter) { JPH_ObjectVsBroadPhaseLayerFilter_Destroy(world->broad_phase_filter); }
		if (world->pair_filter) { JPH_ObjectLayerPairFilter_Destroy(world->pair_filter); }
		if (world->broad_phase_layers) { JPH_BroadPhaseLayerInterface_Destroy(world->broad_phase_layers); }
	}

	free(world);
}

int nb_physics_world_build(nb_physics_world_t* world, scene_t* scene, resource_store_t* resources) {
	if (!world || !scene || !world->system) {
		return 0;
	}

	world->scene = scene;
	world->resources = resources;
	nb_jolt_clear_records(world);
	world->pending.count = 0;
	scene_update_world_transforms(scene);

	for (int i = 0; i < scene->body_count && world->record_count < NB_JOLT_MAX_RECORDS; i++) {
		entity_id_t entity = scene->body_entities[i];
		node_t* node = scene_get_node(scene, entity);
		body_t* body = scene_get_body(scene, entity);
		collider_t* collider = scene_get_collider(scene, entity);
		if (!node || !body || !collider || !(node->components & NB_NODE_COMPONENT_TRANSFORM)) {
			continue;
		}

		JPH_Shape* shape = nb_jolt_create_shape(world, node, collider);
		if (!shape) {
			continue;
		}

		JPH_RVec3 position;
		position.x = node->world_position.x;
		position.y = node->world_position.y;
		position.z = node->world_position.z;

		vec3_t rotation = mat4_to_euler(&node->world_matrix);
		JPH_Quat quat = nb_jolt_quat_from_euler(rotation);
		nb_jolt_record_t* record = &world->records[world->record_count];
		memset(record, 0, sizeof(*record));
		record->entity = entity;
		record->kind = body->kind;
		record->shape = shape;
		record->last_position = node->world_position;
		record->last_rotation = rotation;

		if (body->kind == NB_BODY_CHARACTER) {
			JPH_CharacterVirtualSettings character_settings;
			JPH_CharacterVirtualSettings_Init(&character_settings);
			JPH_Vec3 up;
			up.x = 0.0f;
			up.y = 1.0f;
			up.z = 0.0f;
			character_settings.base.shape = shape;
			character_settings.base.up = up;
			character_settings.base.maxSlopeAngle = 50.0f * 3.141592654f / 180.0f;
			character_settings.mass = body->mass;
			character_settings.maxStrength = 100.0f;
			record->character = JPH_CharacterVirtual_Create(&character_settings, &position, &quat, (uint64_t)entity, world->system);
			if (!record->character) {
				JPH_Shape_Destroy(shape);
				continue;
			}
		}

		else {
			JPH_MotionType motion = body->kind == NB_BODY_RIGID ? JPH_MotionType_Dynamic : JPH_MotionType_Static;
			JPH_BodyCreationSettings* settings = JPH_BodyCreationSettings_Create3(shape, &position, &quat, motion, NB_JOLT_OBJECT_LAYER);
			if (!settings) {
				JPH_Shape_Destroy(shape);
				continue;
			}

			JPH_BodyCreationSettings_SetFriction(settings, body->friction);
			JPH_BodyCreationSettings_SetRestitution(settings, body->restitution);
			JPH_BodyCreationSettings_SetUserData(settings, (uint64_t)entity);
			JPH_BodyCreationSettings_SetAllowSleeping(settings, true);
			if (motion == JPH_MotionType_Dynamic) {
				JPH_MassProperties mass_properties;
				memset(&mass_properties, 0, sizeof(mass_properties));
				mass_properties.mass = body->mass;
				JPH_BodyCreationSettings_SetOverrideMassProperties(settings, JPH_OverrideMassProperties_CalculateInertia);
				JPH_BodyCreationSettings_SetMassPropertiesOverride(settings, &mass_properties);
			}

			record->body_id = JPH_BodyInterface_CreateAndAddBody(world->bodies, settings, JPH_Activation_Activate);
			JPH_BodyCreationSettings_Destroy(settings);
			record->has_body = 1;
		}

		world->record_count++;
	}

	world->revision = scene->body_revision;
	JPH_PhysicsSystem_OptimizeBroadPhase(world->system);

	return 1;
}

static void nb_jolt_sync_node(nb_physics_world_t* world, nb_jolt_record_t* record, node_t* node) {
	vec3_t position = node->world_position;
	vec3_t rotation = mat4_to_euler(&node->world_matrix);
	float epsilon = 0.0001f;

	if (fabsf(position.x - record->last_position.x) < epsilon && fabsf(position.y - record->last_position.y) < epsilon && fabsf(position.z - record->last_position.z) < epsilon &&
		fabsf(rotation.x - record->last_rotation.x) < epsilon && fabsf(rotation.y - record->last_rotation.y) < epsilon && fabsf(rotation.z - record->last_rotation.z) < epsilon) {
		return;
	}

	JPH_RVec3 jolt_position;
	jolt_position.x = position.x;
	jolt_position.y = position.y;
	jolt_position.z = position.z;
	JPH_Quat jolt_rotation = nb_jolt_quat_from_euler(rotation);

	if (record->has_body) {
		JPH_BodyInterface_SetPositionAndRotationWhenChanged(world->bodies, record->body_id, &jolt_position, &jolt_rotation, JPH_Activation_Activate);
	}

	else if (record->character) {
		JPH_CharacterVirtual_SetPosition(record->character, &jolt_position);
		JPH_CharacterVirtual_SetRotation(record->character, &jolt_rotation);
	}

	record->last_position = position;
	record->last_rotation = rotation;
}

static void nb_jolt_write_back(nb_physics_world_t* world, nb_jolt_record_t* record) {
	JPH_RVec3 position;
	JPH_Quat rotation;

	if (record->has_body) {
		JPH_BodyInterface_GetPositionAndRotation(world->bodies, record->body_id, &position, &rotation);
	}

	else if (record->character) {
		JPH_CharacterVirtual_GetPosition(record->character, &position);
		JPH_CharacterVirtual_GetRotation(record->character, &rotation);
	}

	else {
		return;
	}

	float w = rotation.w;
	float x = rotation.x;
	float y = rotation.y;
	float z = rotation.z;
	float sin_x = -(2.0f * (y * z - w * x));
	if (sin_x > 1.0f) { sin_x = 1.0f; }
	if (sin_x < -1.0f) { sin_x = -1.0f; }

	vec3_t euler;
	euler.x = asinf(sin_x);
	euler.y = atan2f(2.0f * (x * z + w * y), 1.0f - 2.0f * (x * x + y * y));
	euler.z = atan2f(2.0f * (x * y - w * z), 1.0f - 2.0f * (x * x + z * z));

	vec3_t world_position = { (float)position.x, (float)position.y, (float)position.z };
	scene_set_world_transform(world->scene, record->entity, world_position, euler);
	record->last_position = world_position;
	record->last_rotation = euler;
}

void nb_physics_world_step(nb_physics_world_t* world, scene_t* scene, float dt, nb_physics_events_t* events) {
	if (!world || !scene || dt <= 0.0f) {
		return;
	}

	if (world->revision != scene->body_revision || world->scene != scene) {
		nb_physics_world_build(world, scene, world->resources);
	}

	world->scene = scene;
	world->pending.count = 0;

	for (int i = 0; i < world->record_count; i++) {
		nb_jolt_record_t* record = &world->records[i];
		node_t* node = scene_get_node(scene, record->entity);
		if (!node) {
			continue;
		}

		nb_jolt_sync_node(world, record, node);

		if (record->character) {
			JPH_Vec3 velocity;
			JPH_CharacterVirtual_GetLinearVelocity(record->character, &velocity);
			velocity.x = record->velocity.x;
			velocity.z = record->velocity.z;
			velocity.y += -9.81f * dt;
			JPH_CharacterVirtual_SetLinearVelocity(record->character, &velocity);

			JPH_ExtendedUpdateSettings extended;
			memset(&extended, 0, sizeof(extended));
			extended.stickToFloorStepDown.x = 0.0f;
			extended.stickToFloorStepDown.y = -0.5f;
			extended.stickToFloorStepDown.z = 0.0f;
			extended.walkStairsStepUp.x = 0.0f;
			extended.walkStairsStepUp.y = 0.4f;
			extended.walkStairsStepUp.z = 0.0f;
			extended.walkStairsMinStepForward = 0.05f;
			extended.walkStairsStepForwardTest = 0.25f;
			extended.walkStairsCosAngleForwardContact = cosf(80.0f * 3.141592654f / 180.0f);
			extended.walkStairsStepDownExtra.x = 0.0f;
			extended.walkStairsStepDownExtra.y = 0.1f;
			extended.walkStairsStepDownExtra.z = 0.0f;

			JPH_CharacterVirtual_StartTrackingContactChanges(record->character);
			JPH_CharacterVirtual_ExtendedUpdate(record->character, dt, &extended, NB_JOLT_OBJECT_LAYER, world->system, NULL, NULL, world->temp_allocator);
			JPH_CharacterVirtual_FinishTrackingContactChanges(record->character);

			uint32_t contacts = JPH_CharacterVirtual_GetNumActiveContacts(record->character);
			for (uint32_t j = 0; j < contacts && j < 32; j++) {
				JPH_CharacterContact contact;
				memset(&contact, 0, sizeof(contact));
				JPH_CharacterVirtual_GetActiveContact(record->character, j, &contact);
				if (contact.hadCollision) {
					nb_jolt_push_contact(world, record->entity, (entity_id_t)contact.userData);
				}
			}
		}
	}

	JPH_PhysicsSystem_Update(world->system, dt, 1, world->temp_allocator, world->jobs);

	for (int i = 0; i < world->record_count; i++) {
		nb_jolt_record_t* record = &world->records[i];
		node_t* node = scene_get_node(scene, record->entity);
		if (node) {
			nb_jolt_write_back(world, record);
		}
	}

	if (events) {
		*events = world->pending;
	}
}

int nb_physics_world_raycast(nb_physics_world_t* world, vec3_t origin, vec3_t direction, float max_distance, nb_physics_raycast_t* hit) {
	if (!world || !world->system || !hit || max_distance <= 0.0f) {
		return 0;
	}

	float length = sqrtf(direction.x * direction.x + direction.y * direction.y + direction.z * direction.z);
	if (length < 0.000001f) {
		return 0;
	}

	JPH_RVec3 jolt_origin;
	jolt_origin.x = origin.x;
	jolt_origin.y = origin.y;
	jolt_origin.z = origin.z;
	JPH_Vec3 jolt_direction;
	float scale = max_distance / length;
	jolt_direction.x = direction.x * scale;
	jolt_direction.y = direction.y * scale;
	jolt_direction.z = direction.z * scale;

	JPH_RayCastResult result;
	memset(&result, 0, sizeof(result));
	const JPH_NarrowPhaseQuery* query = JPH_PhysicsSystem_GetNarrowPhaseQuery(world->system);
	if (!query || !JPH_NarrowPhaseQuery_CastRay(query, &jolt_origin, &jolt_direction, &result, NULL, NULL, NULL)) {
		return 0;
	}

	hit->entity = (entity_id_t)JPH_BodyInterface_GetUserData(world->bodies, result.bodyID);
	hit->distance = result.fraction * max_distance;
	hit->point.x = origin.x + direction.x / length * hit->distance;
	hit->point.y = origin.y + direction.y / length * hit->distance;
	hit->point.z = origin.z + direction.z / length * hit->distance;

	return hit->entity != NB_ENTITY_INVALID;
}

int nb_physics_body_apply_impulse(nb_physics_world_t* world, entity_id_t id, vec3_t impulse) {
	if (!world || !world->bodies) {
		return 0;
	}

	nb_jolt_record_t* record = nb_jolt_find_record(world, id);
	if (!record || !record->has_body) {
		return 0;
	}

	JPH_Vec3 value;
	value.x = impulse.x;
	value.y = impulse.y;
	value.z = impulse.z;
	JPH_BodyInterface_AddImpulse(world->bodies, record->body_id, &value);

	return 1;
}

int nb_physics_body_set_velocity(nb_physics_world_t* world, entity_id_t id, vec3_t velocity) {
	if (!world || !world->bodies) {
		return 0;
	}

	nb_jolt_record_t* record = nb_jolt_find_record(world, id);
	if (!record || !record->has_body) {
		return 0;
	}

	JPH_Vec3 value;
	value.x = velocity.x;
	value.y = velocity.y;
	value.z = velocity.z;
	JPH_BodyInterface_SetLinearVelocity(world->bodies, record->body_id, &value);

	return 1;
}

int nb_physics_character_set_velocity(nb_physics_world_t* world, entity_id_t id, vec3_t velocity) {
	nb_jolt_record_t* record = nb_jolt_find_record(world, id);
	if (!record || !record->character) {
		return 0;
	}

	record->velocity = velocity;
	return 1;
}

int nb_physics_character_move(nb_physics_world_t* world, entity_id_t id, vec3_t velocity, float dt) {
	(void)dt;

	return nb_physics_character_set_velocity(world, id, velocity);
}
