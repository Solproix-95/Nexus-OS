#!/bin/bash
# Crea la ISO avviabile: va su CD, su chiavetta (copiata "cosi' com'e'") e in VirtualBox. Uso: 4-iso.sh <cartella di costruzione>
set -e
QUI=$(cd "$(dirname "$0")/.." && pwd); C=$1; D=$C/disco; mkdir -p "$D/isolinux"; cp /usr/lib/ISOLINUX/isolinux.bin /usr/lib/syslinux/modules/bios/{ldlinux,vesamenu,libcom32,libutil}.c32 "$D/isolinux/"; cp "$QUI/avvio/isolinux.cfg" "$QUI/avvio/sfondo.png" "$D/isolinux/"
# A 64 bit la ISO parte anche sui PC moderni (UEFI): GRUB in un'immagine EFI, che cerca il disco con questa precisa versione.
E=; if [ "$ARCO" = x86_64 ]; then
  V=$(cat "$D/nexus/versione"); rm -f "$D"/nexus/v-*; : >"$D/nexus/v-$V"; cp "$QUI/avvio/grub-iso.cfg" "$D/avvio/"; cp /usr/share/grub/unicode.pf2 "$D/avvio/carattere.pf2"; T=$(mktemp -d)
  MOD="part_gpt part_msdos fat iso9660 ext2 search search_fs_file normal linux configfile loadenv all_video gfxterm font halt test echo efi_gop efi_uga"
  printf 'search --no-floppy --file --set=root /nexus/v-%s\nset prefix=($root)/avvio\nconfigfile /avvio/grub-iso.cfg\n' "$V" >"$T/grub.cfg"; grub-mkstandalone -O x86_64-efi -o "$T/BOOTX64.EFI" --modules="$MOD" --install-modules="$MOD" --locales= --fonts= --themes= "boot/grub/grub.cfg=$T/grub.cfg" 2>/dev/null
  rm -f "$D/isolinux/efi.img"; truncate -s 4M "$D/isolinux/efi.img"; mkfs.vfat "$D/isolinux/efi.img" >/dev/null; mmd -i "$D/isolinux/efi.img" ::/EFI ::/EFI/BOOT; mcopy -i "$D/isolinux/efi.img" "$T/BOOTX64.EFI" ::/EFI/BOOT/BOOTX64.EFI; mkdir -p "$D/EFI/BOOT"; cp "$T/BOOTX64.EFI" "$D/EFI/BOOT/"; rm -rf "$T"
  E="-eltorito-alt-boot -e isolinux/efi.img -no-emul-boot -isohybrid-gpt-basdat"
fi
NOME=nexus-os; [ "$ARCO" = x86_64 ] && NOME=nexus-os-x64
primo() { (cd "$C/primo" && find . | LC_ALL=C sort | cpio -o -H newc -R 0:0 --quiet | zstd -19 -q -c) >"$D/avvio/initramfs"; }
iso() { xorriso -as mkisofs -quiet -o "$C/$NOME.iso" -V NEXUS_OS -J -R -isohybrid-mbr /usr/lib/ISOLINUX/isohdpfx.bin -c isolinux/boot.cat -b isolinux/isolinux.bin -no-emul-boot -boot-load-size 4 -boot-info-table $E "$D"; }
primo; iso
# init deve sapere dove finisce la ISO, per usare lo spazio dopo: si scrive la misura (con un margine) e si rifa'
echo $(( ($(stat -c %s "$C/$NOME.iso") + 4194304) / 512 )) >"$C/primo/nexus-settori"; primo; iso; ls -la "$C/$NOME.iso"
