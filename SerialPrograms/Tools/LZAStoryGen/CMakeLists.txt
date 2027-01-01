#  Legends: Z-A Story Generator: writes the map of Lumiose City that the story
#  of Legends: Z-A is walked by, checks the ways of the story on it, and writes
#  the guide for users. A command line tool of its own: plain C++20, no Qt.
#
#    cmake -S SerialPrograms/Tools/LZAStoryGen -B build-lzagen -DCMAKE_BUILD_TYPE=Release
#    cmake --build build-lzagen --config Release

cmake_minimum_required(VERSION 3.16)
project(LZAStoryGen CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_executable(lza_storygen
    ../FRLGStoryGen/Source/Image.cpp
    ../FRLGStoryGen/Source/Image.h
    ../FRLGStoryGen/Source/Json.cpp
    ../FRLGStoryGen/Source/Json.h
    Source/City.cpp
    Source/City.h
    Source/Story.cpp
    Source/Story.h
    Source/StoryCheck.cpp
    Source/Streets.cpp
    Source/Streets.h
    Source/main.cpp
)

if (MSVC)
    target_compile_options(lza_storygen PRIVATE /W4 /WX /utf-8 /permissive-)
else()
    target_compile_options(lza_storygen PRIVATE -Wall -Wextra -Werror)
endif()
