# The Discord libraries, fetched at their source instead of kept in this repository.
#
# The Discord Social SDK (Discord's own license) and D++ with what it needs (OpenSSL 1.1,
# libsodium, opus, zlib) are only used by the Discord bot and the rich presence: PA_DISCORD_BOT
# on Windows, PA_SOCIAL_SDK and D++ on Linux and macOS. The Windows builds of AIPlaysAll
# leave them out. So they are not in this repository: when a build needs one, CMake
# downloads it from Pokemon Automation's repository at the commit this fork is based on,
# and checks its SHA-256. A file that is already there (and has the right hash) is used
# as it is, so it is downloaded once.
#
# By hand, all of them (for example before installing D++ on a Mac or Linux):
#     cmake -P SerialPrograms/cmake/FetchDiscordBinaries.cmake
# or only some:
#     cmake -DFILES="opus.dll;libsodium.dll" -P SerialPrograms/cmake/FetchDiscordBinaries.cmake
#
# Another version is taken on purpose: change PA_DISCORD_BINARIES_COMMIT and the hashes.

set(PA_DISCORD_BINARIES_COMMIT "743ac0d225d1d7a756d4b861e901c0fc4217eaee")
set(PA_DISCORD_BINARIES_URL "https://raw.githubusercontent.com/PokemonAutomation/Arduino-Source/${PA_DISCORD_BINARIES_COMMIT}/3rdPartyBinaries")

set(PA_DISCORD_BINARIES
    "discord_social_sdk_win.zip=70fbc2d60b3d90301caa1b7a9c8dcdb8e5b7ea85d8a1e4fc01e5b15f325cac8e"
    "discord_social_sdk_mac.zip=e8a4f13c03418ac7c2d1898f7d5f953ce1c31a53228cf9cd96da6ebe5c70ebf1"
    "discord_social_sdk_linux.zip=1d95fa1e2a6ab1e3d6cca7c45908299318294cad8072149778f9659a79fe8364"
    "dpp.lib=5dd28f46d41f0aea58f8048d0de60c2d80b1c11beadb668d172fbae4c1a15a1f"
    "dpp_debug/dpp.dll=c87cf0596b0b5e129087ea5a485b5b8d0e93b055b274a987af2514b51e733447"
    "dpp_release/dpp.dll=da79bebb629731620a2cdc2ed20173e97dea339d168c02c7ca47e413285d709d"
    "libcrypto-1_1-x64.dll=ae8ed4eb9c764c65611cbe78b849f383ada2675ab2e9d8b76b9b799be80c0951"
    "libssl-1_1-x64.dll=640212220e73b2e2fd7ff2c08faf8d66fb5b9387300c0bb12a80379fda7288b4"
    "libsodium.dll=3638b6d7cdd4828f5e53a314756b88f19da36aaa812eb6889a10f3f55860b85e"
    "opus.dll=c740a704598d6c4bb550ff660cb531d98a62b8c182cc48318ef8756f407b5ae7"
    "zlib1.dll=b98933d985116fd71869b879604347cfb630d1eb4b9eef16454913d251021502"
    "libdpp-10.1.6-linux-x64.deb=eb24f2ec62ded010115b264c8f1f4aa1a742a724f19c0780aec788e2a327336c"
    "libdpp@10.1.6.rb=94fda619721dea3594f594b24355e3cd1a715acdda22308ccd786cf44bd39e90"
)

get_filename_component(PA_DISCORD_BINARIES_DIR "${CMAKE_CURRENT_LIST_DIR}/../../3rdPartyBinaries" ABSOLUTE)

# Make sure each of the given files (names as in PA_DISCORD_BINARIES) is in 3rdPartyBinaries.
function(pa_fetch_discord_binaries)
    foreach(NAME IN LISTS ARGN)
        set(EXPECTED "")
        foreach(ENTRY IN LISTS PA_DISCORD_BINARIES)
            string(FIND "${ENTRY}" "=" EQ REVERSE)
            string(SUBSTRING "${ENTRY}" 0 ${EQ} ENTRY_NAME)
            if (ENTRY_NAME STREQUAL NAME)
                math(EXPR HASH_START "${EQ} + 1")
                string(SUBSTRING "${ENTRY}" ${HASH_START} -1 EXPECTED)
            endif()
        endforeach()
        if (EXPECTED STREQUAL "")
            message(FATAL_ERROR "FetchDiscordBinaries: unknown file ${NAME}")
        endif()
        set(TARGET_FILE "${PA_DISCORD_BINARIES_DIR}/${NAME}")
        if (EXISTS "${TARGET_FILE}")
            file(SHA256 "${TARGET_FILE}" ACTUAL)
            if (ACTUAL STREQUAL EXPECTED)
                continue()
            endif()
            message(STATUS "FetchDiscordBinaries: ${NAME} has another SHA-256 (${ACTUAL}); downloading it again")
        endif()
        string(REPLACE "@" "%40" URL_NAME "${NAME}")
        message(STATUS "FetchDiscordBinaries: downloading ${NAME}")
        file(DOWNLOAD "${PA_DISCORD_BINARIES_URL}/${URL_NAME}" "${TARGET_FILE}.part"
            EXPECTED_HASH SHA256=${EXPECTED}
            STATUS DOWNLOAD_STATUS
            TLS_VERIFY ON
        )
        list(GET DOWNLOAD_STATUS 0 DOWNLOAD_CODE)
        if (NOT DOWNLOAD_CODE EQUAL 0)
            file(REMOVE "${TARGET_FILE}.part")
            list(GET DOWNLOAD_STATUS 1 DOWNLOAD_MESSAGE)
            message(FATAL_ERROR "FetchDiscordBinaries: ${NAME} could not be downloaded from "
                "${PA_DISCORD_BINARIES_URL}/${URL_NAME}: ${DOWNLOAD_MESSAGE}. "
                "Turn the Discord parts off (-DPA_DISCORD_BOT=OFF on Windows, -DPA_SOCIAL_SDK=OFF elsewhere), "
                "or put the file in 3rdPartyBinaries by hand.")
        endif()
        file(RENAME "${TARGET_FILE}.part" "${TARGET_FILE}")
    endforeach()
endfunction()

# Run as a script (cmake -P): fetch FILES, or all of them.
if (CMAKE_SCRIPT_MODE_FILE STREQUAL CMAKE_CURRENT_LIST_FILE)
    if (NOT DEFINED FILES)
        set(FILES "")
        foreach(ENTRY IN LISTS PA_DISCORD_BINARIES)
            string(FIND "${ENTRY}" "=" EQ REVERSE)
            string(SUBSTRING "${ENTRY}" 0 ${EQ} ENTRY_NAME)
            list(APPEND FILES "${ENTRY_NAME}")
        endforeach()
    endif()
    pa_fetch_discord_binaries(${FILES})
    message(STATUS "FetchDiscordBinaries: done, in ${PA_DISCORD_BINARIES_DIR}")
endif()
