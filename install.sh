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
    usr/share/fcitx5/inputmethod/mixed-chewing.conf; do
    [[ -f "$project_dir/package/$relative" ]] || { echo "缺少檔案：$relative" >&2; exit 1; }
done
# Replace the inode so a running Fcitx process keeps a valid old mapping.
install -Dm755 "$project_dir/package/usr/lib/fcitx5/libmixedchewing.so" "$install_root/usr/lib/fcitx5/libmixedchewing.so.new"
mv -f -- "$install_root/usr/lib/fcitx5/libmixedchewing.so.new" "$install_root/usr/lib/fcitx5/libmixedchewing.so"
install -Dm644 "$project_dir/package/usr/share/fcitx5/addon/mixedchewing.conf" "$install_root/usr/share/fcitx5/addon/mixedchewing.conf"
install -Dm644 "$project_dir/package/usr/share/fcitx5/inputmethod/mixed-chewing.conf" "$install_root/usr/share/fcitx5/inputmethod/mixed-chewing.conf"
echo '已安裝混合酷音的三個獨立檔案。重新啟動 Fcitx 5 後，在設定中新增「混合酷音（許氏）」。'
