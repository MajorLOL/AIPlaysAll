# libdatachannel: WebRTC for "Player 2 over the internet" (experimental).
#
# libdatachannel (https://github.com/paullouisageneau/libdatachannel, Paul-Louis
# Ageneau and contributors) is under the Mozilla Public License 2.0; its parts
# libjuice (MPL 2.0), usrsctp (BSD-3-Clause) and plog (MIT) come with it. Mbed TLS
# (Apache-2.0, https://github.com/Mbed-TLS/mbedtls) does the DTLS of the connection.
# Their source is not kept in this repository: CMake downloads the release tags
# below and builds static libraries with data channels only (NO_MEDIA: the picture
# goes as H.264 over a data channel and the browser decodes it with WebCodecs;
# NO_WEBSOCKET: the offer and the answer go through AIPlaysAll's own web server).
# The licenses and where to get the source are in docs/LICENSES.md.
#
# Defines the target "aiplaysall_datachannel" and AIPLAYSALL_DATACHANNEL_FOUND, or
# leaves both out with -DAIPLAYSALL_DATACHANNEL=OFF (the program then says that
# playing over the internet is not in this build).
#
# Local source folders instead of the download (offline, or other versions):
#     -DAIPLAYSALL_DATACHANNEL_SOURCE_DIR=/path/to/libdatachannel (with its deps/)
#     -DAIPLAYSALL_MBEDTLS_SOURCE_DIR=/path/to/mbedtls (with its framework/)

option(AIPLAYSALL_DATACHANNEL "Build libdatachannel (WebRTC data channels, MPL 2.0) into the program" ON)
set(AIPLAYSALL_DATACHANNEL_SOURCE_DIR "" CACHE PATH "A local libdatachannel source folder instead of downloading it")
set(AIPLAYSALL_MBEDTLS_SOURCE_DIR "" CACHE PATH "A local Mbed TLS source folder instead of downloading it")

set(AIPLAYSALL_DATACHANNEL_TAG "v0.25.0")
set(AIPLAYSALL_DATACHANNEL_REPOSITORY "https://github.com/paullouisageneau/libdatachannel.git")
set(AIPLAYSALL_MBEDTLS_TAG "v3.6.8")
set(AIPLAYSALL_MBEDTLS_REPOSITORY "https://github.com/Mbed-TLS/mbedtls.git")

set(AIPLAYSALL_DATACHANNEL_FOUND FALSE)

# Fetches "repository" at "tag" with its submodules into a folder; "out" is set to it.
function(aiplaysall_fetch_source name repository tag out)
    include(FetchContent)
    if (POLICY CMP0169)
        cmake_policy(SET CMP0169 OLD)
    endif()
    FetchContent_Declare(
        ${name}
        GIT_REPOSITORY ${repository}
        GIT_TAG ${tag}
        GIT_SHALLOW TRUE
        GIT_SUBMODULES_RECURSE TRUE
        GIT_PROGRESS FALSE
    )
    FetchContent_GetProperties(${name})
    if (NOT ${name}_POPULATED)
        message(STATUS "${name}: fetching ${tag} from ${repository}")
        FetchContent_Populate(${name})
    endif()
    set(${out} "${${name}_SOURCE_DIR}" PARENT_SCOPE)
endfunction()

if (AIPLAYSALL_DATACHANNEL)
    if (AIPLAYSALL_MBEDTLS_SOURCE_DIR)
        get_filename_component(AIPLAYSALL_MBEDTLS_SRC "${AIPLAYSALL_MBEDTLS_SOURCE_DIR}" ABSOLUTE)
    else()
        aiplaysall_fetch_source(aiplaysall_mbedtls_src ${AIPLAYSALL_MBEDTLS_REPOSITORY} ${AIPLAYSALL_MBEDTLS_TAG} AIPLAYSALL_MBEDTLS_SRC)
    endif()
    if (AIPLAYSALL_DATACHANNEL_SOURCE_DIR)
        get_filename_component(AIPLAYSALL_DATACHANNEL_SRC "${AIPLAYSALL_DATACHANNEL_SOURCE_DIR}" ABSOLUTE)
    else()
        aiplaysall_fetch_source(aiplaysall_datachannel_src ${AIPLAYSALL_DATACHANNEL_REPOSITORY} ${AIPLAYSALL_DATACHANNEL_TAG} AIPLAYSALL_DATACHANNEL_SRC)
    endif()
    if (NOT EXISTS "${AIPLAYSALL_MBEDTLS_SRC}/CMakeLists.txt" OR NOT EXISTS "${AIPLAYSALL_DATACHANNEL_SRC}/deps/libjuice/CMakeLists.txt")
        message(FATAL_ERROR "libdatachannel: no source (with its deps/) in ${AIPLAYSALL_DATACHANNEL_SRC}, or no Mbed TLS in ${AIPLAYSALL_MBEDTLS_SRC}")
    endif()

    # Their own options, for their folders only (a function keeps them out of ours).
    function(aiplaysall_add_datachannel MBEDTLS_SRC DATACHANNEL_SRC)
        set(CMAKE_POSITION_INDEPENDENT_CODE ON)
        set(BUILD_SHARED_LIBS OFF)
        set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
        # Their code, not ours: no warnings from it (ours stay errors).
        if (MSVC)
            set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} /W0")
            set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /W0")
        else()
            set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -w")
            set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -w")
        endif()

        # libdatachannel's DTLS needs Mbed TLS's DTLS-SRTP extension (off in Mbed
        # TLS's default configuration), in both folders.
        add_compile_definitions(MBEDTLS_SSL_DTLS_SRTP)

        set(ENABLE_PROGRAMS OFF)
        set(ENABLE_TESTING OFF)
        set(MBEDTLS_FATAL_WARNINGS OFF)
        set(DISABLE_PACKAGE_CONFIG_AND_INSTALL ON)
        set(USE_SHARED_MBEDTLS_LIBRARY OFF)
        set(USE_STATIC_MBEDTLS_LIBRARY ON)
        add_subdirectory("${MBEDTLS_SRC}" "${CMAKE_BINARY_DIR}/aiplaysall_mbedtls" EXCLUDE_FROM_ALL)
        # libdatachannel looks for this target before it looks for a package.
        # (Imported, so that its install rules, which are never used here, do
        # not ask for it in their export set.)
        if (NOT TARGET MbedTLS::MbedTLS)
            add_library(MbedTLS::MbedTLS INTERFACE IMPORTED GLOBAL)
            set_target_properties(MbedTLS::MbedTLS PROPERTIES
                INTERFACE_LINK_LIBRARIES "mbedtls;mbedx509;mbedcrypto"
            )
        endif()

        set(USE_MBEDTLS ON)
        set(USE_GNUTLS OFF)
        set(USE_NICE OFF)
        set(NO_MEDIA ON)
        set(NO_WEBSOCKET ON)
        set(NO_EXAMPLES ON)
        set(NO_TESTS ON)
        set(PREFER_SYSTEM_LIB OFF)
        add_subdirectory("${DATACHANNEL_SRC}" "${CMAKE_BINARY_DIR}/aiplaysall_datachannel" EXCLUDE_FROM_ALL)
    endfunction()
    aiplaysall_add_datachannel("${AIPLAYSALL_MBEDTLS_SRC}" "${AIPLAYSALL_DATACHANNEL_SRC}")

    if (NOT TARGET datachannel-static)
        message(FATAL_ERROR "libdatachannel: its CMakeLists.txt made no datachannel-static target")
    endif()
    add_library(aiplaysall_datachannel INTERFACE)
    target_link_libraries(aiplaysall_datachannel INTERFACE datachannel-static)
    # Its headers are system headers for whoever links it: no warnings from them.
    target_include_directories(aiplaysall_datachannel SYSTEM INTERFACE "${AIPLAYSALL_DATACHANNEL_SRC}/include")
    set(AIPLAYSALL_DATACHANNEL_FOUND TRUE)
endif()

# Links libdatachannel into "target" and defines AIPLAYSALL_DATACHANNEL for its code.
function(aiplaysall_link_datachannel target)
    if (AIPLAYSALL_DATACHANNEL_FOUND)
        target_link_libraries(${target} PRIVATE aiplaysall_datachannel)
        target_compile_definitions(${target} PRIVATE AIPLAYSALL_DATACHANNEL)
    endif()
endfunction()
