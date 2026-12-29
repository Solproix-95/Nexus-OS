#!/bin/sh
# Compila il kernel di Nexus OS. Uso: 1-kernel.sh <sorgenti di Linux> <cartella d'uscita> [x64]
set -e
QUI=$(cd "$(dirname "$0")/.." && pwd); SORG=$1; FUORI=$2; A=i386; CONF="$QUI/kernel/nexus.config"
[ "$3" = x64 ] && { A=x86_64; CONF="$CONF $QUI/kernel/nexus-x64.config"; }
mkdir -p "$FUORI/kernel"
make -C "$SORG" O="$FUORI/kernel" ARCH=$A ${A}_defconfig >/dev/null
cd "$FUORI/kernel"
"$SORG/scripts/kconfig/merge_config.sh" -m .config $CONF >unione.log
make ARCH=$A olddefconfig >/dev/null
make ARCH=$A -j"$(nproc)" bzImage modules
rm -rf "$FUORI/moduli"
make ARCH=$A INSTALL_MOD_PATH="$FUORI/moduli" INSTALL_MOD_STRIP=1 modules_install >/dev/null
make -s ARCH=$A kernelrelease > "$FUORI/versione-kernel"
