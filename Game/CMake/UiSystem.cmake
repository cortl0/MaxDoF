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

    add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${EXECUTABLE_OUTPUT_PATH}/Data/Localization"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_SOURCE_DIR}/bin/Data/2.0/scripts/materials/Imgui"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
            "${EXECUTABLE_OUTPUT_PATH}/Data/Fonts/DejaVuSans.ttf"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
            "${CMAKE_SOURCE_DIR}/bin/Data/Fonts/DejaVuSans.ttf"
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
