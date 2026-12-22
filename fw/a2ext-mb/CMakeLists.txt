set(mb_sources main.c audio.c bus.c
    upstream/src/mb_core.c upstream/src/via6522.c upstream/src/ayumi.c
    upstream/src/ay_audio.c upstream/src/ssi263.c upstream/src/ssi263_synth.c)

# Only the two pad tests need a prerecorded clip. Render it once on the
# host, even when both firmware images are requested in the same build.
set(clip_header ${CMAKE_CURRENT_BINARY_DIR}/clip.h)
set(clip_tool ${CMAKE_CURRENT_BINARY_DIR}/make_clip)
set(clip_sources make_clip.c upstream/src/ssi263.c upstream/src/ssi263_synth.c)
add_custom_command(OUTPUT ${clip_header}
    BYPRODUCTS ${clip_tool}
    COMMAND cc -std=c11 -O2 -DMB_CHECK=1 -DMB_SPEECH_LEFT_ONLY=1
        -DMB_COMPARE_PCM=1 -DMB_SPEECH_REFERENCE=1
        -I../../tests/host -I. -Iupstream/include ${clip_sources} -lm -o ${clip_tool}
    COMMAND ${clip_tool} ${clip_header}
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    DEPENDS ${clip_sources} speech_check.h upstream/src/ssi263_internal.h
        upstream/include/ssi263.h upstream/include/mb_core.h upstream/include/ayumi.h
        upstream/include/via6522.h ../../tests/host/pico.h
    VERBATIM)
add_custom_target(mb-clip DEPENDS ${clip_header})

function(mb_firmware target)
    if(target STREQUAL "a2ext-mb")
        add_executable(${target} ${mb_sources})
        set(pio_dir ${CMAKE_CURRENT_BINARY_DIR})
    else()
        add_executable(${target} EXCLUDE_FROM_ALL ${mb_sources})
        target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
        target_compile_definitions(${target} PRIVATE MB_CHECK=1 ${ARGN})
        set(pio_dir ${CMAKE_CURRENT_BINARY_DIR}/${target}-pio)
    endif()
    if("MB_PAD_TEST=1" IN_LIST ARGN)
        add_dependencies(${target} mb-clip)
        target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
    endif()

    target_include_directories(${target} PRIVATE upstream/include)
    target_link_libraries(${target} PRIVATE a2ext-lib pico_multicore m)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Werror)
    target_compile_definitions(${target} PRIVATE PICO_CXX_DISABLE_ALLOCATION_OVERRIDES=1)
    set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
    pico_enable_stdio_usb(${target} 0)
    pico_enable_stdio_uart(${target} 0)
    pico_set_binary_type(${target} copy_to_ram)
    pico_add_extra_outputs(${target})
    foreach(program audio bus)
        pico_generate_pio_header(${target} ${CMAKE_CURRENT_SOURCE_DIR}/${program}.pio
            OUTPUT_DIR ${pio_dir})
    endforeach()
endfunction()

mb_firmware(a2ext-mb)

# Diagnostic profiles, in order from v19 to v26. Keep the original target
# names so existing checkout commands continue to work.
set(quiet MB_QUIET_START=1)
set(left ${quiet} MB_SPEECH_LEFT_ONLY=1)
set(compare ${left} MB_COMPARE_PCM=1)
set(reference ${compare} MB_SPEECH_REFERENCE=1)
set(pad ${left} MB_PAD_TEST=1)
mb_firmware(a2ext-mb-check)
mb_firmware(a2ext-mb-check-quiet ${quiet})
mb_firmware(a2ext-mb-check-left ${left})
mb_firmware(a2ext-mb-check-compare ${compare})
mb_firmware(a2ext-mb-check-reference ${reference})
mb_firmware(a2ext-mb-check-clock ${reference} MB_CLOCK_TEST=1)
mb_firmware(a2ext-mb-check-pad ${pad})
mb_firmware(a2ext-mb-check-recover ${pad} MB_RECOVER_SLOT=1)
