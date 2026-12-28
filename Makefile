BLOCKSDS ?= /opt/wonderful/thirdparty/blocksds/core
WONDERFUL_TOOLCHAIN ?= /opt/wonderful
CC_ARM := $(WONDERFUL_TOOLCHAIN)/toolchain/gcc-arm-none-eabi/bin/arm-none-eabi-gcc
SPECS := $(BLOCKSDS)/sys/crts/ds_arm9.specs
ARCH := -mthumb -mcpu=arm946e-s+nofp
CFLAGS_ARM := $(ARCH) -O2 -Wall -Wextra -Werror -fmax-errors=3 -DARM9 -D__NDS__ -D__BLOCKSDS__ -ffunction-sections -fdata-sections -Isource -I$(BLOCKSDS)/libs/libnds/include -specs=$(SPECS)
ifneq ($(wildcard build/package_data.h),)
CFLAGS_ARM += -DHAVE_PACKAGE -Ibuild
build/main.o: build/package_data.h
endif
ifneq ($(wildcard build/bsp_data.h),)
CFLAGS_ARM += -DHAVE_BSP -Ibuild
build/main.o: build/bsp_data.h
endif
SDK_IMAGE := skylyrac/blocksds@sha256:c5f19b95d9c2f312e6a68ea244d2ed5120203b4b82af9785937a349096f8e5e4
ARM7 := build/diagnostic-arm7.elf
ARM7_AUDIO :=
ifneq ($(wildcard build/weapons.h),)
CFLAGS_ARM += -DHAVE_WEAPONS
build/main.o: build/weapons.h
endif
ifneq ($(wildcard build/audio/vortex.s3m),)
CFLAGS_ARM += -DHAVE_AUDIO -Ibuild/audio -I$(BLOCKSDS)/libs/maxmod/include
ifneq ($(wildcard build/actor_sound_ids.h),)
CFLAGS_ARM += -DHAVE_ACTOR_AUDIO
build/main.o: build/sfx8/actor_sound_ids.h
endif
AUDIO_LIBS := -L$(BLOCKSDS)/libs/maxmod/lib -lmm9
AUDIO_OBJS := build/soundbank.o
build/music_player.o: arm7/maxmod/core/mas.c $(wildcard arm7/maxmod/core/*.h arm7/maxmod/ds/arm7/*.h) Makefile
	$(CC_ARM) -mthumb -mcpu=arm7tdmi -Os -std=gnu23 -fomit-frame-pointer -DARM7 -D__NDS__ -ffunction-sections -fdata-sections -Iarm7/maxmod -I$(BLOCKSDS)/libs/maxmod/include -specs=$(BLOCKSDS)/sys/crts/ds_arm7.specs -c $< -o $@
build/diagnostic-arm7.elf: arm7/main.c build/music_player.o
ARM7_AUDIO := build/music_player.o -DUSE_MAXMOD -I$(BLOCKSDS)/libs/maxmod/include -L$(BLOCKSDS)/libs/maxmod/lib -lmm7
build/main.o: build/audio/soundbank.h
ifeq ($(wildcard build/nitrofs/maps/vortex.uds),)
build/main.o: build/audio/soundbank_bin.h
endif
MUSIC_FILES := $(patsubst build/audio/%,build/music8/%,$(wildcard build/audio/*.s3m))
$(MUSIC_FILES) &: tools/prepare_music.py tools/prepare_sfx.py $(wildcard build/audio/*.s3m)
	python3 tools/prepare_music.py
SFX_FILES := $(sort build/sfx8/monster_alert.wav $(patsubst build/audio/%,build/sfx8/%,$(wildcard build/audio/*.wav)))
SFX_HEADER := $(patsubst build/%,build/sfx8/%,$(wildcard build/actor_sound_ids.h))
# Python runs on the host before Docker starts. Native make can stage it here.
$(SFX_FILES) $(SFX_HEADER) &: tools/prepare_sfx.py prebuilt/monster_alert.wav $(wildcard prebuilt/female/*.wav) $(wildcard build/audio/*.wav build/actor_sound_ids.h)
	python3 tools/prepare_sfx.py
# Append UI samples to preserve the numbering of existing campaign effects.
MENU_SOUNDS := prebuilt/menu_move.wav prebuilt/menu_enter.wav prebuilt/thunder.wav prebuilt/flight_mflare2.wav prebuilt/flight_swmp10.wav prebuilt/flight_wind01.wav $(sort $(wildcard prebuilt/nyleve/*.wav)) prebuilt/flight_call2b.wav prebuilt/flight_cough1n.wav
build/game_menu.o: build/audio/soundbank.h source/menu_state.h
build/main.o build/game_menu.o build/save_game.o: source/game_menu.h source/save_game.h source/campaign.h
build/unreal_hud.o build/game_menu.o: source/sights.h source/unreal_hud.h source/game_menu.h
build/game_menu.o build/diagnostics.o: prebuilt/intro75_sizes.h
build/game_menu.o: source/flyby.h source/sky63.h source/actors71.h source/torch66.h prebuilt/sky75.h
build/audio/soundbank.bin: prebuilt/flight.it $(MUSIC_FILES) $(SFX_FILES) $(MENU_SOUNDS) Makefile
	$(BLOCKSDS)/tools/mmutil/mmutil -d build/music8/vortex.s3m $(filter-out build/music8/vortex.s3m,$(MUSIC_FILES)) prebuilt/flight.it $(SFX_FILES) $(MENU_SOUNDS) -o $@ -h build/audio/soundbank.h
build/audio/soundbank.h: build/audio/soundbank.bin
build/audio/soundbank_bin.c: build/audio/soundbank.bin
	$(BLOCKSDS)/tools/bin2c/bin2c $< build/audio
build/audio/soundbank_bin.h: build/audio/soundbank_bin.c
build/soundbank.o: build/audio/soundbank_bin.c
	$(CC_ARM) $(CFLAGS_ARM) -c $< -o $@
endif
ifneq ($(wildcard build/textures.h),)
CFLAGS_ARM += -DHAVE_TEXTURES
build/main.o: build/textures.h
endif
ifneq ($(wildcard build/nitrofs/maps/vortex.uds),)
CFLAGS_ARM += -DHAVE_CAMPAIGN -DHAVE_BSP -DHAVE_TEXTURES -Ibuild
NITRO_ARGS := -d build/nitrofs
build/game_menu.o: prebuilt/menu79.h source/menu_water.h
build/nitrofs/textures/menu.bin: prebuilt/menu76.bin prebuilt/menu79.panel tools/menu79.py
	@mkdir -p $(@D)
	python3 tools/menu79.py
AUDIO_OBJS :=
build/nitrofs/soundbank.bin: build/audio/soundbank.bin
	@test $< -ef $@ || ln -f $< $@ || cp $< $@
build/nitrofs/maps/vortex.pvs: build/nitrofs/maps/vortex.uds build/vortex_props.h
	python3 tools/prepare_visibility.py
build/main.o: source/vortex_lighting.h source/mover_strips.h source/world_strips.h source/visibility_budget.h
build/nitrofs/maps/vortex.lit: build/nitrofs/maps/vortex.uds prebuilt/vortex.lit.gz tools/prepare_lighting.py
	python3 tools/prepare_lighting.py $@
build/nitrofs/maps/nyleve.lit build/nitrofs/maps/nyleve.pvs: build/nitrofs/maps/nyleve.uds tools/prepare_lighting.py
	python3 tools/prepare_lighting.py $@
build/campaign.o: source/nyleve_pawns.h source/nyleve_orders.h prebuilt/nyleve_paths.h prebuilt/nyleve_orders.h prebuilt/nyleve_skill.h
build/nitrofs/maps/nyleve.sky: prebuilt/nyleve.sky.gz build/nitrofs/maps/nyleve.uds tools/prepare_lighting.py
	python3 tools/prepare_lighting.py $@
build/nitrofs/maps/nyleve.fx: prebuilt/nyleve.fx.gz build/nitrofs/maps/nyleve.uds tools/prepare_lighting.py
	python3 tools/prepare_lighting.py $@
build/main.o: source/nyleve_fx.h source/nyleve_sky.h source/nyleve_models.h prebuilt/nyleve_models.h prebuilt/nyleve_glows.h prebuilt/nyleve_trim.h
build/nitrofs/maps/nyleve.models: prebuilt/nyleve.models.gz build/nitrofs/maps/nyleve.uds tools/prepare_lighting.py
	python3 tools/prepare_lighting.py $@
build/nitrofs/maps/nyleve.pvs: prebuilt/nyleve.pvs.gz
build/nitrofs/maps/nyleve.lit: prebuilt/nyleve.lit.gz
build/nitrofs/maps/nyleve.links: build/nitrofs/maps/nyleve.lit prebuilt/nyleve86.links
build/nitrofs/maps/vortex.links: build/nitrofs/maps/vortex.lit prebuilt/vortex78.links
build/nitrofs/maps/%.links: build/nitrofs/maps/%.uds source/world_strips.h tools/prepare_world_links.py
	python3 tools/prepare_world_links.py $*
build/nitrofs/weapons/weapon64.bin: prebuilt/weapon64.bin
	mkdir -p $(@D)
	cp $< $@
VX64 := $(addprefix build/nitrofs/textures/,vortex64.bin props64.bin doors64.bin)
$(VX64): build/nitrofs/textures/%: prebuilt/%
	mkdir -p $(@D)
	cp $< $@
build/main.o: source/vortex64.h prebuilt/doors64.h
NITRO_DEPS := $(VX64) build/nitrofs/weapons/weapon64.bin build/nitrofs/maps/nyleve.sky build/nitrofs/maps/nyleve.fx build/nitrofs/maps/nyleve.models build/nitrofs/maps/nyleve.pvs build/nitrofs/maps/nyleve.lit build/nitrofs/maps/vortex.links build/nitrofs/maps/nyleve.links build/nitrofs/textures/menu.bin build/nitrofs/maps/vortex.lit build/nitrofs/maps/vortex.pvs $(wildcard build/nitrofs/maps/*.uds build/nitrofs/weapons/* build/nitrofs/textures/*) build/nitrofs/soundbank.bin
endif
ifneq ($(wildcard build/vortex_props.h),)
CFLAGS_ARM += -DHAVE_VORTEX_PROPS
CHARACTER_HEADER := build/character_strips.h
build/main.o: $(CHARACTER_HEADER)
$(CHARACTER_HEADER): build/vortex_props.h build/vortex_debris.h build/dispersion_assets.h tools/prepare_character_strips.py tools/triangle_strips.py
	python3 tools/prepare_character_strips.py
endif
ifneq ($(wildcard build/vortex_effects.h),)
CFLAGS_ARM += -DHAVE_WORLD_EFFECTS
build/main.o: build/vortex_effects.h
endif
ifneq ($(wildcard build/vortex_debris.h),)
CFLAGS_ARM += -DHAVE_DEBRIS
build/main.o: build/vortex_debris.h
endif
ifneq ($(wildcard build/procedural_textures.h),)
CFLAGS_ARM += -DHAVE_PROCEDURAL_TEXTURES
build/main.o: build/procedural_textures.h
endif
ifneq ($(wildcard build/surface_detail_assets.h),)
CFLAGS_ARM += -DHAVE_SURFACE_DETAIL
build/main.o: build/surface_detail_assets.h source/surface_detail.h
endif
ifneq ($(and $(wildcard build/nitrofs/maps/vortex.uds),$(wildcard build/surface_detail_assets.h),$(wildcard build/dispersion_assets.h),$(wildcard build/weapons.h)),)
CFLAGS_ARM += -DHAVE_WEAPON_STRIPS
STRIP_HEADER := build/weapon_strips.h
build/main.o: build/weapon_strips.h
build/weapon_strips.h: tools/prepare_weapon_strips.py tools/triangle_strips.py build/weapons.h build/surface_detail_assets.h build/nitrofs/weapons/automag-model.bin
	python3 tools/prepare_weapon_strips.py
endif
.DEFAULT_GOAL := all
ifeq ($(BENCHMARK),1)
CFLAGS_ARM += -include build/benchmark_config.h
build/main.o build/scene.o: build/benchmark_config.h
endif
ifneq ($(wildcard build/hud_assets.h),)
CFLAGS_ARM += -DHAVE_UNREAL_HUD -Ibuild
HUD_OBJ := build/unreal_hud.o build/game_menu.o build/save_game.o
build/unreal_hud.o: build/hud_assets.h
endif
ifneq ($(wildcard build/dispersion_assets.h),)
CFLAGS_ARM += -DHAVE_DISPERSION_ASSETS
build/main.o: build/dispersion_assets.h
endif

.PHONY: all docker docker-symbols symbols test clean
all: unreal-ds.nds
build/%.o: source/%.c source/world.h
	@mkdir -p build
	$(CC_ARM) $(CFLAGS_ARM) -MMD -MP -c $< -o $@
# ARM instructions give the hot BSP loops conditional execution and long multiply.
build/movers.o: source/movers.c
	$(CC_ARM) $(filter-out -mthumb,$(CFLAGS_ARM)) -marm -MMD -MP -c $< -o $@
build/scene.o: source/scene.c
	$(CC_ARM) $(filter-out -mthumb,$(CFLAGS_ARM)) -marm -MMD -MP -c $< -o $@
# Preserved reflection experiment; not linked into the production ROM.
build/mirror.itcm.o: source/mirror.c source/mirror.h
	$(CC_ARM) $(filter-out -mthumb,$(CFLAGS_ARM)) -marm -MMD -MP -c $< -o $@
build/diagnostic-arm7.elf: arm7/main.c source/diagnostics.h Makefile
	$(CC_ARM) -mthumb -mcpu=arm7tdmi -O2 -Wall -Wextra -Werror -fmax-errors=3 -DARM7 -D__NDS__ -D__BLOCKSDS__ -ffunction-sections -fdata-sections -Isource -I$(BLOCKSDS)/libs/libnds/include -specs=$(BLOCKSDS)/sys/crts/ds_arm7.specs -Wl,--gc-sections,-Map,build/diagnostic-arm7.map $< $(ARM7_AUDIO) -L$(BLOCKSDS)/libs/libnds/lib -Wl,--start-group -lnds7 -lc -Wl,--end-group -o $@
build/unreal-ds.elf: $(HUD_OBJ) build/vram_pool.o build/diagnostics.o build/main.o build/world.o build/package.o build/scene.o build/combat.o build/dispersion.o build/map_file.o build/player.o build/campaign.o build/movers.o $(AUDIO_OBJS)
	$(CC_ARM) $(ARCH) -specs=$(SPECS) -Wl,--gc-sections,-Map,build/unreal-ds.map $^ -L$(BLOCKSDS)/libs/libnds/lib -Wl,--start-group $(AUDIO_LIBS) -lnds9 -lm -lc -Wl,--end-group -o $@
unreal-ds.nds: build/unreal-ds.elf $(ARM7) Makefile $(NITRO_DEPS)
	$(BLOCKSDS)/tools/ndstool/ndstool -c build/campaign.nds -9 $< -7 $(ARM7) -b $(BLOCKSDS)/sys/icon.gif 'Unreal DS;Vortex and NyLeve port work;Campaign development' $(NITRO_ARGS)
	mv -f build/campaign.nds $@
docker: $(CHARACTER_HEADER) $(STRIP_HEADER) $(if $(NITRO_ARGS),build/nitrofs/maps/vortex.pvs build/nitrofs/maps/vortex.lit) $(MUSIC_FILES) $(SFX_FILES) $(SFX_HEADER)
	docker run --rm --user "$$(id -u):$$(id -g)" -v "$(CURDIR):/work" -w /work $(SDK_IMAGE) make
symbols: build/unreal-ds.elf
	$(WONDERFUL_TOOLCHAIN)/toolchain/gcc-arm-none-eabi/bin/arm-none-eabi-nm -S --defined-only $< > build/symbols.txt
docker-symbols: $(CHARACTER_HEADER) $(STRIP_HEADER) $(MUSIC_FILES) $(SFX_FILES) $(SFX_HEADER)
	docker run --rm --user "$$(id -u):$$(id -g)" -v "$(CURDIR):/work" -w /work $(SDK_IMAGE) make symbols
test:
	sh tests/save_game_test.sh
ifneq ($(wildcard build/audio/soundbank.bin),)
	python3 tests/sfx8_test.py
	python3 tests/music8_test.py
endif
	@mkdir -p build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Isource tests/ambient_test.c -o build/ambient_test
	./build/ambient_test
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Werror -fmax-errors=3 -fsanitize=address,undefined -Isource source/world.c tests/world_test.c -lm -o build/world_test
	./build/world_test
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Werror -fmax-errors=3 -fsanitize=address,undefined -Isource source/package.c tests/package_test.c -o build/package_test
	./build/package_test
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Werror -fmax-errors=3 -fsanitize=address,undefined -Isource source/scene.c tests/scene_test.c -lm -o build/scene_test
	./build/scene_test
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Werror -fmax-errors=3 -fsanitize=address,undefined -DRENDER_CPU_CULL=0 -Isource source/scene.c tests/render_options_test.c -lm -o build/render_options_off
	./build/render_options_off
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Werror -fmax-errors=3 -fsanitize=address,undefined -DRENDER_CPU_CULL=1 -Isource source/scene.c tests/render_options_test.c -lm -o build/render_options_on
	./build/render_options_on
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Werror -fmax-errors=3 -fsanitize=address,undefined -Isource source/scene.c source/mirror.c tests/mirror_test.c -lm -o build/mirror_test
	./build/mirror_test
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Werror -fmax-errors=3 -fsanitize=address,undefined -Isource source/scene.c source/combat.c tests/combat_test.c -lm -o build/combat_test
	./build/combat_test
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Werror -fmax-errors=3 -fsanitize=address,undefined -Isource source/dispersion.c tests/dispersion_test.c -o build/dispersion_test
	./build/dispersion_test
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Werror -fmax-errors=3 -fsanitize=address,undefined -Isource source/scene.c source/map_file.c tests/map_file_test.c -lm -o build/map_file_test
	./build/map_file_test
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Werror -fmax-errors=3 -fsanitize=address,undefined -Isource source/scene.c source/map_file.c tests/portal_test.c -lm -o build/portal_test
	./build/portal_test
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Werror -fmax-errors=3 -fsanitize=address,undefined -Isource source/scene.c source/map_file.c tests/model_visibility_test.c -lm -o build/model_visibility_test
	./build/model_visibility_test
	$(CC) -std=c11 -Wall -Wextra -Werror -fmax-errors=3 -Isource tests/prop_detail_test.c -o build/prop_detail_test
	./build/prop_detail_test
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Werror -fmax-errors=3 -fsanitize=address,undefined -Isource source/scene.c source/player.c tests/player_test.c -lm -o build/player_test
	./build/player_test
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Werror -fmax-errors=3 -fsanitize=address,undefined -Isource source/scene.c source/player.c source/movers.c tests/movers_test.c -lm -o build/movers_test
	./build/movers_test
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Werror -fmax-errors=3 -fsanitize=address,undefined -Isource source/scene.c source/player.c source/map_file.c source/combat.c source/dispersion.c source/campaign.c source/movers.c tests/campaign_test.c -lm -o build/campaign_test
	./build/campaign_test
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Werror -fmax-errors=3 -fsanitize=address,undefined -Isource source/scene.c source/player.c source/map_file.c source/combat.c source/dispersion.c source/campaign.c source/movers.c tests/vortex_logic_test.c -lm -o build/vortex_logic_test
	./build/vortex_logic_test
ifneq ($(wildcard build/nitrofs/maps/vortex.pvs),)
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Isource source/scene.c source/player.c source/map_file.c source/combat.c source/dispersion.c source/campaign.c source/movers.c tests/vortex_events.c -lm -o build/vortex_events
	./build/vortex_events
endif
	python3 tests/surface_detail_test.py
	python3 tests/texture_alpha_test.py
	python3 tests/fire_texture_test.py
	python3 tests/mirror_material_test.py
	python3 tests/quad_pack_test.py
	python3 tests/mesh_lod_test.py
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Werror -fmax-errors=3 -fsanitize=address,undefined -Isource source/scene.c tests/quad_scene_test.c -lm -o build/quad_scene_test
	./build/quad_scene_test
ifneq ($(wildcard build/bsp_data.h),)
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Werror -fmax-errors=3 -fsanitize=address,undefined -Isource -Ibuild source/scene.c tests/scene_integration.c -lm -o build/scene_integration
	./build/scene_integration
endif
ifneq ($(wildcard build/textures.h),)
ifneq ($(wildcard build/weapons.h),)
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Werror -fmax-errors=3 -fsanitize=address,undefined -Isource -Ibuild tests/asset_budget.c -o build/asset_budget
	./build/asset_budget
endif
endif
inspect:
	@mkdir -p build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -fmax-errors=3 -Isource source/package.c tools/inspect_package.c -o build/inspect_package
clean:
	rm -rf build unreal-ds.nds
-include $(wildcard build/*.d)

.PHONY: test-lighting
test-lighting: build/nitrofs/maps/vortex.lit
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Isource source/scene.c source/player.c source/map_file.c source/combat.c source/dispersion.c source/campaign.c source/movers.c tests/lighting_test.c -lm -o build/lighting_test
	./build/lighting_test
