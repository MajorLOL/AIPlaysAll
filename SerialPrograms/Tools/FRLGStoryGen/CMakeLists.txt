#  FRLG Story Generator: the C++ port of the FRLG AutoStory generator
#  (SerialPrograms/Scripts/PokemonFRLG/AutoStory/). A command line tool of
#  its own: plain C++20, no Qt, builds on Windows, Linux and macOS.
#
#    cmake -S SerialPrograms/Tools/FRLGStoryGen -B build-storygen -DCMAKE_BUILD_TYPE=Release
#    cmake --build build-storygen --config Release

cmake_minimum_required(VERSION 3.16)
project(FRLGStoryGen CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_executable(frlg_storygen
    Source/Json.cpp
    Source/Json.h
    Source/ChapterGuide.cpp
    Source/ChapterGuide.h
    Source/Decomp.cpp
    Source/Decomp.h
    Source/Dex.cpp
    Source/Dex.h
    Source/DexAvailability.cpp
    Source/DexCollection.h
    Source/DexReport.cpp
    Source/EmeraldScript.cpp
    Source/EmeraldScript.h
    Source/EmeraldWorld.cpp
    Source/EmeraldWorld.h
    Source/EmeraldWorld_Data.cpp
    Source/EmeraldWorld_Script.cpp
    Source/EmeraldWorld_Specials.cpp
    Source/Engine.cpp
    Source/Engine.h
    Source/Generate.cpp
    Source/Generate.h
    Source/Image.cpp
    Source/Image.h
    Source/Spec.cpp
    Source/Spec.h
    Source/Spec_Base.cpp
    Source/Spec_Emerald.cpp
    Source/Spec_EmeraldChapter2.cpp
    Source/Spec_EmeraldChapter3.cpp
    Source/Spec_EmeraldChapter4.cpp
    Source/Spec_EmeraldChapter5.cpp
    Source/Spec_EmeraldHelpers.cpp
    Source/Spec_Ruby.cpp
    Source/Spec_RubyChapter2.cpp
    Source/Spec_RubyChapter3.cpp
    Source/Spec_RubyChapter4.cpp
    Source/Spec_RubyChapter5.cpp
    Source/Spec_RubyHelpers.cpp
    Source/Spec_RubyStory.cpp
    Source/SpecEmeraldHelpers.h
    Source/SpecEmerald.h
    Source/SpecRuby.h
    Source/SpecRubyHelpers.h
    Source/SpecOakChallenge.h
    Source/Spec_OakChallenge.cpp
    Source/Spec_Chapters00to02.cpp
    Source/Spec_Chapters03to05.cpp
    Source/Spec_Chapters06to08.cpp
    Source/Spec_Chapters09to12.cpp
    Source/Spec_Chapters13to15.cpp
    Source/Spec_Chapters16to19.cpp
    Source/Spec_Chapter20Towns.cpp
    Source/Spec_Chapter20Later.cpp
    Source/Story.cpp
    Source/Story.h
    Source/StoryUtil.h
    Source/Story_Fly.cpp
    Source/Story_Puzzles.cpp
    Source/Story_Steps.cpp
    Source/Render.cpp
    Source/Render.h
    Source/Replay.cpp
    Source/Replay.h
    Source/MapShades.cpp
    Source/main.cpp
    Source/Sim.cpp
    Source/Sim.h
    Source/Sim_Battle.cpp
    Source/Sim_Check.cpp
    Source/Sim_League.cpp
    Source/Sim_LogVideo.cpp
    Source/Sim_MoveAudit.cpp
    Source/Sim_NuggetBridge.cpp
    Source/Sim_Rse.cpp
    Source/Sim_RubyData.cpp
    Source/Sim_RseAI.cpp
    Source/Sim_RseAI.h
    Source/Sim_RseBattle.cpp
    Source/Sim_RseBattle.h
    Source/Sim_Team.cpp
)

#  The program's own rules for the battles of the Emerald story
#  (PokemonRSE_AutoStoryFight.h), which rse-sim plays by.
target_include_directories(frlg_storygen PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../Source)

if (MSVC)
    #  As the program: warnings are errors.
    target_compile_options(frlg_storygen PRIVATE /W4 /WX /utf-8 /permissive-)
    #  std::getenv (the STORY_*_UNLIMITED switches of the Python generator).
    target_compile_definitions(frlg_storygen PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(frlg_storygen PRIVATE -Wall -Wextra -Werror)
endif()

#  x-items-sim runs the fights of one level side by side.
find_package(Threads REQUIRED)
target_link_libraries(frlg_storygen PRIVATE Threads::Threads)
