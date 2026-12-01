#!/usr/bin/env bash
set -euo pipefail
project_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
# DESTDIR allows a staging-only installation without administrator access.
install_root="${DESTDIR:-}"
if [[ -z "$install_root" && "$EUID" -ne 0 ]]; then
    echo '請執行 sudo bash install.sh；或以 DESTDIR=/暫存路徑 進行試裝。' >&2
    exit 1
fi
for relative in \
    usr/lib/fcitx5/libmixedchewing.so \
    usr/share/fcitx5/addon/mixedchewing.conf \
    usr/share/fcitx5/inputmethod/mixed-chewing.conf \
    usr/share/licenses/fcitx5-mixed-chewing/SCOWL-Copyright.txt \
    usr/share/licenses/fcitx5-mixed-chewing/LGPL-2.1-or-later.txt; do
    [[ -f "$project_dir/package/$relative" ]] || { echo "缺少檔案：$relative" >&2; exit 1; }
done
# Replace the inode so a running Fcitx process keeps a valid old mapping.
install -Dm755 "$project_dir/package/usr/lib/fcitx5/libmixedchewing.so" "$install_root/usr/lib/fcitx5/libmixedchewing.so.new"
mv -f -- "$install_root/usr/lib/fcitx5/libmixedchewing.so.new" "$install_root/usr/lib/fcitx5/libmixedchewing.so"
install -Dm644 "$project_dir/package/usr/share/fcitx5/addon/mixedchewing.conf" "$install_root/usr/share/fcitx5/addon/mixedchewing.conf"
install -Dm644 "$project_dir/package/usr/share/fcitx5/inputmethod/mixed-chewing.conf" "$install_root/usr/share/fcitx5/inputmethod/mixed-chewing.conf"
for license_file in SCOWL-Copyright.txt LGPL-2.1-or-later.txt; do
    install -Dm644 "$project_dir/package/usr/share/licenses/fcitx5-mixed-chewing/$license_file" "$install_root/usr/share/licenses/fcitx5-mixed-chewing/$license_file"
done
echo '已安裝混合酷音模組與授權文件。重新啟動 Fcitx 5 後，在設定中新增「混合酷音（許氏）」。'
