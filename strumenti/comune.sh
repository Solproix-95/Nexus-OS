# Funzioni comuni agli script: una radice Alpine (a 32 bit) fatta con apk, che controlla la firma di ogni pacchetto.
ALPINE=https://dl-cdn.alpinelinux.org/alpine/v3.25
apk_statico() { [ -x "$C/apkstatico/sbin/apk.static" ] && return; mkdir -p "$C/apkstatico"; f=$(curl -s $ALPINE/main/x86_64/ | grep -o 'apk-tools-static-[0-9][^"]*\.apk' | head -1); (cd "$C/apkstatico" && curl -sO "$ALPINE/main/x86_64/$f" && tar xzf "$f" 2>/dev/null); }
# radice_nuova <cartella> <pacchetti...>  (le chiavi stanno in strumenti/chiavi: sono quelle ufficiali di Alpine per x86)
radice_nuova() { apk_statico; r=$1; shift; mkdir -p "$r/etc/apk"; cp -r "$QUI/strumenti/chiavi" "$r/etc/apk/keys"; printf '%s/main\n%s/community\n' $ALPINE $ALPINE >"$r/etc/apk/repositories"; "$C/apkstatico/sbin/apk.static" --root "$r" --initdb --arch x86 --no-progress add "$@"; }
