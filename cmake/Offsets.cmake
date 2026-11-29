# offsets/<version>.json is the source of truth, the header is generated from it
find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)

set(MAMMOTH_OFFSETS_FILE "${CMAKE_SOURCE_DIR}/offsets/${MAMMOTH_GAME_VERSION}.json")
if(NOT EXISTS "${MAMMOTH_OFFSETS_FILE}")
    message(FATAL_ERROR "no offsets for Minecraft ${MAMMOTH_GAME_VERSION}: ${MAMMOTH_OFFSETS_FILE} is missing")
endif()

set(MAMMOTH_GENERATED_DIR "${CMAKE_BINARY_DIR}/generated")
set(MAMMOTH_OFFSETS_HEADER "${MAMMOTH_GENERATED_DIR}/mammoth/GeneratedOffsets.hpp")

add_custom_command(
    OUTPUT "${MAMMOTH_OFFSETS_HEADER}"
    COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/offsets/generate.py"
        "${MAMMOTH_OFFSETS_FILE}" "${MAMMOTH_OFFSETS_HEADER}"
    DEPENDS "${MAMMOTH_OFFSETS_FILE}" "${CMAKE_SOURCE_DIR}/tools/offsets/generate.py"
    COMMENT "Generating offsets for Minecraft ${MAMMOTH_GAME_VERSION}"
    VERBATIM
)
add_custom_target(offsets DEPENDS "${MAMMOTH_OFFSETS_HEADER}")
