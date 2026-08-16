cmake_minimum_required(VERSION 3.13)

if(NOT DEFINED ENV{PICO_SDK_PATH})
  message(FATAL_ERROR "Set PICO_SDK_PATH to the Raspberry Pi Pico SDK")
endif()
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(pfe_rpi_pico C CXX ASM)
set(CMAKE_C_STANDARD 17)
pico_sdk_init()

set(PFE_ROOT ${CMAKE_CURRENT_LIST_DIR}/../..)
add_executable(pfe_rpi_pico
  main.c
  board_port.c
  ${PFE_ROOT}/boards/common/pfe_embedded_app.c
  ${PFE_ROOT}/platform/embedded/pfe_embedded_runtime.c
  ${PFE_ROOT}/platform/embedded/pfe_uart_framer.c
  ${PFE_ROOT}/common/src/pfe_status.c
  ${PFE_ROOT}/common/src/pfe_crc32c.c
  ${PFE_ROOT}/common/src/pfe_cobs.c
  ${PFE_ROOT}/common/src/pfe_protocol.c
  ${PFE_ROOT}/common/src/pfe_route.c
  ${PFE_ROOT}/common/src/pfe_node.c
  ${PFE_ROOT}/common/src/pfe_config_minimal.c
)
target_include_directories(pfe_rpi_pico PRIVATE
  ${PFE_ROOT}/common/include
  ${PFE_ROOT}/platform/embedded
  ${PFE_ROOT}/boards/common
)
target_compile_definitions(pfe_rpi_pico PRIVATE
  PFE_EMBEDDED_MINIMAL
  PFE_MAX_FRAME_SIZE=512
  PFE_MAX_ROUTES=8
  PFE_MAX_ROUTE_MATCHES=4
  PFE_MAX_PEERS=4
)
if(DEFINED PFE_CONFIG_HEADER AND NOT PFE_CONFIG_HEADER STREQUAL "")
  get_filename_component(PFE_CONFIG_HEADER_ABS "${PFE_CONFIG_HEADER}" ABSOLUTE)
  target_compile_definitions(pfe_rpi_pico PRIVATE
    PFE_CONFIG_HEADER=\"${PFE_CONFIG_HEADER_ABS}\"
  )
endif()
target_compile_options(pfe_rpi_pico PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(pfe_rpi_pico pico_stdlib hardware_uart)
pico_enable_stdio_usb(pfe_rpi_pico 1)
pico_enable_stdio_uart(pfe_rpi_pico 0)
pico_add_extra_outputs(pfe_rpi_pico)
