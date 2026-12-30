# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
#
# AwayTeamEF's bridge between the engine and Raven's modules. It includes the headers of the game, not of the engine, which
# have the same names: so it is a component of its own.
if(CMAKE_BUILD_EARLY_EXPANSION)
    idf_component_register(PRIV_REQUIRES freertos)
    return()
endif()
get_filename_component(J ${CMAKE_CURRENT_LIST_DIR}/../../upstream/cut ABSOLUTE)
set(G ${J}/../cut_efgame)
idf_component_register(SRCS ${J}/sp/sp_bridge.cpp ${J}/sp/sp_ui_bridge.cpp
    PRIV_INCLUDE_DIRS ${J}/compat ${J}/macos ${G}/android ${G}/src/game ${G}/src/cgame ${G}/src/ui ${G}/src/client
        ${G}/src/renderer ${G}/src/qcommon ${J}/sp
    LDFRAGMENTS linker.lf)
target_compile_options(${COMPONENT_LIB} PRIVATE -w -Os -std=gnu++17 -fpermissive -fno-threadsafe-statics -fno-strict-aliasing
    -fno-math-errno -fsingle-precision-constant -fno-stack-protector "SHELL:-include ${CMAKE_CURRENT_LIST_DIR}/../modules/ef_math.hpp" "SHELL:-include ${G}/android/ef_android_compat.h")
target_compile_definitions(${COMPONENT_LIB} PRIVATE NDEBUG EF_DYLIB_MODULES)
