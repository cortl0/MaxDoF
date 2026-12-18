# Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
# https://github/cortl0/MaxDoF
# Licensed under the GNU Affero General Public License v3.0 or later
# See LICENSE file in the project root for full license information

function(setup_ui_system TARGET_NAME MAXDOF_PATH_DEPENDENCIES)
    set(IMGUI_DIR "${MAXDOF_PATH_DEPENDENCIES}/ogre-next-deps/build/${MAXDOF_TARGET_PLATFORM}/ogredeps/include/imgui")

    if(NOT EXISTS "${IMGUI_DIR}/imgui.h")
        message(FATAL_ERROR "Dear ImGui not found at ${IMGUI_DIR}")
    endif()

    target_sources(${TARGET_NAME} PRIVATE
        "${IMGUI_DIR}/backends/imgui_impl_sdl2.cpp"
    )

    target_include_directories(${TARGET_NAME} SYSTEM PRIVATE
        "${IMGUI_DIR}"
        "${IMGUI_DIR}/backends"
    )

    if(WIN32)
        target_include_directories(${TARGET_NAME} SYSTEM PRIVATE
            "${MAXDOF_PATH_DEPENDENCIES}/sdl2-windows/x86_64-w64-mingw32/include"
        )
    endif()

    find_file(DEJAVU_SANS_FONT
        NAMES DejaVuSans.ttf
        PATHS
            "/usr/share/fonts/truetype/dejavu"
            "/usr/share/fonts/TTF"
            "/usr/share/fonts/dejavu"
            "/usr/share/fonts/dejavu-sans-fonts"
            "/usr/local/share/fonts/dejavu"
            "C:/Windows/Fonts"
            "${OGRE_SOURCE}/Samples/Media/Fonts"
        NO_CMAKE_FIND_ROOT_PATH
    )

    set(FONT_COPY_COMMANDS "")
    if(DEJAVU_SANS_FONT)
        list(APPEND FONT_COPY_COMMANDS
            COMMAND ${CMAKE_COMMAND} -E make_directory "${EXECUTABLE_OUTPUT_PATH}/Data/Fonts"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_SOURCE_DIR}/bin/Data/Fonts"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${DEJAVU_SANS_FONT}"
                "${EXECUTABLE_OUTPUT_PATH}/Data/Fonts/DejaVuSans.ttf"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${DEJAVU_SANS_FONT}"
                "${CMAKE_SOURCE_DIR}/bin/Data/Fonts/DejaVuSans.ttf"
        )
    else()
        message(WARNING "DejaVuSans.ttf not found on build host; relying on system fallback fonts at runtime.")
    endif()

    add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${EXECUTABLE_OUTPUT_PATH}/Data/Localization"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_SOURCE_DIR}/bin/Data/2.0/scripts/materials/Imgui"
        ${FONT_COPY_COMMANDS}
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${OGRE_SOURCE}/Samples/Media/2.0/scripts/materials/Imgui"
            "${CMAKE_SOURCE_DIR}/bin/Data/2.0/scripts/materials/Imgui"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/Game/CMake/Templates/Settings.cfg"
            "${EXECUTABLE_OUTPUT_PATH}/Data/Settings.cfg"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/Game/CMake/Templates/Localization/languages.cfg"
            "${EXECUTABLE_OUTPUT_PATH}/Data/Localization/languages.cfg"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/Game/CMake/Templates/Localization/ru.lang"
            "${EXECUTABLE_OUTPUT_PATH}/Data/Localization/ru.lang"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/Game/CMake/Templates/Localization/en.lang"
            "${EXECUTABLE_OUTPUT_PATH}/Data/Localization/en.lang"
        COMMENT "Copying UI, settings and localization files to output directory"
    )
endfunction()
