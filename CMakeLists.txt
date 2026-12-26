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
find_program(CA65 ca65)
find_program(LD65 ld65)
find_package(Python3 QUIET COMPONENTS Interpreter)
set(A2EXT_APPLE_MODEL "IIE" CACHE STRING "Video host model: IIE or IIPLUS (also original II)")
set_property(CACHE A2EXT_APPLE_MODEL PROPERTY STRINGS IIE IIPLUS)
if(TARGET pico_stdio_usb AND CA65 AND LD65 AND Python3_Interpreter_FOUND)
    set(diag ${CMAKE_CURRENT_SOURCE_DIR}/fw/a2ext-diag)
    add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/firmware_rom.h
        BYPRODUCTS firmware.o firmware.rom
        COMMAND ${CA65} ${diag}/firmware.S -o firmware.o
        COMMAND ${LD65} -C ${diag}/firmware.cfg firmware.o -o firmware.rom
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_rom.py firmware.rom firmware_rom.h
        DEPENDS ${diag}/firmware.S ${diag}/firmware.cfg tools/embed_rom.py
        VERBATIM)
    add_executable(a2ext-diag ${diag}/main.c
        ${diag}/monitor.c ${diag}/console.c
        ${diag}/bus.c ${CMAKE_CURRENT_BINARY_DIR}/firmware_rom.h)
    target_link_libraries(a2ext-diag PRIVATE a2ext-lib pico_multicore)
    target_include_directories(a2ext-diag PRIVATE fw/a2ext-lib ${CMAKE_CURRENT_BINARY_DIR})
    target_compile_options(a2ext-diag PRIVATE -Wall -Wextra -Werror)
    target_compile_definitions(a2ext-diag PRIVATE
        PICO_CXX_DISABLE_ALLOCATION_OVERRIDES=1
        A2EXT_DIAG_CAPTURE=1 PICO_STDIO_USB_CONNECT_WAIT_TIMEOUT_MS=0 PICO_STDIO_USB_STDOUT_TIMEOUT_US=10000)
    pico_enable_stdio_uart(a2ext-diag 0)
    pico_enable_stdio_usb(a2ext-diag 1)
    pico_set_binary_type(a2ext-diag copy_to_ram)
    pico_generate_pio_header(a2ext-diag ${diag}/rom.pio)
    pico_generate_pio_header(a2ext-diag ${diag}/capture_late.pio)
    a2ext_firmware_outputs(a2ext-diag)
else()
    message(WARNING "Skipping a2ext-diag. Install ca65, ld65, Python 3 and the Pico SDK TinyUSB submodule to build it.")
endif()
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

add_subdirectory(fw/a2ext-ssc)
