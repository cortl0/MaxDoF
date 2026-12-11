# Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
# https://github/cortl0/MaxDoF
# Licensed under the GNU Affero General Public License v3.0 or later
# See LICENSE file in the project root for full license information

function(create_audio_library AUDIO_TARGET MAXDOF_PATH_DEPENDENCIES)
    find_package(SDL2 REQUIRED)
    find_program(FAUST_EXECUTABLE faust REQUIRED NO_CMAKE_FIND_ROOT_PATH)

    set(FAUST_GENERATED_DIR "${CMAKE_BINARY_DIR}/generated/dsp")
    file(MAKE_DIRECTORY "${FAUST_GENERATED_DIR}")

    find_path(FAUST_INCLUDE_DIR
        NAMES faust/dsp/dsp.h
        PATHS "/usr/include" "/usr/local/include" "${CMAKE_SOURCE_DIR}/third_party/faust/include"
        NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH REQUIRED
    )

    set(FAUST_ISOLATED_INCLUDE "${CMAKE_BINARY_DIR}/generated/include")
    file(COPY "${FAUST_INCLUDE_DIR}/faust" DESTINATION "${FAUST_ISOLATED_INCLUDE}")

    file(GLOB_RECURSE AUDIO_SOURCES "${CMAKE_SOURCE_DIR}/Game/World/Engine/Audio/*.cpp")
    add_library(${AUDIO_TARGET} SHARED ${AUDIO_SOURCES})

    if(NOT MSVC)
        target_compile_options(${AUDIO_TARGET} PRIVATE -O2 -g)
    endif()

    set_target_properties(${AUDIO_TARGET} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${EXECUTABLE_OUTPUT_PATH}"
        LIBRARY_OUTPUT_DIRECTORY "${EXECUTABLE_OUTPUT_PATH}"
    )

    target_compile_definitions(${AUDIO_TARGET} PRIVATE MAXDOF_AUDIO_EXPORTS)

    target_include_directories(${AUDIO_TARGET} PUBLIC
        "${CMAKE_SOURCE_DIR}"
        "${CMAKE_SOURCE_DIR}/Game/World/Engine/Audio"
    )

    target_include_directories(${AUDIO_TARGET} SYSTEM PUBLIC
        "${FAUST_GENERATED_DIR}"
        "${FAUST_ISOLATED_INCLUDE}"
    )

    if(NOT WIN32 AND NOT MINGW)
        set_target_properties(${AUDIO_TARGET} PROPERTIES
            MAXDOF_BUILD_RPATH "$ORIGIN"
            MAXDOF_INSTALL_RPATH "$ORIGIN"
        )
    endif()

    target_link_libraries(${AUDIO_TARGET}
        PUBLIC
            SDL2::SDL2
    )

    add_custom_command(TARGET ${AUDIO_TARGET} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/Game/CMake/Templates/HrtfProfile.cfg"
            "${EXECUTABLE_OUTPUT_PATH}/Data/HrtfProfile.cfg"
        COMMENT "Copying default HrtfProfile.cfg"
    )
endfunction()

function(add_faust_dsp TARGET_NAME DSP_FILE CLASS_NAME)
    get_filename_component(DSP_ABS_PATH "${DSP_FILE}" ABSOLUTE BASE_DIR "${CMAKE_SOURCE_DIR}")
    set(OUTPUT_HEADER "${CMAKE_BINARY_DIR}/generated/dsp/${CLASS_NAME}.h")

    add_custom_command(
        OUTPUT "${OUTPUT_HEADER}"
        COMMAND ${FAUST_EXECUTABLE} -cn ${CLASS_NAME} -scn dsp "${DSP_ABS_PATH}" -o "${OUTPUT_HEADER}"
        DEPENDS "${DSP_ABS_PATH}"
        COMMENT "Compiling Faust DSP: ${DSP_FILE} -> ${CLASS_NAME}.h"
        VERBATIM
    )
    target_sources(${TARGET_NAME} PRIVATE "${OUTPUT_HEADER}")
endfunction()
