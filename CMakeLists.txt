cmake_minimum_required(VERSION 3.20)

if(NOT PICO_SDK_PATH AND DEFINED ENV{PICO_SDK_PATH})
    set(PICO_SDK_PATH "$ENV{PICO_SDK_PATH}")
endif()
if(NOT EXISTS "${PICO_SDK_PATH}/pico_sdk_init.cmake")
    message(FATAL_ERROR "Set PICO_SDK_PATH to Pico SDK 2.2.0 or newer; see fw/README.md")
endif()
set(PICO_BOARD a2ext_weact CACHE STRING "a2ext stock WeAct module")
set(PICO_BOARD_HEADER_DIRS "${CMAKE_CURRENT_LIST_DIR}/fw/boards")
set(PICO_PLATFORM rp2350-arm-s CACHE STRING "RP2350 ARM target")
include("${PICO_SDK_PATH}/pico_sdk_init.cmake")
project(a2ext VERSION 0.1.0 LANGUAGES C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
pico_sdk_init()
if(PICO_SDK_VERSION_STRING VERSION_LESS "2.2.0")
    message(FATAL_ERROR "Pico SDK 2.2.0 or newer is required (found ${PICO_SDK_VERSION_STRING})")
endif()

# Keep all firmware artifacts at the build root. The Pico SDK uses
# ARCHIVE_OUTPUT_DIRECTORY for UF2 conversion, separate from the ELF path.
function(a2ext_firmware_outputs target)
    set_target_properties(${target} PROPERTIES
        LINKER_LANGUAGE C
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
        ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
    pico_add_extra_outputs(${target})
endfunction()

add_subdirectory(fw/a2ext-lib)
# The slot ROMs use cc65. Only the demo requires TinyUSB.
find_program(CA65 ca65)
find_program(LD65 ld65)
find_package(Python3 QUIET COMPONENTS Interpreter)
set(apps debug)
if(TARGET pico_stdio_usb AND CA65 AND LD65 AND Python3_Interpreter_FOUND)
    list(PREPEND apps demo)
else()
    message(WARNING "Skipping a2ext-demo. Install ca65, ld65, Python 3 and the Pico SDK TinyUSB submodule to build it.")
endif()
foreach(app IN LISTS apps)
    add_executable(a2ext-${app} fw/a2ext-${app}/main.c)
    target_link_libraries(a2ext-${app} PRIVATE a2ext-lib pico_multicore)
    target_compile_options(a2ext-${app} PRIVATE -Wall -Wextra -Werror)
    # Firmware uses C only; no C++ allocation support or libstdc++ required.
    target_compile_definitions(a2ext-${app} PRIVATE PICO_CXX_DISABLE_ALLOCATION_OVERRIDES=1)
    pico_enable_stdio_uart(a2ext-${app} 0)
    if(app STREQUAL "demo")
        pico_enable_stdio_usb(a2ext-demo 1)
        target_compile_definitions(a2ext-demo PRIVATE
            PICO_STDIO_USB_CONNECT_WAIT_TIMEOUT_MS=0 PICO_STDIO_USB_STDOUT_TIMEOUT_US=2000)
    else()
        pico_enable_stdio_usb(a2ext-${app} 0)
    endif()
    a2ext_firmware_outputs(a2ext-${app})
endforeach()

if(TARGET a2ext-demo)
    add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/firmware_rom.h
        BYPRODUCTS firmware.o firmware.rom
        COMMAND ${CA65} ${CMAKE_CURRENT_SOURCE_DIR}/fw/a2ext-demo/firmware.S -o firmware.o
        COMMAND ${LD65} -C ${CMAKE_CURRENT_SOURCE_DIR}/fw/a2ext-demo/firmware.cfg firmware.o -o firmware.rom
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_rom.py firmware.rom firmware_rom.h
        DEPENDS fw/a2ext-demo/firmware.S fw/a2ext-demo/firmware.cfg tools/embed_rom.py
        VERBATIM)
    target_sources(a2ext-demo PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/firmware_rom.h)
    target_include_directories(a2ext-demo PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
    pico_set_binary_type(a2ext-demo copy_to_ram)
    target_sources(a2ext-demo PRIVATE fw/a2ext-demo/bus.c)
    target_include_directories(a2ext-demo PRIVATE fw/a2ext-lib)
    pico_generate_pio_header(a2ext-demo ${CMAKE_CURRENT_LIST_DIR}/fw/a2ext-demo/rom.pio)
endif()

set(A2EXT_APPLE_MODEL "IIE" CACHE STRING "Host model: IIE or IIPLUS (also original II)")
set_property(CACHE A2EXT_APPLE_MODEL PROPERTY STRINGS IIE IIPLUS)
target_sources(a2ext-debug PRIVATE fw/a2ext-debug/monitor.c fw/a2ext-debug/console.c)
target_include_directories(a2ext-debug PRIVATE fw/a2ext-lib)
target_compile_definitions(a2ext-debug PRIVATE APPLE_MODEL_${A2EXT_APPLE_MODEL}=1)
pico_set_binary_type(a2ext-debug copy_to_ram)
if(NOT A2EXT_APPLE_MODEL MATCHES "^(IIE|IIPLUS)$")
    message(FATAL_ERROR "A2EXT_APPLE_MODEL must be IIE or IIPLUS")
endif()
add_subdirectory(fw/a2ext-vga/rom)
add_subdirectory(fw/a2ext-dvi/libdvi)
set(dvi_renderer
    fw/a2ext-dvi/applebus/buffers.c fw/a2ext-dvi/render/frame.c
    fw/a2ext-dvi/render/render_text.c fw/a2ext-dvi/render/render_lores.c
    fw/a2ext-dvi/render/render_hires.c fw/a2ext-dvi/render/render_dgr.c
    fw/a2ext-dvi/render/render_dhgr.c
    fw/a2ext-dvi/dvi/tmds.c fw/a2ext-dvi/dvi/tmds_lores.c
    fw/a2ext-dvi/dvi/tmds_hires.c fw/a2ext-dvi/dvi/tmds_dhgr.c
    fw/a2ext-dvi/fonts/iie_us_enhanced.c fw/a2ext-dvi/fonts/iiplus_us.c)
add_subdirectory(fw/a2ext-dvi/rom)

# Dedicated, experimental Mockingboard personality for the wired PCM5102A.
add_subdirectory(fw/a2ext-mb)
