#  Game Boy Story Generator: writes the stories of the Auto Story in Red, Blue,
#  Yellow, Gold, Silver and Crystal. A command line tool of its own: plain C++20,
#  no Qt, builds on Windows, Linux and macOS.
#
#    cmake -S SerialPrograms/Tools/GBStoryGen -B build-gbstorygen -DCMAKE_BUILD_TYPE=Release
#    cmake --build build-gbstorygen --config Release

cmake_minimum_required(VERSION 3.16)
project(GBStoryGen CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

#  The stories (Spec_RedBlue*.cpp, Spec_Yellow*.cpp, Spec_Gen1.cpp,
#  Spec_GoldSilver*.cpp, Spec_Crystal*.cpp, Spec_Gen2*.cpp).
file(GLOB STORY_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Source/Spec_*.cpp)

add_executable(gb_storygen
    Source/Asm.cpp
    Source/Asm.h
    Source/Check.cpp
    Source/Check.h
    Source/Game.h
    Source/GameBase.cpp
    Source/GameBase.h
    Source/Game_Gen1.cpp
    Source/Game_Gen2.cpp
    Source/Spec.cpp
    Source/Spec.h
    Source/Write.cpp
    Source/Write.h
    Source/main.cpp
    ${STORY_FILES}
)

#  A story that is not written yet is left out.
foreach (STORY RED_BLUE:Spec_RedBlue.cpp YELLOW:Spec_Yellow.cpp GOLD_SILVER:Spec_GoldSilver.cpp CRYSTAL:Spec_Crystal.cpp)
    string(REPLACE ":" ";" PARTS ${STORY})
    list(GET PARTS 0 NAME)
    list(GET PARTS 1 FILE)
    if (EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/Source/${FILE})
        target_compile_definitions(gb_storygen PRIVATE GBSTORY_HAS_${NAME})
    endif()
endforeach()

if (MSVC)
    #  As the program: warnings are errors.
    target_compile_options(gb_storygen PRIVATE /W4 /WX /utf-8 /permissive-)
else()
    target_compile_options(gb_storygen PRIVATE -Wall -Wextra -Wshadow -Werror)
endif()
