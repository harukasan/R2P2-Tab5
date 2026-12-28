cmake_minimum_required(VERSION 3.16)
set(IDF_TARGET esp32p4)
set(ENV{IDF_COMPONENT_MANAGER} 0)
set(PICORB_VM mruby CACHE STRING "PicoRuby VM")
set(ENV{PICORB_TASK_STACK_SIZE} 32768)
set(EXTRA_COMPONENT_DIRS vendor/M5GFX vendor/M5Unified vendor/R2P2-ESP32/components)
set(R2P2_MAIN_TASK "${CMAKE_BINARY_DIR}/tab5_main_task.rb")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(r2p2-tab5)

set(upstream_task "${CMAKE_SOURCE_DIR}/vendor/R2P2-ESP32/components/picoruby-esp32/mrblib/main_task.rb")
set(demo "${CMAKE_SOURCE_DIR}/storage/home/8enc.rb")
set(generator "${CMAKE_SOURCE_DIR}/scripts/main_task.rb")
add_custom_command(OUTPUT "${R2P2_MAIN_TASK}"
  COMMAND ruby "${generator}" "${upstream_task}" "${demo}" "${R2P2_MAIN_TASK}"
  DEPENDS "${generator}" "${upstream_task}" "${demo}"
  VERBATIM)
add_custom_target(tab5_main_task DEPENDS "${R2P2_MAIN_TASK}")
add_dependencies(picoruby tab5_main_task)

# PicoRuby's ESP32 LittleFS HAL uses a fixed 1 MiB volume.
partition_table_get_partition_info(storage_offset "--partition-name storage" "offset")
idf_component_get_property(ruby picoruby-esp32 COMPONENT_LIB)
target_compile_definitions(${ruby} PRIVATE LFS_FLASH_TARGET_OFFSET=${storage_offset})
