// Impostazioni: aspetto, sfondo, schermo, tastiera, informazioni sul PC.
#define _GNU_SOURCE
#include "file.h"
#include "negozio.h"
#include "sfondo.h"
#include <X11/extensions/Xrandr.h>
#include <fcntl.h>
#include <ftw.h>
#include <strings.h>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#include <time.h>
#include <unistd.h>
static Fin *f; static int pagina; static Scorri s; static cairo_surface_t *mini[N_TINTE]; static char scelta[PATH_MAX + 8]; static Elem *foto; static int n_foto; static cairo_surface_t *mini_foto[24];
static const struct { const char *nome, *ico; } PAG[] = {{"Rete", "wifi"}, {"Driver", "scheda"}, {"Suono", "volume"}, {"Aspetto", "sole"}, {"Sfondo", "immagine"}, {"Schermo", "pc"}, {"Tastiera", "tastiera"}, {"Data e ora", "orologio"}, {"Installa e aggiorna", "disco"}, {"Pulizia", "cestino"}, {"Informazioni", "info"}, {"Utente", "persona"}};
#define N_PAG 12

// ---------------------------------------------------------------- schermo: le misure che lo schermo sa fare
static XRRScreenConfiguration *conf; static XRRScreenSize *mis; static int n_mis; static Rotation giro_; static SizeID ora_, prima_; static double torna_a;
static void schermo_leggi(void) { if (conf) XRRFreeScreenConfigInfo(conf); conf = XRRGetScreenInfo(dpy, radice); if (!conf) return; mis = XRRConfigSizes(conf, &n_mis); ora_ = XRRConfigCurrentConfiguration(conf, &giro_); }
static void schermo_metti(SizeID k) { if (!conf) return; XRRSetScreenConfig(dpy, conf, radice, k, giro_, CurrentTime); XSync(dpy, False); schermo_leggi(); f->sporca = true; }
static void va_bene(Fin *x, int k, const char *c) { torna_a = 0; if (k) { schermo_metti(prima_); return; } char p[600], b[40]; snprintf(b, sizeof b, "%dx%d", mis[ora_].width, mis[ora_].height); scrivi_sicuro(nx_config("schermo", p, sizeof p), b, strlen(b)); }
static void ogni_secondo(void *d) { if (torna_a && nx_ora() > torna_a) { torna_a = 0; f->dialogo.aperto = false; schermo_metti(prima_); } }   // nessuna risposta: forse non si vede niente

static void titolo(const char *t, const char *sotto, double *y, double x, double l) { scrivi_in(f, TITOLI, 25, (Rett){x, *y, l, 34}, SINISTRA, T.testo, t); *y += 38; *y += paragrafo(f, SANS, 13.5, (Rett){x, *y, l, 0}, 20, T.tenue, sotto) + 16; }
static void interruttore(Rett b, bool si) { if (f->prova) return; Colore k = si ? T.tasto : velo(T.testo, 0.2); cairo_set_source_rgba(f->c, k.r, k.g, k.b, k.a); percorso_tondo(f->c, b, 11); cairo_fill(f->c); k = si ? T.tasto_testo : T.testo; cairo_set_source_rgba(f->c, k.r, k.g, k.b, k.a); cairo_arc(f->c, si ? b.x + 29 : b.x + 11, b.y + 11, 7.5, 0, 2 * M_PI); cairo_fill(f->c); }
static void aspetto(double x, double y, double l) {
  titolo("Aspetto", "I colori di tutto il sistema: cambiano subito, in tutte le finestre.", &y, x, l); double w = (l - 12) / 2;
  for (int i = 0; i < 2; i++) { Rett r = {x + i * (w + 12), y, w, 118}; Tema q; tema_colori(&q, i, i == T.chiaro ? T.tonalita : "nexus"); bool sc = T.chiaro == i; riemp(f, r, 14, velo(T.testo, sc ? 0.1 : 0.045)); if (sc) evidenzia(f, r, 14); else contorno(f, r, 14, sopra(f, r) ? T.tenue : T.bordo, 1); riemp(f, (Rett){r.x + 12, r.y + 12, r.l - 24, 62}, 8, q.sfondo); riemp(f, (Rett){r.x + 12, r.y + 12, 36, 62}, 8, q.laterale); riemp(f, (Rett){r.x + 60, r.y + 24, r.l * 0.4, 8}, 4, q.testo); riemp(f, (Rett){r.x + 60, r.y + 40, r.l * 0.55, 8}, 4, q.tenue); riemp(f, (Rett){r.x + 60, r.y + 56, 40, 8}, 4, q.iri[0]); icona(f, i ? "sole" : "luna", r.x + 14, r.y + 86, 18, T.testo); scrivi_in(f, MEDIO, 14, (Rett){r.x + 40, r.y + 80, w - 50, 30}, SINISTRA, T.testo, i ? "Chiaro" : "Scuro"); if (cliccato(f, r)) tema_salva(i, "nexus"); }
  y += 142; scrivi_in(f, FORTE, 15, (Rett){x, y, l, 24}, SINISTRA, T.testo, "Tonalità"); y += 32; static const char *const n[2][4] = {{"nexus", "notte", "grafite", "prugna"}, {"nexus", "neve", "sabbia", "cielo"}}; static const char *const nome[2][4] = {{"Nexus", "Notte", "Grafite", "Prugna"}, {"Nexus", "Neve", "Sabbia", "Cielo"}}; w = (l - 30) / 4;
  for (int i = 0; i < 4; i++) { Rett r = {x + i * (w + 10), y, w, 84}; Tema q; tema_colori(&q, T.chiaro, n[T.chiaro][i]); bool sc = !strcmp(T.tonalita, n[T.chiaro][i]); riemp(f, (Rett){r.x, r.y, w, 54}, 11, q.sfondo); riemp(f, (Rett){r.x + 9, r.y + 9, w - 18, 36}, 7, q.superficie2); if (sc) evidenzia(f, (Rett){r.x, r.y, w, 54}, 11); else contorno(f, (Rett){r.x, r.y, w, 54}, 11, sopra(f, r) ? T.tenue : T.bordo, 1); scrivi_in(f, sc ? MEDIO : SANS, 13, (Rett){r.x, r.y + 58, w, 24}, CENTRO, sc ? T.testo : T.tenue, nome[T.chiaro][i]); if (cliccato(f, r)) tema_salva(T.chiaro, n[T.chiaro][i]); }
  y += 104; Rett q = {x, y, l, 58}; riemp(f, q, 12, velo(T.testo, sopra(f, q) ? 0.08 : 0.045)); contorno(f, q, 12, velo(T.testo, 0.11), 1); scrivi_in(f, MEDIO, 14, (Rett){x + 16, y + 9, l - 90, 22}, SINISTRA, T.testo, "Effetto vetro"); scrivi_in(f, SANS, 12.5, (Rett){x + 16, y + 29, l - 90, 20}, SINISTRA, T.tenue, "Lo sfondo si intravede dietro alle finestre. Spento, il PC è un po' più veloce.");
  interruttore((Rett){x + l - 58, y + 18, 40, 22}, T.vetro); if (cliccato(f, q)) tema_vetro(!T.vetro);
}
static void sfondi_rifai(void) { for (int i = 0; i < N_TINTE; i++) { if (mini[i]) cairo_surface_destroy(mini[i]); mini[i] = cairo_image_surface_create(CAIRO_FORMAT_RGB24, 240, 150); cairo_t *c = cairo_create(mini[i]); char t[20]; snprintf(t, sizeof t, "tinta:%d", i); sfondo_disegna(c, 240, 150, t); cairo_destroy(c); } }
static void foto_leggi(void) { char d[600]; casa("Immagini", d, sizeof d); Elem *v; int n = elenca(d, &v), k = 0; for (int i = 0; i < 24; i++) if (mini_foto[i]) { cairo_surface_destroy(mini_foto[i]); mini_foto[i] = NULL; } for (int i = 0; i < n; i++) if (!v[i].cartella && e_immagine(v[i].nome) && k < 24) v[k++] = v[i]; free(foto); foto = v; n_foto = k; }
static void quadro(Rett r, cairo_surface_t *m, bool sc) { if (!f->prova && m) { cairo_save(f->c); percorso_tondo(f->c, r, 4); cairo_clip(f->c); cairo_translate(f->c, r.x, r.y); cairo_scale(f->c, r.l / 240, r.a / 150); cairo_set_source_surface(f->c, m, 0, 0); cairo_paint(f->c); cairo_restore(f->c); } if (sc) { evidenzia(f, r, 11); if (!f->prova) { riemp(f, (Rett){r.x + r.l - 30, r.y + 8, 22, 22}, 11, T.tasto); icona(f, "spunta", r.x + r.l - 26, r.y + 12, 14, T.tasto_testo); } } else contorno(f, r, 11, sopra(f, r) ? T.tenue : T.bordo, 1); }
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
  char p_[600], b_[40] = ""; FILE *g_ = fopen(nx_config("schermo", p_, sizeof p_), "r"); if (g_) { if (fscanf(g_, "%39s", b_) < 1) b_[0] = 0; fclose(g_); } bool adatta = !strchr(b_, 'x');
  Rett q_ = {x, y, l, 58}; riemp(f, q_, 12, velo(T.testo, adatta ? 0.13 : sopra(f, q_) ? 0.08 : 0.045)); contorno(f, q_, 12, velo(T.testo, 0.13), 1); icona(f, "adatta", x + 16, y + 19, 20, T.testo); scrivi_in(f, MEDIO, 14, (Rett){x + 50, y + 9, l - 100, 22}, SINISTRA, T.testo, "Adatta allo schermo"); scrivi_in(f, SANS, 12.5, (Rett){x + 50, y + 29, l - 100, 20}, SINISTRA, T.tenue, "Sceglie da solo la misura giusta. In VirtualBox segue la finestra."); if (adatta) icona(f, "spunta", x + l - 32, y + 20, 18, T.testo);
  if (cliccato(f, q_)) { scrivi_sicuro(nx_config("schermo", p_, sizeof p_), "adatta", 6); tema_salva(T.chiaro, T.tonalita); } y += 76; y -= 4; { // la grandezza di testi, icone e finestre (nx_scala)
    int g = 0; FILE *h = fopen(nx_config("grandezza", p_, sizeof p_), "r"); if (h) { if (fscanf(h, "%d", &g) != 1) g = 0; fclose(h); } static const int G[] = {0, 70, 85, 100, 125, 150}; scrivi_in(f, FORTE, 14, (Rett){x, y, l, 22}, SINISTRA, T.testo, "Grandezza di testi e icone"); y += 28; double w = (l - 30) / 6;
    for (int i = 0; i < 6; i++) { char t[20]; if (G[i]) snprintf(t, sizeof t, "%d%%", G[i]); else strcpy(t, "Auto"); if (tasto(f, (Rett){x + i * (w + 6), y, w, 32}, NULL, t, g == G[i] ? ACCESO : CONTORNO)) { snprintf(t, sizeof t, "%d", G[i]); scrivi_sicuro(nx_config("grandezza", p_, sizeof p_), t, strlen(t)); tema_salva(T.chiaro, T.tonalita); return 0; } } y += 50; }
  scrivi_in(f, FORTE, 14, (Rett){x, y, l, 22}, SINISTRA, T.testo, "Misura dello schermo"); y += 30;
  int ord[64], n = 0; for (int i = 0; i < n_mis && n < 64; i++) { int k = n++; for (; k > 0 && (mis[ord[k - 1]].width < mis[i].width || (mis[ord[k - 1]].width == mis[i].width && mis[ord[k - 1]].height < mis[i].height)); k--) ord[k] = ord[k - 1]; ord[k] = i; }   // dalla piu' grande alla piu' piccola
  for (int j = 0; j < n; j++) { int i = ord[j]; Rett r = {x, y, l, 42}; char t[60]; snprintf(t, sizeof t, "%d × %d", mis[i].width, mis[i].height); bool sc = i == ora_ && !adatta; if (sc) { prescelto(f, r, 10); icona(f, "spunta", x + l - 32, y + 12, 18, T.testo); } else if (sopra(f, r)) riemp(f, r, 10, velo(T.testo, 0.06)); scrivi_in(f, sc ? MEDIO : SANS, 14, (Rett){x + 14, y, l - 60, 42}, SINISTRA, T.testo, t); if (cliccato(f, r) && !sc) { prima_ = ora_; schermo_metti(i); torna_a = nx_ora() + 15000; dialogo_apri(f, "Si vede bene?", "Se non rispondi entro 15 secondi lo schermo torna com'era.", NULL, "Sì, tieni così", "No, torna com'era", NULL, 0, va_bene); return 0; } y += 44; }
  return y - y0 + 20;
}
static char tast[24] = "it";
static void tastiera(double x, double y, double l) {
  static const struct { const char *cod, *nome; } K[] = {{"it", "Italiana"}, {"us", "Americana (Stati Uniti)"}, {"gb", "Inglese (Regno Unito)"}, {"fr", "Francese"}, {"de", "Tedesca"}, {"es", "Spagnola"}}; titolo("Tastiera", "Se premendo un tasto esce un altro segno, scegli quella giusta.", &y, x, l);
  for (int i = 0; i < 6; i++) { Rett r = {x, y, l, 42}; bool sc = !strcmp(tast, K[i].cod); if (sc) { prescelto(f, r, 10); icona(f, "spunta", x + l - 32, y + 12, 18, T.testo); } else if (sopra(f, r)) riemp(f, r, 10, velo(T.testo, 0.06)); scrivi_in(f, sc ? MEDIO : SANS, 14, (Rett){x + 14, y, l - 60, 42}, SINISTRA, T.testo, K[i].nome); if (cliccato(f, r)) { snprintf(tast, sizeof tast, "%s", K[i].cod); char p[600]; scrivi_sicuro(nx_config("tastiera", p, sizeof p), tast, strlen(tast)); const char *a[] = {"setxkbmap", tast, NULL}; nx_esegui(a); } y += 44; }
  y += 14; static Campo prova_; scrivi_in(f, MEDIO, 13.5, (Rett){x, y, l, 24}, SINISTRA, T.tenue, "Prova qui"); campo(f, (Rett){x, y + 28, l, 38}, &prova_, "Scrivi qualcosa: è, à, @, €…", NULL); y += 92;
  static const char *const S[][2] = {{"Win", "Menu Start"}, {"F11", "Schermo intero"}, {"Alt+Tab", "Cambia finestra"}, {"Alt+F4", "Chiudi la finestra"}, {"Alt+Spazio", "Menu della finestra"}, {"Win+frecce", "Ingrandisci o affianca"}, {"Win+D", "Mostra il desktop"}, {"Win+M", "Riduci tutto"}, {"Win+Home", "Riduci le altre finestre"}, {"Win+1, 2, 3…", "Programmi della barra"}, {"Win+E", "Gestione file"}, {"Win+I", "Impostazioni"}, {"Win+S", "Cerca"}, {"Win+X", "Menu rapido e spegnimento"}, {"Ctrl+Maiusc+Esc", "Gestione attività"}, {"Alt+F, Fn+F", "Prestazioni: Risparmio, Bilanciate, Massime"}, {"Stamp", "Salva una schermata"}, {"Alt+Stamp", "Schermata della finestra"}, {"F2", "Rinomina"}, {"Canc", "Sposta nel cestino"}, {"Maiusc+Canc", "Elimina per sempre"}, {"Ctrl+Maiusc+N", "Nuova cartella"}, {"Alt+Invio", "Proprietà"}, {"Ctrl+C, X, V", "Copia, taglia, incolla"}, {"Ctrl+Z, Y", "Annulla, ripeti (nel testo)"}, {"Ctrl+F", "Trova"}, {"F5", "Aggiorna (nel testo: ora e data)"}};
  scrivi_in(f, FORTE, 15, (Rett){x, y, l, 24}, SINISTRA, T.testo, "Scorciatoie"); y += 30; for (size_t i = 0; i < sizeof S / sizeof *S; i++) { riemp(f, (Rett){x, y, l, 1}, 0, T.bordo); scrivi_in(f, MONO, 12, (Rett){x, y, 150, 34}, SINISTRA, T.testo, S[i][0]); scrivi_in(f, SANS, 13.5, (Rett){x + 160, y, l - 160, 34}, SINISTRA, T.tenue, S[i][1]); y += 34; }
}
static void riga_info(double x, double *y, double l, const char *a, const char *b) { riemp(f, (Rett){x, *y, l, 1}, 0, T.bordo); scrivi_in(f, SANS, 13.5, (Rett){x, *y, 150, 42}, SINISTRA, T.tenue, a); scrivi_in(f, MEDIO, 13.5, (Rett){x + 150, *y, l - 150, 42}, DESTRA, T.testo, b); *y += 42; }
static void info(double x, double y, double l) {
  char cpu[128] = "sconosciuto", r[256], t[120], a[40], b[40]; long tot = 0, lib = 0; FILE *g = fopen("/proc/cpuinfo", "r"); if (g) { while (fgets(r, sizeof r, g)) if (!strncmp(r, "model name", 10)) { char *p = strchr(r, ':'); if (p) { p[strcspn(p, "\n")] = 0; char *o = cpu; bool sp = true; for (p += 1; *p && o < cpu + 120; p++) { if (*p == ' ' && sp) continue; sp = *p == ' '; *o++ = *p; } *o = 0; } break; } fclose(g); }
  if ((g = fopen("/proc/meminfo", "r"))) { while (fgets(r, sizeof r, g)) { sscanf(r, "MemTotal: %ld", &tot); sscanf(r, "MemAvailable: %ld", &lib); } fclose(g); } titolo("Informazioni", "Cosa c'è dentro questo PC.", &y, x, l);
  if (!f->prova) logo(f->c, x + 26, y + 26, 22, &T); scrivi_in(f, TITOLI, 21, (Rett){x + 64, y + 2, l - 70, 28}, SINISTRA, T.testo, "Nexus OS"); scrivi_in(f, SANS, 13, (Rett){x + 64, y + 28, l - 70, 22}, SINISTRA, T.tenue, "Versione " VERSIONE); y += 72;
  struct utsname u; uname(&u); snprintf(t, sizeof t, "Linux %s", u.release); riga_info(x, &y, l, "Processore", cpu); peso_umano((long long)tot * 1024, a, sizeof a); peso_umano((long long)(tot - lib) * 1024, b, sizeof b); char m[120]; snprintf(m, sizeof m, "%s, in uso %s", a, b); riga_info(x, &y, l, "Memoria", m);
  struct statvfs q; char c[600]; if (!statvfs(casa("", c, sizeof c), &q)) { peso_umano((long long)q.f_bavail * q.f_frsize, a, sizeof a); snprintf(m, sizeof m, "%s", a); riga_info(x, &y, l, "Spazio libero", m); } riga_info(x, &y, l, "Kernel", t); snprintf(m, sizeof m, "%d × %d", DisplayWidth(dpy, schermo), DisplayHeight(dpy, schermo)); riga_info(x, &y, l, "Schermo", m);
  if ((g = fopen("/run/nexus/grafica", "r"))) { if (fgets(r, sizeof r, g)) { r[strcspn(r, "\n")] = 0; riga_info(x, &y, l, "Disegna", r); } fclose(g); }
  g = fopen("/run/nexus/memoria", "r"); if (g) { if (fgets(r, sizeof r, g)) riga_info(x, &y, l, "I tuoi file", strstr(r, "temporanea") ? "Solo in memoria: spariscono allo spegnimento" : "Salvati sul disco"); fclose(g); }
  if ((g = fopen("/run/nexus/perche", "r"))) { if (fgets(r, sizeof r, g) && r[0] != '\n') { r[strcspn(r, "\n")] = 0; riga_info(x, &y, l, "Perché", r); } fclose(g); }
}
// ---------------------------------------------------------------- installare Nexus OS su un disco (il lavoro lo fa radice/usr/share/nexus/installa)
static char disco_scelto[40]; static bool installa_in_corso; static double alto_rete = 400;
static void comanda(const char *t) { int d = open("/run/nexus/comandi", O_WRONLY | O_NONBLOCK | O_CLOEXEC); if (d < 0) { avvisa(f, "Il sistema non risponde: riprova fra poco"); return; } if (write(d, t, strlen(t)) < 0) {} close(d); }
static void conferma_installa(Fin *x, int k, const char *c) { if (k) return; if (strcasecmp(c, "cancella")) { avvisa(f, "Non ho fatto niente: per procedere va scritto CANCELLA"); return; } char t[80]; snprintf(t, sizeof t, "installa %s\n", disco_scelto); installa_in_corso = true; comanda(t); }
static void installa(double x, double y, double l) {
  titolo("Installa e aggiorna", "Mette Nexus OS sul disco di questo PC: parte più veloce e i tuoi file restano anche quando spegni.", &y, x, l); char r[300], m[20] = ""; FILE *g = fopen("/run/nexus/installazione", "r"); r[0] = 0; if (g) { if (fgets(r, sizeof r, g)) r[strcspn(r, "\n")] = 0; fclose(g); }
  if (!strncmp(r, "passo ", 6) || (installa_in_corso && !r[0])) { static const char *const p[] = {"Mi preparo…", "Preparo il disco…", "Preparo lo spazio per i file…", "Copio Nexus OS… può volerci qualche minuto", "Ultimi ritocchi…"}; int k = r[0] ? atoi(r + 6) : 0; if (k < 0 || k > 4) k = 0; riemp(f, (Rett){x, y + 34, l, 8}, 4, velo(T.testo, 0.12)); riemp(f, (Rett){x, y + 34, l * (k + 0.5) / 5, 8}, 4, T.testo); scrivi_in(f, MEDIO, 14, (Rett){x, y, l, 26}, SINISTRA, T.testo, p[k]); scrivi_in(f, SANS, 13, (Rett){x, y + 50, l, 24}, SINISTRA, T.tenue, "Non spegnere il PC."); return; }
  if (!strcmp(r, "fatto")) { scrivi_in(f, FORTE, 16, (Rett){x, y, l, 26}, SINISTRA, T.ok, "Fatto! Nexus OS è installato."); paragrafo(f, SANS, 14, (Rett){x, y + 34, l, 0}, 21, T.testo, "Ora riavvia dal menu Start e togli il CD o la chiavetta mentre il PC si spegne."); return; }
  if (!strcmp(r, "aggiornato")) { scrivi_in(f, FORTE, 16, (Rett){x, y, l, 26}, SINISTRA, T.ok, "Fatto! Il PC è aggiornato."); paragrafo(f, SANS, 14, (Rett){x, y + 34, l, 0}, 21, T.testo, "I tuoi file sono rimasti al loro posto. Riavvia dal menu Start e togli il CD o la chiavetta mentre il PC si spegne."); return; }
  if (!strncmp(r, "errore ", 7)) y += paragrafo(f, MEDIO, 14, (Rett){x, y, l, 0}, 21, T.errore, r + 7) + 14;
  if ((g = fopen("/run/nexus/memoria", "r"))) { if (fgets(m, sizeof m, g)) {} fclose(g); } int n = 0; char vecchia[40], nuova[40], parte[40]; int st = nx_installato(parte, vecchia, nuova);
  if (st) {   // Nexus OS c'e' gia' su questo PC: si aggiorna tenendo i file
    char t[200]; Rett q = {x, y, l, 104}; riemp(f, q, 12, T.superficie); if (st == 1) evidenzia(f, q, 12); else contorno(f, q, 12, T.bordo, 1); scrivi_in(f, FORTE, 15, (Rett){x + 18, y + 12, l - 36, 24}, SINISTRA, T.testo, st == 1 ? "C'è un aggiornamento per questo PC" : "Nexus OS è già su questo PC"); snprintf(t, sizeof t, st == 1 ? "Dalla %s alla %s. I tuoi file restano." : "La versione installata (%s) è già aggiornata.", vecchia, nuova); scrivi_in(f, SANS, 13.5, (Rett){x + 18, y + 36, l - 36, 22}, SINISTRA, T.tenue, t);
    if (tasto(f, (Rett){x + 18, y + 62, st == 1 ? 120 : 150, 32}, st == 1 ? "scarica" : "ricarica", st == 1 ? "Aggiorna" : "Copia di nuovo", st == 1 ? PIENO : CONTORNO)) { char k[80]; snprintf(k, sizeof k, "aggiorna %s\n", parte); installa_in_corso = true; comanda(k); } y += 124;
  }
  g = fopen("/run/nexus/dischi-interi", "r");
  while (g && fgets(r, sizeof r, g) && n < 6) {
    r[strcspn(r, "\n")] = 0; char *s_ = r, *d = strsep(&s_, "|"), *nome = strsep(&s_, "|"), *b = strsep(&s_, "|"), *c = s_; if (!c) continue; char a[40], t[200]; if (st && !n) { scrivi_in(f, FORTE, 14, (Rett){x, y, l, 22}, SINISTRA, T.testo, "Oppure installa da capo, cancellando tutto"); y += 32; } peso_umano(atoll(b), a, sizeof a); bool win = !strcmp(c, "windows"), vuoto = !strcmp(c, "vuoto");
    snprintf(t, sizeof t, "%s · %s", a, win ? "contiene Windows" : !strcmp(c, "nexus") ? "contiene Nexus OS e i tuoi file" : vuoto ? "vuoto" : "contiene dei file"); Rett q = {x, y, l, 68}; riemp(f, q, 12, velo(T.testo, 0.045)); contorno(f, q, 12, velo(T.testo, 0.11), 1); icona(f, "disco", x + 16, y + 22, 24, T.testo); scrivi_in(f, MEDIO, 14, (Rett){x + 54, y + 12, l - 190, 22}, SINISTRA, T.testo, nome); scrivi_in(f, SANS, 13, (Rett){x + 54, y + 34, l - 190, 22}, SINISTRA, win ? T.attenzione : T.tenue, t);
    if (tasto(f, (Rett){x + l - 122, y + 17, 106, 34}, NULL, "Installa qui", CONTORNO)) { snprintf(disco_scelto, sizeof disco_scelto, "%s", d); snprintf(t, sizeof t, "Tutto quello che c'è su “%s” (%s)%s verrà cancellato per sempre. Se sei sicuro, scrivi CANCELLA qui sotto.", nome, a, win ? ", compreso Windows," : !strcmp(c, "nexus") ? ", compresi i tuoi file di Nexus OS," : ""); dialogo_apri(f, "Cancellare tutto il disco?", t, "", "Cancella e installa", "Annulla", NULL, 1, conferma_installa); }
    y += 78; n++;
  }
  if (g) fclose(g); if (!n && !st) paragrafo(f, SANS, 14, (Rett){x, y, l, 0}, 21, T.tenue, !strncmp(m, "disco", 5) ? "Non ci sono altri dischi. I tuoi file sono già salvati sul disco da cui è partito il PC." : "Non ho trovato nessun disco su cui installare.");
}
// ---------------------------------------------------------------- rete: il cavo e il Wi-Fi (il lavoro lo fa radice/usr/share/nexus/rete)
static char wifi_scelto[80], wifi_nome[80];
static void da_esa(const char *h, char *o, size_t n) { size_t k = 0; unsigned v; while (h[0] && h[1] && k + 1 < n && sscanf(h, "%2x", &v) == 1) { o[k++] = v < 32 ? ' ' : v; h += 2; } o[k] = 0; }
static void con_password(Fin *x, int k, const char *c) {
  if (k) return; size_t n = strlen(c); if (n < 8 || n > 63) { avvisa(f, "La password del Wi-Fi ha da 8 a 63 caratteri"); return; } for (const char *q = c; *q; q++) if (*q < 32 || *q > 126) { avvisa(f, "La password del Wi-Fi non può contenere lettere accentate"); return; }
  char t[300]; int l = snprintf(t, sizeof t, "wifi-collega %s ", wifi_scelto); for (const char *q = c; *q; q++) l += snprintf(t + l, sizeof t - l, "%02x", (unsigned char)*q); snprintf(t + l, sizeof t - l, "\n"); comanda(t); explicit_bzero(t, sizeof t); avvisa(f, "Mi collego a %.40s…", wifi_nome);
}
static void rete_(double x, double y, double l) {
  double y0 = y; titolo("Rete", "Con il cavo si collega da solo. Per il Wi-Fi scegli la tua rete e scrivi la password del modem.", &y, x, l); char r[300], t[200], unita[80] = "", *c[6]; bool wifi = false, sbagliata = false; int n = 0; FILE *g = fopen("/run/nexus/rete", "r");
  while (g && fgets(r, sizeof r, g)) {
    r[strcspn(r, "\n")] = 0; char *s_ = r; for (int i = 0; i < 6; i++) { c[i] = strsep(&s_, "|"); if (!c[i]) c[i] = ""; } bool w = !strcmp(c[0], "wifi"), ok = !strcmp(c[2], "collegato"); wifi |= w; sbagliata |= !strcmp(c[2], "password"); char nome[80] = ""; if (w) { da_esa(c[4], nome, sizeof nome); if (*c[4]) snprintf(unita, sizeof unita, "%s", c[4]); }
    if (ok) snprintf(t, sizeof t, "Collegato%s%s · indirizzo %s", *nome ? " a " : "", nome, c[3]); else snprintf(t, sizeof t, "%s", !strcmp(c[2], "attesa") ? "Mi sto collegando…" : !strcmp(c[2], "password") ? "La password non è giusta: scegli la rete e riscrivila" : !strcmp(c[2], "spento") ? "Il Wi-Fi è spento con il tasto o l'interruttore del portatile" : w ? "Non collegato: scegli una rete qui sotto" : "Nessun cavo collegato");
    Rett q = {x, y, l, 62}; riemp(f, q, 12, T.superficie); contorno(f, q, 12, ok ? velo(T.ok, 0.6) : T.bordo, 1); icona(f, w ? "wifi" : "rete", x + 16, y + 20, 22, ok ? T.ok : T.tenue); scrivi_in(f, MEDIO, 14, (Rett){x + 52, y + 10, l - 60, 22}, SINISTRA, T.testo, w ? "Wi-Fi" : "Cavo"); scrivi_in(f, SANS, 13, (Rett){x + 52, y + 31, l - 60, 20}, SINISTRA, !strcmp(c[2], "password") ? T.errore : T.tenue, t); y += 72; n++;
  }
  if (g) fclose(g); if (!n) y += paragrafo(f, SANS, 14, (Rett){x, y, l, 0}, 21, T.tenue, "Non vedo nessuna scheda di rete che so usare. Se ne hai una esterna, collegala: compare qui da sola. Se le manca il driver, lo trovi nella pagina Driver.") + 10;
  if ((g = fopen("/run/nexus/rete-auto", "r"))) {   // c'e' solo nella versione a 32 bit
    char a[8] = ""; if (fgets(a, sizeof a, g)) {} fclose(g); static int chiesto = -1; static double fino; bool ac = *a == 's'; if (chiesto >= 0) { if (chiesto == ac || nx_ora() > fino) chiesto = -1; else ac = chiesto; }
    Rett q = {x, y, l, 58}; riemp(f, q, 12, velo(T.testo, sopra(f, q) ? 0.08 : 0.045)); contorno(f, q, 12, velo(T.testo, 0.11), 1); scrivi_in(f, MEDIO, 14, (Rett){x + 16, y + 9, l - 90, 22}, SINISTRA, T.testo, "Connessione automatica"); scrivi_in(f, SANS, 12.5, (Rett){x + 16, y + 29, l - 90, 20}, SINISTRA, T.tenue, "Quando accendi il PC si collega da solo alle reti salvate."); interruttore((Rett){x + l - 58, y + 18, 40, 22}, ac);
    if (cliccato(f, q)) { chiesto = !ac; fino = nx_ora() + 6000; comanda(ac ? "wifi-auto no\n" : "wifi-auto si\n"); } y += 72;
  }
  if (wifi) {
    y += 6; scrivi_in(f, FORTE, 15, (Rett){x, y, l, 24}, SINISTRA, T.testo, "Reti Wi-Fi vicine"); if (tasto(f, (Rett){x + l - 110, y - 4, 110, 32}, "ricarica", "Cerca", CONTORNO)) { comanda("wifi-cerca\n"); avvisa(f, "Cerco le reti…"); } y += 36; n = 0; g = fopen("/run/nexus/wifi", "r");
    while (g && fgets(r, sizeof r, g)) {
      r[strcspn(r, "\n")] = 0; char *s_ = r; for (int i = 0; i < 4; i++) { c[i] = strsep(&s_, "|"); if (!c[i]) c[i] = ""; } char nome[80]; da_esa(c[0], nome, sizeof nome); int sg = atoi(c[1]), tipo = atoi(c[2]); bool nota = *c[3] == '1' && !(sbagliata && !strcmp(wifi_scelto, c[0])), qui = *unita && !strcmp(unita, c[0]); Rett q = {x, y, l, 44}; if (qui) { prescelto(f, q, 10); } else if (sopra(f, q)) riemp(f, q, 10, velo(T.testo, 0.06));
      icona(f, "wifi", x + 14, y + 13, 18, velo(T.testo, sg > 66 ? 1 : sg > 33 ? 0.65 : 0.35)); scrivi_in(f, qui ? MEDIO : SANS, 14, (Rett){x + 46, y, l - 230, 44}, SINISTRA, T.testo, nome); scrivi_in(f, SANS, 12.5, (Rett){x + l - 180, y, 100, 44}, DESTRA, T.tenue, qui ? "collegata" : tipo == 2 ? "vecchia (WEP)" : tipo == 3 ? "aziendale" : nota ? "salvata" : ""); if (tipo) icona(f, "lucchetto", x + l - 66, y + 14, 15, T.tenue); bool via = false;
      if (nota && tasto(f, (Rett){x + l - 40, y + 7, 30, 30}, "x", NULL, PIATTO)) { snprintf(t, sizeof t, "wifi-dimentica %s\n", c[0]); comanda(t); avvisa(f, "Ho dimenticato %.40s", nome); via = true; }
      if (!via && cliccato(f, q) && !qui) { snprintf(wifi_scelto, sizeof wifi_scelto, "%s", c[0]); snprintf(wifi_nome, sizeof wifi_nome, "%s", nome); if (tipo == 2 || tipo == 3) avvisa(f, tipo == 2 ? "Questa rete usa una protezione troppo vecchia e insicura" : "Le reti aziendali non sono ancora supportate"); else if (nota || !tipo) { snprintf(t, sizeof t, nota ? "wifi-entra %s\n" : "wifi-collega %s\n", c[0]); comanda(t); avvisa(f, "Mi collego a %.40s…", nome); } else { snprintf(t, sizeof t, "Wi-Fi “%.60s”", nome); dialogo_apri(f, t, "Scrivi la password: di solito è sull'etichetta del modem.", "", "Collega", "Annulla", NULL, 0, con_password); } }
      y += 46; n++;
    }
    if (g) fclose(g); if (!n) { scrivi_in(f, SANS, 13.5, (Rett){x, y, l, 24}, SINISTRA, T.tenue, "Sto cercando…"); y += 30; }
  }
  if (!f->prova) alto_rete = y - y0 + 40;
}
// ---------------------------------------------------------------- driver: quelli che si scaricano e quelli gia' dentro (il lavoro lo fa radice/usr/share/nexus/driver)
static double alto_driver = 400;
static void driver_(double x, double y, double l) {
  double y0 = y; titolo("Driver", negozio(NULL) ? "Nexus controlla sempre le schede di questo PC: se manca un driver lo scarica da solo, appena c'è Internet. Da qui puoi anche farlo tu." : "Quasi tutti sono già nel sistema. Quelli che mancano li scarichi da qui, se ti servono: restano anche dopo gli aggiornamenti.", &y, x, l); char r[500], t[300]; int n = 0; bool occupato = false;
  FILE *g = fopen("/run/nexus/driver-corso", "r"); if (g) { occupato = true; fclose(g); }
  for (int giro = 0; giro < 2; giro++) {
    if (giro) y += 14; scrivi_in(f, FORTE, 15, (Rett){x, y, l, 24}, SINISTRA, T.testo, giro ? "Già dentro" : "Da scaricare"); y += 34; if (!(g = fopen("/run/nexus/driver", "r"))) break;
    while (fgets(r, sizeof r, g)) {
      r[strcspn(r, "\n")] = 0; char *s_ = r, *c[7]; for (int i = 0; i < 7; i++) { c[i] = strsep(&s_, "|"); if (!c[i]) c[i] = ""; } bool dentro = !strcmp(c[3], "dentro"), qui = *c[5] == '1', si = !strcmp(c[3], "si"), corre = !strcmp(c[3], "scarico"), serve = !strcmp(c[3], "serve"); if (dentro != giro) continue; n++;
      double a = dentro ? 52 : 66; Rett q = {x, y, l, a}; riemp(f, q, 12, velo(T.testo, 0.045)); contorno(f, q, 12, serve ? velo(T.attenzione, 0.7) : velo(T.testo, 0.11), 1); double lt = l - (dentro ? 150 : 170), yt = y + (a - 42) / 2;
      scrivi_in(f, MEDIO, 14, (Rett){x + 16, yt, lt, 22}, SINISTRA, T.testo, c[1]); snprintf(t, sizeof t, "%s", corre ? "Lo sto scaricando… puoi continuare a usare il PC" : *c[6] ? c[6] : serve ? "Il tuo PC ha questa scheda e le manca il driver" : c[2]); scrivi_in(f, SANS, 12.5, (Rett){x + 16, yt + 21, lt, 20}, SINISTRA, *c[6] && !corre ? T.errore : serve ? T.attenzione : T.tenue, t);
      if (dentro) { if (qui) { scrivi_in(f, MEDIO, 12.5, (Rett){x + l - 140, y, 96, a}, DESTRA, T.ok, "In uso qui"); icona(f, "spunta", x + l - 34, y + a / 2 - 8, 16, T.ok); } }
      else if (si) { if (tasto_spento(f, (Rett){x + l - 116, y + 16, 100, 34}, "cestino", "Togli", CONTORNO, occupato)) { snprintf(t, sizeof t, "driver-togli %.20s\n", c[0]); comanda(t); avvisa(f, "Tolto. Vale dal prossimo riavvio"); } }
      else { if (corre) strcpy(t, "Attendi…"); else snprintf(t, sizeof t, "%s MB", c[4]); if (tasto_spento(f, (Rett){x + l - 116, y + 16, 100, 34}, corre ? NULL : "scarica", t, serve ? PIENO : CONTORNO, occupato)) { snprintf(t, sizeof t, "driver-scarica %.20s\n", c[0]); comanda(t); avvisa(f, "Scarico %.60s…", c[1]); } }
      y += a + 8;
    }
    fclose(g);
  }
  if (!n) y += paragrafo(f, SANS, 14, (Rett){x, y, l, 0}, 21, T.tenue, "Sto guardando quali schede ha questo PC…") + 10;
  if (!f->prova) alto_driver = y - y0 + 40;
}
// ---------------------------------------------------------------- suono: volume, scheda da usare, prova
static void suono_(double x, double y, double l) {
  titolo("Suono", "Il volume si cambia anche dalla barra e con i tasti della tastiera.", &y, x, l); char p[600], r[300]; int vol = 70, mu = 0; FILE *g = fopen(nx_config("volume", p, sizeof p), "r"); if (g) { if (fscanf(g, "%d %d", &vol, &mu) < 1) vol = 70; fclose(g); }
  static bool preso; static int mio = -1; if (mio >= 0) vol = mio; Rett b = {x + 34, y + 12, l - 90, 6}, z = {x + 26, y, l - 74, 30}; icona(f, mu || !vol ? "muto" : "volume", x, y + 5, 20, T.testo); riemp(f, b, 3, velo(T.testo, 0.16)); riemp(f, (Rett){b.x, b.y, b.l * vol / 100, 6}, 3, T.testo); if (!f->prova) { cairo_set_source_rgb(f->c, T.testo.r, T.testo.g, T.testo.b); cairo_arc(f->c, b.x + b.l * vol / 100, b.y + 3, 8, 0, 2 * M_PI); cairo_fill(f->c); } snprintf(r, sizeof r, "%d%%", vol); scrivi_in(f, MEDIO, 13.5, (Rett){x + l - 50, y, 50, 30}, DESTRA, T.testo, r);
  if (f->prova) { if (f->giu && sopra(f, z)) preso = true; if (preso) { mio = (int)round(fmax(0, fmin(1, (f->mx - b.x) / b.l)) * 100); f->sporca = true; if (f->su || !f->premuto) { preso = false; snprintf(r, sizeof r, "%d 0", mio); scrivi_sicuro(p, r, strlen(r)); XChangeProperty(dpy, radice, XInternAtom(dpy, "_NEXUS_VOLUME", False), XA_STRING, 8, PropModeReplace, (unsigned char *)r, strlen(r)); XFlush(dpy); mio = -1; } } }
  y += 46; if (tasto(f, (Rett){x, y, 150, 34}, "musica", "Prova il suono", CONTORNO)) { static const char *const a[] = {"aplay", "-q", "/usr/share/nexus/prova.wav", NULL}; nx_esegui(a); } y += 58; scrivi_in(f, FORTE, 14, (Rett){x, y, l, 22}, SINISTRA, T.testo, "Da dove esce"); y += 30; int n = 0; g = fopen("/run/nexus/suono", "r");
  while (g && fgets(r, sizeof r, g)) { r[strcspn(r, "\n")] = 0; char *s_ = r, *num = strsep(&s_, "|"), *nome = strsep(&s_, "|"); if (!s_) continue; bool sc = *s_ == '1'; Rett q = {x, y, l, 42}; if (sc) { prescelto(f, q, 10); icona(f, "spunta", x + l - 32, y + 12, 18, T.testo); } else if (sopra(f, q)) riemp(f, q, 10, velo(T.testo, 0.06)); scrivi_in(f, sc ? MEDIO : SANS, 14, (Rett){x + 14, y, l - 60, 42}, SINISTRA, T.testo, nome); if (cliccato(f, q) && !sc) { char t[60]; snprintf(t, sizeof t, "suono %.8s\n", num); comanda(t); avvisa(f, "Fatto. I programmi già aperti vanno riavviati"); } y += 46; n++; }
  if (g) fclose(g); if (!n) paragrafo(f, SANS, 14, (Rett){x, y, l, 0}, 21, T.tenue, "Non ho trovato nessuna scheda audio. In Gestione attività → Componenti si vede se le manca il driver.");
}
// ---------------------------------------------------------------- data e ora: si cambia con i tasti + e -
static struct tm quando; static bool ora_toccata;
static void data_ora(double x, double y, double l) {
  titolo("Data e ora", "Se il PC le perde ogni volta che stacchi la corrente, la pila della scheda madre è scarica (di solito una CR2032).", &y, x, l); if (!ora_toccata) { time_t t = time(NULL); quando = *localtime(&t); }
  static const char *const M[] = {"gennaio", "febbraio", "marzo", "aprile", "maggio", "giugno", "luglio", "agosto", "settembre", "ottobre", "novembre", "dicembre"}; static const char *const N[] = {"Giorno", "Mese", "Anno", "Ora", "Minuti"}; char v[5][16]; snprintf(v[0], 16, "%d", quando.tm_mday); snprintf(v[1], 16, "%s", M[quando.tm_mon]); snprintf(v[2], 16, "%d", quando.tm_year + 1900); snprintf(v[3], 16, "%02d", quando.tm_hour); snprintf(v[4], 16, "%02d", quando.tm_min);
  for (int i = 0; i < 5; i++) {
    riemp(f, (Rett){x, y, l, 1}, 0, T.bordo); scrivi_in(f, SANS, 14, (Rett){x, y, 120, 46}, SINISTRA, T.tenue, N[i]); int d = tasto(f, (Rett){x + l - 184, y + 6, 34, 34}, "meno", NULL, CONTORNO) ? -1 : 0; scrivi_in(f, MEDIO, 15, (Rett){x + l - 148, y, 112, 46}, CENTRO, T.testo, v[i]); if (tasto(f, (Rett){x + l - 34, y + 6, 34, 34}, "piu", NULL, CONTORNO)) d = 1; y += 46;
    if (d) { ora_toccata = true; if (i == 0) quando.tm_mday += d; else if (i == 1) { quando.tm_mon += d; if (quando.tm_mday > 28) quando.tm_mday = 28; } else if (i == 2) quando.tm_year += d; else if (i == 3) quando.tm_hour += d; else quando.tm_min += d; quando.tm_isdst = -1; if (quando.tm_year < 126) quando.tm_year = 126; if (quando.tm_year > 199) quando.tm_year = 199; mktime(&quando); f->sporca = true; }
  }
  y += 14; if (tasto_spento(f, (Rett){x, y, 110, 36}, "spunta", "Imposta", PIENO, !ora_toccata)) { char t[60]; strftime(t, sizeof t, "ora %Y-%m-%d %H:%M\n", &quando); comanda(t); ora_toccata = false; avvisa(f, "Fatto"); }
}
// ---------------------------------------------------------------- pulizia: cosa occupa spazio nei file dell'utente. Niente si cancella senza conferma.
#define N_GRANDI 12
static bool pul_vista, pul_lavora; static struct { char p[PATH_MAX]; off_t peso; time_t quando; } grandi[N_GRANDI]; static int n_grandi, pul_cosa; static long long pul_cestino, pul_cache; static char pul_casa[600], pul_dir[2][600];
static int pul_guarda(const char *p, const struct stat *st, int tipo, struct FTW *w) {
  if (tipo != FTW_F) return 0; for (int i = 0; i < 2; i++) { size_t n = strlen(pul_dir[i]); if (!strncmp(p, pul_dir[i], n) && p[n] == '/') { *(i ? &pul_cache : &pul_cestino) += (long long)st->st_blocks * 512; return 0; } }
  if (strstr(p + strlen(pul_casa), "/.") || st->st_size < 1 << 20) return 0; int k = n_grandi; while (k > 0 && grandi[k - 1].peso < st->st_size) k--; if (k >= N_GRANDI) return 0;   // (i file nascosti sono dei programmi: non si propongono)
  if (n_grandi < N_GRANDI) n_grandi++; memmove(&grandi[k + 1], &grandi[k], (n_grandi - 1 - k) * sizeof *grandi); snprintf(grandi[k].p, PATH_MAX, "%s", p); grandi[k].peso = st->st_size; grandi[k].quando = st->st_mtime; return 0;
}
static void pul_leggi(void) { pul_vista = true; n_grandi = 0; pul_cestino = pul_cache = 0; casa("", pul_casa, sizeof pul_casa); size_t n = strlen(pul_casa); while (n > 1 && pul_casa[n - 1] == '/') pul_casa[--n] = 0; snprintf(pul_dir[0], 600, "%s", cestino_file()); casa(".cache", pul_dir[1], 600); nftw(pul_casa, pul_guarda, 32, FTW_PHYS | FTW_MOUNT); }
static void pul_fatto(void *d, const char *errore) { pul_lavora = pul_vista = false; f->sporca = true; if (errore) avvisa(f, "%s", errore); else avvisa(f, "Fatto"); }
static void pul_conferma(Fin *x, int k, const char *t) {
  if (k || pul_lavora) return; Elem *v; int n = elenca(pul_dir[pul_cosa], &v), m = 0; if (n <= 0) return; char **q = calloc(n, sizeof *q); for (int i = 0; i < n; i++) if (asprintf(&q[m], "%s/%s", pul_dir[pul_cosa], v[i].nome) > 0) m++;
  pul_lavora = m && operazione(ELIMINA, q, m, NULL, pul_fatto, NULL); for (int i = 0; i < m; i++) free(q[i]); free(q); free(v);
}
static void pulizia(double x, double y, double l) {
  if (!pul_vista && !pul_lavora) pul_leggi(); char a[40], t[200]; struct statvfs q; titolo("Pulizia", "Quello che occupa spazio tra i tuoi file. Decidi tu cosa togliere.", &y, x, l);
  if (!statvfs(pul_casa, &q)) { peso_umano((long long)q.f_bavail * q.f_frsize, a, sizeof a); snprintf(t, sizeof t, "Spazio libero: %s", a); scrivi_in(f, MEDIO, 14, (Rett){x, y, l, 24}, SINISTRA, T.testo, t); y += 34; }
  for (int i = 0; i < 2; i++) {
    Rett r = {x, y, l, 62}; riemp(f, r, 12, velo(T.testo, 0.045)); contorno(f, r, 12, velo(T.testo, 0.11), 1); long long b = i ? pul_cache : pul_cestino; peso_umano(b, a, sizeof a); snprintf(t, sizeof t, i ? "%s · copie che Firefox si rifà da solo" : "%s", b ? a : "Vuoto"); if (i && !b) strcpy(t, "Niente da pulire");
    icona(f, i ? "ricarica" : "cestino", x + 16, y + 20, 22, T.tenue); scrivi_in(f, MEDIO, 14, (Rett){x + 52, y + 10, l - 180, 22}, SINISTRA, T.testo, i ? "File temporanei" : "Cestino"); scrivi_in(f, SANS, 12.5, (Rett){x + 52, y + 31, l - 180, 20}, SINISTRA, T.tenue, t);
    if (tasto_spento(f, (Rett){x + l - 106, y + 14, 90, 34}, NULL, i ? "Pulisci" : "Svuota", CONTORNO, !b || pul_lavora)) { pul_cosa = i; dialogo_apri(f, i ? "Pulire i file temporanei?" : "Svuotare il cestino?", i ? "I tuoi file non si toccano. Se Firefox è aperto, chiudilo prima." : "Tutto quello che c'è dentro sparirà per sempre.", NULL, i ? "Pulisci" : "Svuota", "Annulla", NULL, 1, pul_conferma); return; } y += 72;
  }
  y += 6; scrivi_in(f, FORTE, 15, (Rett){x, y, l, 24}, SINISTRA, T.testo, "I file più grandi"); y += 32; if (!n_grandi) scrivi_in(f, SANS, 13.5, (Rett){x, y, l, 24}, SINISTRA, T.tenue, "Nessun file sopra 1 MB.");
  for (int i = 0; i < n_grandi; i++) {
    const char *nome = strrchr(grandi[i].p, '/') + 1; char d[20]; int c = (int)(nome - grandi[i].p) - (int)strlen(pul_casa) - 2; strftime(d, sizeof d, "%d/%m/%Y", localtime(&grandi[i].quando)); peso_umano(grandi[i].peso, a, sizeof a); snprintf(t, sizeof t, "%s · %s · %.*s", a, d, c > 0 ? (c > 90 ? 90 : c) : 0, grandi[i].p + strlen(pul_casa) + 1);
    riemp(f, (Rett){x, y, l, 1}, 0, T.bordo); scrivi_in(f, MEDIO, 13.5, (Rett){x, y + 5, l - 50, 20}, SINISTRA, T.testo, nome); scrivi_in(f, SANS, 12, (Rett){x, y + 24, l - 50, 18}, SINISTRA, T.tenue, t);
    if (tasto_spento(f, (Rett){x + l - 36, y + 7, 34, 34}, "cestino", NULL, PIATTO, pul_lavora)) { char *v[] = {grandi[i].p}; pul_lavora = operazione(CESTINA, v, 1, NULL, pul_fatto, NULL); return; } y += 48;
  }
}
// ---------------------------------------------------------------- il nome che si vede quando si entra
static bool utente_letto;
static void utente(double x, double y, double l) {
  static Campo c; static char ora[128]; if (!utente_letto) { utente_letto = true; nome_utente(ora, sizeof ora); campo_metti(&c, ora); }
  titolo("Utente", "Il tuo nome si vede quando accendi il PC e nel menu Start.", &y, x, l); riemp(f, (Rett){x, y, 72, 72}, 36, velo(T.testo, 0.1)); contorno(f, (Rett){x, y, 72, 72}, 36, velo(T.testo, 0.25), 1); char z[12]; snprintf(z, sizeof z, "%.*s", c.t[0] ? u8_avanti(c.t, 0, strlen(c.t)) : 0, c.t); if (z[0] >= 'a' && z[0] <= 'z') z[0] -= 32;
  if (z[0]) scrivi_in(f, TITOLI, 31, (Rett){x, y, 72, 72}, CENTRO, T.testo, z); else icona(f, "persona", x + 20, y + 20, 32, T.testo);
  scrivi_in(f, MEDIO, 13.5, (Rett){x + 90, y + 2, l - 90, 22}, SINISTRA, T.tenue, "Il tuo nome"); double w = fmin(280, l - 90 - 100); campo(f, (Rett){x + 90, y + 28, w, 38}, &c, "Come ti chiami?", NULL); bool cambiato = strcmp(c.t, ora);
  if (tasto_spento(f, (Rett){x + 90 + w + 10, y + 28, 84, 38}, NULL, "Salva", PIENO, !cambiato) || (cambiato && f->prova && f->fuoco == &c && premuto(f, XK_Return, 0))) { nome_utente_salva(c.t); nome_utente(ora, sizeof ora); campo_metti(&c, ora); avvisa(f, ora[0] ? "Fatto. Ciao, %s!" : "Fatto", ora); }
}
static void vai_a(int i) { if (i < 0 || i >= N_PAG) return; pagina = i; s.y = 0; if (i == 1) comanda("driver-elenco\n"); if (i == 4) foto_leggi(); if (i == 9) pul_vista = false; if (i == N_PAG - 1) utente_letto = false; if (i == 5) schermo_leggi(); f->fuoco = NULL; }
static void disegna(Fin *x) {
  bool st = f->l < 600; double lat = st ? 56 : 200; fondo(f, (Rett){0, 0, f->l, f->a}, FONDO); fondo(f, (Rett){0, 0, lat, f->a}, LATO); riemp(f, (Rett){lat - 1, 0, 1, f->a}, 0, T.bordo);
  for (int i = 0; i < N_PAG; i++) { Rett r = {8, 14 + i * 40, lat - 16, 36}; bool sc = pagina == i; if (sc) { prescelto(f, r, 9); } else if (sopra(f, r)) riemp(f, r, 9, velo(T.testo, 0.06)); icona(f, PAG[i].ico, r.x + 11, r.y + 9, 18, sc ? T.testo : T.tenue); if (!st) scrivi_in(f, sc ? MEDIO : SANS, 14, (Rett){r.x + 40, r.y, r.l - 46, 36}, SINISTRA, T.testo, PAG[i].nome); if (cliccato(f, r)) vai_a(i); }
  double l = fmin(620, f->l - lat - 56), xx = lat + 28; static double alto[N_PAG] = {400, 400, 420, 540, 600, 400, 1470, 430, 640, 760, 552, 360}; alto[0] = alto_rete; alto[1] = alto_driver; Rett z = {lat, 0, f->l - lat, f->a}; scorrevole(f, z, &s, alto[pagina]); taglia(f, z); double y = 22 - s.y, h;
  switch (pagina) { case 0: rete_(xx, y, l); break; case 1: driver_(xx, y, l); break; case 2: suono_(xx, y, l); break; case 3: aspetto(xx, y, l); break; case 4: h = sfondo(xx, y, l) + 22; if (h != alto[4]) { alto[4] = h; } break; case 5: h = schermo_(xx, y, l); if (h > 0) alto[5] = h + 22; break; case 6: tastiera(xx, y, l); break; case 7: data_ora(xx, y, l); break; case 8: installa(xx, y, l); break; case 9: pulizia(xx, y, l); break; case 10: info(xx, y, l); break; default: utente(xx, y, l); } ritaglio_fine(f);
}
static void tema_nuovo(void) { sfondo_leggi(scelta, sizeof scelta); sfondi_rifai(); }
static void aggiorna(void *d) { if (pagina >= 7 || pagina < 3) f->sporca = true; }
int impostazioni(const char *quale) {
  char p[600]; FILE *g = fopen(nx_config("tastiera", p, sizeof p), "r"); if (g) { if (fscanf(g, "%15s", tast) < 1) strcpy(tast, "it"); fclose(g); } pagina = 3; static const char *const COD[] = {"rete", "driver", "suono", "aspetto", "sfondo", "schermo", "tastiera", "data", "installa", "pulizia", "info", "utente"}; for (int i = 0; quale && i < N_PAG; i++) if (!strcmp(quale, COD[i])) pagina = i; if (nx_unico("impostazioni", quale ? pagina : -1)) return 0; if (pagina < 0 || pagina >= N_PAG) pagina = 0;
  f = fin_nuova("Impostazioni", "impostazioni", 780, 560, NORMALE, disegna, NULL); nx_unico_sono(f, "impostazioni", vai_a); nx_tema_cambiato = tema_nuovo; tema_nuovo(); foto_leggi(); schermo_leggi(); nx_ogni(500, ogni_secondo, NULL); nx_ogni(1500, aggiorna, NULL); fin_mostra(f, true); nx_ciclo(); return 0;
}
