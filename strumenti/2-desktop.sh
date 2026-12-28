#!/bin/sh
# Compila il desktop dentro una radice Alpine a 32 bit. Uso: 2-desktop.sh <cartella di costruzione>
set -e
QUI=$(cd "$(dirname "$0")/.." && pwd); C=$1; R=$C/sviluppo; . "$QUI/strumenti/comune.sh"
mkdir -p "$C"
[ -e "$R/bin/busybox" ] || radice_nuova "$R" alpine-base build-base cairo-dev libx11-dev libxext-dev libxrender-dev libxcomposite-dev libxdamage-dev libxfixes-dev libxrandr-dev libxcursor-dev freetype-dev
mkdir -p "$R/nexus-os" "$R/uscita"
unshare -m sh -c "mount --bind '$QUI' '$R/nexus-os' && chroot '$R' make -j$(nproc) -s -C /nexus-os/src USCITA=/uscita"
strip -o "$C/nexus" "$R/uscita/nexus"
