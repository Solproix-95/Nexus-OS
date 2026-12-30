// Il Nexus Store: le app da scaricare. Scaricare e aprire lo fa radice-x64/usr/share/nexus/negozio.
#define _GNU_SOURCE
#include "file.h"
#include "negozio.h"
#include <strings.h>
#include <unistd.h>
#define DOVE "/usr/share/nexus/negozio"
#define STATO "/tmp/.nexus-negozio/stato"
#define MAX_APP 80
static App app[MAX_APP]; static int n_app = -1;
int negozio(const App **v) {
  if (n_app < 0) { n_app = 0; char r[400]; FILE *g = fopen(DOVE ".elenco", "r"); while (g && n_app < MAX_APP && fgets(r, sizeof r, g)) { if (*r == '#') continue; r[strcspn(r, "\n")] = 0; char *s = r, *c[6]; int n = 0; while (n < 6 && s) c[n++] = strsep(&s, "|"); if (n < 6) continue; App *a = &app[n_app++]; snprintf(a->id, sizeof a->id, "%s", c[0]); snprintf(a->nome, sizeof a->nome, "%s", c[1]); snprintf(a->cosa, sizeof a->cosa, "%s", c[2]); snprintf(a->cat, sizeof a->cat, "%s", c[3]); a->mb = atoi(c[4]); snprintf(a->classe, sizeof a->classe, "%s", c[5]); } if (g) fclose(g); }
  if (v) *v = app; return n_app;
}
bool negozio_ha(const App *a) { char b[600], p[800]; snprintf(p, sizeof p, "%s/%s/current", casa(".local/share/flatpak/app", b, sizeof b), a->id); return !access(p, F_OK); }
void negozio_fa(const char *cosa, const App *a) { const char *v[] = {DOVE, cosa, a->id, NULL}; nx_esegui(v); }
bool negozio_icona(cairo_t *c, const char *nome, double x, double y, double lato) {
  static cairo_surface_t *ic[MAX_APP]; static bool provata[MAX_APP]; int n = negozio(NULL), i = 0; while (i < n && strcmp(app[i].id, nome) && strcasecmp(app[i].classe, nome)) i++; if (i == n) return false;
  if (!provata[i]) { provata[i] = true; char p[300]; snprintf(p, sizeof p, DOVE ".icone/%s.png", app[i].id); ic[i] = cairo_image_surface_create_from_png(p); if (cairo_surface_status(ic[i])) { cairo_surface_destroy(ic[i]); ic[i] = NULL; } }
  if (!ic[i]) return false; double k = lato / cairo_image_surface_get_width(ic[i]); cairo_save(c); cairo_translate(c, x, y); cairo_scale(c, k, k); cairo_set_source_surface(c, ic[i], 0, 0); cairo_pattern_set_filter(cairo_get_source(c), CAIRO_FILTER_GOOD); cairo_paint(c); cairo_restore(c); return true;
}
// ---------------------------------------------------------------- la finestra
static Fin *f; static Scorri s; static Campo cerca; static const App *scelta; static char ora_id[80], ora_cosa[16], ora_testo[200]; static double chiesto; static char chiesto_id[80];
static void leggi_stato(void) { char r[400]; ora_id[0] = ora_cosa[0] = ora_testo[0] = 0; FILE *g = fopen(STATO, "r"); if (!g) return; if (fgets(r, sizeof r, g)) { r[strcspn(r, "\n")] = 0; char *q = r, *a = strsep(&q, "|"), *b = strsep(&q, "|"); if (b) { snprintf(ora_id, sizeof ora_id, "%s", a); snprintf(ora_cosa, sizeof ora_cosa, "%s", b); snprintf(ora_testo, sizeof ora_testo, "%s", q ? q : ""); } } fclose(g); }
static bool lavora(void) { return !access("/tmp/.nexus-negozio/blocco", F_OK) || nx_ora() < chiesto; }
static void fa(const char *cosa, const App *a) { unlink(STATO); snprintf(chiesto_id, sizeof chiesto_id, "%s", a->id); chiesto = nx_ora() + 2500; negozio_fa(cosa, a); f->sporca = true; }
static void togli_si(Fin *x, int k, const char *c) { if (!k && scelta) fa("togli", scelta); }
static void disegna(Fin *x) {
  fondo(f, (Rett){0, 0, f->l, f->a}, FONDO); double m = 24, l = f->l - 2 * m, y; bool occ = lavora(); if (f->prova && !occ) leggi_stato();
  Rett z = {0, 76, f->l, f->a - 76}; static double alto = 900; scorrevole(f, z, &s, alto); taglia(f, z); y = z.y + 4 - s.y; int col = fmax(1, floor((l + 12) / 330)); double w = floor((l - 12 * (col - 1)) / col), y0 = y; int trovate = 0;
  if (!cerca.t[0]) { y += paragrafo(f, SANS, 13, (Rett){m, y, l, 0}, 19, T.tenue, "Le app arrivano da Flathub. La prima che installi scarica anche i pezzi in comune, quindi ci mette di più; le altre sono più svelte.") + 14; }
  for (int i = 0; i < n_app; i++) {
    if (i && !strcmp(app[i].cat, app[i - 1].cat)) continue; int k = 0;   // una categoria alla volta
    for (int j = i; j < n_app && !strcmp(app[j].cat, app[i].cat); j++) {
      const App *a = &app[j]; if (cerca.t[0] && !strcasestr(a->nome, cerca.t) && !strcasestr(a->cosa, cerca.t) && !strcasestr(a->cat, cerca.t)) continue;
      if (!k) { scrivi_in(f, FORTE, 15, (Rett){m, y, l, 24}, SINISTRA, T.testo, a->cat); y += 32; } Rett r = {m + k % col * (w + 12), y + k / col * 90, w, 78}; k++; trovate++;
      if (r.y > z.y + z.a || r.y + r.a < z.y) continue; bool ha = negozio_ha(a), suo = !strcmp(ora_id, a->id), corre = occ && (suo || !strcmp(chiesto_id, a->id)); riemp(f, r, 12, velo(T.testo, 0.045)); contorno(f, r, 12, velo(T.testo, 0.11), 1); if (!f->prova) negozio_icona(f->c, a->id, r.x + 14, r.y + 17, 44);
      char t[260]; bool male = suo && !occ && !strcmp(ora_cosa, "errore"); if (corre) { if (!strcmp(ora_cosa, "togli")) strcpy(t, "La sto togliendo…"); else snprintf(t, sizeof t, atoi(ora_testo) > 0 ? "Scarico… %d MB già presi" : "Mi preparo…", atoi(ora_testo)); } else snprintf(t, sizeof t, "%s", a->cosa);
      scrivi_in(f, MEDIO, 14.5, (Rett){r.x + 70, r.y + 17, w - 178, 22}, SINISTRA, T.testo, a->nome); scrivi_in(f, SANS, 12.5, (Rett){r.x + 70, r.y + 39, w - 178, 20}, SINISTRA, T.tenue, t); Rett b = {r.x + w - 100, r.y + 23, 88, 32};
      if (corre) scrivi_in(f, MEDIO, 12.5, b, CENTRO, T.tenue, "Attendi…");
      else if (ha) { if (tasto(f, (Rett){b.x, b.y, 54, 32}, NULL, "Apri", PIENO)) { negozio_fa("apri", a); avvisa(f, "Apro %s… la prima volta ci mette un po'", a->nome); } if (tasto_spento(f, (Rett){b.x + 58, b.y, 30, 32}, "cestino", NULL, PIATTO, occ)) { scelta = a; dialogo_apri(f, "Togliere questa app?", "I file che hai salvato nelle tue cartelle restano.", NULL, "Togli", "Annulla", NULL, 1, togli_si); } }
      else { snprintf(t, sizeof t, "Installa"); if (tasto_spento(f, b, "scarica", t, CONTORNO, occ)) fa("installa", a); }
      if (male) { static char detto[200]; if (strcmp(detto, ora_testo)) { snprintf(detto, sizeof detto, "%s", ora_testo); dialogo_apri(f, a->nome, ora_testo, NULL, "Va bene", NULL, NULL, 0, NULL); } }
    }
    if (k) y += (k + col - 1) / col * 90 + 12;
  }
  if (!trovate) { scrivi_in(f, MEDIO, 14.5, (Rett){m, y + 40, l, 24}, CENTRO, T.tenue, "Per ora questa app non c'è"); y += 100; } if (!f->prova) alto = y - y0 + 24; ritaglio_fine(f);
  scrivi_in(f, TITOLI, 25, (Rett){m, 20, l - 260, 36}, SINISTRA, T.testo, "Nexus Store"); if (campo(f, (Rett){f->l - m - 240, 20, 240, 38}, &cerca, "Cerca un'app", "cerca")) s.y = 0;
}
static void ogni_tanto(void *d) { leggi_stato(); f->sporca = true; }
int finestra_negozio(void) { if (!negozio(NULL)) return 1; if (nx_unico("negozio", -1)) return 0; f = fin_nuova("Nexus Store", "negozio", 960, 640, NORMALE, disegna, NULL); nx_unico_sono(f, "negozio", NULL); nx_ogni(1000, ogni_tanto, NULL); fin_mostra(f, true); nx_ciclo(); return 0; }
