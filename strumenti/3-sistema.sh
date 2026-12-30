#!/bin/bash
# Mette insieme il sistema (sistema.sfs) e il primo pezzo che parte (initramfs). Uso: 3-sistema.sh <cartella di costruzione>
set -e
QUI=$(cd "$(dirname "$0")/.." && pwd); C=$1; R=$C/radice; F=$C/fuori; . "$QUI/strumenti/comune.sh"
PACCHETTI="firefox-esr firefox-esr-intl font-liberation font-noto-emoji wpa_supplicant wireless-regdb hwdata-pci hwdata-usb alsa-utils tzdata
  linux-firmware-ath9k_htc linux-firmware-ath10k linux-firmware-ath6k linux-firmware-rtlwifi linux-firmware-rtl_nic linux-firmware-rtw88 linux-firmware-mediatek linux-firmware-other linux-firmware-brcm linux-firmware-libertas linux-firmware-mwl8k linux-firmware-intel linux-firmware-e100 linux-firmware-tigon linux-firmware-3com linux-firmware-adaptec linux-firmware-atmel zd1211-firmware b43-fwcutter"
FUORI32="--exclude=/usr/lib/libLLVM* --exclude=/usr/lib/libgallium* --exclude=/usr/lib/libSPIRV* --exclude=/usr/lib/libEGL* --exclude=/usr/lib/libGLES* --exclude=/usr/lib/libGL.so* --exclude=/usr/lib/dri --exclude=/usr/lib/gbm --exclude=/usr/lib/xorg/modules/libglamoregl.so --exclude=/usr/lib/xorg/modules/extensions/libglx.so --exclude=/lib/firmware/amdgpu --exclude=/usr/lib/libsensors*"
[ $ARCO = x86_64 ] || PACCHETTI="$PACCHETTI xf86-video-intel xf86-video-ati xf86-video-nouveau"   # le schede vecchie disegnano con il loro driver 2D
if [ $ARCO = x86_64 ]; then   # sui portatili moderni la grafica la fa la scheda video: qui il 3D serve
  FUORI32=; PACCHETTI="$PACCHETTI mesa-dri-gallium mesa-va-gallium intel-media-driver libva sof-firmware alsa-ucm-conf dosfstools efibootmgr intel-ucode amd-ucode linux-firmware-i915 linux-firmware-xe linux-firmware-amdgpu linux-firmware-ath11k linux-firmware-ath12k linux-firmware-rtw89 linux-firmware-qca linux-firmware-cirrus linux-firmware-ti apk-tools zstd flatpak dbus dbus-x11 pulseaudio pulseaudio-alsa pulseaudio-utils steam-devices"
fi
[ -e "$R/bin/busybox" ] || radice_nuova "$R" alpine-baselayout busybox musl eudev xorg-server xf86-input-libinput xf86-video-vesa xf86-video-fbdev setxkbmap xauth cairo libxcursor libxrandr libxcomposite libxdamage libxfixes libxrender libxext libx11 freetype e2fsprogs blkid sfdisk wipefs syslinux linux-firmware-radeon $PACCHETTI
P=$C/pulita; rm -rf "$P"; mkdir "$P"
# Quello che non serve resta fuori: LLVM e il disegno 3D da soli peserebbero piu' di tutto il resto.
rsync -a $FUORI32 --exclude='/usr/bin/spirv-*' --exclude='/usr/share/fonts/misc' --exclude='/usr/share/fonts/encodings' --exclude='/var/cache/*' --exclude='/lib/apk' --exclude='/usr/lib/apk' --exclude='/etc/apk' \
  --exclude='/usr/share/man' --exclude='/usr/share/doc' --exclude='/usr/share/syslinux/*' --exclude='/dev/*' --exclude='/proc/*' --exclude='/sys/*' --exclude='/boot/*' "$R/" "$P/"
# firmware: solo quelli delle schede di rete (e video) che il kernel sa usare; di Intel solo il Wi-Fi
FW=$P/lib/firmware; [ -L "$P/lib" ] && FW=$P/usr/lib/firmware; [ -d "$FW" ] || FW=$P/usr/lib/firmware
"$QUI/strumenti/firmware.sh" "$FW" "$F/moduli/lib/modules/$(cat "$F/versione-kernel")" $([ $ARCO = x86_64 ] && echo x64)
rm -rf "$P"/usr/share/{gtk-doc,help,locale,gir-1.0,icons/Adwaita/cursors,zoneinfo} "$P"/usr/lib/gtk-3.0/demo "$P"/usr/lib/girepository-1.0; find "$P/usr/lib" -name '*.a' -delete
# Firefox in italiano: il pacchetto della lingua, firmato da Mozilla, della stessa versione
VF=$(sed -n 's/^Version=//p' "$P/usr/lib/firefox-esr/application.ini" | head -1); [ -s "$C/it-$VF.xpi" ] || curl -sfL -o "$C/it-$VF.xpi" "https://releases.mozilla.org/pub/firefox/releases/${VF}esr/linux-x86_64/xpi/it.xpi"
mkdir -p "$P/usr/lib/firefox-esr/distribution/extensions"; cp "$C/it-$VF.xpi" "$P/usr/lib/firefox-esr/distribution/extensions/langpack-it@firefox.mozilla.org.xpi"
mkdir -p "$P/usr/share/syslinux" "$P/usr/share/fonts" "$P/run" "$P/media" "$P/home"; cp "$R"/usr/share/syslinux/{menu.c32,libutil.c32,mbr.bin} "$P/usr/share/syslinux/"; cp -a "$R/usr/share/fonts/misc/cursor.pcf.gz" "$P/usr/share/fonts/" 2>/dev/null || true
cp -r "$QUI/radice/." "$P/"; cp -r "$QUI/radice-$([ $ARCO = x86_64 ] && echo x64 || echo x32)/." "$P/"; chmod 755 "$P"/etc/init.d/{avvio,spegnimento} "$P"/usr/share/nexus/{sessione,servizio,installa,aggiorna-pc,rete,firefox,prestazioni,suono,volume,driver}
[ $ARCO = x86_64 ] && chmod 755 "$P/usr/share/nexus/negozio"
[ $ARCO = x86_64 ] || touch "$P/usr/share/nexus/rete-automatica"   # la connessione automatica al Wi-Fi e' solo della versione a 32 bit
[ $ARCO = x86_64 ] && { mkdir -p "$P/usr/share/nexus/chiavi"; cp "$QUI"/strumenti/chiavi-x86_64/* "$P/usr/share/nexus/chiavi/"; }   # per controllare la firma di quello che si scarica
install -m755 "$C/nexus" "$P/usr/bin/nexus"; mkdir -p "$P/usr/share/nexus/caratteri"; cp "$QUI"/caratteri/* "$P/usr/share/nexus/caratteri/"
mkdir -p "$P/usr/share/icons/default/cursors"; printf "[Icon Theme]\nName=Nexus\n" >"$P/usr/share/icons/default/index.theme"; chroot "$P" /usr/bin/nexus cursori /usr/share/icons/default/cursors
mkdir -p "$P/lib/modules"; rsync -a --exclude=build --exclude=source "$F/moduli/lib/modules/" "$P/lib/modules/"; depmod -b "$P" "$(cat "$F/versione-kernel")"
grep -q '^utente:' "$P/etc/passwd" || { echo 'utente:x:1000:1000:Utente:/home/utente:/bin/false' >>"$P/etc/passwd"; echo 'utente:x:1000:' >>"$P/etc/group"; echo 'utente:!::0:::::' >>"$P/etc/shadow"; }
sed -i 's/^root:[^:]*:/root:!:/' "$P/etc/shadow"; rm -f "$P/etc/resolv.conf"; echo nexus >"$P/etc/hostname"
chroot "$P" /usr/bin/fc-cache -s 2>/dev/null || true   # l'elenco dei caratteri gia' pronto: Firefox parte prima
if [ $ARCO = x86_64 ]; then   # l'avvio UEFI per il disco installato: GRUB che cerca /avvio/grub.cfg
  T=$(mktemp -d); MOD="part_gpt part_msdos fat ext2 search search_fs_file normal linux configfile all_video gfxterm font halt test echo efi_gop efi_uga"; printf 'search --no-floppy --file --set=root /avvio/grub.cfg\nset prefix=($root)/avvio\nconfigfile /avvio/grub.cfg\n' >"$T/grub.cfg"
  grub-mkstandalone -O x86_64-efi -o "$P/usr/share/nexus/BOOTX64.EFI" --modules="$MOD" --install-modules="$MOD" --locales= --fonts= --themes= "boot/grub/grub.cfg=$T/grub.cfg" 2>/dev/null; rm -rf "$T"
fi
rm -f "$P"/usr/lib/libvulkan_* "$P"/usr/share/vulkan/icd.d/*   # (Vulkan torna quando ci saranno i giochi)
python3 "$QUI/strumenti/controlla-librerie.py" "$P"
V="$(sed -n 's/^VERSIONE = //p' "$QUI/src/Makefile")-$(date +%Y%m%d%H%M)"; mkdir -p "$C/disco/nexus" "$C/disco/avvio"; echo "$V" >"$C/disco/nexus/versione"
rm -f "$C/disco/nexus/sistema.sfs"; mksquashfs "$P" "$C/disco/nexus/sistema.sfs" -comp zstd -Xcompression-level ${COMPRIMI:-19} -b $([ $ARCO = x86_64 ] && echo 1M || echo 256K) -all-root -noappend -no-progress -quiet
cp "$F/kernel/arch/x86/boot/bzImage" "$C/disco/avvio/vmlinuz"
# initramfs: solo busybox, e2fsck/mke2fs e lo script avvio/init
I=$C/primo; rm -rf "$I"; mkdir -p "$I"/{bin,sbin,lib,usr/lib,proc,sys,dev,etc}; cp "$P/bin/busybox" "$I/bin/"
for b in sbin/e2fsck sbin/mke2fs; do cp -L "$P/$b" "$P/usr/$b" "$I/sbin/" 2>/dev/null || true; done; [ -x "$I/sbin/e2fsck" ] && [ -x "$I/sbin/mke2fs" ]
librerie() { for l in $(readelf -d "$1" 2>/dev/null | sed -n 's/.*NEEDED.*\[\(.*\)\]/\1/p'); do for d in lib usr/lib; do if [ -e "$P/$d/$l" ] && [ ! -e "$I/$d/$l" ]; then cp -L "$P/$d/$l" "$I/$d/$l"; librerie "$P/$d/$l"; fi; done; done; }
for b in "$I/bin/busybox" "$I"/sbin/*; do librerie "$b"; done; cp -L "$P"/lib/ld-musl-*.so.1 "$I/lib/"; cp "$P/etc/mke2fs.conf" "$I/etc/" 2>/dev/null || true
cp "$QUI/avvio/init" "$I/init"; chmod 755 "$I/init"; cp "$C/disco/nexus/versione" "$I/versione"; echo 0 >"$I/nexus-settori"
du -sh "$P" "$C"/disco/*/*
