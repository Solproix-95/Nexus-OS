# Nexus OS

Un sistema operativo leggero, in italiano, per PC vecchi con 1 GB di RAM. Si usa come Windows: scrivania, barra al centro,
menu Start, gestione file, Firefox, editor di testo, gestione attività, impostazioni. Sotto c'è Linux 6.18 LTS a 32 bit, configurato da noi; il desktop è scritto in C da zero.

## Le cartelle
- `src/` il desktop e i programmi, in C (`guscio.c` scrivania, barra e finestre; `esplora.c` gestione file; `blocco.c` editor;
  `impostazioni.c`; `attivita.c` gestione attività; `componenti.c` riconosce i pezzi del PC; `nx.c` la libreria grafica; `file.c` tutto quello che si fa sui file)
- `kernel/` la configurazione di Linux
- `radice/` i file di sistema (avvio dei servizi, dischi, rete, prestazioni, spegnimento, impostazioni di Firefox)
- `avvio/` il menu di avvio e il primo programma che parte
- `caratteri/` i font, con le loro licenze
- `strumenti/` gli script che compilano tutto e creano la ISO
- `prove/` le prove automatiche sui file

## Le due versioni
- **32 bit** (`nexus-os.iso`): PC vecchi, con 1 GB di RAM e avvio BIOS.
- **64 bit** (`nexus-os-x64.iso`): portatili e PC moderni, avvio UEFI o BIOS. Il "Secure Boot" va spento nel BIOS.

## Provarlo
- **VirtualBox:** nuova macchina, tipo Linux, "Other Linux (32-bit)", 1024 MB di RAM, un disco nuovo da 4 GB o più; nel lettore CD si mette `nexus-os.iso`.
  Per tenere i file: Impostazioni → Installa e aggiorna, poi si toglie la ISO e si riavvia.
- **Aggiornare un PC dove c'è già:** si avvia dalla chiavetta (o CD) nuova e si preme "Aggiorna": i file restano. "Installa qui" invece cancella tutto il disco.
- **Chiavetta:** si scrive la ISO con Rufus (scegliendo "Immagine DD") o balenaEtcher. Cancella la chiavetta. Lo spazio che avanza diventa il posto dei file.
- La versione a 32 bit vuole l'avvio in modalità BIOS ("Legacy").
- Se lo schermo resta nero, nel menu di avvio c'è "Schermo nero? Prova questa".

## Compilarlo
Su Ubuntu 24.04 a 64 bit, come root (servono gcc, flex, bison, bc, libelf-dev, rsync, squashfs-tools, xorriso, isolinux, cpio, zstd, kmod):

    mkdir ../costruzione && cd ../costruzione
    # qui dentro si estrae linux-6.18.71.tar.xz, preso da kernel.org
    ../nexus-os/strumenti/1-kernel.sh  $PWD/linux-6.18.71 $PWD/fuori
    ../nexus-os/strumenti/2-desktop.sh $PWD
    ../nexus-os/strumenti/3-sistema.sh $PWD
    ../nexus-os/strumenti/4-iso.sh     $PWD

Per i 64 bit: gli stessi comandi con `ARCO=x86_64` davanti, un'altra cartella di costruzione e `x64` in fondo a `1-kernel.sh`
(servono anche grub-efi-amd64-bin, grub-common, mtools e dosfstools).

## Cosa c'è dentro, oltre al nostro codice
Linux (GPL-2.0, sorgenti su kernel.org, nessuna modifica), i pacchetti di Alpine Linux 3.25 (busybox, musl, Xorg, cairo, e2fsprogs, syslinux, wpa_supplicant, Firefox ESR, firmware delle schede di rete:
sorgenti su git.alpinelinux.org), stb_image (pubblico dominio), icone Lucide (ISC), caratteri con licenza OFL.
Firefox è un marchio di Mozilla: è quello di Alpine, non modificato (solo le impostazioni in `radice/usr/lib/firefox-esr/`).
