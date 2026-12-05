# Desktop simulator for the pet rig (openspec pet-parts-rig, design D12).
# Builds the REAL src/rig/ and the generated src/art/*_parts.c against LVGL
# v9.6.0 (the firmware's pinned version) + SDL2. No firmware main, nothing
# board-specific.
#
#   bun run sim                    (configure + build + run; args go to pet_sim)
#   cmake -S tools/sim -B tools/sim/build -DCMAKE_BUILD_TYPE=Release && cmake --build tools/sim/build -j
#   -DSIM_ASAN=ON                  AddressSanitizer build (arena overrun checks)
cmake_minimum_required(VERSION 3.16)
project(pet_sim C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_CXX_STANDARD 17)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
option(SIM_ASAN "Build with AddressSanitizer" OFF)
if(SIM_ASAN)
  add_compile_options(-fsanitize=address -fno-omit-frame-pointer -g)
  add_link_options(-fsanitize=address)
endif()

set(REPO ${CMAKE_CURRENT_SOURCE_DIR}/../..)
set(SRC ${REPO}/src)

find_package(SDL2 REQUIRED)
find_package(ZLIB REQUIRED)

# LVGL pinned to the firmware's version (platformio.ini: lvgl/lvgl@9.6.0).
include(FetchContent)
set(LV_CONF_PATH ${CMAKE_CURRENT_SOURCE_DIR}/lv_conf.h CACHE STRING "" FORCE)
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_USE_THORVG_INTERNAL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(lvgl
  GIT_REPOSITORY https://github.com/lvgl/lvgl.git
  GIT_TAG v9.6.0
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(lvgl)
# "lv_conf.h" resolves to tools/sim/lv_conf.h (which includes the firmware's
# include/lv_conf.h by relative path); the repo's include/ is NOT on the path.
target_include_directories(lvgl PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE)
target_link_libraries(lvgl PUBLIC SDL2::SDL2)

file(GLOB RIG_SOURCES CONFIGURE_DEPENDS ${SRC}/rig/*.cpp)
# The candy chrome (candy-redesign): theme, action bar, icons and the Fredoka fonts
# are LVGL-only, so the sim builds the real files and can look-check them.
file(GLOB UI_FONTS CONFIGURE_DEPENDS ${SRC}/ui/fonts/*.c)
set(UI_SOURCES ${SRC}/ui/theme.cpp ${SRC}/ui/actionbar.cpp ${SRC}/ui/hud.cpp ${SRC}/ui/fx.cpp ${SRC}/ui/decor.cpp ${SRC}/ui/egg.cpp ${SRC}/ui/namepad.cpp ${SRC}/ui/gift.cpp ${SRC}/ui/bath.cpp ${SRC}/ui/bedtime.cpp ${SRC}/ui/playmenu.cpp ${SRC}/ui/gameshell.cpp ${SRC}/ui/catchgame.cpp ${SRC}/ui/memorygame.cpp ${SRC}/ui/pethit.cpp ${SRC}/ui/drink.cpp ${SRC}/core/play.cpp ${SRC}/play/tricks.cpp ${SRC}/core/life.cpp ${SRC}/core/care.cpp ${SRC}/core/season.cpp ${SRC}/core/text.cpp ${SRC}/ui/icons.c
    ${SRC}/render/draw.cpp ${UI_FONTS})
# The firmware's foreground effects (src/anim/engine.cpp: the thought bubble) with the real species
# descriptors and procedural art; pet_view_shim.cpp stands in for anim/pet_view.cpp over the sim's rig.
file(GLOB SPECIES_SOURCES CONFIGURE_DEPENDS ${SRC}/species/*.cpp)
set(ANIM_SOURCES ${SRC}/anim/engine.cpp ${SRC}/ui.cpp ${SRC}/core/sky.cpp ${SPECIES_SOURCES} pet_view_shim.cpp)
file(GLOB PART_SETS CONFIGURE_DEPENDS ${SRC}/art/*_parts.c)
file(GLOB PROP_SETS CONFIGURE_DEPENDS ${SRC}/art/*_props.c)   # the animals' own food (catch)
add_executable(pet_sim
  main.cpp
  app.cpp
  ${RIG_SOURCES}
  ${UI_SOURCES}
  ${ANIM_SOURCES}
  ${PART_SETS}
  ${PROP_SETS})
target_include_directories(pet_sim PRIVATE ${SRC} ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(pet_sim PRIVATE SIM_DEBUG)
# SIM_HAVE_<SPECIES> per generated part set, so app.cpp lists only cut species
# (--species NAME).
foreach(ps ${PART_SETS})
  get_filename_component(stem ${ps} NAME_WE)
  string(REGEX REPLACE "_parts$" "" sp ${stem})
  string(TOUPPER ${sp} SP)
  target_compile_definitions(pet_sim PRIVATE SIM_HAVE_${SP})
endforeach()
target_link_libraries(pet_sim PRIVATE lvgl SDL2::SDL2 ZLIB::ZLIB)
