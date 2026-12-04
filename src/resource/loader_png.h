#ifndef NB_RESOURCE_LOADER_PNG_H
#define NB_RESOURCE_LOADER_PNG_H

#include <stdio.h>

#include "resource/loader.h"

int image_load_png_stream(FILE* file, image_t* image);

#endif
