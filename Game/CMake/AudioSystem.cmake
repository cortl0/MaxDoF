# Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
# https://github/cortl0/MaxDoF
# Licensed under the GNU Affero General Public License v3.0 or later
# See LICENSE file in the project root for full license information

function(create_audio_library AUDIO_TARGET MAXDOF_PATH_DEPENDENCIES)
    find_package(SDL2 REQUIRED)
    find_program(FAUST_EXECUTABLE faust REQUIRED NO_CMAKE_FIND_ROOT_PATH)

    set(STEAMAUDIO_DIR "${MAXDOF_PATH_DEPENDENCIES}/steam-audio")
    set(FAUST_GENERATED_DIR "${CMAKE_BINARY_DIR}/generated/dsp")
    file(MAKE_DIRECTORY "${FAUST_GENERATED_DIR}")

    find_path(FAUST_INCLUDE_DIR
        NAMES faust/dsp/dsp.h
        PATHS "/usr/include" "/usr/local/include" "${CMAKE_SOURCE_DIR}/third_party/faust/include"
        NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH REQUIRED
    )

    set(FAUST_ISOLATED_INCLUDE "${CMAKE_BINARY_DIR}/generated/include")
    file(COPY "${FAUST_INCLUDE_DIR}/faust" DESTINATION "${FAUST_ISOLATED_INCLUDE}")

    file(GLOB AUDIO_SOURCES "${CMAKE_SOURCE_DIR}/Game/World/Engine/Audio/*.cpp")
    add_library(${AUDIO_TARGET} SHARED ${AUDIO_SOURCES})

    set_target_properties(${AUDIO_TARGET} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${EXECUTABLE_OUTPUT_PATH}"
        LIBRARY_OUTPUT_DIRECTORY "${EXECUTABLE_OUTPUT_PATH}"
    )

    target_compile_definitions(${AUDIO_TARGET} PRIVATE MAXDOF_AUDIO_EXPORTS)

    option(MAXDOF_AUDIO_ASYNC "Run Steam Audio simulation in a background thread" ON)
    if(MAXDOF_AUDIO_ASYNC)
        target_compile_definitions(${AUDIO_TARGET} PUBLIC MAXDOF_AUDIO_ASYNC_SIMULATION)
    endif()

    target_include_directories(${AUDIO_TARGET} PUBLIC
        "${CMAKE_SOURCE_DIR}"
        "${CMAKE_SOURCE_DIR}/Game/World/Engine/Audio"
        "${STEAMAUDIO_DIR}/include"
    )

    target_include_directories(${AUDIO_TARGET} SYSTEM PRIVATE
        "${FAUST_GENERATED_DIR}"
        "${FAUST_ISOLATED_INCLUDE}"
    )

    if(WIN32 OR MINGW)
        set(STEAMAUDIO_LIB_DIR "${STEAMAUDIO_DIR}/lib/windows-x64")
        find_file(PHONON_LIB
            NAMES phonon.dll phonon.lib libphonon.dll.a
            PATHS "${STEAMAUDIO_LIB_DIR}" "${STEAMAUDIO_DIR}/bin/windows-x64"
            NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH REQUIRED
        )
    else()
        set(STEAMAUDIO_LIB_DIR "${STEAMAUDIO_DIR}/lib/linux-x64")
        find_library(PHONON_LIB
            NAMES phonon libphonon
            PATHS "${STEAMAUDIO_LIB_DIR}"
            NO_DEFAULT_PATH REQUIRED
        )
        set_target_properties(${AUDIO_TARGET} PROPERTIES
            MAXDOF_BUILD_RPATH "$ORIGIN"
            MAXDOF_INSTALL_RPATH "$ORIGIN"
        )
    endif()

    target_link_libraries(${AUDIO_TARGET}
        PUBLIC
            SDL2::SDL2
        PRIVATE
            ${PHONON_LIB}
    )

    if(WIN32 OR MINGW)
        file(GLOB STEAMAUDIO_RUNTIME_LIBS
            "${STEAMAUDIO_LIB_DIR}/phonon.dll"
            "${STEAMAUDIO_LIB_DIR}/embree*.dll"
            "${STEAMAUDIO_LIB_DIR}/tbb*.dll"
        )
    else()
        file(GLOB STEAMAUDIO_RUNTIME_LIBS
            "${STEAMAUDIO_LIB_DIR}/libphonon.so*"
            "${STEAMAUDIO_LIB_DIR}/libembree*.so*"
            "${STEAMAUDIO_LIB_DIR}/libtbb*.so*"
        )
    endif()

    if(STEAMAUDIO_RUNTIME_LIBS)
        add_custom_command(TARGET ${AUDIO_TARGET} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${STEAMAUDIO_RUNTIME_LIBS}
                "$<TARGET_FILE_DIR:${AUDIO_TARGET}>"
            COMMENT "Copying Steam Audio, Embree and TBB runtime libraries to output directory"
        )
    endif()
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
