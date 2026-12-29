#  LGPE Story Generator: makes the data of the Let's Go AutoStory. Plain C++20
#  without Qt, like FRLGStoryGen. See README.md.
#
#    cmake -S SerialPrograms/Tools/LGPEStoryGen -B build-lgpe -DCMAKE_BUILD_TYPE=Release
#    cmake --build build-lgpe --config Release

cmake_minimum_required(VERSION 3.16)
project(LGPEStoryGen CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_executable(lgpe_storygen
    Source/Generate.cpp
    Source/Generate.h
    Source/Measure.cpp
    Source/Measure.h
    Source/Spec.cpp
    Source/Spec.h
    Source/main.cpp
)

#  The ground views are made and compared by the program's own code
#  (PokemonLGPE_AutoStoryGround.h).
target_include_directories(lgpe_storygen PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../Source)

if (MSVC)
    target_compile_options(lgpe_storygen PRIVATE /W4 /WX /utf-8 /permissive-)
else()
    target_compile_options(lgpe_storygen PRIVATE -Wall -Wextra -Werror)
endif()
