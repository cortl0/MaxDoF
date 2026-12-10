#!/bin/sh

# Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
# https://github/cortl0/MaxDoF
# Licensed under the GNU Affero General Public License v3.0 or later
# See LICENSE file in the project root for full license information

SCRIPT_DIR=$(dirname "$0")
cd "${SCRIPT_DIR}" || exit $?
#  "windows-x86_64"
for PLATFORM in "linux-x86_64"; do
    for CONFIG in "Debug" "Release"; do
        ./build.sh "${PLATFORM}" "${CONFIG}" || exit $?
    done
done
