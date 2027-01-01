#  Sinnoh Story Generator: the generator of the Auto Story of Brilliant
#  Diamond and Shining Pearl, on the decompilation of Diamond. A command line
#  tool of its own: plain C++20, no Qt, builds on Windows, Linux and macOS.
#
#    cmake -S SerialPrograms/Tools/SinnohStoryGen -B build-sinnoh -DCMAKE_BUILD_TYPE=Release
#    cmake --build build-sinnoh --config Release

cmake_minimum_required(VERSION 3.16)
project(SinnohStoryGen CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_executable(sinnoh_storygen
    ../FRLGStoryGen/Source/Json.cpp
    ../FRLGStoryGen/Source/Json.h
    Source/Decomp.cpp
    Source/Decomp.h
    Source/Guide.cpp
    Source/Guide.h
    Source/Maps.cpp
    Source/Maps.h
    Source/PlanTeam.h
    Source/Plans.cpp
    Source/Plans.h
    Source/Script.cpp
    Source/Script.h
    Source/ScriptCommands.inc
    Source/ScriptTable.cpp
    Source/ScriptTable.h
    Source/Story.cpp
    Source/Story.h
    Source/StoryChapter00.cpp
    Source/StoryChapter01.cpp
    Source/StoryChapter02.cpp
    Source/StoryChapter03.cpp
    Source/StoryChapter04.cpp
    Source/StoryChapter05.cpp
    Source/StoryChapter06.cpp
    Source/StoryChapter07.cpp
    Source/StoryChapter08.cpp
    Source/StoryChapter09.cpp
    Source/StoryJson.cpp
    Source/StoryJson.h
    Source/Tiles.h
    Source/World.cpp
    Source/World.h
    Source/World_Natives.cpp
    Source/World_Script.cpp
    Source/World_Walk.cpp
    Source/main.cpp
)

if (MSVC)
    #  As the program: warnings are errors.
    target_compile_options(sinnoh_storygen PRIVATE /W4 /WX /utf-8 /permissive-)
else()
    target_compile_options(sinnoh_storygen PRIVATE -Wall -Wextra -Werror)
endif()
