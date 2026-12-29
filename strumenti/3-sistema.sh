#!/bin/bash
# Mette insieme il sistema (sistema.sfs) e il primo pezzo che parte (initramfs). Uso: 3-sistema.sh <cartella di costruzione>
set -e
QUI=$(cd "$(dirname "$0")/.." && pwd); C=$1; R=$C/radice; F=$C/fuori; . "$QUI/strumenti/comune.sh"
[ -e "$R/bin/busybox" ] || radice_nuova "$R" alpine-baselayout busybox musl eudev xorg-server xf86-input-libinput xf86-video-vesa xf86-video-fbdev setxkbmap xauth cairo libxcursor libxrandr libxcomposite libxdamage libxfixes libxrender libxext libx11 freetype e2fsprogs blkid sfdisk wipefs syslinux linux-firmware-radeon
P=$C/pulita; rm -rf "$P"; mkdir "$P"
# Quello che non serve resta fuori: LLVM e il disegno 3D da soli peserebbero piu' di tutto il resto.
rsync -a --exclude='/usr/lib/libLLVM*' --exclude='/usr/lib/libgallium*' --exclude='/usr/lib/libSPIRV*' --exclude='/usr/lib/libEGL*' --exclude='/usr/lib/libGLES*' --exclude='/usr/lib/libGL.so*' --exclude='/usr/lib/dri' --exclude='/usr/lib/gbm' --exclude='/usr/lib/libwayland*' \
  --exclude='/usr/lib/xorg/modules/libglamoregl.so' --exclude='/usr/lib/xorg/modules/extensions/libglx.so' --exclude='/usr/lib/libepoxy*' --exclude='/usr/share/fonts/*' --exclude='/lib/firmware/amdgpu' --exclude='/usr/lib/firmware/amdgpu' --exclude='/usr/share/hwdata' --exclude='/var/cache/*' --exclude='/lib/apk' --exclude='/usr/lib/apk' --exclude='/etc/apk' \
  --exclude='/usr/share/man' --exclude='/usr/share/doc' --exclude='/usr/share/syslinux/*' --exclude='/dev/*' --exclude='/proc/*' --exclude='/sys/*' --exclude='/usr/lib/libxml2*' --exclude='/usr/lib/libsensors*' "$R/" "$P/"
mkdir -p "$P/usr/share/syslinux" "$P/usr/share/fonts" "$P/run" "$P/media" "$P/home"; cp "$R"/usr/share/syslinux/{menu.c32,libutil.c32,mbr.bin} "$P/usr/share/syslinux/"; cp -a "$R/usr/share/fonts/misc/cursor.pcf.gz" "$P/usr/share/fonts/" 2>/dev/null || true
cp -r "$QUI/radice/." "$P/"; chmod 755 "$P"/etc/init.d/{avvio,spegnimento} "$P"/usr/share/nexus/{sessione,servizio,installa,aggiorna-pc}
install -m755 "$C/nexus" "$P/usr/bin/nexus"; mkdir -p "$P/usr/share/nexus/caratteri"; cp "$QUI"/caratteri/* "$P/usr/share/nexus/caratteri/"
mkdir -p "$P/lib/modules"; rsync -a --exclude=build --exclude=source "$F/moduli/lib/modules/" "$P/lib/modules/"; depmod -b "$P" "$(cat "$F/versione-kernel")"
grep -q '^utente:' "$P/etc/passwd" || { echo 'utente:x:1000:1000:Utente:/home/utente:/bin/false' >>"$P/etc/passwd"; echo 'utente:x:1000:' >>"$P/etc/group"; echo 'utente:!::0:::::' >>"$P/etc/shadow"; }
sed -i 's/^root:[^:]*:/root:!:/' "$P/etc/shadow"; rm -f "$P/etc/resolv.conf"; echo nexus >"$P/etc/hostname"
V="$(sed -n 's/^VERSIONE = //p' "$QUI/src/Makefile")-$(date +%Y%m%d%H%M)"; mkdir -p "$C/disco/nexus" "$C/disco/avvio"; echo "$V" >"$C/disco/nexus/versione"
rm -f "$C/disco/nexus/sistema.sfs"; mksquashfs "$P" "$C/disco/nexus/sistema.sfs" -comp zstd -Xcompression-level 19 -b 256K -all-root -noappend -no-progress -quiet
cp "$F/kernel/arch/x86/boot/bzImage" "$C/disco/avvio/vmlinuz"
# initramfs: solo busybox, e2fsck/mke2fs e lo script avvio/init
I=$C/primo; rm -rf "$I"; mkdir -p "$I"/{bin,sbin,lib,usr/lib,proc,sys,dev,etc}; cp "$P/bin/busybox" "$I/bin/"
for b in sbin/e2fsck sbin/mke2fs; do cp -L "$P/$b" "$P/usr/$b" "$I/sbin/" 2>/dev/null || true; done; [ -x "$I/sbin/e2fsck" ] && [ -x "$I/sbin/mke2fs" ]
librerie() { for l in $(readelf -d "$1" 2>/dev/null | sed -n 's/.*NEEDED.*\[\(.*\)\]/\1/p'); do for d in lib usr/lib; do if [ -e "$P/$d/$l" ] && [ ! -e "$I/$d/$l" ]; then cp -L "$P/$d/$l" "$I/$d/$l"; librerie "$P/$d/$l"; fi; done; done; }
for b in "$I/bin/busybox" "$I"/sbin/*; do librerie "$b"; done; cp -L "$P/lib/ld-musl-i386.so.1" "$I/lib/"; cp "$P/etc/mke2fs.conf" "$I/etc/" 2>/dev/null || true
cp "$QUI/avvio/init" "$I/init"; chmod 755 "$I/init"; cp "$C/disco/nexus/versione" "$I/versione"; echo 0 >"$I/nexus-settori"
du -sh "$P" "$C"/disco/*/*
