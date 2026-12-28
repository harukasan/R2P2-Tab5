cmake_minimum_required(VERSION 3.16)
set(IDF_TARGET esp32p4)
set(ENV{IDF_COMPONENT_MANAGER} 0)
set(PICORB_VM mruby CACHE STRING "PicoRuby VM")
set(ENV{PICORB_TASK_STACK_SIZE} 32768)
set(EXTRA_COMPONENT_DIRS vendor/M5GFX vendor/M5Unified vendor/R2P2-ESP32/components)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(r2p2-tab5)

# PicoRuby's ESP32 LittleFS HAL uses a fixed 1 MiB volume.
partition_table_get_partition_info(storage_offset "--partition-name storage" "offset")
idf_component_get_property(ruby picoruby-esp32 COMPONENT_LIB)
target_compile_definitions(${ruby} PRIVATE LFS_FLASH_TARGET_OFFSET=${storage_offset})
