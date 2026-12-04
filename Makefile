CC := cc
CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -MMD -MP -I. -Isrc -Ibuild/generated -Ithird_party/joltc/include $(shell pkg-config --cflags sdl2)
CXXFLAGS := -std=c++17 -Wall -Wextra -Wpedantic -MMD -MP -I. -Isrc -Ibuild/generated -Ithird_party/joltc/include $(shell pkg-config --cflags sdl2)
LDFLAGS := $(shell pkg-config --libs sdl2) -lm -lz
BUILD_DIR := build
JOLTC_BUILD := $(BUILD_DIR)/joltc
JOLTC_LIB := $(JOLTC_BUILD)/libjoltc.a
JOLT_LIB := $(JOLTC_BUILD)/_deps/joltphysics-build/libJolt.a
JOLTC_STAMP := $(JOLTC_BUILD)/.built
JOLTC_SOURCES := $(shell find third_party/joltc third_party/JoltPhysics -type f)
PHYSICS_LDFLAGS := -L$(JOLTC_BUILD) -L$(JOLTC_BUILD)/_deps/joltphysics-build -Wl,--start-group -ljoltc -lJolt -Wl,--end-group -lstdc++ -lpthread
GENERATED_DIR := $(BUILD_DIR)/generated
GENERATED_ASSET_HEADER := $(GENERATED_DIR)/editor_assets.h
EMBED_SCRIPT := tools/embed_assets.py
EMBED_ASSETS := assets/fonts/IBMPlexMono-Regular.ttf assets/fonts/IBMPlexMono-SemiBold.ttf $(wildcard assets/icons/*.svg)
SRC := $(shell find src -type f -name '*.c' ! -path 'src/test/*')
VENDOR_SRC := third_party/wren/wren.c
OBJ := $(patsubst src/%.c,$(BUILD_DIR)/%.o,$(SRC)) $(patsubst %.c,$(BUILD_DIR)/%.o,$(VENDOR_SRC))
DEP := $(OBJ:.o=.d)
TARGET := $(BUILD_DIR)/nodebench
TEST_SRC := src/test/test_frame.c src/test/test_scene.c src/test/test_wren.c src/test/test_collision.c src/test/test_audio.c
TEST_OBJ := $(BUILD_DIR)/test/test_frame.o $(BUILD_DIR)/test/test_scene.o $(BUILD_DIR)/test/test_wren.o $(BUILD_DIR)/test/test_collision.o $(BUILD_DIR)/test/test_audio.o
TEST_TARGET := $(BUILD_DIR)/test_frame
SCENE_TEST_TARGET := $(BUILD_DIR)/test_scene
WREN_TEST_TARGET := $(BUILD_DIR)/test_wren
COLLISION_TEST_TARGET := $(BUILD_DIR)/test_collision
PHYSICS_TEST_TARGET := $(BUILD_DIR)/test_physics
PHYSICS_TEST_OBJ := $(BUILD_DIR)/test/test_physics.o
AUDIO_TEST_TARGET := $(BUILD_DIR)/test_audio
DEPTH_TEST_TARGET := $(BUILD_DIR)/test_depth
DEPTH_TEST_OBJ := $(BUILD_DIR)/test/test_depth.o
EDITOR_FS_TEST_TARGET := $(BUILD_DIR)/test_editor_fs
EDITOR_FS_TEST_OBJ := $(BUILD_DIR)/test/test_editor_fs.o $(BUILD_DIR)/editor/editor_fs.o
EDITOR_DND_TEST_TARGET := $(BUILD_DIR)/test_editor_dnd
EDITOR_DND_TEST_OBJ := $(BUILD_DIR)/test/test_editor_dnd.o $(BUILD_DIR)/editor/editor_dnd.o $(BUILD_DIR)/editor/editor_fs.o $(BUILD_DIR)/core/math.o
CONFIG_ROOT_TEST_TARGET := $(BUILD_DIR)/test_config_root
CONFIG_ROOT_TEST_OBJ := $(BUILD_DIR)/test/test_config_root.o $(BUILD_DIR)/core/config.o
SCENE_DOC_TEST_TARGET := $(BUILD_DIR)/test_scene_doc
SCENE_DOC_TEST_OBJ := $(BUILD_DIR)/test/test_scene_doc.o
SCENE_DOC_TEST_LIB_OBJ := $(filter-out $(BUILD_DIR)/main.o,$(OBJ))
DYNAMIC_ARRAY_OBJ := $(BUILD_DIR)/core/dynamic_array.o
EDITOR_LIFECYCLE_TEST_TARGET := $(BUILD_DIR)/test_editor_lifecycle
EDITOR_LIFECYCLE_TEST_OBJ := $(BUILD_DIR)/test/test_editor_lifecycle.o
EDITOR_LIFECYCLE_TEST_LIB_OBJ := $(filter-out $(BUILD_DIR)/main.o,$(OBJ))
ASSET_DB_TEST_TARGET := $(BUILD_DIR)/test_asset_db
ASSET_DB_TEST_OBJ := $(BUILD_DIR)/test/test_asset_db.o
ASSET_DB_TEST_LIB_OBJ := $(DYNAMIC_ARRAY_OBJ) $(BUILD_DIR)/asset/asset_db.o
ASSET_SOURCE_TEST_TARGET := $(BUILD_DIR)/test_asset_source
ASSET_SOURCE_TEST_OBJ := $(BUILD_DIR)/test/test_asset_source.o
EXPORT_TEST_TARGET := $(BUILD_DIR)/test_export
EXPORT_TEST_OBJ := $(BUILD_DIR)/test/test_export.o
DYNAMIC_TEST_TARGET := $(BUILD_DIR)/test_dynamic
DYNAMIC_TEST_OBJ := $(BUILD_DIR)/test/test_dynamic.o
DYNAMIC_TEST_LIB_OBJ := $(filter-out $(BUILD_DIR)/main.o,$(OBJ))
RESOURCE_CREATE_TEST_TARGET := $(BUILD_DIR)/test_resource_create
RESOURCE_CREATE_TEST_OBJ := $(BUILD_DIR)/test/test_resource_create.o
RESOURCE_CREATE_TEST_LIB_OBJ := $(filter-out $(BUILD_DIR)/main.o,$(OBJ))
LAUNCHER_TEST_TARGET := $(BUILD_DIR)/test_launcher
LAUNCHER_TEST_OBJ := $(BUILD_DIR)/test/test_launcher.o
LAUNCHER_TEST_LIB_OBJ := $(filter-out $(BUILD_DIR)/main.o,$(OBJ))
PNG_TEST_TARGET := $(BUILD_DIR)/test_png
PNG_TEST_OBJ := $(BUILD_DIR)/test/test_png.o
PNG_TEST_LIB_OBJ := $(BUILD_DIR)/resource/loader_ppm.o $(BUILD_DIR)/resource/loader_png.o $(BUILD_DIR)/render/color.o
TEST_OUTPUT := $(BUILD_DIR)/test_frame.ppm
TEST_LIB_OBJ := $(DYNAMIC_ARRAY_OBJ) $(BUILD_DIR)/core/math.o $(BUILD_DIR)/core/config.o $(BUILD_DIR)/render/color.o $(BUILD_DIR)/render/texture.o $(BUILD_DIR)/render/mesh.o $(BUILD_DIR)/render/material.o $(BUILD_DIR)/render/draw_list.o $(BUILD_DIR)/render/framebuffer.o $(BUILD_DIR)/render/renderer.o
WREN_TEST_LIB_OBJ := $(DYNAMIC_ARRAY_OBJ) $(BUILD_DIR)/asset/asset_db.o $(BUILD_DIR)/core/math.o $(BUILD_DIR)/core/log.o $(BUILD_DIR)/core/platform.o $(BUILD_DIR)/scene/scene.o $(BUILD_DIR)/physics/collision.o $(BUILD_DIR)/physics/jolt_backend.o $(BUILD_DIR)/script/script.o $(BUILD_DIR)/script/wren_vm.o $(BUILD_DIR)/third_party/wren/wren.o $(BUILD_DIR)/resource/resource.o $(BUILD_DIR)/audio/audio.o $(BUILD_DIR)/audio/wav.o
PHYSICS_LINK_TARGETS := $(TARGET) $(SCENE_DOC_TEST_TARGET) $(ASSET_SOURCE_TEST_TARGET) $(EXPORT_TEST_TARGET) $(EDITOR_LIFECYCLE_TEST_TARGET) $(DYNAMIC_TEST_TARGET) $(RESOURCE_CREATE_TEST_TARGET) $(LAUNCHER_TEST_TARGET) $(WREN_TEST_TARGET) $(PHYSICS_TEST_TARGET)
$(PHYSICS_LINK_TARGETS): $(JOLTC_STAMP)
SCENE_TEST_LIB_OBJ := $(DYNAMIC_ARRAY_OBJ) $(BUILD_DIR)/core/math.o $(BUILD_DIR)/scene/scene.o
COLLISION_TEST_LIB_OBJ := $(DYNAMIC_ARRAY_OBJ) $(BUILD_DIR)/core/math.o $(BUILD_DIR)/scene/scene.o $(BUILD_DIR)/physics/collision.o
PHYSICS_TEST_LIB_OBJ := $(DYNAMIC_ARRAY_OBJ) $(BUILD_DIR)/core/math.o $(BUILD_DIR)/scene/scene.o $(BUILD_DIR)/physics/jolt_backend.o $(BUILD_DIR)/resource/resource.o
AUDIO_TEST_LIB_OBJ := $(DYNAMIC_ARRAY_OBJ) $(BUILD_DIR)/audio/audio.o $(BUILD_DIR)/audio/wav.o $(BUILD_DIR)/resource/resource.o

.PHONY: all run test assets smoke clean

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS) $(PHYSICS_LDFLAGS)

$(TEST_TARGET): $(BUILD_DIR)/test/test_frame.o $(TEST_LIB_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(SCENE_TEST_TARGET): $(BUILD_DIR)/test/test_scene.o $(SCENE_TEST_LIB_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(WREN_TEST_TARGET): $(BUILD_DIR)/test/test_wren.o $(WREN_TEST_LIB_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS) $(PHYSICS_LDFLAGS)

$(COLLISION_TEST_TARGET): $(BUILD_DIR)/test/test_collision.o $(COLLISION_TEST_LIB_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(PHYSICS_TEST_TARGET): $(PHYSICS_TEST_OBJ) $(PHYSICS_TEST_LIB_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS) $(PHYSICS_LDFLAGS)

$(AUDIO_TEST_TARGET): $(BUILD_DIR)/test/test_audio.o $(AUDIO_TEST_LIB_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(DEPTH_TEST_TARGET): $(DEPTH_TEST_OBJ) $(TEST_LIB_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(EDITOR_FS_TEST_TARGET): $(EDITOR_FS_TEST_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(EDITOR_DND_TEST_TARGET): $(EDITOR_DND_TEST_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(CONFIG_ROOT_TEST_TARGET): $(CONFIG_ROOT_TEST_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(SCENE_DOC_TEST_TARGET): $(SCENE_DOC_TEST_OBJ) $(SCENE_DOC_TEST_LIB_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS) $(PHYSICS_LDFLAGS)

$(ASSET_DB_TEST_TARGET): $(ASSET_DB_TEST_OBJ) $(ASSET_DB_TEST_LIB_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(ASSET_SOURCE_TEST_TARGET): $(ASSET_SOURCE_TEST_OBJ) $(filter-out $(BUILD_DIR)/main.o,$(OBJ))
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS) $(PHYSICS_LDFLAGS)

$(EXPORT_TEST_TARGET): $(EXPORT_TEST_OBJ) $(filter-out $(BUILD_DIR)/main.o,$(OBJ))
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS) $(PHYSICS_LDFLAGS)

$(EDITOR_LIFECYCLE_TEST_TARGET): $(EDITOR_LIFECYCLE_TEST_OBJ) $(EDITOR_LIFECYCLE_TEST_LIB_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS) $(PHYSICS_LDFLAGS)

$(DYNAMIC_TEST_TARGET): $(DYNAMIC_TEST_OBJ) $(DYNAMIC_TEST_LIB_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS) $(PHYSICS_LDFLAGS)

$(RESOURCE_CREATE_TEST_TARGET): $(RESOURCE_CREATE_TEST_OBJ) $(RESOURCE_CREATE_TEST_LIB_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS) $(PHYSICS_LDFLAGS)

$(LAUNCHER_TEST_TARGET): $(LAUNCHER_TEST_OBJ) $(LAUNCHER_TEST_LIB_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS) $(PHYSICS_LDFLAGS)

$(PNG_TEST_TARGET): $(PNG_TEST_OBJ) $(PNG_TEST_LIB_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(JOLTC_STAMP): $(JOLTC_SOURCES)
	mkdir -p $(JOLTC_BUILD)
	cmake -S third_party/joltc -B $(JOLTC_BUILD) -DJPH_MASTER_PROJECT=OFF -DJOLT_PHYSICS_ROOT=$(CURDIR)/third_party/JoltPhysics -DCMAKE_BUILD_TYPE=Distribution -DBUILD_SHARED_LIBS=OFF -DJPH_USE_DX12=OFF -DJPH_USE_VK=OFF -DJPH_USE_MTL=OFF -DJPH_USE_CPU_COMPUTE=OFF -DENABLE_OBJECT_STREAM=OFF
	cmake --build $(JOLTC_BUILD) --target joltc --parallel 4
	touch $@

$(GENERATED_ASSET_HEADER): $(EMBED_SCRIPT) $(EMBED_ASSETS)
	mkdir -p $(dir $@)
	python3 $(EMBED_SCRIPT) $@

$(BUILD_DIR)/editor/editor.o $(BUILD_DIR)/editor/editor_icons.o: $(GENERATED_ASSET_HEADER)
$(BUILD_DIR)/test/test_editor_lifecycle.o: $(GENERATED_ASSET_HEADER)

$(BUILD_DIR)/%.o: src/%.c
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD_DIR)/physics/jolt_backend.o: src/physics/jolt_backend.c $(JOLTC_STAMP)
	mkdir -p $(dir $@)
	g++ $(CXXFLAGS) -c -o $@ $<

$(BUILD_DIR)/third_party/%.o: third_party/%.c
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

run: all
	./$(TARGET)

smoke: all
	SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout 20s ./$(TARGET) --mode=launcher --max_frames=60

test: $(TEST_TARGET) $(SCENE_TEST_TARGET) $(WREN_TEST_TARGET) $(COLLISION_TEST_TARGET) $(PHYSICS_TEST_TARGET) $(AUDIO_TEST_TARGET) $(DEPTH_TEST_TARGET) $(EDITOR_FS_TEST_TARGET) $(EDITOR_DND_TEST_TARGET) $(CONFIG_ROOT_TEST_TARGET) $(SCENE_DOC_TEST_TARGET) $(ASSET_DB_TEST_TARGET) $(ASSET_SOURCE_TEST_TARGET) $(EXPORT_TEST_TARGET) $(EDITOR_LIFECYCLE_TEST_TARGET) $(DYNAMIC_TEST_TARGET) $(RESOURCE_CREATE_TEST_TARGET) $(LAUNCHER_TEST_TARGET) $(PNG_TEST_TARGET)
	./$(ASSET_DB_TEST_TARGET)
	./$(ASSET_SOURCE_TEST_TARGET)
	./$(EXPORT_TEST_TARGET)
	./$(EDITOR_LIFECYCLE_TEST_TARGET)
	./$(SCENE_DOC_TEST_TARGET)
	./$(SCENE_TEST_TARGET)
	./$(EDITOR_FS_TEST_TARGET)
	./$(EDITOR_DND_TEST_TARGET)
	./$(CONFIG_ROOT_TEST_TARGET)
	./$(WREN_TEST_TARGET)
	./$(COLLISION_TEST_TARGET)
	./$(PHYSICS_TEST_TARGET)
	./$(AUDIO_TEST_TARGET)
	./$(DEPTH_TEST_TARGET)
	./$(DYNAMIC_TEST_TARGET)
	./$(RESOURCE_CREATE_TEST_TARGET)
	./$(LAUNCHER_TEST_TARGET)
	./$(PNG_TEST_TARGET)
	./$(TEST_TARGET) $(TEST_OUTPUT)
	@read -r expected < tests/golden.sha256; \
	actual=$$(sha256sum $(TEST_OUTPUT) | cut -d' ' -f1); \
	if [ "$$actual" != "$$expected" ]; then \
		printf 'hash mismatch: %s != %s\n' "$$actual" "$$expected"; \
		exit 1; \
	fi; \
	printf 'test ok: %s\n' "$$actual"

clean:
	rm -rf $(BUILD_DIR)

-include $(DEP)
-include $(TEST_OBJ:.o=.d)
-include $(PHYSICS_TEST_OBJ:.o=.d)
-include $(DEPTH_TEST_OBJ:.o=.d)
-include $(EDITOR_FS_TEST_OBJ:.o=.d)
-include $(EDITOR_DND_TEST_OBJ:.o=.d)
-include $(CONFIG_ROOT_TEST_OBJ:.o=.d)
-include $(SCENE_DOC_TEST_OBJ:.o=.d)
-include $(ASSET_DB_TEST_OBJ:.o=.d)
-include $(ASSET_SOURCE_TEST_OBJ:.o=.d)
-include $(EXPORT_TEST_OBJ:.o=.d)
-include $(EDITOR_LIFECYCLE_TEST_OBJ:.o=.d)
-include $(DYNAMIC_TEST_OBJ:.o=.d)
-include $(RESOURCE_CREATE_TEST_OBJ:.o=.d)
-include $(LAUNCHER_TEST_OBJ:.o=.d)
-include $(PNG_TEST_OBJ:.o=.d)
