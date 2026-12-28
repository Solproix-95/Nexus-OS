#!/bin/bash
# Crea la ISO avviabile: va su CD, su chiavetta (copiata "cosi' com'e'") e in VirtualBox. Uso: 4-iso.sh <cartella di costruzione>
set -e
QUI=$(cd "$(dirname "$0")/.." && pwd); C=$1; D=$C/disco; mkdir -p "$D/isolinux"; cp /usr/lib/ISOLINUX/isolinux.bin /usr/lib/syslinux/modules/bios/{ldlinux,vesamenu,libcom32,libutil}.c32 "$D/isolinux/"; cp "$QUI/avvio/isolinux.cfg" "$QUI/avvio/sfondo.png" "$D/isolinux/"
primo() { (cd "$C/primo" && find . | LC_ALL=C sort | cpio -o -H newc -R 0:0 --quiet | zstd -19 -q -c) >"$D/avvio/initramfs"; }
iso() { xorriso -as mkisofs -quiet -o "$C/nexus-os.iso" -V NEXUS_OS -J -R -isohybrid-mbr /usr/lib/ISOLINUX/isohdpfx.bin -c isolinux/boot.cat -b isolinux/isolinux.bin -no-emul-boot -boot-load-size 4 -boot-info-table "$D"; }
primo; iso
# init deve sapere dove finisce la ISO, per usare lo spazio dopo: si scrive la misura (con un margine) e si rifa'
echo $(( ($(stat -c %s "$C/nexus-os.iso") + 4194304) / 512 )) >"$C/primo/nexus-settori"; primo; iso; ls -la "$C/nexus-os.iso"
