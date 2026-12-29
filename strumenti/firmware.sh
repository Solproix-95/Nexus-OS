#!/bin/bash
# Tiene solo i firmware che i moduli del nostro kernel chiedono davvero. Uso: firmware.sh <cartella dei firmware> <cartella dei moduli> [x64]
# (a 64 bit si tengono anche quelli delle schede video e audio dei portatili)
FW=$(realpath "$1"); MO=$(realpath "$2"); X64=$3; T=$(mktemp -d); find "$MO" -name '*.ko' -print0 | xargs -0 -n1 modinfo -F firmware 2>/dev/null | sort -u >"$T/chiesti"; mkdir "$T/fw"; cd "$FW" || exit 1
prendi() { for f in "$1" "$1.zst" "$1.xz"; do if [ -e "$f" ] || [ -L "$f" ]; then mkdir -p "$T/fw/$(dirname "$f")"; cp -a "$f" "$T/fw/$f"; [ -L "$f" ] && { l=$(realpath --relative-to="$FW" "$f" 2>/dev/null) && [ -e "$l" ] && [ ! -e "$T/fw/$l" ] && { mkdir -p "$T/fw/$(dirname "$l")"; cp -a "$l" "$T/fw/$l"; }; }; fi; done; }
while read -r r; do [ "$X64" ] || case $r in amdgpu/*|i915/*|xe/*) continue;; esac; case $r in nvidia/*|*qat*|cxgb*|liquidio/*|mellanox/*|netronome/*|qed/*|bnx2x/*) continue;; esac; for f in $(compgen -G "$r*"); do prendi "${f%.zst}"; done; done <"$T/chiesti"
# Wi-Fi Intel: per ogni scheda basta la versione piu' nuova fra quelle che ci sono
( cd "$T/fw" && for b in $(ls iwlwifi-*.ucode* 2>/dev/null | sed 's/-[0-9]*\.ucode.*//' | sort -u); do ls $b-[0-9]*.ucode* | sort -t- -k99 -V | head -n -2 | xargs -r rm -f; done ); for d in intel/iwlwifi; do [ -d "$d" ] && [ ! -d "$T/fw/$d" ] && mkdir -p "$T/fw/$d"; done
for x in regulatory.db regulatory.db.p7s; do prendi $x; done; [ -d radeon ] && cp -a radeon "$T/fw/"; prendi mt7601u.bin; [ -d brcm ] && for f in brcm/brcmfmac43*usb* ; do :; done
if [ "$X64" ]; then for d in intel/sof intel/sof-tplg intel/sof-ace-tplg intel/sof-ipc4 intel/sof-ipc4-tplg intel/sof-ipc4-lib amd/sof amd/sof-tplg cirrus; do [ -d "$d" ] && mkdir -p "$T/fw/$d" && cp -a "$d/." "$T/fw/$d/"; done; fi
# I firmware si mettono gia' aperti: il kernel non deve saper leggere i .zst, e a comprimere ci pensa comunque sistema.sfs.
find "$T/fw" -type l -name '*.zst' | while read -r l; do m=$(readlink "$l"); ln -sf "${m%.zst}" "${l%.zst}"; rm -f "$l"; done; find "$T/fw" -type f -name '*.zst' -print0 | xargs -0 -r zstd -q -d --rm; find "$T/fw" -name '*.xz' -type f -print0 | xargs -0 -r xz -d
find "$FW" -mindepth 1 -maxdepth 1 -exec rm -rf {} +; cp -a "$T/fw/." "$FW/"; find "$FW" -xtype l -print -delete | head -5; [ -z "$(find "$FW" -name "*.zst" -o -name "*.xz")" ] || { echo "ERRORE: firmware ancora compressi"; exit 1; };  du -sh "$FW"; rm -rf "$T"
