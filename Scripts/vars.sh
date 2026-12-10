#!/bin/sh

# Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
# https://github/cortl0/MaxDoF
# Licensed under the GNU Affero General Public License v3.0 or later
# See LICENSE file in the project root for full license information

SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
cd "${SCRIPT_DIR}" || exit $?

MAXDOF_PATH=$(pwd)/..
MAXDOF_PATH_DEPENDENCIES=${MAXDOF_PATH}/../MaxDoF-Dependencies

MAXDOF_DIR_JOLT_PHYSICS="jolt-physics"
MAXDOF_DIR_OGRE_NEXT_DEPS="ogre-next-deps"
MAXDOF_DIR_OGRE_NEXT="ogre-next"

MAXDOF_PATH_JOLT_PHYSICS="${MAXDOF_PATH_DEPENDENCIES}/${MAXDOF_DIR_JOLT_PHYSICS}"
MAXDOF_PATH_OGRE_NEXT_DEPS="${MAXDOF_PATH_DEPENDENCIES}/${MAXDOF_DIR_OGRE_NEXT_DEPS}"
MAXDOF_PATH_OGRE_NEXT="${MAXDOF_PATH_DEPENDENCIES}/${MAXDOF_DIR_OGRE_NEXT}"
MAXDOF_PATH_SDL2_WIN="${MAXDOF_PATH_DEPENDENCIES}/sdl2-windows"
MAXDOF_PATH_VULKAN_WIN="${MAXDOF_PATH_DEPENDENCIES}/vulkan-windows"
DXMATH_FILE="${MAXDOF_PATH_OGRE_NEXT}/OgreMain/src/WIN32/OgreOptimisedUtilDirectXMath.cpp"
MAXDOF_PATH_GLSLANG_WIN="${MAXDOF_PATH_DEPENDENCIES}/glslang-windows"
MAXDOF_PATH_STBI="${MAXDOF_PATH_DEPENDENCIES}/stbi"
