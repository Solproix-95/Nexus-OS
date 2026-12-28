#!/bin/sh
# Compila il kernel di Nexus OS. Uso: 1-kernel.sh <sorgenti di Linux> <cartella d'uscita>
set -e
QUI=$(cd "$(dirname "$0")/.." && pwd); SORG=$1; FUORI=$2
mkdir -p "$FUORI/kernel"
make -C "$SORG" O="$FUORI/kernel" ARCH=i386 i386_defconfig >/dev/null
cd "$FUORI/kernel"
"$SORG/scripts/kconfig/merge_config.sh" -m .config "$QUI/kernel/nexus.config" >unione.log
make ARCH=i386 olddefconfig >/dev/null
make ARCH=i386 -j"$(nproc)" bzImage modules
rm -rf "$FUORI/moduli"
make ARCH=i386 INSTALL_MOD_PATH="$FUORI/moduli" INSTALL_MOD_STRIP=1 modules_install >/dev/null
make -s ARCH=i386 kernelrelease > "$FUORI/versione-kernel"
