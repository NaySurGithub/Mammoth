# every Mammoth.Loader/offsets/<version>.json goes in; the loader picks the table of the running build
set(MAMMOTH_OFFSETS_DIR "${CMAKE_SOURCE_DIR}/Mammoth.Loader/offsets")
file(GLOB MAMMOTH_OFFSETS_FILES CONFIGURE_DEPENDS "${MAMMOTH_OFFSETS_DIR}/*.json")
if(NOT MAMMOTH_OFFSETS_FILES)
    message(FATAL_ERROR "no offsets in ${MAMMOTH_OFFSETS_DIR}")
endif()

set(MAMMOTH_GENERATED_DIR "${CMAKE_BINARY_DIR}/generated")
set(MAMMOTH_OFFSETS_HEADER "${MAMMOTH_GENERATED_DIR}/mammoth/GeneratedOffsets.hpp")

add_custom_command(
    OUTPUT "${MAMMOTH_OFFSETS_HEADER}"
    COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/Mammoth.Tools/offsets/generate.py"
        "${MAMMOTH_OFFSETS_DIR}" "${MAMMOTH_OFFSETS_HEADER}"
    DEPENDS ${MAMMOTH_OFFSETS_FILES} "${CMAKE_SOURCE_DIR}/Mammoth.Tools/offsets/generate.py"
    COMMENT "Generating the offsets of every supported Minecraft version"
    VERBATIM
)
add_custom_target(offsets DEPENDS "${MAMMOTH_OFFSETS_HEADER}")
