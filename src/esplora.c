#define _GNU_SOURCE
// Gestione file: come Esplora file di Windows. L'elenco vero e proprio e' `vista` (lo stesso della scrivania).
#include "vista.h"
#include <fcntl.h>
#include <sys/statvfs.h>
#include <unistd.h>
#define MAX_STORIA 64
static Fin *f; static Vista v; static Campo cerca; static bool questo_pc; static char storia[MAX_STORIA][PATH_MAX]; static int n_storia, qui = -1; static Scorri spc;
typedef struct { char dev[40], nome[80], tipo[16], dove[200]; long long peso; bool chiavetta; } Disco;
static Disco dischi[16]; static int n_dischi; static char attesa[40];   // attesa: il disco che si sta aprendo
static const struct { const char *nome, *dir, *ico; } LUOGHI[] = {{"Desktop", "Desktop", "scrivania"}, {"Documenti", "Documenti", "foglio"}, {"Immagini", "Immagini", "immagine"}, {"Musica", "Musica", "musica"}, {"Video", "Video", "video"}, {"Scaricati", "Scaricati", "scarica"}};

// I dischi li elenca il servizio di sistema (radice/usr/share/nexus/servizio) in /run/nexus/dischi.
static void leggi_dischi(void) {
  FILE *g = fopen("/run/nexus/dischi", "r"); char r[600]; n_dischi = 0; if (!g) return;
  while (n_dischi < 16 && fgets(r, sizeof r, g)) { r[strcspn(r, "\n")] = 0; Disco *d = &dischi[n_dischi]; memset(d, 0, sizeof *d); char *s = r, *c[6] = {0}; for (int i = 0; i < 6 && s; i++) c[i] = strsep(&s, "|"); if (!c[5]) continue; snprintf(d->dev, sizeof d->dev, "%s", c[0]); snprintf(d->nome, sizeof d->nome, "%s", c[1]); snprintf(d->tipo, sizeof d->tipo, "%s", c[2]); d->peso = atoll(c[3]); d->chiavetta = c[4][0] == '1'; snprintf(d->dove, sizeof d->dove, "%s", c[5]); n_dischi++; }
  fclose(g);
}
static void comanda(const char *t) { int d = open("/run/nexus/comandi", O_WRONLY | O_NONBLOCK | O_CLOEXEC); if (d < 0) { avvisa(f, "Il sistema non risponde: riprova fra poco"); return; } if (write(d, t, strlen(t)) < 0) {} close(d); }
static void vai(const char *dir, bool ricorda) {
  questo_pc = !strcmp(dir, "pc:"); campo_metti(&cerca, ""); if (f->fuoco == &cerca) f->fuoco = NULL;
  if (!questo_pc) vista_cartella(&v, dir); else leggi_dischi();
  if (ricorda) { if (qui == MAX_STORIA - 1) { memmove(storia, storia + 1, sizeof storia - sizeof *storia); qui--; } qui++; snprintf(storia[qui], PATH_MAX, "%s", dir); n_storia = qui + 1; }
  const char *n = strrchr(dir, '/'); char c[600]; static char nd[90]; for (int i = 0; i < n_dischi; i++) if (dischi[i].dove[0] && !strcmp(dischi[i].dove, dir)) { snprintf(nd, sizeof nd, "/%s", dischi[i].nome); n = nd; } fin_titolo(f, questo_pc ? "Questo PC" : v.cestino ? "Cestino" : !strcmp(dir, casa("", c, sizeof c)) ? "I miei file" : n && n[1] ? n + 1 : dir); f->sporca = true;
}
static void entra(Vista *w, const char *dir) { char d[PATH_MAX]; snprintf(d, sizeof d, "%s", dir); vai(d, true); }
static void su(void) { if (questo_pc) return; char d[PATH_MAX], c[600]; snprintf(d, sizeof d, "%s", v.dir); if (v.cestino || !strcmp(d, casa("", c, sizeof c))) { vai("pc:", true); return; } for (int i = 0; i < n_dischi; i++) if (!strcmp(dischi[i].dove, d)) { vai("pc:", true); return; } char *b = strrchr(d, '/'); if (!b || b == d) return; *b = 0; vai(d, true); }
static double scrivi_fino; static char scrivi_dir[PATH_MAX];
static void permetti(Fin *x, int k, const char *c) { if (k) return; char t[80]; snprintf(scrivi_dir, sizeof scrivi_dir, "%s", v.dir); snprintf(t, sizeof t, "scrivi %.*s\n", (int)strcspn(v.dir + 7, "/"), v.dir + 7); comanda(t); scrivi_fino = nx_ora() + 5000; }
static void ogni_tanto(void *x) {
  if (scrivi_fino) { struct statvfs q; bool si = !statvfs(scrivi_dir, &q) && !(q.f_flag & ST_RDONLY); if (si || nx_ora() > scrivi_fino) { scrivi_fino = 0; f->sporca = true; avvisa(f, si ? "Fatto: ora puoi eliminare i file" : "Il disco ha degli errori: aprilo con Windows, spegni bene e riprova"); } }
  Disco p[16]; int n = n_dischi; memcpy(p, dischi, sizeof p); leggi_dischi(); if (n != n_dischi || memcmp(p, dischi, sizeof p)) { f->sporca = true; for (int i = 0; i < n_dischi; i++) if (attesa[0] && !strcmp(attesa, dischi[i].dev) && dischi[i].dove[0]) { attesa[0] = 0; vai(dischi[i].dove, true); } } }
static void apri_disco(Disco *d) { if (d->dove[0]) { vai(d->dove, true); return; } char t[80]; snprintf(t, sizeof t, "monta %s\n", d->dev); snprintf(attesa, sizeof attesa, "%s", d->dev); comanda(t); avvisa(f, "Apro il disco…"); }

// Una voce della colonna a sinistra.
static bool voce(double y, double l, const char *ico, const char *nome, bool acceso) {
  Rett r = {8, y, l - 16, 34}; if (acceso) { prescelto(f, r, 9); } else if (sopra(f, r)) riemp(f, r, 9, velo(T.testo, 0.06));
  icona(f, ico, 20, y + 8.5, 17, acceso ? T.testo : T.tenue); scrivi_in(f, acceso ? MEDIO : SANS, 13.5, (Rett){47, y, l - 62, 34}, SINISTRA, T.testo, nome); return cliccato(f, r);
}
static void barra_uso(Rett r, double q) { riemp(f, r, r.a / 2, velo(T.testo, 0.14)); riemp(f, (Rett){r.x, r.y, fmax(r.a, r.l * q), r.a}, r.a / 2, q > 0.92 ? T.errore : T.testo); }
static void pagina_pc(Rett z) {
  char c[PATH_MAX], a[40], b[40], t[120]; int col = fmax(1, floor((z.l - 20) / 220)); double lw = floor((z.l - 20 - 10 * (col - 1) - 12) / col), alto = 60 + (6 + col - 1) / col * 74.0 + 50 + (1 + n_dischi + col - 1) / col * 104.0; scorrevole(f, z, &spc, alto); double y = z.y + 12 - spc.y;
  taglia(f, z); scrivi_in(f, FORTE, 15, (Rett){z.x + 16, y, 300, 26}, SINISTRA, T.testo, "Cartelle"); y += 34;
  for (int i = 0; i < 6; i++) { Rett r = {z.x + 14 + i % col * (lw + 10), y + i / col * 74, lw, 64}; bool s = sopra(f, r); riemp(f, r, 12, velo(T.testo, s ? 0.09 : 0.045)); contorno(f, r, 12, velo(T.testo, 0.11), 1); Elem e = {.cartella = true}; icona_elem(f, "", &e, r.x + 14, r.y + 13, 38); scrivi_in(f, MEDIO, 14, (Rett){r.x + 64, r.y, r.l - 74, 64}, SINISTRA, T.testo, LUOGHI[i].nome); if (cliccato(f, r)) { vai(casa(LUOGHI[i].dir, c, sizeof c), true); ritaglio_fine(f); return; } }
  y += (6 + col - 1) / col * 74 + 10; scrivi_in(f, FORTE, 15, (Rett){z.x + 16, y, 300, 26}, SINISTRA, T.testo, "Dischi"); y += 34;
  for (int i = -1; i < n_dischi; i++) {
    Disco *d = i >= 0 ? &dischi[i] : NULL; Rett r = {z.x + 14 + (i + 1) % col * (lw + 10), y + (i + 1) / col * 104, lw, 94}; bool s = sopra(f, r); riemp(f, r, 12, velo(T.testo, s ? 0.09 : 0.045)); contorno(f, r, 12, velo(T.testo, 0.11), 1);
    bool cd = d && !strncmp(d->dev, "sr", 2), esp = d && d->chiavetta && d->dove[0]; icona(f, cd ? "cd" : d && d->chiavetta ? "salva" : "disco", r.x + 14, r.y + 14, 24, T.testo); scrivi_in(f, MEDIO, 14, (Rett){r.x + 50, r.y + 8, r.l - (esp ? 130 : 60), 20}, SINISTRA, T.testo, d ? d->nome : "I miei file"); const char *m = d ? d->dove : casa("", c, sizeof c); struct statvfs q;
    if (cd) { peso_umano(d->peso, a, sizeof a); snprintf(t, sizeof t, "CD · %s · si può solo leggere", a); } else if (*m && !statvfs(m, &q) && q.f_blocks) { long long tot = (long long)q.f_blocks * q.f_frsize, lib = (long long)q.f_bavail * q.f_frsize; peso_umano(lib, a, sizeof a); peso_umano(tot, b, sizeof b); snprintf(t, sizeof t, "%s liberi su %s", a, b); barra_uso((Rett){r.x + 14, r.y + 70, r.l - 28, 7}, 1 - (double)lib / tot); }
    else if (d) { peso_umano(d->peso, a, sizeof a); snprintf(t, sizeof t, "%s · clicca per aprirlo", a); } else snprintf(t, sizeof t, " ");
    scrivi_in(f, SANS, 12.5, (Rett){r.x + 50, r.y + 28, r.l - 60, 20}, SINISTRA, T.tenue, t);
    if (d && d->chiavetta && d->dove[0]) { Rett e = {r.x + r.l - 72, r.y + 6, 62, 24}; if (tasto(f, e, NULL, "Espelli", CONTORNO)) { snprintf(t, sizeof t, "smonta %s\n", d->dev); comanda(t); avvisa(f, cd ? "Prendi il CD dal lettore" : "Ora puoi togliere la chiavetta"); continue; } }
    if (cliccato(f, r)) { if (d) apri_disco(d); else vai(casa("", c, sizeof c), true); ritaglio_fine(f); return; }
  }
  ritaglio_fine(f);
}
// Il percorso in alto: ogni pezzo si clicca. La cartella personale si chiama "I miei file".
static void percorso(Rett r) {
  char c[PATH_MAX], d[PATH_MAX]; riemp(f, r, 9, velo(T.testo, 0.045)); contorno(f, r, 9, velo(T.testo, 0.11), 1); const char *base = questo_pc ? "Questo PC" : v.cestino ? "Cestino" : NULL; casa("", c, sizeof c); size_t n = strlen(c), k = 0; const char *radice_ = "Questo PC";
  if (!base) { if (!strncmp(v.dir, c, n) && (!v.dir[n] || v.dir[n] == '/')) { radice_ = "I miei file"; k = n; } else for (int i = 0; i < n_dischi; i++) { size_t q = strlen(dischi[i].dove); if (q && !strncmp(v.dir, dischi[i].dove, q) && (!v.dir[q] || v.dir[q] == '/')) { radice_ = dischi[i].nome; k = q; } } }
  // si mostrano gli ultimi pezzi che ci stanno
  char pezzi[24][NAME_MAX + 1]; size_t fino[24]; int m = 0; snprintf(pezzi[m], NAME_MAX + 1, "%s", base ? base : radice_); fino[m++] = k; if (!base) for (const char *p = v.dir + k; *p && m < 24;) { while (*p == '/') p++; const char *q = strchrnul(p, '/'); if (q > p) { snprintf(pezzi[m], NAME_MAX + 1, "%.*s", (int)(q - p), p); fino[m++] = q - v.dir; } p = q; }
  int da = m; double w = 16; while (da > 0) { double q = fmin(180, largo(MEDIO, 13.5, pezzi[da - 1], -1)) + 30; if (w + q > r.l && da < m) break; w += q; da--; }
  double x = r.x + 8; for (int i = da; i < m; i++) { double q = fmin(180, largo(MEDIO, 13.5, pezzi[i], -1)); Rett z = {x, r.y + 4, q + 14, r.a - 8}; if (sopra(f, z)) riemp(f, z, 6, velo(T.testo, 0.08)); scrivi_in(f, i == m - 1 ? MEDIO : SANS, 13.5, (Rett){x + 7, r.y, q + 2, r.a}, SINISTRA, i == m - 1 ? T.testo : T.tenue, pezzi[i]); if (cliccato(f, z) && !base) { if (fino[i]) { snprintf(d, sizeof d, "%.*s", (int)fino[i], v.dir); vai(d, true); } else vai("pc:", true); return; } x += q + 14; if (i < m - 1) { icona(f, "destra", x + 1, r.y + r.a / 2 - 6, 12, velo(T.tenue, 0.7)); x += 14; } }
}
static void nuovo(Fin *x, int k) { vista_comando(&v, k); }
static void disegna(Fin *x) {
  char c[PATH_MAX]; double lat = f->l < 640 ? 0 : 200;
  if (f->prova && !f->sopra_attivo && f->fuoco != &v.nome) { if (premuto(f, XK_Left, Mod1Mask) && qui > 0) { vai(storia[--qui], false); return; } if (premuto(f, XK_Right, Mod1Mask) && qui < n_storia - 1) { vai(storia[++qui], false); return; } if (premuto(f, XK_Up, Mod1Mask) || (!f->fuoco && premuto(f, XK_BackSpace, 0))) { su(); return; } if (premuto(f, XK_f, ControlMask) || premuto(f, XK_e, ControlMask) || premuto(f, XK_F3, 0)) { f->fuoco = &cerca; cerca.sel = 0; cerca.cur = strlen(cerca.t); } if (premuto(f, XK_n, ControlMask)) nx_nexus("esplora", questo_pc ? "pc:" : v.dir); if (premuto(f, XK_w, ControlMask)) { fin_elimina(f); return; } if (premuto(f, XK_2, ControlMask | ShiftMask)) v.modo = GRIGLIA; if (premuto(f, XK_6, ControlMask | ShiftMask)) v.modo = ELENCO; if (f->fuoco == &cerca && premuto(f, XK_Escape, 0)) { campo_metti(&cerca, ""); vista_filtra(&v, ""); f->fuoco = NULL; } }
  fondo(f, (Rett){0, 0, f->l, f->a}, FONDO);
  if (lat) {
    fondo(f, (Rett){0, 0, lat, f->a}, LATO); riemp(f, (Rett){lat - 1, 0, 1, f->a}, 0, T.bordo); double y = 12;
    for (int i = 0; i < 6; i++, y += 36) if (voce(y, lat, LUOGHI[i].ico, LUOGHI[i].nome, !questo_pc && !strcmp(v.dir, casa(LUOGHI[i].dir, c, sizeof c)))) { vai(c, true); return; }
    riemp(f, (Rett){18, y + 5, lat - 36, 1}, 0, T.bordo); y += 12; if (voce(y, lat, "pc", "Questo PC", questo_pc)) { vai("pc:", true); return; } y += 36;
    for (int i = 0; i < n_dischi && y < f->a - 90; i++) if (dischi[i].chiavetta) { if (voce(y, lat, "salva", dischi[i].nome, !questo_pc && dischi[i].dove[0] && !strcmp(v.dir, dischi[i].dove))) { apri_disco(&dischi[i]); return; } y += 36; }
    if (voce(y, lat, "cestino", "Cestino", !questo_pc && v.cestino)) { vai(cestino_file(), true); return; }
  }
  double xx = lat + 10; if (tasto_spento(f, (Rett){xx, 10, 34, 34}, "indietro", NULL, PIATTO, qui <= 0)) { vai(storia[--qui], false); return; } if (tasto_spento(f, (Rett){xx + 36, 10, 34, 34}, "avanti", NULL, PIATTO, qui >= n_storia - 1)) { vai(storia[++qui], false); return; } if (tasto_spento(f, (Rett){xx + 72, 10, 34, 34}, "su", NULL, PIATTO, questo_pc)) { su(); return; }
  double lc = f->l - lat > 620 ? 200 : 140; percorso((Rett){xx + 112, 10, f->l - xx - 112 - lc - 20, 34}); if (campo(f, (Rett){f->l - lc - 10, 10, lc, 34}, &cerca, "Cerca qui", "cerca") && !questo_pc) vista_filtra(&v, cerca.t);
  double y = 52; Rett z = {lat, y, f->l - lat, f->a - y - 28};
  if (questo_pc) { pagina_pc((Rett){lat, y, f->l - lat, f->a - y}); return; }
  // la riga dei comandi
  int k = vista_scelti(&v, NULL); bool st = f->l - lat < 660; double x1 = lat + 10; long long p;
#define TASTO(ico, t, l, spento, com) { double w_ = st ? 34 : l; if (tasto_spento(f, (Rett){x1, y, w_, 32}, ico, st ? NULL : t, PIATTO, spento)) vista_comando(&v, com); x1 += w_ + 2; }
  if (v.cestino) { TASTO("annulla", "Ripristina", 110, !k, V_RIPRISTINA) TASTO("x", "Elimina per sempre", 172, !k, V_ELIMINA) TASTO("cestino", "Svuota il cestino", 160, !v.n, V_SVUOTA) }
  else {
    if (tasto(f, (Rett){x1, y, 98, 32}, "piu", "Nuovo", CONTORNO)) { static const Voce q[] = {{"Cartella", "cartella", NULL, V_NUOVA_CARTELLA, 0, 0}, {"Documento di testo", "foglio", NULL, V_NUOVO_TESTO, 0, 0}}; menu_apri(f, x1, y + 36, q, 2, nuovo); } x1 += 106;
    if (tasto_spento(f, (Rett){x1, y, 34, 32}, "forbici", NULL, PIATTO, !k)) vista_comando(&v, V_TAGLIA);
    if (tasto_spento(f, (Rett){x1 + 36, y, 34, 32}, "copia", NULL, PIATTO, !k)) vista_comando(&v, V_COPIA);
    if (tasto_spento(f, (Rett){x1 + 72, y, 34, 32}, "incolla", NULL, PIATTO, !vista_puo_incollare())) vista_comando(&v, V_INCOLLA);
    x1 += 112; TASTO("matita", "Rinomina", 108, k != 1, V_RINOMINA) TASTO("cestino", "Elimina", 94, !k, V_CESTINA)
  }
  if (tasto(f, (Rett){f->l - 78, y, 32, 32}, "griglia", NULL, v.modo == GRIGLIA ? ACCESO : PIATTO)) { v.modo = GRIGLIA; v.s.y = 0; } if (tasto(f, (Rett){f->l - 44, y, 32, 32}, "elenco", NULL, v.modo == ELENCO ? ACCESO : PIATTO)) { v.modo = ELENCO; v.s.y = 0; }
  riemp(f, (Rett){lat, y + 40, f->l - lat, 1}, 0, T.bordo); z.y += 41; z.a -= 41; vista_giro(&v, z);
  // un disco interno si apre in sola lettura: le modifiche si permettono da qui, e valgono fino allo spegnimento
  bool blocca = false; if (!strncmp(v.dir, "/media/", 7)) { struct statvfs q; if (!statvfs(v.dir, &q) && q.f_flag & ST_RDONLY && strncmp(v.dir, "/media/sr", 9)) blocca = true; }
  if (blocca && tasto(f, (Rett){f->l - 176, f->a - 27, 170, 26}, "lucchetto", "Permetti modifiche", PIATTO)) { dialogo_apri(f, "Permettere le modifiche?", "Potrai spostare nel cestino i file di questo disco. Le cartelle di Windows restano protette. Vale finché non spegni.", NULL, "Permetti", "Annulla", NULL, 0, permetti); return; }
  k = vista_scelti(&v, &p); char t[200], a[40]; riemp(f, (Rett){lat, f->a - 28, f->l - lat, 1}, 0, T.bordo); snprintf(t, sizeof t, v.n_mostra == 1 ? "1 elemento" : "%d elementi", v.n_mostra); if (k) { size_t q = strlen(t); peso_umano(p, a, sizeof a); snprintf(t + q, sizeof t - q, k == 1 ? "  ·  1 scelto" : "  ·  %d scelti", k); q = strlen(t); if (p) snprintf(t + q, sizeof t - q, "  ·  %s", a); }
  scrivi_in(f, SANS, 12.5, (Rett){lat + 16, f->a - 27, f->l - lat - 30, 27}, SINISTRA, T.tenue, t);
}
static bool chiudi(Fin *x) { return true; }
int esplora(const char *dove) {
  char c[PATH_MAX]; f = fin_nuova("Gestione file", "esplora", 880, 560, NORMALE, disegna, NULL); f->chiudi = chiudi; f->pezzi = true; vista_nuova(&v, f, GRIGLIA, entra); leggi_dischi(); vai(dove && *dove ? dove : casa("", c, sizeof c), true); nx_ogni(1500, ogni_tanto, NULL); fin_mostra(f, true); nx_ciclo(); return 0;
}
