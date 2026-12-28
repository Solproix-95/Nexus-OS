// Impostazioni: aspetto, sfondo, schermo, tastiera, informazioni sul PC.
#define _GNU_SOURCE
#include "file.h"
#include "sfondo.h"
#include <X11/extensions/Xrandr.h>
#include <fcntl.h>
#include <strings.h>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#include <unistd.h>
static Fin *f; static int pagina; static Scorri s; static cairo_surface_t *mini[N_TINTE]; static char scelta[PATH_MAX + 8]; static Elem *foto; static int n_foto; static cairo_surface_t *mini_foto[24];
static const struct { const char *nome, *ico; } PAG[] = {{"Aspetto", "sole"}, {"Sfondo", "immagine"}, {"Schermo", "pc"}, {"Tastiera", "tastiera"}, {"Installa", "disco"}, {"Informazioni", "info"}};
#define N_PAG 6

// ---------------------------------------------------------------- schermo: le misure che lo schermo sa fare
static XRRScreenConfiguration *conf; static XRRScreenSize *mis; static int n_mis; static Rotation giro_; static SizeID ora_, prima_; static double torna_a;
static void schermo_leggi(void) { if (conf) XRRFreeScreenConfigInfo(conf); conf = XRRGetScreenInfo(dpy, radice); if (!conf) return; mis = XRRConfigSizes(conf, &n_mis); ora_ = XRRConfigCurrentConfiguration(conf, &giro_); }
static void schermo_metti(SizeID k) { if (!conf) return; XRRSetScreenConfig(dpy, conf, radice, k, giro_, CurrentTime); XSync(dpy, False); schermo_leggi(); f->sporca = true; }
static void va_bene(Fin *x, int k, const char *c) { torna_a = 0; if (k) { schermo_metti(prima_); return; } char p[600], b[40]; snprintf(b, sizeof b, "%dx%d", mis[ora_].width, mis[ora_].height); scrivi_sicuro(nx_config("schermo", p, sizeof p), b, strlen(b)); }
static void ogni_secondo(void *d) { if (torna_a && nx_ora() > torna_a) { torna_a = 0; f->dialogo.aperto = false; schermo_metti(prima_); } }   // nessuna risposta: forse non si vede niente

static void titolo(const char *t, const char *sotto, double *y, double x, double l) { scrivi_in(f, TITOLI, 25, (Rett){x, *y, l, 34}, SINISTRA, T.testo, t); *y += 38; *y += paragrafo(f, SANS, 13.5, (Rett){x, *y, l, 0}, 20, T.tenue, sotto) + 16; }
static void aspetto(double x, double y, double l) {
  titolo("Aspetto", "I colori di tutto il sistema: cambiano subito, in tutte le finestre.", &y, x, l); double w = (l - 12) / 2;
  for (int i = 0; i < 2; i++) { Rett r = {x + i * (w + 12), y, w, 118}; Tema q; tema_colori(&q, i, i == T.chiaro ? T.tonalita : "nexus"); bool sc = T.chiaro == i; riemp(f, r, 14, sc ? T.scelto : T.superficie); if (sc) iride(f, r, 14, 1.6); else contorno(f, r, 14, sopra(f, r) ? T.tenue : T.bordo, 1); riemp(f, (Rett){r.x + 12, r.y + 12, r.l - 24, 62}, 8, q.sfondo); riemp(f, (Rett){r.x + 12, r.y + 12, 36, 62}, 8, q.laterale); riemp(f, (Rett){r.x + 60, r.y + 24, r.l * 0.4, 8}, 4, q.testo); riemp(f, (Rett){r.x + 60, r.y + 40, r.l * 0.55, 8}, 4, q.tenue); riemp(f, (Rett){r.x + 60, r.y + 56, 40, 8}, 4, q.iri[0]); icona(f, i ? "sole" : "luna", r.x + 14, r.y + 86, 18, T.testo); scrivi_in(f, MEDIO, 14, (Rett){r.x + 40, r.y + 80, w - 50, 30}, SINISTRA, T.testo, i ? "Chiaro" : "Scuro"); if (cliccato(f, r)) tema_salva(i, "nexus"); }
  y += 142; scrivi_in(f, FORTE, 15, (Rett){x, y, l, 24}, SINISTRA, T.testo, "Tonalità"); y += 32; static const char *const n[2][4] = {{"nexus", "notte", "grafite", "prugna"}, {"nexus", "neve", "sabbia", "cielo"}}; static const char *const nome[2][4] = {{"Nexus", "Notte", "Grafite", "Prugna"}, {"Nexus", "Neve", "Sabbia", "Cielo"}}; w = (l - 30) / 4;
  for (int i = 0; i < 4; i++) { Rett r = {x + i * (w + 10), y, w, 84}; Tema q; tema_colori(&q, T.chiaro, n[T.chiaro][i]); bool sc = !strcmp(T.tonalita, n[T.chiaro][i]); riemp(f, (Rett){r.x, r.y, w, 54}, 11, q.sfondo); riemp(f, (Rett){r.x + 9, r.y + 9, w - 18, 36}, 7, q.superficie2); if (sc) iride(f, (Rett){r.x, r.y, w, 54}, 11, 1.8); else contorno(f, (Rett){r.x, r.y, w, 54}, 11, sopra(f, r) ? T.tenue : T.bordo, 1); scrivi_in(f, sc ? MEDIO : SANS, 13, (Rett){r.x, r.y + 58, w, 24}, CENTRO, sc ? T.testo : T.tenue, nome[T.chiaro][i]); if (cliccato(f, r)) tema_salva(T.chiaro, n[T.chiaro][i]); }
}
static void sfondi_rifai(void) { for (int i = 0; i < N_TINTE; i++) { if (mini[i]) cairo_surface_destroy(mini[i]); mini[i] = cairo_image_surface_create(CAIRO_FORMAT_RGB24, 240, 150); cairo_t *c = cairo_create(mini[i]); char t[20]; snprintf(t, sizeof t, "tinta:%d", i); sfondo_disegna(c, 240, 150, t); cairo_destroy(c); } }
static void foto_leggi(void) { char d[600]; casa("Immagini", d, sizeof d); Elem *v; int n = elenca(d, &v), k = 0; for (int i = 0; i < 24; i++) if (mini_foto[i]) { cairo_surface_destroy(mini_foto[i]); mini_foto[i] = NULL; } for (int i = 0; i < n; i++) if (!v[i].cartella && e_immagine(v[i].nome) && k < 24) v[k++] = v[i]; free(foto); foto = v; n_foto = k; }
static void quadro(Rett r, cairo_surface_t *m, bool sc) { if (!f->prova && m) { cairo_save(f->c); percorso_tondo(f->c, r, 11); cairo_clip(f->c); cairo_translate(f->c, r.x, r.y); cairo_scale(f->c, r.l / 240, r.a / 150); cairo_set_source_surface(f->c, m, 0, 0); cairo_paint(f->c); cairo_restore(f->c); } if (sc) { iride(f, r, 11, 2.4); if (!f->prova) { riemp(f, (Rett){r.x + r.l - 30, r.y + 8, 22, 22}, 11, T.tasto); icona(f, "spunta", r.x + r.l - 26, r.y + 12, 14, T.tasto_testo); } } else contorno(f, r, 11, sopra(f, r) ? T.tenue : T.bordo, 1); }
static double sfondo(double x, double y, double l) {
  double y0 = y; titolo("Sfondo", "Scegli un colore, oppure una tua foto dalla cartella Immagini.", &y, x, l); int col = l > 480 ? 4 : 3; double w = floor((l - 10 * (col - 1)) / col), h = floor(w * 0.625); char t[PATH_MAX + 8], d[600];
  for (int i = 0; i < N_TINTE; i++) { Rett r = {x + i % col * (w + 10), y + i / col * (h + 32), w, h}; snprintf(t, sizeof t, "tinta:%d", i); bool sc = !strcmp(scelta, t); quadro(r, mini[i], sc); scrivi_in(f, sc ? MEDIO : SANS, 12.5, (Rett){r.x, r.y + h + 2, w, 24}, CENTRO, sc ? T.testo : T.tenue, NOMI_TINTE[i]); if (cliccato(f, r)) sfondo_salva(t); }
  y += (N_TINTE + col - 1) / col * (h + 32) + 10; scrivi_in(f, FORTE, 15, (Rett){x, y, l, 24}, SINISTRA, T.testo, "Le tue foto"); if (tasto(f, (Rett){x + l - 170, y - 4, 170, 32}, "cartella", "Apri Immagini", CONTORNO)) nx_nexus("esplora", casa("Immagini", d, sizeof d)); y += 38; casa("Immagini", d, sizeof d);
  if (!n_foto) { y += paragrafo(f, SANS, 13.5, (Rett){x, y, l, 0}, 20, T.tenue, "Non ci sono ancora foto. Copiane una nella cartella Immagini (per esempio da una chiavetta) e la trovi qui."); }
  for (int i = 0; i < n_foto; i++) { Rett r = {x + i % col * (w + 10), y + i / col * (h + 10), w, h}; snprintf(t, sizeof t, "foto:%s/%s", d, foto[i].nome); if (!mini_foto[i] && !f->prova && r.y < f->a) { mini_foto[i] = cairo_image_surface_create(CAIRO_FORMAT_RGB24, 240, 150); cairo_t *c = cairo_create(mini_foto[i]); sfondo_disegna(c, 240, 150, t); cairo_destroy(c); } quadro(r, mini_foto[i], !strcmp(scelta, t)); if (cliccato(f, r)) sfondo_salva(t); }
  return y + (n_foto + col - 1) / col * (h + 10) - y0 + 20;
}
static double schermo_(double x, double y, double l) {
  double y0 = y; titolo("Schermo", "Quanto è grande quello che vedi. Se dopo il cambio lo schermo resta nero, aspetta: torna com'era da solo.", &y, x, l);
  for (int i = 0; i < n_mis && i < 14; i++) { Rett r = {x, y, l, 42}; char t[60]; snprintf(t, sizeof t, "%d × %d", mis[i].width, mis[i].height); bool sc = i == ora_; if (sc) { riemp(f, r, 10, T.scelto); contorno(f, r, 10, velo(T.testo, 0.14), 1); icona(f, "spunta", x + l - 32, y + 12, 18, T.testo); } else if (sopra(f, r)) riemp(f, r, 10, velo(T.testo, 0.06)); scrivi_in(f, sc ? MEDIO : SANS, 14, (Rett){x + 14, y, l - 60, 42}, SINISTRA, T.testo, t); if (cliccato(f, r) && !sc) { prima_ = ora_; schermo_metti(i); torna_a = nx_ora() + 15000; dialogo_apri(f, "Si vede bene?", "Se non rispondi entro 15 secondi lo schermo torna com'era.", NULL, "Sì, tieni così", "No, torna com'era", NULL, 0, va_bene); return 0; } y += 44; }
  return y - y0 + 20;
}
static char tast[24] = "it";
static void tastiera(double x, double y, double l) {
  static const struct { const char *cod, *nome; } K[] = {{"it", "Italiana"}, {"us", "Americana (Stati Uniti)"}, {"gb", "Inglese (Regno Unito)"}, {"fr", "Francese"}, {"de", "Tedesca"}, {"es", "Spagnola"}}; titolo("Tastiera", "Se premendo un tasto esce un altro segno, scegli quella giusta.", &y, x, l);
  for (int i = 0; i < 6; i++) { Rett r = {x, y, l, 42}; bool sc = !strcmp(tast, K[i].cod); if (sc) { riemp(f, r, 10, T.scelto); contorno(f, r, 10, velo(T.testo, 0.14), 1); icona(f, "spunta", x + l - 32, y + 12, 18, T.testo); } else if (sopra(f, r)) riemp(f, r, 10, velo(T.testo, 0.06)); scrivi_in(f, sc ? MEDIO : SANS, 14, (Rett){x + 14, y, l - 60, 42}, SINISTRA, T.testo, K[i].nome); if (cliccato(f, r)) { snprintf(tast, sizeof tast, "%s", K[i].cod); char p[600]; scrivi_sicuro(nx_config("tastiera", p, sizeof p), tast, strlen(tast)); const char *a[] = {"setxkbmap", tast, NULL}; nx_esegui(a); } y += 44; }
  y += 14; static Campo prova_; scrivi_in(f, MEDIO, 13.5, (Rett){x, y, l, 24}, SINISTRA, T.tenue, "Prova qui"); campo(f, (Rett){x, y + 28, l, 38}, &prova_, "Scrivi qualcosa: è, à, @, €…", NULL);
}
static void riga_info(double x, double *y, double l, const char *a, const char *b) { riemp(f, (Rett){x, *y, l, 1}, 0, T.bordo); scrivi_in(f, SANS, 13.5, (Rett){x, *y, 150, 42}, SINISTRA, T.tenue, a); scrivi_in(f, MEDIO, 13.5, (Rett){x + 150, *y, l - 150, 42}, DESTRA, T.testo, b); *y += 42; }
static void info(double x, double y, double l) {
  char cpu[128] = "sconosciuto", r[256], t[120], a[40], b[40]; long tot = 0, lib = 0; FILE *g = fopen("/proc/cpuinfo", "r"); if (g) { while (fgets(r, sizeof r, g)) if (!strncmp(r, "model name", 10)) { char *p = strchr(r, ':'); if (p) { p[strcspn(p, "\n")] = 0; char *o = cpu; bool sp = true; for (p += 1; *p && o < cpu + 120; p++) { if (*p == ' ' && sp) continue; sp = *p == ' '; *o++ = *p; } *o = 0; } break; } fclose(g); }
  if ((g = fopen("/proc/meminfo", "r"))) { while (fgets(r, sizeof r, g)) { sscanf(r, "MemTotal: %ld", &tot); sscanf(r, "MemAvailable: %ld", &lib); } fclose(g); } titolo("Informazioni", "Cosa c'è dentro questo PC.", &y, x, l);
  if (!f->prova) logo(f->c, x + 26, y + 26, 22, &T); scrivi_in(f, TITOLI, 21, (Rett){x + 64, y + 2, l - 70, 28}, SINISTRA, T.testo, "Nexus OS"); scrivi_in(f, SANS, 13, (Rett){x + 64, y + 28, l - 70, 22}, SINISTRA, T.tenue, "Versione " VERSIONE); y += 72;
  struct utsname u; uname(&u); snprintf(t, sizeof t, "Linux %s", u.release); riga_info(x, &y, l, "Processore", cpu); peso_umano((long long)tot * 1024, a, sizeof a); peso_umano((long long)(tot - lib) * 1024, b, sizeof b); char m[120]; snprintf(m, sizeof m, "%s, in uso %s", a, b); riga_info(x, &y, l, "Memoria", m);
  struct statvfs q; char c[600]; if (!statvfs(casa("", c, sizeof c), &q)) { peso_umano((long long)q.f_bavail * q.f_frsize, a, sizeof a); snprintf(m, sizeof m, "%s", a); riga_info(x, &y, l, "Spazio libero", m); } riga_info(x, &y, l, "Kernel", t); snprintf(m, sizeof m, "%d × %d", DisplayWidth(dpy, schermo), DisplayHeight(dpy, schermo)); riga_info(x, &y, l, "Schermo", m);
  g = fopen("/run/nexus/memoria", "r"); if (g) { if (fgets(r, sizeof r, g)) riga_info(x, &y, l, "I tuoi file", strstr(r, "temporanea") ? "Solo in memoria: spariscono allo spegnimento" : "Salvati sul disco"); fclose(g); }
}
// ---------------------------------------------------------------- installare Nexus OS su un disco (il lavoro lo fa radice/usr/share/nexus/installa)
static char disco_scelto[40]; static bool installa_in_corso;
static void comanda(const char *t) { int d = open("/run/nexus/comandi", O_WRONLY | O_NONBLOCK | O_CLOEXEC); if (d < 0) { avvisa(f, "Il sistema non risponde: riprova fra poco"); return; } if (write(d, t, strlen(t)) < 0) {} close(d); }
static void conferma_installa(Fin *x, int k, const char *c) { if (k) return; if (strcasecmp(c, "cancella")) { avvisa(f, "Non ho fatto niente: per procedere va scritto CANCELLA"); return; } char t[80]; snprintf(t, sizeof t, "installa %s\n", disco_scelto); installa_in_corso = true; comanda(t); }
static void installa(double x, double y, double l) {
  titolo("Installa", "Mette Nexus OS sul disco di questo PC: parte più veloce e i tuoi file restano anche quando spegni.", &y, x, l); char r[300], m[20] = ""; FILE *g = fopen("/run/nexus/installazione", "r"); r[0] = 0; if (g) { if (fgets(r, sizeof r, g)) r[strcspn(r, "\n")] = 0; fclose(g); }
  if (!strncmp(r, "passo ", 6) || (installa_in_corso && !r[0])) { static const char *const p[] = {"Mi preparo…", "Preparo il disco…", "Preparo lo spazio per i file…", "Copio Nexus OS… può volerci qualche minuto", "Ultimi ritocchi…"}; int k = r[0] ? atoi(r + 6) : 0; if (k < 0 || k > 4) k = 0; riemp(f, (Rett){x, y + 34, l, 8}, 4, velo(T.testo, 0.12)); riemp(f, (Rett){x, y + 34, l * (k + 0.5) / 5, 8}, 4, T.iri[1]); scrivi_in(f, MEDIO, 14, (Rett){x, y, l, 26}, SINISTRA, T.testo, p[k]); scrivi_in(f, SANS, 13, (Rett){x, y + 50, l, 24}, SINISTRA, T.tenue, "Non spegnere il PC."); return; }
  if (!strcmp(r, "fatto")) { scrivi_in(f, FORTE, 16, (Rett){x, y, l, 26}, SINISTRA, T.ok, "Fatto! Nexus OS è installato."); paragrafo(f, SANS, 14, (Rett){x, y + 34, l, 0}, 21, T.testo, "Ora riavvia dal menu Start e togli il CD o la chiavetta mentre il PC si spegne."); return; }
  if (!strncmp(r, "errore ", 7)) y += paragrafo(f, MEDIO, 14, (Rett){x, y, l, 0}, 21, T.errore, r + 7) + 14;
  if ((g = fopen("/run/nexus/memoria", "r"))) { if (fgets(m, sizeof m, g)) {} fclose(g); } int n = 0; g = fopen("/run/nexus/dischi-interi", "r");
  while (g && fgets(r, sizeof r, g) && n < 6) {
    r[strcspn(r, "\n")] = 0; char *s_ = r, *d = strsep(&s_, "|"), *nome = strsep(&s_, "|"), *b = strsep(&s_, "|"), *c = s_; if (!c) continue; char a[40], t[200]; peso_umano(atoll(b), a, sizeof a); bool win = !strcmp(c, "windows"), vuoto = !strcmp(c, "vuoto");
    snprintf(t, sizeof t, "%s · %s", a, win ? "contiene Windows" : vuoto ? "vuoto" : "contiene dei file"); Rett q = {x, y, l, 68}; riemp(f, q, 12, T.superficie); contorno(f, q, 12, T.bordo, 1); icona(f, "disco", x + 16, y + 22, 24, T.testo); scrivi_in(f, MEDIO, 14, (Rett){x + 54, y + 12, l - 190, 22}, SINISTRA, T.testo, nome); scrivi_in(f, SANS, 13, (Rett){x + 54, y + 34, l - 190, 22}, SINISTRA, win ? T.attenzione : T.tenue, t);
    if (tasto(f, (Rett){x + l - 122, y + 17, 106, 34}, NULL, "Installa qui", CONTORNO)) { snprintf(disco_scelto, sizeof disco_scelto, "%s", d); snprintf(t, sizeof t, "Tutto quello che c'è su “%s” (%s)%s verrà cancellato per sempre. Se sei sicuro, scrivi CANCELLA qui sotto.", nome, a, win ? ", compreso Windows," : ""); dialogo_apri(f, "Cancellare tutto il disco?", t, "", "Cancella e installa", "Annulla", NULL, 1, conferma_installa); }
    y += 78; n++;
  }
  if (g) fclose(g); if (!n) paragrafo(f, SANS, 14, (Rett){x, y, l, 0}, 21, T.tenue, !strncmp(m, "disco", 5) ? "Non ci sono altri dischi. I tuoi file sono già salvati sul disco da cui è partito il PC." : "Non ho trovato nessun disco su cui installare.");
}
static void disegna(Fin *x) {
  bool st = f->l < 600; double lat = st ? 56 : 200; riemp(f, (Rett){0, 0, f->l, f->a}, 0, T.sfondo); riemp(f, (Rett){0, 0, lat, f->a}, 0, T.laterale); riemp(f, (Rett){lat - 1, 0, 1, f->a}, 0, T.bordo);
  for (int i = 0; i < N_PAG; i++) { Rett r = {8, 14 + i * 40, lat - 16, 36}; bool sc = pagina == i; if (sc) { riemp(f, r, 9, T.scelto); contorno(f, r, 9, velo(T.testo, 0.14), 1); } else if (sopra(f, r)) riemp(f, r, 9, velo(T.testo, 0.06)); icona(f, PAG[i].ico, r.x + 11, r.y + 9, 18, sc ? T.testo : T.tenue); if (!st) scrivi_in(f, sc ? MEDIO : SANS, 14, (Rett){r.x + 40, r.y, r.l - 46, 36}, SINISTRA, T.testo, PAG[i].nome); if (cliccato(f, r)) { pagina = i; s.y = 0; if (i == 1) foto_leggi(); if (i == 2) schermo_leggi(); f->fuoco = NULL; } }
  double l = fmin(620, f->l - lat - 56), xx = lat + 28; static double alto[N_PAG] = {470, 600, 400, 520, 500, 470}; Rett z = {lat, 0, f->l - lat, f->a}; scorrevole(f, z, &s, alto[pagina]); taglia(f, z); double y = 22 - s.y, h;
  switch (pagina) { case 0: aspetto(xx, y, l); break; case 1: h = sfondo(xx, y, l) + 22; if (h != alto[1]) { alto[1] = h; } break; case 2: h = schermo_(xx, y, l); if (h > 0) alto[2] = h + 22; break; case 3: tastiera(xx, y, l); break; case 4: installa(xx, y, l); break; default: info(xx, y, l); } ritaglio_fine(f);
}
static void tema_nuovo(void) { sfondo_leggi(scelta, sizeof scelta); sfondi_rifai(); }
static void aggiorna(void *d) { if (pagina >= 4) f->sporca = true; }
int impostazioni(const char *quale) {
  char p[600]; FILE *g = fopen(nx_config("tastiera", p, sizeof p), "r"); if (g) { if (fscanf(g, "%15s", tast) < 1) strcpy(tast, "it"); fclose(g); } if (quale) pagina = atoi(quale); if (pagina < 0 || pagina >= N_PAG) pagina = 0;
  f = fin_nuova("Impostazioni", "impostazioni", 780, 560, NORMALE, disegna, NULL); nx_tema_cambiato = tema_nuovo; tema_nuovo(); foto_leggi(); schermo_leggi(); nx_ogni(500, ogni_secondo, NULL); nx_ogni(1500, aggiorna, NULL); fin_mostra(f, true); nx_ciclo(); return 0;
}
