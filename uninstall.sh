#!/usr/bin/env bash
set -euo pipefail
install_root="${DESTDIR:-}"
if [[ -z "$install_root" && "$EUID" -ne 0 ]]; then
    echo '請執行 sudo bash uninstall.sh。' >&2
    exit 1
fi
rm -f -- \
    "$install_root/usr/lib/fcitx5/libmixedchewing.so" \
    "$install_root/usr/share/fcitx5/addon/mixedchewing.conf" \
    "$install_root/usr/share/fcitx5/inputmethod/mixed-chewing.conf" \
    "$install_root/usr/share/licenses/fcitx5-mixed-chewing/SCOWL-Copyright.txt" \
    "$install_root/usr/share/licenses/fcitx5-mixed-chewing/LGPL-2.1-or-later.txt"
echo '已移除混合酷音模組。使用者設定與詞庫保留；重新啟動 Fcitx 5 即可。'
