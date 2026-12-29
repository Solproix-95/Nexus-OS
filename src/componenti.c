#define _GNU_SOURCE
// Riconosce i componenti del PC. Lo lancia il servizio di sistema (come amministratore, perche' la tabella della scheda madre la legge solo lui) e
// scrive una riga per componente:  categoria|nome|dettaglio|stato     (stato: ok, manca = il driver non c'e', spento, vuoto = non si sa)
// I nomi vengono da pci.ids e usb.ids, gli elenchi pubblici dei produttori.
#include <ctype.h>
#include <dirent.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char *leggi(const char *p, char *b, size_t n) { FILE *f = fopen(p, "r"); *b = 0; if (f) { size_t k = fread(b, 1, n - 1, f); b[k] = 0; fclose(f); } while (*b && (unsigned char)b[strlen(b) - 1] <= ' ') b[strlen(b) - 1] = 0; return b; }
static char *di(const char *dir, const char *nome, char *b, size_t n) { char p[600]; snprintf(p, sizeof p, "%s/%s", dir, nome); return leggi(p, b, n); }
// Pulisce un testo: niente barre, niente spazi doppi.
static char *pulisci(char *t) { char *o = t; bool sp = true; for (char *p = t; *p; p++) { unsigned char c = *p; if (c == '|' || c == '\n' || c == '\t') c = ' '; if (c < 32) continue; if (c == ' ' && sp) continue; sp = c == ' '; *o++ = c; } while (o > t && o[-1] == ' ') o--; *o = 0; return t; }
static void riga(const char *cat, char *nome, char *det, const char *stato) { pulisci(nome); pulisci(det); if (*nome) printf("%s|%s|%s|%s\n", cat, nome, det, stato); }
// I segnaposto che i produttori dimenticano nel BIOS non sono nomi veri.
static bool vero(const char *t) { static const char *const no[] = {"To Be Filled", "Default string", "System Product Name", "System manufacturer", "Not Specified", "Not Available", "OEM", "None", "Unknown", "N/A", "xxxx", "0123456789", NULL}; if (!*t) return false; for (int i = 0; no[i]; i++) if (strcasestr(t, no[i])) return false; return true; }

// Cerca produttore e modello in pci.ids / usb.ids (testo: "vvvv  Nome" e sotto "\tdddd  Nome").
static bool cerca_nome(const char *file, unsigned v, unsigned d, char *prod, char *mod, size_t n) {
  FILE *f = fopen(file, "r"); char r[400], a[6], b[6]; bool qui = false; *prod = *mod = 0; if (!f) return false; snprintf(a, sizeof a, "%04x", v); snprintf(b, sizeof b, "%04x", d);
  while (fgets(r, sizeof r, f)) { if (r[0] == '#' || r[0] == '\n') continue; r[strcspn(r, "\r\n")] = 0; if (r[0] != '\t') { if (qui) break; if (!strncmp(r, a, 4) && r[4] == ' ') { qui = true; snprintf(prod, n, "%s", r + 6); } } else if (qui && r[1] != '\t' && !strncmp(r + 1, b, 4)) { snprintf(mod, n, "%s", r + 7); break; } }
  fclose(f); return qui;
}
// "82865G [Grantsdale]" -> si tiene il nome fra parentesi quando e' quello che conosce la gente (GeForce, Radeon); i nomi dei produttori si accorciano.
static void corto(char *p) { static const char *const via[] = {" Corporation", " Corp.", " Co., Ltd.", ", Inc.", " Inc.", " Technology", " Semiconductor", " Technologies", " Limited", " Ltd.", " Ltd", " [AMD/ATI]", " [AMD]", " Computer", " Communications", " International", " Electronics", " Microelectronics", " Systems", ",", NULL}; for (int i = 0; via[i]; i++) { char *q; while ((q = strstr(p, via[i]))) memmove(q, q + strlen(via[i]), strlen(q + strlen(via[i])) + 1); } if (!strncmp(p, "Advanced Micro Devices", 22)) strcpy(p, "AMD"); if (!strncmp(p, "Intel", 5)) p[5] = 0; if (!strncmp(p, "Realtek", 7)) p[7] = 0; if (!strncmp(p, "NVIDIA", 6)) p[6] = 0; if (!strncmp(p, "Qualcomm Atheros", 16)) strcpy(p, "Atheros"); }
static void nome_intero(char *fuori, size_t n, char *prod, char *mod) { corto(prod); char *a = strchr(mod, '['), *b = a ? strchr(a, ']') : NULL; if (a && b && b > a + 3 && (strstr(a, "GeForce") || strstr(a, "Radeon") || strstr(a, "Quadro"))) { *b = 0; snprintf(fuori, n, "%s %s", prod, a + 1); } else snprintf(fuori, n, "%s %s", prod, *mod ? mod : "(modello sconosciuto)"); }

// ---------------------------------------------------------------- la tabella del BIOS (SMBIOS): scheda madre, BIOS, memorie
static const char *stringa(const uint8_t *s, int k) { const char *p = (const char *)s + s[1]; if (k <= 0) return ""; while (--k && *p) p += strlen(p) + 1; return p; }
static void bios(void) {
  static uint8_t t[65536]; FILE *f = fopen("/sys/firmware/dmi/tables/DMI", "rb"); size_t n = f ? fread(t, 1, sizeof t - 2, f) : 0; if (f) fclose(f); int banchi = 0, pieni = 0; double max = 0; char a[300], b[300]; const char *md = "/sys/class/dmi/id"; char x[200], y[200], z[200];
  di(md, "sys_vendor", x, sizeof x); di(md, "product_name", y, sizeof y); if (vero(y)) { snprintf(a, sizeof a, "%s %s", vero(x) && !strcasestr(y, x) ? x : "", y); di(md, "chassis_type", z, sizeof z); int c = atoi(z); strcpy(b, c == 8 || c == 9 || c == 10 || c == 14 || c == 31 ? "Portatile" : c == 3 || c == 4 || c == 5 || c == 6 || c == 7 || c == 15 || c == 16 ? "Fisso" : c == 13 ? "Tutto in uno" : ""); riga("PC", a, b, "ok"); }
  di(md, "board_vendor", x, sizeof x); di(md, "board_name", y, sizeof y); if (vero(y)) { snprintf(a, sizeof a, "%s %s", vero(x) ? x : "", y); di(md, "bios_vendor", x, sizeof x); di(md, "bios_version", y, sizeof y); di(md, "bios_date", z, sizeof z); int me, gi, an; if (sscanf(z, "%d/%d/%d", &me, &gi, &an) == 3) snprintf(z, sizeof z, "%02d/%02d/%d", gi, me, an); snprintf(b, sizeof b, "BIOS %s %s del %s", x, y, z); riga("Scheda madre", a, b, "ok"); }
  for (size_t i = 0; i + 4 < n && t[i + 1] >= 4;) {
    const uint8_t *s = t + i; int lun = s[1];
    if (s[0] == 16 && lun >= 0x0F) { uint32_t kb; memcpy(&kb, s + 7, 4); if (kb != 0x80000000u && s[5] == 3) max += kb / 1048576.0; }
    if (s[0] == 17 && lun >= 0x15) {   // un banco di memoria
      banchi++; uint16_t mb; memcpy(&mb, s + 0x0C, 2); long tot = mb == 0xFFFF ? 0 : mb & 0x8000 ? (mb & 0x7FFF) / 1024 : mb; if (mb == 0x7FFF && lun >= 0x20) { uint32_t g; memcpy(&g, s + 0x1C, 4); tot = g; }
      static const char *const T[] = {[0x0F] = "SDRAM", [0x12] = "DDR", [0x13] = "DDR2", [0x14] = "DDR2", [0x18] = "DDR3", [0x1A] = "DDR4", [0x1B] = "LPDDR", [0x1C] = "LPDDR2", [0x1D] = "LPDDR3", [0x1E] = "LPDDR4", [0x22] = "DDR5"}; const char *tipo = s[0x12] < sizeof T / sizeof *T && T[s[0x12]] ? T[s[0x12]] : ""; uint16_t mhz = 0; if (lun >= 0x17) memcpy(&mhz, s + 0x15, 2);
      const char *dove = stringa(s, s[0x10]), *chi = lun >= 0x18 ? stringa(s, s[0x17]) : ""; if (tot) { pieni++; if (tot >= 1024 && tot % 1024 == 0) snprintf(a, sizeof a, "%ld GB %s", tot / 1024, tipo); else snprintf(a, sizeof a, "%ld MB %s", tot, tipo); char v[40] = ""; if (mhz && mhz != 0xFFFF) snprintf(v, sizeof v, "%d MHz · ", mhz); snprintf(b, sizeof b, "%s%s%sbanco %s", v, vero(chi) ? chi : "", vero(chi) ? " · " : "", *dove ? dove : "?"); riga("Memoria", a, b, "ok"); }
    }
    size_t k = i + lun; while (k + 1 < n && (t[k] || t[k + 1])) k++; i = k + 2; if (s[0] == 127) break;
  }
  FILE *m = fopen("/proc/meminfo", "r"); long kb = 0; if (m) { if (fscanf(m, "MemTotal: %ld", &kb) != 1) kb = 0; fclose(m); }
  snprintf(a, sizeof a, "%ld MB utilizzabili", kb / 1024); *b = 0; if (banchi) { snprintf(b, sizeof b, "%d banchi su %d occupati", pieni, banchi); if (max >= 0.5) snprintf(b + strlen(b), sizeof b - strlen(b), " · al massimo %.4g GB", max); } riga("Memoria", a, b, "ok");
}
static void processore(void) {
  FILE *f = fopen("/proc/cpuinfo", "r"); char r[2000], nome[200] = "", b[400], x[60]; int filo = 0, core = 0; double mhz = 0; bool lm = false, sse2 = false; char cache[60] = ""; if (!f) return;
  while (fgets(r, sizeof r, f)) { char *p = strchr(r, ':'); if (!p) continue; p++; if (!strncmp(r, "processor", 9)) filo++; else if (!strncmp(r, "model name", 10)) snprintf(nome, sizeof nome, "%.190s", p); else if (!strncmp(r, "cpu cores", 9)) core = atoi(p); else if (!strncmp(r, "cache size", 10)) snprintf(cache, sizeof cache, "%.50s", p); else if (!strncmp(r, "cpu MHz", 7) && atof(p) > mhz) mhz = atof(p); else if (!strncmp(r, "flags", 5)) { lm = strstr(p, " lm ") || strstr(p, " lm\n"); sse2 = strstr(p, " sse2 ") || strstr(p, " sse2\n"); } } fclose(f);
  leggi("/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_max_freq", x, sizeof x); if (atol(x) > 0) mhz = atol(x) / 1000.0; char *q; while ((q = strstr(nome, "(R)"))) memmove(q, q + 3, strlen(q + 3) + 1); while ((q = strstr(nome, "(TM)"))) memmove(q, q + 4, strlen(q + 4) + 1); while ((q = strstr(nome, "(tm)"))) memmove(q, q + 4, strlen(q + 4) + 1);
  if (core > filo || !core) core = filo; snprintf(b, sizeof b, "%d core, %d thread · %.0f MHz · cache %s · %s%s", core, filo, mhz, cache, lm ? "64 bit" : "32 bit", sse2 ? "" : " · troppo vecchio per Firefox"); riga("Processore", nome, b, "ok");
}
// Il driver che sta usando un dispositivo (o vuoto).
static bool driver(const char *dir, char *b, size_t n) { char p[600], l[300]; snprintf(p, sizeof p, "%s/driver", dir); ssize_t k = readlink(p, l, sizeof l - 1); *b = 0; if (k < 0) return false; l[k] = 0; char *s = strrchr(l, '/'); snprintf(b, n, "%s", s ? s + 1 : l); return true; }
static void pci(void) {
  DIR *d = opendir("/sys/bus/pci/devices"); struct dirent *e; char p[400], x[200], prod[200], mod[300], nome[600], det[300], dr[80]; if (!d) return;
  while ((e = readdir(d))) {
    if (e->d_name[0] == '.') continue;
    snprintf(p, sizeof p, "/sys/bus/pci/devices/%s", e->d_name); unsigned cl = strtoul(di(p, "class", x, sizeof x), NULL, 16) >> 8, v = strtoul(di(p, "vendor", x, sizeof x), NULL, 16), dv = strtoul(di(p, "device", x, sizeof x), NULL, 16); const char *cat = NULL;
    switch (cl) { case 0x0300: case 0x0302: case 0x0380: case 0x0301: cat = "Scheda video"; break; case 0x0200: cat = "Rete"; break; case 0x0280: cat = "Rete"; break; case 0x0401: case 0x0403: cat = "Suono"; break; case 0x0101: case 0x0106: case 0x0104: case 0x0100: case 0x0107: case 0x0108: cat = "Controller"; break; case 0x0C03: cat = "Controller"; break; case 0x0C00: cat = "Controller"; break; case 0x0607: case 0x0805: case 0x0180: cat = "Controller"; break; case 0x0600: cat = "Chipset"; break; case 0x0703: case 0x0780: cat = "Modem"; break; case 0x0480: case 0x0400: cat = "TV e video"; break; }
    if (!cat) continue; cerca_nome("/usr/share/hwdata/pci.ids", v, dv, prod, mod, sizeof prod); nome_intero(nome, sizeof nome, prod, mod); bool c = driver(p, dr, sizeof dr); *det = 0;
    if (cl == 0x0280) strcpy(det, "Wi-Fi"); else if (cl == 0x0200) strcpy(det, "Cavo"); else if (cl == 0x0C03) strcpy(det, "USB"); else if (cl == 0x0101 || cl == 0x0106) strcpy(det, "Dischi"); if (cl == 0x0300 && !c) strcpy(det, "driver generico"); if (c) snprintf(det + strlen(det), sizeof det - strlen(det), "%sdriver %s", *det ? " · " : "", dr);
    snprintf(det + strlen(det), sizeof det - strlen(det), "%s%04x:%04x", *det ? " · " : "", v, dv); riga(cat, nome, det, c ? "ok" : cl == 0x0600 || cl == 0x0300 ? "ok" : "manca");
  }
  closedir(d);
}
static void usb(void) {
  DIR *d = opendir("/sys/bus/usb/devices"); struct dirent *e; char p[400], q[700], x[200], prod[200], mod[300], nome[600], det[300], dr[80]; if (!d) return;
  while ((e = readdir(d))) {
    if (e->d_name[0] == '.' || !strncmp(e->d_name, "usb", 3) || strchr(e->d_name, ':')) continue;
    snprintf(p, sizeof p, "/sys/bus/usb/devices/%s", e->d_name); unsigned v = strtoul(di(p, "idVendor", x, sizeof x), NULL, 16), dv = strtoul(di(p, "idProduct", x, sizeof x), NULL, 16); if (strtoul(di(p, "bDeviceClass", x, sizeof x), NULL, 16) == 9) continue;   // gli hub non interessano
    char m1[120], m2[120]; di(p, "manufacturer", m1, sizeof m1); di(p, "product", m2, sizeof m2); cerca_nome("/usr/share/hwdata/usb.ids", v, dv, prod, mod, sizeof prod); if (*mod) nome_intero(nome, sizeof nome, prod, mod); else if (*m2) snprintf(nome, sizeof nome, "%s %s", *m1 && !strcasestr(m2, m1) ? m1 : "", m2); else nome_intero(nome, sizeof nome, prod, mod);
    bool rete = false, vid = false, aud = false, hid = false, disco = false, stampa = false, bt = false, alt = false, c = false; *dr = 0; DIR *k = opendir(p); struct dirent *i;
    while (k && (i = readdir(k))) if (!strncmp(i->d_name, e->d_name, strlen(e->d_name)) && strchr(i->d_name, ':')) { snprintf(q, sizeof q, "%s/%s", p, i->d_name); unsigned cl = strtoul(di(q, "bInterfaceClass", x, sizeof x), NULL, 16); char u[80]; if (driver(q, u, sizeof u)) { c = true; strcpy(dr, u); } snprintf(x, sizeof x, "%s/net", q); if (!access(x, F_OK) || cl == 2 || cl == 0x0A) rete = true; if (cl == 3) hid = true; if (cl == 8) disco = true; if (cl == 0x0E) vid = true; if (cl == 1) aud = true; if (cl == 7) stampa = true; if (cl == 0xE0) bt = true; if (cl == 0xFF) alt = true; }
    if (k) closedir(k);
    if (alt && !rete && (strcasestr(nome, "wireless") || strcasestr(nome, "WLAN") || strcasestr(nome, "802.11") || strcasestr(nome, "ethernet") || strcasestr(nome, "network") || strcasestr(nome, "WiFi") || strcasestr(nome, "Wi-Fi"))) rete = true;
    const char *cat = rete ? "Rete" : vid ? "Videocamera" : aud ? "Suono" : disco ? "Dispositivi USB" : bt ? "Bluetooth" : stampa ? "Stampante" : hid ? "Mouse e tastiera" : "Dispositivi USB"; snprintf(det, sizeof det, "USB%s%s · %04x:%04x", c ? " · driver " : "", dr, v, dv); riga(cat, nome, det, c || bt || stampa || vid ? "ok" : "manca");
  }
  closedir(d);
}
static void dischi(void) {
  DIR *d = opendir("/sys/class/block"); struct dirent *e; char p[400], m[200], x[100], a[300], b[300], l[600]; if (!d) return;
  while ((e = readdir(d))) {
    if (e->d_name[0] == '.' || !strncmp(e->d_name, "loop", 4) || !strncmp(e->d_name, "ram", 3) || !strncmp(e->d_name, "zram", 4) || !strncmp(e->d_name, "fd", 2)) continue;
    snprintf(p, sizeof p, "/sys/class/block/%s/partition", e->d_name); if (!access(p, F_OK)) continue; snprintf(p, sizeof p, "/sys/class/block/%s", e->d_name); double gb = atof(di(p, "size", x, sizeof x)) * 512 / 1e9; di(p, "device/model", m, sizeof m); if (!*m) di(p, "device/name", m, sizeof m);
    bool cd = !strncmp(e->d_name, "sr", 2), gira = atoi(di(p, "queue/rotational", x, sizeof x)) == 1; ssize_t k = readlink(p, l, sizeof l - 1); l[k > 0 ? k : 0] = 0; bool u = strstr(l, "/usb") != NULL; snprintf(a, sizeof a, "%s", *m ? m : e->d_name); if (cd) strcpy(b, "Lettore CD/DVD"); else snprintf(b, sizeof b, gb < 1 ? "%s · %.0f MB" : "%s · %.0f GB", u ? "USB" : gira ? "Disco rigido" : "Memoria (SSD o scheda)", gb < 1 ? gb * 1000 : gb); riga(cd ? "Lettore CD" : "Disco", a, b, "ok");
  }
  closedir(d);
}
static void schermi(void) {
  DIR *d = opendir("/sys/class/drm"); struct dirent *e; char p[400], x[4000], a[200], b[200]; if (!d) return;
  while ((e = readdir(d))) {
    if (!strchr(e->d_name, '-')) continue; snprintf(p, sizeof p, "/sys/class/drm/%s", e->d_name); if (strcmp(di(p, "status", x, sizeof x), "connected")) continue; char modo[40] = ""; di(p, "modes", x, sizeof x); snprintf(modo, sizeof modo, "%.*s", (int)strcspn(x, "\n"), x);
    unsigned char ed[256]; snprintf(b, sizeof b, "%s/edid", p); FILE *f = fopen(b, "rb"); size_t n = f ? fread(ed, 1, sizeof ed, f) : 0; if (f) fclose(f); char nome[20] = "", poll[40] = ""; if (n >= 128) { for (int i = 54; i <= 108; i += 18) if (!ed[i] && !ed[i + 1] && ed[i + 3] == 0xFC) { snprintf(nome, 14, "%.13s", ed + i + 5); nome[strcspn(nome, "\n")] = 0; } if (ed[21] && ed[22]) snprintf(poll, sizeof poll, " · %.0f pollici", __builtin_sqrt(ed[21] * ed[21] + ed[22] * ed[22]) / 2.54); }
    const char *presa = strstr(e->d_name, "LVDS") || strstr(e->d_name, "eDP") ? "Schermo del portatile" : strstr(e->d_name, "VGA") ? "VGA" : strstr(e->d_name, "DVI") ? "DVI" : strstr(e->d_name, "HDMI") ? "HDMI" : strstr(e->d_name, "DP") ? "DisplayPort" : "Collegato"; snprintf(a, sizeof a, "%s", *nome ? nome : "Schermo"); snprintf(b, sizeof b, "%s · %s%s", presa, modo, poll); riga("Schermo", a, b, "ok");
  }
  closedir(d);
}
static void ingressi(void) {   // tastiera, mouse e touchpad interni (PS/2): quelli USB sono gia' nell'elenco USB
  FILE *f = fopen("/proc/bus/input/devices", "r"); char r[600], nome[200] = "", b[80]; bool ps2 = false; if (!f) return;
  while (fgets(r, sizeof r, f)) { if (!strncmp(r, "N: Name=\"", 9)) { r[strcspn(r + 9, "\"") + 9] = 0; snprintf(nome, sizeof nome, "%s", r + 9); } else if (!strncmp(r, "P: Phys=", 8)) ps2 = strstr(r, "isa0060") != NULL; else if (r[0] == '\n') { if (ps2 && *nome) { bool t = strcasestr(nome, "keyboard") != NULL; strcpy(b, t ? "Tastiera" : strcasestr(nome, "touch") || strcasestr(nome, "synaptics") || strcasestr(nome, "alps") ? "Touchpad" : "Mouse"); riga("Mouse e tastiera", nome, b, "ok"); } *nome = 0; ps2 = false; } }
  fclose(f);
}
static void batteria(void) { for (int i = 0; i < 3; i++) { char p[80], m[80], x[60], y[60], a[200], b[200]; snprintf(p, sizeof p, "/sys/class/power_supply/BAT%d", i); if (access(p, F_OK)) continue; di(p, "manufacturer", m, sizeof m); di(p, "model_name", x, sizeof x); snprintf(a, sizeof a, "Batteria %s %s", m, x); double pieno = atof(di(p, "energy_full", x, sizeof x)), nuovo = atof(di(p, "energy_full_design", y, sizeof y)); if (!nuovo) { pieno = atof(di(p, "charge_full", x, sizeof x)); nuovo = atof(di(p, "charge_full_design", y, sizeof y)); } if (nuovo > 0) snprintf(b, sizeof b, "tiene il %.0f%% di quando era nuova", pieno / nuovo * 100); else strcpy(b, ""); riga("Batteria", a, b, "ok"); } }
int componenti(void) { bios(); processore(); schermi(); dischi(); pci(); usb(); ingressi(); batteria(); return 0; }
