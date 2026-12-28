# libmgba: mGBA's cores for the Game Boy, Game Boy Color and Game Boy Advance, built into
# AIPlaysAll (experimental).
#
# mGBA (https://mgba.io/, Jeffrey Pfau and contributors) is under the Mozilla Public
# License 2.0. Its source is not kept in this repository: CMake downloads the release
# tag below from mGBA's own repository and builds only the library with its two cores
# (LIBMGBA_ONLY: no frontends, no scripting, no debugger, no third-party libraries such as
# zlib, libpng or SQLite). The program links it statically; the license and where to get
# the source are in CREDITS.md.
#
# Defines the target "aiplaysall_mgba" and AIPLAYSALL_MGBA_FOUND, or leaves both out
# with -DAIPLAYSALL_MGBA=OFF (the program then says the built-in mGBA is not in this
# build).
#
# A local mGBA source folder instead of the download (offline, or another version):
#     -DAIPLAYSALL_MGBA_SOURCE_DIR=/path/to/mgba
# Another version on purpose: change AIPLAYSALL_MGBA_TAG (and AIPLAYSALL_MGBA_COMMIT).

option(AIPLAYSALL_MGBA "Build mGBA's Game Boy and GBA cores into the program (libmgba, MPL 2.0)" ON)
set(AIPLAYSALL_MGBA_SOURCE_DIR "" CACHE PATH "A local mGBA source folder instead of downloading it")

set(AIPLAYSALL_MGBA_TAG "0.11.0")
set(AIPLAYSALL_MGBA_REPOSITORY "https://github.com/mgba-emu/mgba.git")

set(AIPLAYSALL_MGBA_FOUND FALSE)
if (AIPLAYSALL_MGBA)
    if (AIPLAYSALL_MGBA_SOURCE_DIR)
        get_filename_component(AIPLAYSALL_MGBA_SRC "${AIPLAYSALL_MGBA_SOURCE_DIR}" ABSOLUTE)
        message(STATUS "libmgba: from ${AIPLAYSALL_MGBA_SRC}")
    else()
        include(FetchContent)
        if (POLICY CMP0169)
            # FetchContent_Populate() on its own: the library is added below with
            # EXCLUDE_FROM_ALL and our own settings, not by FetchContent_MakeAvailable().
            cmake_policy(SET CMP0169 OLD)
        endif()
        FetchContent_Declare(
            aiplaysall_mgba_src
            GIT_REPOSITORY ${AIPLAYSALL_MGBA_REPOSITORY}
            GIT_TAG ${AIPLAYSALL_MGBA_TAG}
            GIT_SHALLOW TRUE
            GIT_PROGRESS FALSE
        )
        FetchContent_GetProperties(aiplaysall_mgba_src)
        if (NOT aiplaysall_mgba_src_POPULATED)
            message(STATUS "libmgba: fetching mGBA ${AIPLAYSALL_MGBA_TAG} from ${AIPLAYSALL_MGBA_REPOSITORY}")
            FetchContent_Populate(aiplaysall_mgba_src)
        endif()
        set(AIPLAYSALL_MGBA_SRC "${aiplaysall_mgba_src_SOURCE_DIR}")
        find_package(Git QUIET)
        if (GIT_FOUND)
            execute_process(
                COMMAND ${GIT_EXECUTABLE} rev-parse HEAD
                WORKING_DIRECTORY "${AIPLAYSALL_MGBA_SRC}"
                OUTPUT_VARIABLE AIPLAYSALL_MGBA_COMMIT
                OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET
            )
            message(STATUS "libmgba: mGBA ${AIPLAYSALL_MGBA_TAG} is commit ${AIPLAYSALL_MGBA_COMMIT}")
        endif()
    endif()

    if (NOT EXISTS "${AIPLAYSALL_MGBA_SRC}/CMakeLists.txt")
        message(FATAL_ERROR "libmgba: no mGBA source in ${AIPLAYSALL_MGBA_SRC}")
    endif()

    # mGBA's own options, for its folder only (a function keeps them out of ours).
    function(aiplaysall_add_mgba SRC)
        set(LIBMGBA_ONLY ON)
        set(BINARY_NAME aiplaysall_mgba)
        set(M_CORE_GBA ON)
        set(M_CORE_GB ON)
        set(USE_DEBUGGERS OFF)
        set(ENABLE_SCRIPTING OFF)
        set(BUILD_GL OFF)
        set(BUILD_GLES2 OFF)
        set(BUILD_GLES3 OFF)
        set(BUILD_STATIC ON)
        set(BUILD_SHARED OFF)
        set(CMAKE_POSITION_INDEPENDENT_CODE ON)
        # Its code, not ours: no warnings from it (ours stay errors).
        if (MSVC)
            set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} /W0")
        else()
            set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -w")
        endif()
        add_subdirectory("${SRC}" "${CMAKE_BINARY_DIR}/aiplaysall_mgba" EXCLUDE_FROM_ALL)
    endfunction()
    aiplaysall_add_mgba("${AIPLAYSALL_MGBA_SRC}")

    if (NOT TARGET aiplaysall_mgba)
        message(FATAL_ERROR "libmgba: mGBA's CMakeLists.txt made no aiplaysall_mgba target")
    endif()
    # Its headers are system headers for whoever links it: no warnings from them.
    get_target_property(AIPLAYSALL_MGBA_INCLUDE_DIRS aiplaysall_mgba INTERFACE_INCLUDE_DIRECTORIES)
    set_target_properties(aiplaysall_mgba PROPERTIES
        INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${AIPLAYSALL_MGBA_INCLUDE_DIRS}"
    )
    set(AIPLAYSALL_MGBA_FOUND TRUE)
endif()

# Links libmgba into "target", with its headers as system headers (no warnings from them).
function(aiplaysall_link_mgba target)
    if (AIPLAYSALL_MGBA_FOUND)
        target_link_libraries(${target} PRIVATE aiplaysall_mgba)
        target_compile_definitions(${target} PRIVATE AIPLAYSALL_MGBA)
        # mGBA's headers ask what the library was built with to lay out their structs
        # (mCore). Its flags.h should say so, but 0.11.0 leaves out ENABLE_DIRECTORIES:
        # without it every call lands in the wrong place. So the only file that includes
        # them gets what the library itself was compiled with.
        set_property(SOURCE Source/AIPlaysAll/AIPlaysAll_MgbaCore.cpp APPEND PROPERTY COMPILE_DEFINITIONS
            "$<FILTER:$<TARGET_PROPERTY:aiplaysall_mgba,COMPILE_DEFINITIONS>,INCLUDE,^ENABLE_>"
        )
    endif()
endfunction()
