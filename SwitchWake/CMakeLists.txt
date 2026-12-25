cmake_minimum_required(VERSION 3.16)
set(COMPONENTS main)
# Raise this when the firmware changes. Without it the number of the commit
# would be in the file, and the same source would give another file each time.
set(PROJECT_VER "2")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(switch_wake)
