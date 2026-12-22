# Separate active image. The passive VGA build needs neither cc65 nor the font submodule.
set(fonts ${PROJECT_SOURCE_DIR}/ref/AppleII-VGA/pico/textfont)
set(demo ${PROJECT_SOURCE_DIR}/fw/a2ext-demo)
if(NOT CA65 OR NOT LD65 OR NOT Python3_Interpreter_FOUND OR NOT EXISTS "${fonts}/textfont.c")
    message(STATUS "Skipping a2ext-vga-rom (needs ca65, ld65, Python and ref/AppleII-VGA)")
    return()
endif()
set(model_args)
if(A2EXT_APPLE_MODEL STREQUAL "IIPLUS")
    set(model_args -D IIPLUS=1)
endif()
set(rom vga-${A2EXT_APPLE_MODEL})
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/${rom}.h
    BYPRODUCTS ${rom}.raw ${rom}.o ${rom}.rom ${rom}.map
    COMMAND ${CA65} ${model_args} ${CMAKE_CURRENT_SOURCE_DIR}/menu.s -o ${rom}.o
    COMMAND ${LD65} -C ${demo}/firmware.cfg ${rom}.o -o ${rom}.raw -m ${rom}.map
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/seal.py ${rom}.raw ${rom}.rom
    COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tools/embed_rom.py ${rom}.rom ${rom}.h
    DEPENDS menu.s vga_menu.inc seal.py ${demo}/firmware.cfg ${PROJECT_SOURCE_DIR}/tools/embed_rom.py VERBATIM)
add_executable(a2ext-vga-rom EXCLUDE_FROM_ALL main.c config.c ${CMAKE_CURRENT_BINARY_DIR}/${rom}.h
    ../buffers.c ../colors.c ../render.c ../render_text.c ../render_lores.c ../render_hires.c ../vga.c
    ${fonts}/textfont.c ${fonts}/clone_pravetz_cyrillic.c)
if(A2EXT_APPLE_MODEL STREQUAL "IIPLUS")
    file(GLOB variants CONFIGURE_DEPENDS "${fonts}/iiplus_*.c")
else()
    file(GLOB variants CONFIGURE_DEPENDS "${fonts}/iie_*.c")
endif()
target_sources(a2ext-vga-rom PRIVATE ${variants})
target_include_directories(a2ext-vga-rom PRIVATE .. ../../video ../../a2ext-lib ${demo} ${CMAKE_CURRENT_BINARY_DIR})
target_compile_definitions(a2ext-vga-rom PRIVATE APPLE_MODEL_${A2EXT_APPLE_MODEL}=1
    CONFIG_SYSCLOCK=252.0 VIDEO_ROM_HEADER="${rom}.h" PICO_CXX_DISABLE_ALLOCATION_OVERRIDES=1)
target_compile_options(a2ext-vga-rom PRIVATE -Wall -Wextra -Werror -O3)
target_link_libraries(a2ext-vga-rom PRIVATE a2ext-lib pico_multicore hardware_flash)
set_target_properties(a2ext-vga-rom PROPERTIES LINKER_LANGUAGE C RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
pico_set_binary_type(a2ext-vga-rom copy_to_ram)
pico_enable_stdio_uart(a2ext-vga-rom 0)
pico_enable_stdio_usb(a2ext-vga-rom 0)
pico_generate_pio_header(a2ext-vga-rom ${demo}/rom.pio)
pico_generate_pio_header(a2ext-vga-rom ${CMAKE_CURRENT_SOURCE_DIR}/../vga.pio)
pico_add_extra_outputs(a2ext-vga-rom)
add_custom_command(TARGET a2ext-vga-rom POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_BINARY_DIR}/a2ext-vga-rom.uf2
            ${CMAKE_BINARY_DIR}/a2ext-vga-rom.uf2 VERBATIM)
