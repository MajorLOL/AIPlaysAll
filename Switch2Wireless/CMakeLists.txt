cmake_minimum_required(VERSION 3.20)

# espp, with the wireless Pro Controller: get_espp.sh puts it here.
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/espp/components")
if(NOT EXISTS "${EXTRA_COMPONENT_DIRS}/switch2_pro")
    message(FATAL_ERROR "Run get_espp.sh first.")
endif()
set(ENV{IDF_COMPONENT_MANAGER} "0")
set(COMPONENTS main esptool_py)

# Raise this when the firmware changes, together with FIRMWARE_VERSION in
# main/BoardCore.h. Without it the number of the commit would be in the file,
# and the same source would give another file each time.
set(PROJECT_VER "1")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(switch2_wireless)
