#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail
dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
prefix="$HOME/.local"
files=(bin/nivalis-alpha share/applications/nivalis-alpha.desktop
       share/icons/hicolor/256x256/apps/nivalis-alpha.png share/licenses/nivalis-alpha/LICENSE)
check_closed() {
    local process
    for process in nivalis nivalis-alpha; do
        if pgrep -u "$UID" -x "$process" >/dev/null; then
            echo "Nivalis è aperto. Chiudi tutti i profili con Esci dalla tray o chiudi la finestra se la tray è disattivata." >&2
            exit 1
        elif [[ $? != 1 ]]; then
            echo "Impossibile controllare i processi con pgrep." >&2
            exit 1
        fi
    done
}
check_closed
bash "$dir/prepara.sh"
check_closed
for file in "${files[@]}"; do
    if [[ -L "$prefix/$file" || ( -e "$prefix/$file" && ! -f "$prefix/$file" ) ]]; then
        echo "Percorso di installazione inatteso. Controlla $prefix/$file." >&2
        exit 1
    fi
done
if [[ -f "$prefix/bin/nivalis-alpha" ]]; then
    root="${XDG_STATE_HOME:-$HOME/.local/state}/nivalis-backups"
    mkdir -p -- "$root"
    backup=$(mktemp -d "$root/programma-$(date +%Y%m%d-%H%M%S)-XXXXXXXX")
    for file in "${files[@]}"; do
        if [[ -f "$prefix/$file" ]]; then
            mkdir -p -- "$backup/$(dirname -- "$file")"
            cp -a -- "$prefix/$file" "$backup/$file"
        fi
    done
    printf 'Backup del programma in %s\n' "$backup"
fi
unset DESTDIR
cmake --install "$dir/desktop/build" --prefix "$prefix"
QT_QPA_PLATFORM=offscreen "$prefix/bin/nivalis-alpha" --version
