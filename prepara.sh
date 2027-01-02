#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
build="$dir/desktop/build"
cmake -S "$dir/desktop" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build "$build" --parallel 2
ctest --test-dir "$build" --output-on-failure
echo "Nivalis Linux Alpha 2.1 pronta. Esegui bash \"$dir/avvia-alpha.sh\" per aprire il profilo."
