#include <stdio.h>

#include "render/framebuffer.h"
#include "render/renderer.h"

static int is_red(uint16_t color) {
	int r = 0;
	int g = 0;
	int b = 0;

	rgb555_unpack(color, &r, &g, &b);
	return r > 192 && g < 64 && b < 64;
}

static int is_green(uint16_t color) {
	int r = 0;
	int g = 0;
	int b = 0;

	rgb555_unpack(color, &r, &g, &b);
	return g > 192 && r < 64 && b < 64;
}

static int is_blue(uint16_t color) {
	int r = 0;
	int g = 0;
	int b = 0;

	rgb555_unpack(color, &r, &g, &b);
	return b > 192 && r < 64 && g < 64;
}

static int test_framebuffer_depth(framebuffer_t* framebuffer) {
	framebuffer_clear(framebuffer, rgb555_pack(0, 0, 0));
	framebuffer_write_depth(framebuffer, 16, 16, 255, 0, 0, NB_BLEND_NONE, 10.0f);
	framebuffer_write_depth(framebuffer, 16, 16, 0, 255, 0, NB_BLEND_NONE, 5.0f);
	framebuffer_write_depth(framebuffer, 16, 16, 0, 0, 255, NB_BLEND_NONE, 20.0f);
	if (!is_green(framebuffer->color[16 * framebuffer->width + 16])) { return 0; }

	framebuffer_clear_depth(framebuffer);
	framebuffer_write_depth(framebuffer, 16, 16, 0, 0, 255, NB_BLEND_NONE, 7.0f);
	return is_blue(framebuffer->color[16 * framebuffer->width + 16]);
}

static void make_quad(vertex_t* vertices, triangle_t* triangles, float z, uint16_t color) {
	vertices[0] = (vertex_t){ (vec3_t){ -1.0f, -1.0f, z }, 0.0f, 0.0f, color };
	vertices[1] = (vertex_t){ (vec3_t){ 1.0f, -1.0f, z }, 1.0f, 0.0f, color };
	vertices[2] = (vertex_t){ (vec3_t){ 1.0f, 1.0f, z }, 1.0f, 1.0f, color };
	vertices[3] = (vertex_t){ (vec3_t){ -1.0f, 1.0f, z }, 0.0f, 1.0f, color };
	triangles[0] = (triangle_t){ 0, 1, 2 };
	triangles[1] = (triangle_t){ 0, 2, 3 };
}

static int test_renderer_depth(framebuffer_t* framebuffer) {
	vertex_t near_vertices[4];
	triangle_t near_triangles[2];
	make_quad(near_vertices, near_triangles, 0.0f, rgb555_pack(255, 0, 0));

	vertex_t far_vertices[4];
	triangle_t far_triangles[2];
	make_quad(far_vertices, far_triangles, -2.0f, rgb555_pack(0, 255, 0));

	mesh_t near_mesh;
	mesh_init(&near_mesh, near_vertices, 4, near_triangles, 2);

	mesh_t far_mesh;
	mesh_init(&far_mesh, far_vertices, 4, far_triangles, 2);

	material_t material;
	material_init(&material, 0, NB_BLEND_NONE, NB_SHADE_GOURAUD, 1, (vec3_t){ 1.0f, 1.0f, 1.0f });

	renderer_t renderer;
	if (!renderer_init(&renderer, framebuffer)) {
		return 0;
	}

	draw_list_t list;
	draw_list_init(&list);

	mat4_t projection;
	mat4_t view;
	mat4_t model;
	mat4_perspective(&projection, 60.0f * 3.14159265f / 180.0f, (float)framebuffer->width / (float)framebuffer->height, 0.1f, 100.0f);
	mat4_look_at(&view, (vec3_t){ 0.0f, 0.0f, 5.0f }, (vec3_t){ 0.0f, 0.0f, 0.0f }, (vec3_t){ 0.0f, 1.0f, 0.0f });
	mat4_identity(&model);

	framebuffer_clear(framebuffer, rgb555_pack(0, 0, 0));
	draw_list_set_camera(&list, &view, &projection);
	draw_list_push(&list, &near_mesh, NULL, &material, &model);
	draw_list_push(&list, &far_mesh, NULL, &material, &model);
	renderer_submit(&renderer, &list);
	renderer_flush(&renderer);

	uint16_t center = framebuffer->color[16 * framebuffer->width + 16];

	draw_list_free(&list);
	renderer_shutdown(&renderer);

	return is_red(center);
}

static int test_near_clip(framebuffer_t* framebuffer, render_config_t* config) {
	vertex_t vertices[3];
	vertices[0] = (vertex_t){ (vec3_t){ 0.0f, 0.0f, 4.95f }, 0.0f, 0.0f, rgb555_pack(255, 0, 0) };
	vertices[1] = (vertex_t){ (vec3_t){ -0.1f, -0.1f, 4.0f }, 0.0f, 0.0f, rgb555_pack(255, 0, 0) };
	vertices[2] = (vertex_t){ (vec3_t){ 0.1f, -0.1f, 4.0f }, 1.0f, 0.0f, rgb555_pack(255, 0, 0) };
	triangle_t triangles[1] = { { 0, 1, 2 } };

	mesh_t mesh;
	mesh_init(&mesh, vertices, 3, triangles, 1);

	material_t material;
	material_init(&material, 0, NB_BLEND_NONE, NB_SHADE_GOURAUD, 1, (vec3_t){ 1.0f, 1.0f, 1.0f });

	renderer_t renderer;
	if (!renderer_init(&renderer, framebuffer)) { return 0; }

	draw_list_t list;
	draw_list_init(&list);

	mat4_t projection;
	mat4_t view;
	mat4_t model;
	mat4_perspective(&projection, 60.0f * 3.14159265f / 180.0f, (float)framebuffer->width / (float)framebuffer->height, 0.1f, 100.0f);
	mat4_look_at(&view, (vec3_t){ 0.0f, 0.0f, 5.0f }, (vec3_t){ 0.0f, 0.0f, 0.0f }, (vec3_t){ 0.0f, 1.0f, 0.0f });
	mat4_identity(&model);

	draw_list_set_camera(&list, &view, &projection);
	draw_list_push(&list, &mesh, NULL, &material, &model);
	framebuffer_clear(framebuffer, rgb555_pack(0, 0, 0));
	renderer_submit(&renderer, &list);
	renderer_flush(&renderer);
	uint16_t visible = framebuffer->color[17 * framebuffer->width + 16];
	uint16_t stray = framebuffer->color[10 * framebuffer->width + 8];

	config->reject_near_triangles = 1;
	framebuffer_clear(framebuffer, rgb555_pack(0, 0, 0));
	renderer_submit(&renderer, &list);
	renderer_flush(&renderer);
	uint16_t rejected = framebuffer->color[17 * framebuffer->width + 16];

	config->reject_near_triangles = 0;
	draw_list_free(&list);
	renderer_shutdown(&renderer);

	return visible != 0 && stray == 0 && rejected == 0;
}

int main(void) {
	render_config_t config;
	render_config_init(&config);
	config.width = 32;
	config.height = 32;
	config.near_plane = 0.1f;
	config.far_plane = 100.0f;
	config.dither_enabled = 0;
	config.cull_backfaces = 0;
	config.reject_near_triangles = 0;
	config.fog_enabled = 0;
	config.blend_mode = NB_BLEND_NONE;
	config.shade_mode = NB_SHADE_GOURAUD;

	framebuffer_t framebuffer;
	if (!framebuffer_init(&framebuffer, &config)) {
		return 1;
	}

	int ok = test_framebuffer_depth(&framebuffer);
	ok = ok && test_renderer_depth(&framebuffer);
	ok = ok && test_near_clip(&framebuffer, &config);

	framebuffer_shutdown(&framebuffer);

	if (!ok) {
		return 1;
	}

	printf("depth test ok\n");
	return 0;
}
