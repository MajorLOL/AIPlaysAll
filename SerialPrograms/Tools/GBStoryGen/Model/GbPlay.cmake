#  Plays the stories of the Game Boy games on a model of the games, for who
#  changes a story or the engine (README.md next to this folder). Not part of
#  AIPlaysAll and not built by itself: configure with -DAIPLAYSALL_GB_PLAY=ON.
#
#    gb_play         plays a story
#    gb_gen1_check   the model of Red, Blue and Yellow against the program's own
#    gb_gen2_check   the same for Gold, Silver and Crystal

set(GB_MODEL_DIR ${CMAKE_CURRENT_LIST_DIR})
file(GLOB GB_MODEL_GEN1 CONFIGURE_DEPENDS ${GB_MODEL_DIR}/Model_Gen1*.cpp ${GB_MODEL_DIR}/Model_Gen1*.h)
file(GLOB GB_MODEL_GEN2 CONFIGURE_DEPENDS ${GB_MODEL_DIR}/Model_Gen2*.cpp ${GB_MODEL_DIR}/Model_Gen2*.h)
set(GB_MODEL_PLAIN ${GB_MODEL_GEN1} ${GB_MODEL_GEN2})
list(FILTER GB_MODEL_PLAIN EXCLUDE REGEX "_Check")

add_executable(gb_play EXCLUDE_FROM_ALL ${GB_MODEL_DIR}/Play.cpp ${GB_MODEL_DIR}/Model.h ${GB_MODEL_PLAIN})
add_executable(gb_gen1_check EXCLUDE_FROM_ALL ${GB_MODEL_DIR}/Model.h ${GB_MODEL_GEN1})
add_executable(gb_gen2_check EXCLUDE_FROM_ALL ${GB_MODEL_DIR}/Model.h ${GB_MODEL_GEN2})

foreach (GB_TOOL gb_play gb_gen1_check gb_gen2_check)
    apply_common_target_properties(${GB_TOOL})
    target_link_libraries(${GB_TOOL} PRIVATE SerialProgramsLib)
endforeach()
