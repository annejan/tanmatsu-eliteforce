# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Raven's two modules, efgame (game, cgame and the scripts) and efui (the menus), as files of their own: on a PC they are
# libefgame.so and libefui.so. Nothing of them is in the app. Each is a static library here, which the project's CMakeLists.txt
# links after the app (link_module.py), at the address of the app's area for it. The engine's port/ef_modules.c loads them.
# Raven's code is not in this repository: upstream/cut_efgame, made with raven/game.patch. It has Raven's licence (raven/).
if(CMAKE_BUILD_EARLY_EXPANSION)
    idf_component_register()
    return()
endif()
idf_component_register(PRIV_REQUIRES freertos)
idf_build_get_property(python PYTHON)
set(HERE ${CMAKE_CURRENT_LIST_DIR})
get_filename_component(G ${HERE}/../../upstream/cut_efgame ABSOLUTE)
set(S ${G}/src)
if(NOT EXISTS ${S}/game/g_main.cpp)
    message(FATAL_ERROR "Raven's code is not in upstream/cut_efgame: run tools/getengine.sh (raven/README.md)")
endif()
string(REGEX REPLACE "gcc$" "" tools ${CMAKE_C_COMPILER})

# Not PlayerOverbouncePrediction.cpp: what it needs, overbounce_prediction, has no licence of its own and is not used.
file(GLOB_RECURSE speedrun ${S}/speedrun/*.cpp ${S}/speedrun/*.c)
list(FILTER speedrun EXCLUDE REGEX "[Oo]verbounce")
file(GLOB game ${S}/game/*.cpp ${S}/cgame/*.cpp ${S}/icarus/*.cpp)
list(FILTER game EXCLUDE REGEX "/(bg_lib|Interface|Interpreter|Tokenizer)\\.cpp$")
list(APPEND game ${speedrun} ${S}/ui/gameinfo.cpp)
file(GLOB ui ${S}/ui/*.cpp)
foreach(f q_math q_shared g_weaponLoad q_color)
    if(EXISTS ${S}/game/${f}.cpp)
        list(APPEND ui ${S}/game/${f}.cpp)
    endif()
endforeach()

set(libs)
set(needs)
function(ef_module name entries)
    add_library(${name} STATIC EXCLUDE_FROM_ALL ${ARGN})
    target_include_directories(${name} PRIVATE ${G}/android ${S}/game ${S}/cgame ${S}/ui ${S}/icarus ${S}/qcommon ${S}/client
        ${S}/renderer ${S}/speedrun ${S}/speedrun/strafe_helper)
    target_compile_options(${name} PRIVATE -w -Os -fno-strict-aliasing -fno-math-errno -fno-trapping-math -fsingle-precision-constant
        -fno-stack-protector -fno-asynchronous-unwind-tables
        $<$<COMPILE_LANGUAGE:CXX>:-std=gnu++17> $<$<COMPILE_LANGUAGE:CXX>:-fpermissive>
        $<$<COMPILE_LANGUAGE:CXX>:-Wno-narrowing> $<$<COMPILE_LANGUAGE:CXX>:-fno-threadsafe-statics>
        "SHELL:-include ${HERE}/ef_math.hpp" "SHELL:-include ${G}/android/ef_android_compat.h")
    target_compile_definitions(${name} PRIVATE NDEBUG EF_DYLIB_MODULES)
    add_library(${name}_head OBJECT EXCLUDE_FROM_ALL module_head.c)
    target_compile_definitions(${name}_head PRIVATE EF_MODULE_NAME="${name}" "EF_MODULE_ENTRIES=${entries}")
endfunction()
ef_module(efgame "X(_Z10GetGameAPIP13game_import_t) X(_Z6vmMainiiiiiiiii) X(_Z8dllEntryPFiizE) X(_Z15CG_GetCameraPosPf)" ${game})
ef_module(efui "X(_Z8GetUIAPIv)" ${ui})
target_compile_definitions(efui PRIVATE _USRDLL UI_EXPORTS EF_APP_VERSION="1")

# What the app has to keep for them
set(externs ${CMAKE_CURRENT_BINARY_DIR}/externs.rsp)
add_custom_command(OUTPUT ${externs}
    COMMAND ${python} ${HERE}/externs.py ${tools}nm ${externs} $<TARGET_FILE:efgame>,$<TARGET_OBJECTS:efgame_head>
        $<TARGET_FILE:efui>,$<TARGET_OBJECTS:efui_head>
    DEPENDS ${HERE}/externs.py efgame efui efgame_head efui_head
    COMMENT "Listing what the modules use of the C library" VERBATIM)
add_custom_target(ef_externs DEPENDS ${externs})
set_property(GLOBAL PROPERTY EF_EXTERNS ${externs})
