# The diskless Apple II menu shares the VGA ROM's slot responder and bootstrap.
set(fonts ${PROJECT_SOURCE_DIR}/ref/A2DVI-Firmware/firmware/fonts)
set(demo ${PROJECT_SOURCE_DIR}/fw/a2ext-demo)
set(shared ${PROJECT_SOURCE_DIR}/fw/a2ext-vga/rom)
if(NOT CA65 OR NOT LD65 OR NOT Python3_Interpreter_FOUND OR NOT EXISTS "${fonts}/iie_uk_enhanced.c")
    message(STATUS "Skipping a2ext-dvi-rom (needs ca65, ld65, Python and ref/A2DVI-Firmware)")
    return()
endif()
set(model_args -D DVI_ROM=1)
if(A2EXT_APPLE_MODEL STREQUAL "IIPLUS")
    list(APPEND model_args -D IIPLUS=1)
    file(GLOB variants CONFIGURE_DEPENDS "${fonts}/iiplus_*.c")
else()
    file(GLOB variants CONFIGURE_DEPENDS "${fonts}/iie_*.c")
endif()
list(REMOVE_ITEM variants "${fonts}/iiplus_us.c" "${fonts}/iie_us_enhanced.c")
set(rom dvi-${A2EXT_APPLE_MODEL})
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/${rom}.h
    BYPRODUCTS ${rom}.raw ${rom}.o ${rom}.rom ${rom}.map
    COMMAND ${CA65} ${model_args} -I ${CMAKE_CURRENT_SOURCE_DIR} ${shared}/menu.s -o ${rom}.o
    COMMAND ${LD65} -C ${demo}/firmware.cfg ${rom}.o -o ${rom}.raw -m ${rom}.map
    COMMAND ${Python3_EXECUTABLE} ${shared}/seal.py ${rom}.raw ${rom}.rom
    COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tools/embed_rom.py ${rom}.rom ${rom}.h
    DEPENDS ${shared}/menu.s menu.inc ${shared}/seal.py ${demo}/firmware.cfg ${PROJECT_SOURCE_DIR}/tools/embed_rom.py VERBATIM)
list(TRANSFORM dvi_renderer PREPEND "${PROJECT_SOURCE_DIR}/")
add_executable(a2ext-dvi-rom EXCLUDE_FROM_ALL ${shared}/main.c ${shared}/config.c
    ${CMAKE_CURRENT_BINARY_DIR}/${rom}.h ../main.c ${dvi_renderer} ${variants} ${fonts}/clone_pravetz_cyrillic.c)
target_include_directories(a2ext-dvi-rom PRIVATE .. ../../video ../../a2ext-lib ${demo} ${CMAKE_CURRENT_BINARY_DIR})
target_compile_definitions(a2ext-dvi-rom PRIVATE APPLE_MODEL_${A2EXT_APPLE_MODEL}=1 DVI_ROM=1
    DVI_N_TMDS_BUFFERS=8 DVI_VERTICAL_REPEAT=2 VIDEO_ROM_HEADER="${rom}.h" PICO_CXX_DISABLE_ALLOCATION_OVERRIDES=1)
target_compile_options(a2ext-dvi-rom PRIVATE -Wall -Wextra -Werror -O3)
target_link_libraries(a2ext-dvi-rom PRIVATE a2ext-lib pico_multicore hardware_flash libdvi)
set_target_properties(a2ext-dvi-rom PROPERTIES LINKER_LANGUAGE C RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
pico_set_binary_type(a2ext-dvi-rom copy_to_ram)
pico_enable_stdio_uart(a2ext-dvi-rom 0)
pico_enable_stdio_usb(a2ext-dvi-rom 0)
pico_generate_pio_header(a2ext-dvi-rom ${demo}/rom.pio)
pico_add_extra_outputs(a2ext-dvi-rom)
add_custom_command(TARGET a2ext-dvi-rom POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_BINARY_DIR}/a2ext-dvi-rom.uf2
            ${CMAKE_BINARY_DIR}/a2ext-dvi-rom.uf2 VERBATIM)
