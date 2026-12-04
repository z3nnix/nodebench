#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "resource/loader.h"

static int read_file(const char* path, uint8_t** data, size_t* size) {
	FILE* file = fopen(path, "rb");
	if (!file) { return 0; }
	if (fseek(file, 0, SEEK_END) != 0) {
		fclose(file);
		return 0;
	}
	long length = ftell(file);
	if (length < 0 || fseek(file, 0, SEEK_SET) != 0) {
		fclose(file);
		return 0;
	}
	uint8_t* buffer = (uint8_t*)malloc((size_t)length);
	if (!buffer) {
		fclose(file);
		return 0;
	}
	if (fread(buffer, 1, (size_t)length, file) != (size_t)length) {
		free(buffer);
		fclose(file);
		return 0;
	}
	fclose(file);
	*data = buffer;
	*size = (size_t)length;
	return 1;
}

static int same_image(const image_t* a, const image_t* b) {
	if (a->width != b->width || a->height != b->height || !a->rgb || !b->rgb) { return 0; }
	size_t count = (size_t)a->width * (size_t)a->height * 3;
	return memcmp(a->rgb, b->rgb, count) == 0;
}

static int check_rgb(const image_t* image, size_t x, size_t y, const uint8_t* expected) {
	size_t offset = (y * (size_t)image->width + x) * 3;
	return memcmp(image->rgb + offset, expected, 3) == 0;
}

int main(void) {
	image_t image;
	memset(&image, 0, sizeof(image));

	const char* rgb_path = "examples/Endline/assets/textures/car_Albedo.png";
	if (!image_load(rgb_path, &image)) { return 1; }
	if (image.width != 256 || image.height != 256 || !image.rgb) {
		image_free(&image);
		return 1;
	}

	const uint8_t first[3] = { 221, 221, 223 };
	const uint8_t second[3] = { 200, 200, 202 };
	const uint8_t middle[3] = { 100, 96, 49 };
	const uint8_t last[3] = { 220, 219, 222 };
	if (!check_rgb(&image, 0, 0, first) || !check_rgb(&image, 1, 0, second)) {
		image_free(&image);
		return 1;
	}
	if (!check_rgb(&image, 128, 128, middle) || !check_rgb(&image, 255, 255, last)) {
		image_free(&image);
		return 1;
	}

	uint8_t* data = NULL;
	size_t size = 0;
	if (!read_file(rgb_path, &data, &size)) {
		image_free(&image);
		return 1;
	}

	image_t from_mem;
	memset(&from_mem, 0, sizeof(from_mem));
	int ok = image_load_mem(data, size, &from_mem) && same_image(&image, &from_mem);
	free(data);
	image_free(&from_mem);
	image_free(&image);
	if (!ok) { return 1; }

	const char* gray_path = "examples/Endline/assets/textures/car_Roughness.png";
	if (!image_load(gray_path, &image)) { return 1; }
	if (image.width != 256 || image.height != 256 || !image.rgb) {
		image_free(&image);
		return 1;
	}
	const uint8_t gray_first[3] = { 231, 231, 231 };
	const uint8_t gray_middle[3] = { 186, 186, 186 };
	ok = check_rgb(&image, 0, 0, gray_first) && check_rgb(&image, 128, 128, gray_middle);
	image_free(&image);
	if (!ok) { return 1; }

	const uint8_t invalid[8] = { 0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x00 };
	memset(&image, 0, sizeof(image));
	if (image_load_mem(invalid, sizeof(invalid), &image) || image.rgb) { return 1; }

	printf("png test ok\n");
	return 0;
}
