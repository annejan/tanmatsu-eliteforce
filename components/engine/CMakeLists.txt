# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The engine for the Tanmatsu: AwayTeamEF's client and server (its bridge to the game: components/bridge), and ioef-sp's GL1 renderer, which draws
# through components/softgl. Raven's game code is not in the app: components/modules makes files of it.
# The sources are in upstream/cut, which git leaves out: patches/engine.patch and patches/bridge.patch make them (tools/getengine.sh).
set(EF_CODE_KB 172)       # room for the functions that run from PSRAM (psram/functions.txt)
set(EF_GAME_AREA_KB 2256)  # for the two modules, whole: code and variables (components/modules; link_module.py says the sizes)
set(EF_UI_AREA_KB 1352)
set(requires badge-bsp esp_app_format esp_timer esp_hw_support esp_mm freertos fatfs sdmmc softgl bridge
    tpk_audio tpk_badge_hid tpk_sdlog tpk_crashlog tpk_display tpk_profiler)
if(CMAKE_BUILD_EARLY_EXPANSION)
    idf_component_register(INCLUDE_DIRS port PRIV_REQUIRES ${requires})
    return()
endif()
get_filename_component(J ${CMAKE_CURRENT_LIST_DIR}/../../upstream/cut ABSOLUTE)
set(E ${J}/efcode)
if(NOT EXISTS ${E}/qcommon/ef_card.c)
    message(FATAL_ERROR "The sources of the engine are not in upstream/cut: run tools/getengine.sh")
endif()

set(client cl_cgame cl_cin cl_console cl_input cl_keys cl_main cl_net_chan cl_parse cl_scrn cl_ui cl_avi snd_adpcm snd_dma
    snd_mem snd_mix snd_wavelet snd_main snd_codec snd_codec_wav snd_codec_mp3)
list(TRANSFORM client PREPEND ${E}/client/)
set(common cm_load cm_patch cm_polylib cm_test cm_trace cmd common cvar cfg_overlay files ef_card md4 md5 msg net_chan huffman
    q_math q_shared unzip ioapi puff vm vm_interpreted regress)
list(TRANSFORM common PREPEND ${E}/qcommon/)
set(server sv_bot sv_ccmds sv_client sv_game sv_init sv_main sv_net_chan sv_snapshot sv_world)
list(TRANSFORM server PREPEND ${E}/server/)
set(render tr_font tr_image_bmp tr_image_jpg tr_image_pcx tr_image_png tr_image_tga tr_noise)
list(TRANSFORM render PREPEND ${E}/renderercommon/)
set(engine ${client} ${common} ${server} ${render})
list(TRANSFORM engine APPEND .c)
file(GLOB mad ${E}/libmad-0.15.1b/*.c)
file(GLOB zlib ${E}/zlib/*.c)
file(GLOB jpeg ${E}/jpeg-8c/j*.c)
file(GLOB gl1 ${E}/renderergl1/*.c)
list(FILTER gl1 EXCLUDE REGEX "tr_subs")
list(APPEND engine ${mad} ${zlib} ${jpeg} ${gl1} ${J}/sp/sp_integration.c ${J}/macos/bink_stub.c)
file(GLOB port ${CMAKE_CURRENT_LIST_DIR}/port/*.c)

idf_component_register(SRCS ${engine} ${port}
    INCLUDE_DIRS port
    PRIV_INCLUDE_DIRS shim ../modules ${J}/compat ${J}/macos ${E} ${E}/zlib ${E}/jpeg-8c ${E}/libmad-0.15.1b ${E}/libmad-0.15.1b/include
        ${J}/sp ../softgl/shim ../softgl/sdl
    PRIV_REQUIRES ${requires}
    LDFRAGMENTS linker.lf)

target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -fno-strict-aliasing -fsingle-precision-constant -fno-stack-protector)
# Someone else's code: no warnings.
set(defines -D_GNU_SOURCE -DELITEFORCE -DBOTLIB -DNO_VM_COMPILED -DNO_WINDOW -DUSE_CODEC_MP3 -DUSE_INTERNAL_MP3 -DFPM_64BIT
    "-DPRODUCT_VERSION=\"1.40\"" "-DEF_APP_VERSION=\"1\"" "-DEF_HOMEPATH_NAME=\"ef\"" -DUSE_INTERNAL_JPEG -DUSE_LOCAL_HEADERS
    -DDEF_COMZONEMEGS=1)
set(prefix "-include;${CMAKE_CURRENT_LIST_DIR}/port/ef_prefix.h")
set_source_files_properties(${engine} PROPERTIES COMPILE_OPTIONS "-w;-std=gnu11;-ffast-math;-Wno-incompatible-pointer-types;-Wno-int-conversion;-Wno-implicit-int;-Werror=implicit-function-declaration;${defines};${prefix}")
set(use_engine port/ef_pad.c port/ef_sys.c port/ef_mkdir.c port/ef_net.c port/ef_snd.c port/ef_input.c port/ef_glimp.c port/ef_tour.c)
set_source_files_properties(${use_engine} PROPERTIES COMPILE_OPTIONS "-Wno-error;${defines};${prefix}")
target_compile_definitions(${COMPONENT_LIB} PRIVATE NDEBUG EF_CODE_KB=${EF_CODE_KB} EF_GAME_AREA_KB=${EF_GAME_AREA_KB}
    EF_UI_AREA_KB=${EF_UI_AREA_KB})
# Reads from the card: port/ef_fastread.c. The panel's refreshes: port/ef_refresh.c.
target_link_libraries(${COMPONENT_LIB} INTERFACE
    "-Wl,--wrap=read,--wrap=sdmmc_read_sectors,--wrap=sdmmc_write_sectors,--wrap=sdmmc_erase_sectors"
    "-Wl,--wrap=dw_gdma_channel_enable_ctrl")

# psram/functions.txt as input sections of psram/psram.ld.in. The project's CMakeLists.txt adds the script to the app's link,
# ahead of ESP-IDF's own, and runs psram/fill_image.py after it.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/psram/functions.txt)
file(STRINGS psram/functions.txt lines REGEX "^[a-z]")
set(EF_CODE_INPUT "")
foreach(line ${lines})
    string(REGEX REPLACE "^.* " "" name "${line}")
    string(REGEX REPLACE " .*$" "" from "${line}")
    if(from STREQUAL "maths")
        set(from "*libc.a:libm_*")
    else()
        set(from "*lib${from}.a:*")
    endif()
    # With the compiler's copies of it (.isra.0, .constprop.0, .part.0)
    string(APPEND EF_CODE_INPUT
        "        ${from}(.text.${name} .text.${name}.isra.* .text.${name}.constprop.* .text.${name}.part.* .rodata.${name})\n")
endforeach()
configure_file(psram/psram.ld.in ${CMAKE_CURRENT_BINARY_DIR}/psram.ld @ONLY)
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,-u,ef_code_load" "-Wl,-u,ef_code_image")
set_property(GLOBAL PROPERTY EF_PSRAM_SCRIPT ${CMAKE_CURRENT_BINARY_DIR}/psram.ld)
set_property(GLOBAL PROPERTY EF_PSRAM_FILL ${CMAKE_CURRENT_LIST_DIR}/psram/fill_image.py)
