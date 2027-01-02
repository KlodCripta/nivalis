#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
app="$dir/desktop/build/nivalis"
if [ ! -x "$app" ]; then
    echo "Prima esegui bash \"$dir/prepara.sh\"" >&2
    exit 1
fi
case "${1:-}" in
    test[1-4]) exec "$app" --account "$1" ;;
    demo) exec "$app" --demo ;;
    profili) exec "$app" --setup ;;
    *) exec "$app" "$@" ;;
esac
