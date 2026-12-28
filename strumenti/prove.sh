#!/bin/sh
# Lancia le prove dei file dentro la radice di sviluppo. Uso: prove.sh <cartella di costruzione>
QUI=$(cd "$(dirname "$0")/.." && pwd); R=$1/sviluppo; mkdir -p "$R/nexus-os"
unshare -m sh -c "mount -t proc proc '$R/proc'; mount --bind '$QUI' '$R/nexus-os' && chroot '$R' sh -c 'cd /nexus-os/prove && gcc -std=gnu17 -O1 -g -fsanitize=undefined -fsanitize-trap=undefined -o /tmp/prova-file prova-file.c ../src/file.c \$(pkg-config --cflags cairo x11 xext) -lm 2>&1 | grep -E \"error|undefined\"; /tmp/prova-file'"
