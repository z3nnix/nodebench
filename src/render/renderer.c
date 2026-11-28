#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "core/dynamic_array.h"
#include "render/renderer.h"

static int renderer_reserve(renderer_t* renderer, int vertex_count, int triangle_count) {
	if (!renderer) { return 0; }

	if (vertex_count > 0) {
		projected_vertex_t* projected = nb_array_grow(renderer->projected, &renderer->projected_capacity, vertex_count, sizeof(*renderer->projected));
		if (!projected) { return 0; }
		renderer->projected = projected;

		vec3_t* world = nb_array_grow(renderer->world, &renderer->world_capacity, vertex_count, sizeof(*renderer->world));
		if (!world) { return 0; }
		renderer->world = world;
	}

	if (triangle_count > 0) {
		projected_triangle_t* triangles = nb_array_grow(renderer->triangles, &renderer->triangle_capacity, triangle_count, sizeof(*renderer->triangles));
		if (!triangles) { return 0; }
		renderer->triangles = triangles;
	}

	return 1;
}

static float clamp01(float value) {
	if (value < 0.0f) { return 0.0f; }
	if (value > 1.0f) { return 1.0f; }
	return value;
}

static float edge2(float ax, float ay, float bx, float by, float px, float py) {
	return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
}

static float min3f(float a, float b, float c) {
	float result = a;
	if (b < result) { result = b; }
	if (c < result) { result = c; }
	return result;
}

static float max3f(float a, float b, float c) {
	float result = a;
	if (b > result) { result = b; }
	if (c > result) { result = c; }
	return result;
}

static int triangle_compare(const void* a, const void* b) {
	const projected_triangle_t* left = (const projected_triangle_t*)a;
	const projected_triangle_t* right = (const projected_triangle_t*)b;

	if (left->depth > right->depth) { return -1; }
	if (left->depth < right->depth) { return 1; }
	return 0;
}

static void renderer_project_vertex(renderer_t* renderer, projected_vertex_t* projected) {
	const render_config_t* config = renderer->config;
	int width = renderer->framebuffer->width;
	int height = renderer->framebuffer->height;
	float snap_step_x = config->snap_grid_width > 0 ? (float)width / (float)config->snap_grid_width : 1.0f;
	float snap_step_y = config->snap_grid_height > 0 ? (float)height / (float)config->snap_grid_height : 1.0f;

	if (projected->clip.w <= config->near_plane) {
		projected->x = 0.0f;
		projected->y = 0.0f;
		projected->inv_w = 0.0f;
		return;
	}

	projected->inv_w = 1.0f / projected->clip.w;
	float ndc_x = projected->clip.x * projected->inv_w;
	float ndc_y = projected->clip.y * projected->inv_w;
	float screen_x = (ndc_x * 0.5f + 0.5f) * (float)width;
	float screen_y = (0.5f - ndc_y * 0.5f) * (float)height;
	projected->x = floorf(screen_x / snap_step_x + 0.5f) * snap_step_x;
	projected->y = floorf(screen_y / snap_step_y + 0.5f) * snap_step_y;
}

static projected_vertex_t renderer_lerp_vertex(const projected_vertex_t* a, const projected_vertex_t* b, float t) {
	projected_vertex_t out;

	out.clip = (vec4_t){
		a->clip.x + (b->clip.x - a->clip.x) * t,
		a->clip.y + (b->clip.y - a->clip.y) * t,
		a->clip.z + (b->clip.z - a->clip.z) * t,
		a->clip.w + (b->clip.w - a->clip.w) * t
	};
	out.x = 0.0f;
	out.y = 0.0f;
	out.inv_w = 0.0f;
	out.u = a->u + (b->u - a->u) * t;
	out.v = a->v + (b->v - a->v) * t;
	out.r = a->r + (b->r - a->r) * t;
	out.g = a->g + (b->g - a->g) * t;
	out.b = a->b + (b->b - a->b) * t;
	out.fog = a->fog + (b->fog - a->fog) * t;

	return out;
}

static void renderer_emit_triangle(renderer_t* renderer, int* triangle_count, const projected_vertex_t* v0, const projected_vertex_t* v1, const projected_vertex_t* v2, const vec3_t* world_a, const vec3_t* world_b, const vec3_t* world_c, const material_t* material) {
	const render_config_t* config = renderer->config;
	projected_vertex_t out0 = *v0;
	projected_vertex_t out1 = *v1;
	projected_vertex_t out2 = *v2;

	float area = edge2(out0.x, out0.y, out1.x, out1.y, out2.x, out2.y);
	if (fabsf(area) < 0.0001f) { return; }
	if (config->cull_backfaces && area > 0.0f) {
		renderer->culled_triangles++;
		return;
	}

	vec3_t edge_a = vec3_sub(*world_b, *world_a);
	vec3_t edge_b = vec3_sub(*world_c, *world_a);
	vec3_t normal = vec3_normalize(vec3_cross(edge_a, edge_b));
	vec3_t light = vec3_normalize((vec3_t){ config->light_direction[0], config->light_direction[1], config->light_direction[2] });
	float facing = vec3_dot(normal, light);
	if (facing < 0.0f) { facing = 0.0f; }
	float intensity = 0.35f + 0.65f * facing;
	float intensity_r = intensity * config->light_color[0];
	float intensity_g = intensity * config->light_color[1];
	float intensity_b = intensity * config->light_color[2];

	if (material->shade_mode == NB_SHADE_FLAT) {
		out1.r = out0.r;
		out1.g = out0.g;
		out1.b = out0.b;
		out2.r = out0.r;
		out2.g = out0.g;
		out2.b = out0.b;
	}

	out0.r *= intensity_r;
	out0.g *= intensity_g;
	out0.b *= intensity_b;
	out1.r *= intensity_r;
	out1.g *= intensity_g;
	out1.b *= intensity_b;
	out2.r *= intensity_r;
	out2.g *= intensity_g;
	out2.b *= intensity_b;

	projected_triangle_t* target = &renderer->triangles[*triangle_count];
	target->v[0] = out0;
	target->v[1] = out1;
	target->v[2] = out2;
	target->depth = (out0.clip.w + out1.clip.w + out2.clip.w) / 3.0f;
	(*triangle_count)++;
}

static void rasterize_triangle(renderer_t* renderer, const projected_triangle_t* triangle, const texture_t* texture, nb_blend_mode_t blend_mode) {
	const render_config_t* config = renderer->config;
	framebuffer_t* framebuffer = renderer->framebuffer;
	const projected_vertex_t* v0 = &triangle->v[0];
	const projected_vertex_t* v1 = &triangle->v[1];
	const projected_vertex_t* v2 = &triangle->v[2];

	float area = edge2(v0->x, v0->y, v1->x, v1->y, v2->x, v2->y);
	if (fabsf(area) < 0.0001f) { return; }

	float inverse_area = 1.0f / area;
	float strength = clamp01(config->affine_strength);

	int min_x = (int)floorf(min3f(v0->x, v1->x, v2->x));
	int max_x = (int)ceilf(max3f(v0->x, v1->x, v2->x));
	int min_y = (int)floorf(min3f(v0->y, v1->y, v2->y));
	int max_y = (int)ceilf(max3f(v0->y, v1->y, v2->y));

	if (min_x < 0) { min_x = 0; }
	if (min_y < 0) { min_y = 0; }
	if (max_x >= framebuffer->width) { max_x = framebuffer->width - 1; }
	if (max_y >= framebuffer->height) { max_y = framebuffer->height - 1; }

	for (int y = min_y; y <= max_y; y++) {
		for (int x = min_x; x <= max_x; x++) {
			float px = (float)x + 0.5f;
			float py = (float)y + 0.5f;

			float w0 = edge2(v1->x, v1->y, v2->x, v2->y, px, py) * inverse_area;
			float w1 = edge2(v2->x, v2->y, v0->x, v0->y, px, py) * inverse_area;
			float w2 = edge2(v0->x, v0->y, v1->x, v1->y, px, py) * inverse_area;

			if (w0 < 0.0f || w1 < 0.0f || w2 < 0.0f) { continue; }

			float inverse_w = w0 * v0->inv_w + w1 * v1->inv_w + w2 * v2->inv_w;
			if (inverse_w <= 0.000001f) { continue; }

			float u_affine = w0 * v0->u + w1 * v1->u + w2 * v2->u;
			float v_affine = w0 * v0->v + w1 * v1->v + w2 * v2->v;
			float u = u_affine;
			float v = v_affine;

			if (strength < 1.0f) {
				float u_perspective = (w0 * v0->u * v0->inv_w + w1 * v1->u * v1->inv_w + w2 * v2->u * v2->inv_w) / inverse_w;
				float v_perspective = (w0 * v0->v * v0->inv_w + w1 * v1->v * v1->inv_w + w2 * v2->v * v2->inv_w) / inverse_w;

				u = u_perspective + (u_affine - u_perspective) * strength;
				v = v_perspective + (v_affine - v_perspective) * strength;
			}

			float fog = clamp01(w0 * v0->fog + w1 * v1->fog + w2 * v2->fog);
			float r = w0 * v0->r + w1 * v1->r + w2 * v2->r;
			float g = w0 * v0->g + w1 * v1->g + w2 * v2->g;
			float b = w0 * v0->b + w1 * v1->b + w2 * v2->b;

			r = r * (1.0f - fog) + (float)config->fog_color_rgb[0] * fog;
			g = g * (1.0f - fog) + (float)config->fog_color_rgb[1] * fog;
			b = b * (1.0f - fog) + (float)config->fog_color_rgb[2] * fog;

			if (texture) {
				uint16_t texel = texture_sample(texture, u, v);
				if (texel == NB_TEXTURE_TRANSPARENT) { continue; }

				int tr = 0;
				int tg = 0;
				int tb = 0;

				rgb555_unpack(texel, &tr, &tg, &tb);
				r = r * (float)tr / 255.0f;
				g = g * (float)tg / 255.0f;
				b = b * (float)tb / 255.0f;
			}

			if (config->xray_enabled) {
				r *= 0.35f;
				g *= 0.35f;
				b *= 0.35f;
			}

			framebuffer_write_depth(framebuffer, x, y, r, g, b, blend_mode, 1.0f / inverse_w);
		}
	}
}

int renderer_init(renderer_t* renderer, framebuffer_t* framebuffer) {
	if (!renderer || !framebuffer || !framebuffer->config) { return 0; }

	renderer->framebuffer = framebuffer;
	renderer->config = framebuffer->config;
	renderer->projected = NULL;
	renderer->world = NULL;
	renderer->triangles = NULL;
	renderer->projected_capacity = 0;
	renderer->world_capacity = 0;
	renderer->triangle_capacity = 0;
	renderer->commands = NULL;
	renderer->command_count = 0;
	renderer->command_capacity = 0;
	renderer->draw_calls = 0;
	renderer->drawn_triangles = 0;
	renderer->culled_triangles = 0;
	renderer->near_culled_triangles = 0;

	mat4_identity(&renderer->view);
	mat4_identity(&renderer->view_projection);

	if (!renderer_reserve(renderer, 64, 128)) { return 0; }

	return 1;
}

void renderer_shutdown(renderer_t* renderer) {
	if (!renderer) { return; }

	free(renderer->projected);
	free(renderer->world);
	free(renderer->triangles);
	nb_array_free(renderer->commands);

	renderer->projected = NULL;
	renderer->world = NULL;
	renderer->triangles = NULL;
	renderer->commands = NULL;
	renderer->projected_capacity = 0;
	renderer->world_capacity = 0;
	renderer->triangle_capacity = 0;
	renderer->command_count = 0;
	renderer->command_capacity = 0;
	renderer->draw_calls = 0;
	renderer->drawn_triangles = 0;
	renderer->culled_triangles = 0;
	renderer->near_culled_triangles = 0;
}

void renderer_submit(renderer_t* renderer, const draw_list_t* list) {
	if (!renderer || !list) { return; }

	renderer->view = list->view;
	renderer->view_projection = list->view_projection;

	if (list->count > 0) {
		void* commands = nb_array_grow(renderer->commands, &renderer->command_capacity, list->count, sizeof(*renderer->commands));
		if (!commands) {
			renderer->command_count = 0;
			return;
		}

		renderer->commands = commands;
		memcpy(renderer->commands, list->commands, (size_t)list->count * sizeof(draw_command_t));
	}

	renderer->command_count = list->count;
}

static void renderer_draw_command(renderer_t* renderer, const draw_command_t* command) {
	if (!renderer || !renderer->framebuffer || !command) { return; }

	const mesh_t* mesh = command->mesh;
	const material_t* material = command->material;
	if (!mesh || !mesh->vertices || !mesh->triangles || !material) { return; }
	if (!renderer_reserve(renderer, mesh->vertex_count, mesh->triangle_count * 2)) { return; }

	const render_config_t* config = renderer->config;
	mat4_t local_model = command->model;

	for (int i = 0; i < mesh->vertex_count; i++) {
		const vertex_t* vertex = &mesh->vertices[i];
		vec4_t world4 = mat4_transform(&local_model, (vec4_t){ vertex->position.x, vertex->position.y, vertex->position.z, 1.0f });
		vec4_t view4 = mat4_transform(&renderer->view, world4);
		vec4_t clip = mat4_transform(&renderer->view_projection, world4);

		projected_vertex_t* projected = &renderer->projected[i];
		projected->clip = clip;
		projected->x = 0.0f;
		projected->y = 0.0f;
		projected->inv_w = 0.0f;
		projected->u = vertex->u;
		projected->v = vertex->v;

		int color_r = 0;
		int color_g = 0;
		int color_b = 0;

		rgb555_unpack(vertex->color, &color_r, &color_g, &color_b);
		projected->r = (float)color_r * command->tint.x;
		projected->g = (float)color_g * command->tint.y;
		projected->b = (float)color_b * command->tint.z;

		float distance = -view4.z;
		float fog = 0.0f;

		if (config->fog_enabled && material->fog_enabled && config->fog_far != config->fog_near) { fog = (distance - config->fog_near) / (config->fog_far - config->fog_near); }
		projected->fog = clamp01(fog);

		renderer->world[i] = (vec3_t){ world4.x, world4.y, world4.z };

		renderer_project_vertex(renderer, projected);
	}

	int triangle_count = 0;

	for (int i = 0; i < mesh->triangle_count; i++) {
		const triangle_t* source = &mesh->triangles[i];

		if (source->a < 0 || source->b < 0 || source->c < 0) { continue; }
		if (source->a >= mesh->vertex_count || source->b >= mesh->vertex_count || source->c >= mesh->vertex_count) { continue; }

		const projected_vertex_t* base[3] = { &renderer->projected[source->a], &renderer->projected[source->b], &renderer->projected[source->c] };
		const vec3_t* world[3] = { &renderer->world[source->a], &renderer->world[source->b], &renderer->world[source->c] };
		int inside[3];
		int inside_count = 0;

		for (int k = 0; k < 3; k++) {
			inside[k] = base[k]->clip.w > config->near_plane;
			if (inside[k]) { inside_count++; }
		}

		if (config->reject_near_triangles && inside_count < 3) {
			renderer->near_culled_triangles++;
			renderer->culled_triangles++;
			continue;
		}

		if (inside_count == 0) {
			renderer->near_culled_triangles++;
			renderer->culled_triangles++;
			continue;
		}

		if (inside_count == 3) {
			renderer_emit_triangle(renderer, &triangle_count, base[0], base[1], base[2], world[0], world[1], world[2], material);
			continue;
		}

		projected_vertex_t polygon[4];
		int polygon_count = 0;

		for (int k = 0; k < 3; k++) {
			int next = (k + 1) % 3;

			if (inside[k] != inside[next]) {
				float t = (config->near_plane - base[k]->clip.w) / (base[next]->clip.w - base[k]->clip.w);
				projected_vertex_t clipped = renderer_lerp_vertex(base[k], base[next], t);
				clipped.clip.w = nextafterf(config->near_plane, INFINITY);
				renderer_project_vertex(renderer, &clipped);
				polygon[polygon_count++] = clipped;
			}

			if (inside[next]) {
				polygon[polygon_count++] = *base[next];
			}
		}

		for (int k = 1; k + 1 < polygon_count; k++) {
			renderer_emit_triangle(renderer, &triangle_count, &polygon[0], &polygon[k], &polygon[k + 1], world[0], world[1], world[2], material);
		}
	}

	renderer->drawn_triangles += triangle_count;

	if (triangle_count > 1) { qsort(renderer->triangles, (size_t)triangle_count, sizeof(projected_triangle_t), triangle_compare); }

	nb_blend_mode_t blend_mode = config->xray_enabled ? NB_BLEND_ADD : material->blend_mode;

	if (config->wireframe_enabled) {
		nb_blend_mode_t wire_blend = config->xray_enabled ? NB_BLEND_ADD : NB_BLEND_NONE;
		float wire_r = 40.0f * command->tint.x;
		float wire_g = 220.0f * command->tint.y;
		float wire_b = 180.0f * command->tint.z;

		for (int i = 0; i < triangle_count; i++) {
			const projected_triangle_t* triangle = &renderer->triangles[i];
			framebuffer_draw_line(renderer->framebuffer, (int)triangle->v[0].x, (int)triangle->v[0].y, (int)triangle->v[1].x, (int)triangle->v[1].y, wire_r, wire_g, wire_b, wire_blend);
			framebuffer_draw_line(renderer->framebuffer, (int)triangle->v[1].x, (int)triangle->v[1].y, (int)triangle->v[2].x, (int)triangle->v[2].y, wire_r, wire_g, wire_b, wire_blend);
			framebuffer_draw_line(renderer->framebuffer, (int)triangle->v[2].x, (int)triangle->v[2].y, (int)triangle->v[0].x, (int)triangle->v[0].y, wire_r, wire_g, wire_b, wire_blend);
		}
	}

	else {
		for (int i = 0; i < triangle_count; i++) { rasterize_triangle(renderer, &renderer->triangles[i], command->texture, blend_mode); }
	}
}

void renderer_flush(renderer_t* renderer) {
	if (!renderer) {
		return;
	}

	renderer->draw_calls = renderer->command_count;
	renderer->drawn_triangles = 0;
	renderer->culled_triangles = 0;
	renderer->near_culled_triangles = 0;

	for (int i = 0; i < renderer->command_count; i++) {
		renderer_draw_command(renderer, &renderer->commands[i]);
	}
}
