#include "resource/loader_png.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

typedef struct {
	int width;
	int height;
	int bit_depth;
	int color_type;
	int channels;
	int interlace;
	int palette_count;
	uint8_t palette[256 * 3];
} png_info_t;

static const uint8_t png_signature[8] = { 0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a };

static uint32_t png_be32(const uint8_t* p) {
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static int png_read_exact(FILE* file, void* buffer, size_t size) {
	return fread(buffer, 1, size, file) == size;
}

static int png_channels(int color_type, int bit_depth) {
	if (color_type == 0) {
		if (bit_depth != 1 && bit_depth != 2 && bit_depth != 4 && bit_depth != 8 && bit_depth != 16) { return -1; }
		return 1;
	}
	if (color_type == 2) {
		if (bit_depth != 8 && bit_depth != 16) { return -1; }
		return 3;
	}
	if (color_type == 3) {
		if (bit_depth != 1 && bit_depth != 2 && bit_depth != 4 && bit_depth != 8) { return -1; }
		return 1;
	}
	if (color_type == 4) {
		if (bit_depth != 8 && bit_depth != 16) { return -1; }
		return 2;
	}
	if (color_type == 6) {
		if (bit_depth != 8 && bit_depth != 16) { return -1; }
		return 4;
	}
	return -1;
}

static int png_parse_ihdr(const uint8_t* data, png_info_t* info) {
	uint32_t width = png_be32(data);
	uint32_t height = png_be32(data + 4);
	if (width <= 0 || height <= 0 || width > INT_MAX || height > INT_MAX) { return 0; }
	if (data[10] != 0 || data[11] != 0 || data[12] != 0) { return 0; }

	int channels = png_channels(data[9], data[8]);
	if (channels < 0) { return 0; }

	info->width = (int)width;
	info->height = (int)height;
	info->bit_depth = data[8];
	info->color_type = data[9];
	info->channels = channels;
	info->interlace = data[12];

	return 1;
}

static int png_parse_plte(const uint8_t* data, size_t length, png_info_t* info) {
	if (length == 0 || length % 3 != 0 || length > sizeof(info->palette)) { return 0; }
	info->palette_count = (int)(length / 3);
	memcpy(info->palette, data, length);
	return 1;
}

static int png_paeth(int a, int b, int c) {
	int p = a + b - c;
	int pa = abs(p - a);
	int pb = abs(p - b);
	int pc = abs(p - c);
	if (pa <= pb && pa <= pc) { return a; }
	if (pb <= pc) { return b; }
	return c;
}

static void png_unfilter(uint8_t* raw, size_t row_bytes, int height, int bpp) {
	size_t stride = row_bytes + 1;
	for (int y = 0; y < height; y++) {
		uint8_t* row = raw + (size_t)y * stride;
		uint8_t* previous = y > 0 ? raw + (size_t)(y - 1) * stride : NULL;
		int filter = row[0];
		for (size_t i = 0; i < row_bytes; i++) {
			int a = i >= (size_t)bpp ? row[1 + i - bpp] : 0;
			int b = previous ? previous[1 + i] : 0;
			int c = previous && i >= (size_t)bpp ? previous[1 + i - bpp] : 0;
			int value = row[1 + i];
			if (filter == 1) { value += a; }
			else if (filter == 2) { value += b; }
			else if (filter == 3) { value += (a + b) / 2; }
			else if (filter == 4) { value += png_paeth(a, b, c); }
			row[1 + i] = (uint8_t)value;
		}
	}
}

static int png_palette_color(const png_info_t* info, int index, uint8_t* rgb) {
	if (index < 0 || index >= info->palette_count) { return 0; }
	rgb[0] = info->palette[index * 3];
	rgb[1] = info->palette[index * 3 + 1];
	rgb[2] = info->palette[index * 3 + 2];
	return 1;
}

static int png_convert(const uint8_t* raw, size_t row_bytes, const png_info_t* info, image_t* image) {
	if (info->color_type == 3 && info->palette_count == 0) { return 0; }

	size_t count = (size_t)info->width * (size_t)info->height;
	if (count > SIZE_MAX / 3 || info->width <= 0 || info->height <= 0) { return 0; }

	image->rgb = (uint8_t*)malloc(count * 3);
	if (!image->rgb) { return 0; }

	size_t stride = row_bytes + 1;
	for (int y = 0; y < info->height; y++) {
		const uint8_t* row = raw + (size_t)y * stride + 1;
		for (int x = 0; x < info->width; x++) {
			uint8_t rgb[3] = { 0, 0, 0 };

			if (info->bit_depth >= 8) {
				int step = info->bit_depth == 16 ? 2 : 1;
				const uint8_t* sample = row + (size_t)x * (size_t)info->channels * step;
				if (info->color_type == 0 || info->color_type == 4) {
					rgb[0] = sample[0];
					rgb[1] = sample[0];
					rgb[2] = sample[0];
				}
				else if (info->color_type == 2 || info->color_type == 6) {
					rgb[0] = sample[0];
					rgb[1] = sample[step];
					rgb[2] = sample[2 * step];
				}
				else if (!png_palette_color(info, sample[0], rgb)) {
					return 0;
				}
			}
			else {
				int bit = x * info->bit_depth;
				int index = (row[bit / 8] >> (8 - info->bit_depth - bit % 8)) & ((1 << info->bit_depth) - 1);
				if (info->color_type == 0) {
					int max_value = (1 << info->bit_depth) - 1;
					uint8_t gray = (uint8_t)((index * 255) / max_value);
					rgb[0] = gray;
					rgb[1] = gray;
					rgb[2] = gray;
				}
				else if (!png_palette_color(info, index, rgb)) {
					return 0;
				}
			}

			size_t offset = ((size_t)y * (size_t)info->width + (size_t)x) * 3;
			image->rgb[offset] = rgb[0];
			image->rgb[offset + 1] = rgb[1];
			image->rgb[offset + 2] = rgb[2];
		}
	}

	image->width = info->width;
	image->height = info->height;

	return 1;
}

static int png_decode(const uint8_t* idat, size_t idat_size, const png_info_t* info, image_t* image) {
	if ((size_t)info->width > SIZE_MAX / (size_t)info->height) { return 0; }

	size_t row_bytes = ((size_t)info->width * (size_t)info->channels * (size_t)info->bit_depth + 7) / 8;
	if (row_bytes + 1 > SIZE_MAX / (size_t)info->height) { return 0; }

	size_t raw_size = (row_bytes + 1) * (size_t)info->height;
	uint8_t* raw = (uint8_t*)malloc(raw_size);
	if (!raw) { return 0; }

	uLongf destination_size = (uLongf)raw_size;
	int status = uncompress(raw, &destination_size, idat, (uLong)idat_size);
	if (status != Z_OK || (size_t)destination_size != raw_size) {
		free(raw);
		return 0;
	}

	int bpp = (info->channels * info->bit_depth + 7) / 8;
	if (bpp < 1) { bpp = 1; }

	for (int y = 0; y < info->height; y++) {
		if (raw[(size_t)y * (row_bytes + 1)] > 4) {
			free(raw);
			return 0;
		}
	}

	png_unfilter(raw, row_bytes, info->height, bpp);
	int ok = png_convert(raw, row_bytes, info, image);
	free(raw);
	return ok;
}

static int png_read_chunk(FILE* file, uint32_t* length, uint8_t type[4]) {
	uint8_t header[8];
	if (!png_read_exact(file, header, sizeof(header))) { return 0; }
	*length = png_be32(header);
	memcpy(type, header + 4, 4);
	return 1;
}

int image_load_png_stream(FILE* file, image_t* image) {
	if (!file || !image) { return 0; }

	image->width = 0;
	image->height = 0;
	image->rgb = NULL;

	uint8_t signature[8];
	if (!png_read_exact(file, signature, sizeof(signature))) { return 0; }
	if (memcmp(signature, png_signature, sizeof(signature)) != 0) { return 0; }

	png_info_t info;
	memset(&info, 0, sizeof(info));

	uint8_t* idat = NULL;
	size_t idat_size = 0;
	uint8_t chunk[768];
	uint8_t type[4] = { 0, 0, 0, 0 };
	uint32_t length = 0;
	int got_ihdr = 0;
	int got_iend = 0;
	int ok = 0;

	while (png_read_chunk(file, &length, type)) {
		if (memcmp(type, "IDAT", 4) == 0) {
			if (length == 0 || length > SIZE_MAX - idat_size) { goto done; }
			uint8_t* next = (uint8_t*)realloc(idat, idat_size + length);
			if (!next) { goto done; }
			idat = next;
			if (!png_read_exact(file, idat + idat_size, length)) { goto done; }
			idat_size += length;
		}
		else {
			if (length > sizeof(chunk)) {
				if (fseek(file, (long)length, SEEK_CUR) != 0) { goto done; }
			}
			else {
				if (!png_read_exact(file, chunk, length)) { goto done; }
				if (memcmp(type, "IHDR", 4) == 0 && !got_ihdr) {
					if (length != 13 || !png_parse_ihdr(chunk, &info)) { goto done; }
					got_ihdr = 1;
				}
				else if (memcmp(type, "PLTE", 4) == 0 && !png_parse_plte(chunk, length, &info)) {
					goto done;
				}
			}
		}

		if (fseek(file, 4, SEEK_CUR) != 0) { goto done; }

		if (memcmp(type, "IEND", 4) == 0) {
			got_iend = 1;
			break;
		}
	}

	if (!got_ihdr || !got_iend || idat_size == 0) { goto done; }
	ok = png_decode(idat, idat_size, &info, image);

done:
	free(idat);
	if (!ok) { image_free(image); }
	return ok;
}
