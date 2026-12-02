#!/bin/sh

# Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
# https://github/cortl0/MaxDoF
# Licensed under the GNU Affero General Public License v3.0 or later
# See LICENSE file in the project root for full license information

. ./vars.sh

mkdir -p ${MAXDOF_PATH_DEPENDENCIES}

# 1. Клонируем исходники зависимостей один раз
if [ ! -d "${MAXDOF_PATH_JOLT_PHYSICS}" ]; then
    echo "Cloning https://github.com/jrouwe/joltphysics"
    if true; then
        mkdir -p "${MAXDOF_PATH_JOLT_PHYSICS}"
        wget -qO /tmp/jolt-physics.tar.gz https://github.com/jrouwe/joltphysics/archive/v5.6.0.tar.gz || exit $?
        tar -xzf /tmp/jolt-physics.tar.gz -C "${MAXDOF_PATH_JOLT_PHYSICS}" --strip-components=1 || exit $?
        rm /tmp/jolt-physics.tar.gz
    else
        git clone https://github.com/jrouwe/joltphysics ${MAXDOF_PATH_JOLT_PHYSICS} || exit $?
        cd ${MAXDOF_PATH_JOLT_PHYSICS}
        git checkout v5.6.0
    fi
fi

if [ ! -d "${MAXDOF_PATH_OGRE_NEXT_DEPS}" ]; then
    echo "Cloning https://github.com/OGRECave/ogre-next-deps"
    git clone --recurse-submodules --shallow-submodules https://github.com/OGRECave/ogre-next-deps "${MAXDOF_PATH_OGRE_NEXT_DEPS}" || exit $?
    cd ${MAXDOF_PATH_OGRE_NEXT_DEPS}
    git checkout 20dd36410a81a2b05214cf37f99e58e00810a291
    git submodule update --init --recursive || exit $?
fi

if [ ! -d "${MAXDOF_PATH_OGRE_NEXT}" ]; then
    echo "Cloning https://github.com/OGRECave/ogre-next"
    if true; then
        mkdir -p "${MAXDOF_PATH_OGRE_NEXT}"
        wget -qO /tmp/ogre-next.tar.gz https://github.com/OGRECave/ogre-next/archive/c13fa29e69b5f4deb9ef88f145fda239273f88c0.tar.gz || exit $?
        tar -xzf /tmp/ogre-next.tar.gz -C "${MAXDOF_PATH_OGRE_NEXT}" --strip-components=1 || exit $?
        rm /tmp/ogre-next.tar.gz
    else
        echo "Cloning https://github.com/OGRECave/ogre-next"
        git clone https://github.com/OGRECave/ogre-next ${MAXDOF_PATH_OGRE_NEXT} || exit $?
        cd ${MAXDOF_PATH_OGRE_NEXT}
        git checkout c13fa29e69b5f4deb9ef88f145fda239273f88c0
    fi
fi

if [ ! -d "${MAXDOF_PATH_SDL2_WIN}" ]; then
    echo "Downloading SDL2 development libraries for MinGW"
    mkdir -p "${MAXDOF_PATH_SDL2_WIN}"
    wget -qO /tmp/SDL2-mingw.tar.gz "https://libsdl.org/release/SDL2-devel-2.30.11-mingw.tar.gz" || exit $?
    tar -xzf /tmp/SDL2-mingw.tar.gz -C "${MAXDOF_PATH_SDL2_WIN}" --strip-components=1 || exit $?
    rm /tmp/SDL2-mingw.tar.gz
fi

if [ ! -d "${MAXDOF_PATH_VULKAN_WIN}" ]; then
    echo "Preparing Vulkan headers and import library for MinGW"
    mkdir -p "${MAXDOF_PATH_VULKAN_WIN}/lib"
    git clone --depth 1 --branch v1.3.296 https://github.com/KhronosGroup/vulkan-headers "${MAXDOF_PATH_VULKAN_WIN}/headers" || exit $?
    gendef - /usr/lib/x86_64-linux-gnu/wine/x86_64-windows/vulkan-1.dll > "${MAXDOF_PATH_VULKAN_WIN}/lib/vulkan-1.def" || exit $?
    x86_64-w64-mingw32-dlltool -d "${MAXDOF_PATH_VULKAN_WIN}/lib/vulkan-1.def" -l "${MAXDOF_PATH_VULKAN_WIN}/lib/libvulkan-1.dll.a" || exit $?
fi

if [ -f "${DXMATH_FILE}" ] && ! grep -q "PATCHED_FOR_MINGW" "${DXMATH_FILE}"; then
    sed -i '1i // PATCHED_FOR_MINGW\n#ifdef _MSC_VER' "${DXMATH_FILE}"
    cat << 'EOF' >> "${DXMATH_FILE}"
#else
namespace Ogre { class OptimisedUtil; extern OptimisedUtil* _getOptimisedUtilDirectXMath() { return 0; } }
#endif
EOF
fi

if [ ! -d "${MAXDOF_PATH_GLSLANG_WIN}/src" ]; then
    echo "Cloning glslang for Windows (MinGW)"
    mkdir -p "${MAXDOF_PATH_GLSLANG_WIN}"
    git clone --depth 1 --branch 14.3.0 https://github.com/khronosGroup/glslang "${MAXDOF_PATH_GLSLANG_WIN}/src" || exit $?
fi

if [ ! -d "${MAXDOF_PATH_STBI}" ]; then
    echo "Downloading STBI"
    mkdir -p "${MAXDOF_PATH_STBI}"
    wget -qO /tmp/stbi.tar.gz https://github.com/nothings/stb/archive/6b5799bae8a1fe3792691ef4b72ae26434c3e799.tar.gz || exit $?
    tar -xzf /tmp/stbi.tar.gz -C "${MAXDOF_PATH_STBI}" --strip-components=1 || exit $?
    rm /tmp/stbi.tar.gz
fi

if [ ! -d "${MAXDOF_PATH_STEAM_AUDIO}" ]; then
    echo "Downloading https://github.com/valvesoftware/steam-audio"
    mkdir -p "${MAXDOF_PATH_STEAM_AUDIO}"
    wget -qO /tmp/steam-audio.zip https://github.com/ValveSoftware/steam-audio/releases/download/v4.8.1/steamaudio_4.8.1.zip || exit $?
    unzip /tmp/steam-audio.zip -d ${MAXDOF_PATH_STEAM_AUDIO}
    mv ${MAXDOF_PATH_STEAM_AUDIO}/steamaudio/* ${MAXDOF_PATH_STEAM_AUDIO}
    rm -r ${MAXDOF_PATH_STEAM_AUDIO}/steamaudio
    rm /tmp/steam-audio.zip
fi

if [ ! -d "${MAXDOF_PATH_SOFA_FILES}" ]; then
    echo "Downloading https://zenodo.org/records/3928297/files/HRIR_L2702.sofa?download=1"
    mkdir -p "${MAXDOF_PATH_SOFA_FILES}"
    wget -qO ${MAXDOF_PATH_SOFA_FILES}/HRIR_L2702.sofa https://zenodo.org/records/3928297/files/HRIR_L2702.sofa?download=1 || exit $?
fi
