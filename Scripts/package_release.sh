#!/bin/sh

# Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
# https://github/cortl0/MaxDoF
# Licensed under the GNU Affero General Public License v3.0 or later
# See LICENSE file in the project root for full license information

SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
cd "${SCRIPT_DIR}" || exit $?

MAXDOF_PATH=$(cd "${SCRIPT_DIR}/.." && pwd)
MAXDOF_PATH_DEPENDENCIES=$(cd "${MAXDOF_PATH}/.." && pwd)/MaxDoF-Dependencies

PROJECT_VERSION="v$(grep -E "project\(MaxDoF VERSION" "${MAXDOF_PATH}/CMakeLists.txt" | sed -E 's/.*VERSION ([0-9.]+).*/\1/')"
if [ -z "${PROJECT_VERSION}" ]; then
    echo "PROJECT_VERSION [${PROJECT_VERSION}] is wrong"
    exit 1
fi

DIST_ROOT="${MAXDOF_PATH}/ReleasePackages"
rm -rf "${DIST_ROOT}"
mkdir -p "${DIST_ROOT}"

for PLATFORM in "linux-x86_64" "windows-x86_64"; do
    echo "=========================================="
    echo "Packaging Release for ${PLATFORM}"
    echo "=========================================="

    PKG_NAME="MaxDoF-${PROJECT_VERSION}-${PLATFORM}"
    PKG_DIR="${DIST_ROOT}/${PKG_NAME}"
    BIN_SRC="${MAXDOF_PATH}/bin/${PLATFORM}/Release"
    OGRE_BIN="${MAXDOF_PATH_DEPENDENCIES}/ogre-next/build/${PLATFORM}/Release"
    JOLT_BIN="${MAXDOF_PATH_DEPENDENCIES}/jolt-physics/build/${PLATFORM}/Release"

    if [ ! -d "${BIN_SRC}" ]; then
        echo "Error: Release binaries not found at ${BIN_SRC}. Run build_all.sh first."
        exit 1
    fi

    mkdir -p "${PKG_DIR}/bin"
    mkdir -p "${PKG_DIR}/Data"
    mkdir -p "${PKG_DIR}/Licenses"

    cp "${MAXDOF_PATH}/LICENSE" "${PKG_DIR}/" || exit $?
    cp "${MAXDOF_PATH}/THIRD_PARTY_LICENSES.md" "${PKG_DIR}/" || exit $?

    # Копирование оригинальных лицензий из директории зависимостей
    cp "${MAXDOF_PATH_DEPENDENCIES}/ogre-next/COPYING" "${PKG_DIR}/Licenses/OGRE-Next-LICENSE" || exit $?
    cp "${MAXDOF_PATH_DEPENDENCIES}/jolt-physics/LICENSE" "${PKG_DIR}/Licenses/JoltPhysics-LICENSE.txt" || exit $?
    wget -qO "${PKG_DIR}/Licenses/SteamAudio-Apache-2.0.md" https://raw.githubusercontent.com/ValveSoftware/steam-audio/refs/heads/master/LICENSE.md || exit $?
    cp "${MAXDOF_PATH_DEPENDENCIES}/stbi/LICENSE" "${PKG_DIR}/Licenses/stb-LICENSE.txt" || exit $?
    cp "${MAXDOF_PATH_DEPENDENCIES}/ogre-next-deps/src/imgui/LICENSE.txt" "${PKG_DIR}/Licenses/DearImGui-LICENSE.txt" || exit $?

    if [ "${PLATFORM}" = "windows-x86_64" ]; then
        cp "${MAXDOF_PATH_DEPENDENCIES}/sdl2-windows/LICENSE.txt" "${PKG_DIR}/Licenses/SDL2-LICENSE.txt" 2>/dev/null || exit $?
    fi

    if [ -f "/usr/share/doc/fonts-dejavu-core/copyright" ]; then
        cp "/usr/share/doc/fonts-dejavu-core/copyright" "${PKG_DIR}/Licenses/DejaVuFonts-LICENSE.txt" || exit $?
    fi

    cp -r "${MAXDOF_PATH}/bin/Data/"* "${PKG_DIR}/Data/" || exit $?
    mkdir -p "${PKG_DIR}/Data/Media"
    cp "${BIN_SRC}/Data/Settings.cfg" "${PKG_DIR}/Data/" || exit $?
    cp -r "${BIN_SRC}/Data/Localization" "${PKG_DIR}/Data/" || exit $?
    cp -r "${MAXDOF_PATH_DEPENDENCIES}/ogre-next/Samples/Media/models" "${PKG_DIR}/Data/Media/" || exit $?
    mkdir -p "${PKG_DIR}/Data/Textures"
    mkdir -p "${PKG_DIR}/Data/SofaFiles"
    cp "${MAXDOF_PATH_DEPENDENCIES}/sofa-files/"* "${PKG_DIR}/Data/SofaFiles" || exit $?

    cat << 'EOF' > "${PKG_DIR}/bin/resources2.cfg"
[Esseal]
Zip=../Data/DebugPack.zip

[General]
FileSystem=../Data
FileSystem=../Data/2.0/scripts/Materials/Common
FileSystem=../Data/2.0/scripts/Materials/Common/Any
FileSystem=../Data/2.0/scripts/Materials/Common/GLSL
FileSystem=../Data/2.0/scripts/Materials/Common/HLSL
FileSystem=../Data/2.0/scripts/Materials/Common/Metal
FileSystem=../Data/Media/models
FileSystem=../Data/Textures

[Hlms]
DoNotUseAsResource=../Data
EOF

    if [ "${PLATFORM}" = "windows-x86_64" ]; then
        cp "${BIN_SRC}/MaxDoFGame.exe" "${PKG_DIR}/bin/" || exit $?
        cp "${BIN_SRC}/MaxDoFServer.exe" "${PKG_DIR}/bin/" || exit $?
        cp "${BIN_SRC}/"*.dll "${PKG_DIR}/bin/" || exit $?

        x86_64-w64-mingw32-strip "${PKG_DIR}/bin/MaxDoFGame.exe" "${PKG_DIR}/bin/MaxDoFServer.exe" "${PKG_DIR}/bin/"*.dll 2>/dev/null || true

        cat << 'EOF' > "${PKG_DIR}/bin/plugins.cfg"
# Defines plugins to load
PluginFolder=.

# Define plugins
Plugin=RenderSystem_GL3Plus
Plugin=RenderSystem_Vulkan
EOF

        printf '@echo off\r\ncd /d "%%~dp0bin"\r\nstart "" "MaxDoFGame.exe" %%*\r\n' > "${PKG_DIR}/run_game.bat"
        printf '@echo off\r\ncd /d "%%~dp0bin"\r\n"MaxDoFServer.exe" %%*\r\npause\r\n' > "${PKG_DIR}/run_server.bat"

        cd "${DIST_ROOT}"
        zip -r -q "${PKG_NAME}.zip" "${PKG_NAME}" || exit $?
        echo "Created: ${DIST_ROOT}/${PKG_NAME}.zip"
    else
        cp "${BIN_SRC}/MaxDoFGame" "${PKG_DIR}/bin/" || exit $?
        cp "${BIN_SRC}/MaxDoFServer" "${PKG_DIR}/bin/" || exit $?

        cp -a "${BIN_SRC}/libMaxDoFAudio.so"* "${PKG_DIR}/bin/" || exit $?
        cp -a "${JOLT_BIN}/libJolt.so"* "${PKG_DIR}/bin/" || exit $?
        cp -a "${OGRE_BIN}/lib/"*.so* "${PKG_DIR}/bin/" || exit $?
        cp -a "${MAXDOF_PATH_DEPENDENCIES}/steam-audio/lib/linux-x64/libphonon.so"* "${PKG_DIR}/bin/" || exit $?

        strip --strip-unneeded "${PKG_DIR}/bin/MaxDoFGame" "${PKG_DIR}/bin/MaxDoFServer" "${PKG_DIR}/bin/libMaxDoFAudio.so"* 2>/dev/null || true

        cat << 'EOF' > "${PKG_DIR}/bin/plugins.cfg"
# Defines plugins to load
PluginFolder=.

# Define plugins
Plugin=RenderSystem_GL3Plus
Plugin=RenderSystem_Vulkan
EOF

        cat << 'EOF' > "${PKG_DIR}/run_game.sh"
#!/bin/sh
cd "$(dirname "$0")/bin" || exit 1
LD_LIBRARY_PATH=".:${LD_LIBRARY_PATH}" ./MaxDoFGame "$@"
EOF
        cat << 'EOF' > "${PKG_DIR}/run_server.sh"
#!/bin/sh
cd "$(dirname "$0")/bin" || exit 1
LD_LIBRARY_PATH=".:${LD_LIBRARY_PATH}" ./MaxDoFServer "$@"
EOF
        chmod +x "${PKG_DIR}/run_game.sh" "${PKG_DIR}/run_server.sh"

        cd "${DIST_ROOT}"
        tar -czf "${PKG_NAME}.tar.gz" "${PKG_NAME}" || exit $?
        echo "Created: ${DIST_ROOT}/${PKG_NAME}.tar.gz"
    fi
done

echo "All release packages are ready in: ${DIST_ROOT}"
