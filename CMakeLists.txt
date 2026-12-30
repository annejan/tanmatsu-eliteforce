# SPDX-FileCopyrightText: 2024 Nicolai Electronics
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
cmake_minimum_required(VERSION 3.16)
# tanmatsu-port-kit's components (the submodule port-kit/)
set(EXTRA_COMPONENT_DIRS ${CMAKE_CURRENT_LIST_DIR}/port-kit/components)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(application)

# The busiest functions live in PSRAM (components/engine/psram/). Their bytes
# go into the app's read-only data right after the link, before the image.
get_property(ef_psram_script GLOBAL PROPERTY EF_PSRAM_SCRIPT)
get_property(ef_psram_fill GLOBAL PROPERTY EF_PSRAM_FILL)
idf_build_get_property(exe EXECUTABLE)
idf_build_get_property(python PYTHON)
target_link_options(${exe} PRIVATE "-T" "${ef_psram_script}")
set_property(TARGET ${exe} APPEND PROPERTY LINK_DEPENDS ${ef_psram_script} ${ef_psram_fill})
add_custom_command(TARGET ${exe} POST_BUILD COMMAND ${python} ${ef_psram_fill} $<TARGET_FILE:${exe}> VERBATIM)

# Raven's game code: two files for the card (components/modules), linked after the app, at the places that it keeps for them.
get_property(ef_externs GLOBAL PROPERTY EF_EXTERNS)
add_dependencies(${exe} ef_externs)
set_property(TARGET ${exe} APPEND PROPERTY LINK_DEPENDS ${ef_externs})
target_link_options(${exe} PRIVATE "-Wl,@${ef_externs}")
string(REGEX REPLACE "gcc$" "" ef_tools ${CMAKE_C_COMPILER})
set(ef_modules_dir ${CMAKE_CURRENT_LIST_DIR}/components/modules)
foreach(module efgame efui)
    string(REPLACE "ef" "ef_" area ${module})
    set(order)
    if(module STREQUAL efgame)
        set(order --order ${ef_modules_dir}/order.txt)
    endif()
    add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/${module}.plg
        COMMAND ${python} ${ef_modules_dir}/link_module.py --name ${module} --area ${area}_area --app $<TARGET_FILE:${exe}>
            --map ${CMAKE_BINARY_DIR}/application.map --lib $<TARGET_FILE:${module}> --head $<TARGET_OBJECTS:${module}_head>
            --lds ${ef_modules_dir}/module.ld.in --out ${CMAKE_BINARY_DIR}/${module}.plg --tools ${ef_tools} ${order}
        DEPENDS ${exe} ${module} ${module}_head ${ef_modules_dir}/link_module.py ${ef_modules_dir}/module.ld.in
            ${ef_modules_dir}/module_head.h ${ef_modules_dir}/order.txt
        COMMENT "Linking ${module}.plg" VERBATIM)
    add_custom_target(${module}_plg ALL DEPENDS ${CMAKE_BINARY_DIR}/${module}.plg)
endforeach()
# Raven's agreement goes with every copy of the two files.
configure_file(${CMAKE_CURRENT_LIST_DIR}/raven/LICENSE.txt ${CMAKE_BINARY_DIR}/efgame-efui-LICENSE.txt COPYONLY)
