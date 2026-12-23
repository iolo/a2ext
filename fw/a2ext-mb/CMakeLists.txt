add_executable(a2ext-mb main.c audio.c bus.c
    upstream/src/mb_core.c upstream/src/via6522.c upstream/src/ayumi.c
    upstream/src/ay_audio.c upstream/src/ssi263.c upstream/src/ssi263_synth.c)

target_include_directories(a2ext-mb PRIVATE upstream/include)
target_link_libraries(a2ext-mb PRIVATE a2ext-lib pico_multicore m)
target_compile_options(a2ext-mb PRIVATE -Wall -Wextra -Werror)
target_compile_definitions(a2ext-mb PRIVATE PICO_CXX_DISABLE_ALLOCATION_OVERRIDES=1
    MB_SPEECH_LEFT_ONLY=1)
set_target_properties(a2ext-mb PROPERTIES LINKER_LANGUAGE C)
pico_enable_stdio_usb(a2ext-mb 0)
pico_enable_stdio_uart(a2ext-mb 0)
pico_set_binary_type(a2ext-mb copy_to_ram)
pico_add_extra_outputs(a2ext-mb)
foreach(program audio bus)
    pico_generate_pio_header(a2ext-mb ${CMAKE_CURRENT_SOURCE_DIR}/${program}.pio
        OUTPUT_DIR ${CMAKE_CURRENT_BINARY_DIR})
endforeach()
