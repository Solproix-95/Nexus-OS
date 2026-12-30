#define _GNU_SOURCE
#include "vista.h"
#include "negozio.h"
#include "sfondo.h"
#include <errno.h>
#include <fcntl.h>
#include <sys/inotify.h>
#include <sys/stat.h>
#include <strings.h>
#include <unistd.h>
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_HDR
#define STBI_NO_PSD
#define STBI_NO_PIC
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#pragma GCC diagnostic ignored "-Wunused-function"
#include "stb_image.h"
#pragma GCC diagnostic pop
#define TAGLI "/tmp/.nexus-appunti-file"

// ---------------------------------------------------------------- icone dei file
// Le miniature delle foto: poche, piccole e tenute in memoria (al massimo 48), lette solo sotto i 12 MB.
cairo_surface_t *immagine_carica(const char *p, const char **err) {
  size_t n; char *b = leggi_tutto(p, 40 << 20, &n, err); if (!b) return NULL;
  int l, a, k; if (!stbi_info_from_memory((stbi_uc *)b, n, &l, &a, &k)) { free(b); *err = "Questa immagine è rovinata o di un tipo che non conosco."; return NULL; }
  if ((long long)l * a > 30000000) { free(b); *err = "L'immagine è troppo grande per la memoria di questo PC."; return NULL; }
  stbi_uc *d = stbi_load_from_memory((stbi_uc *)b, n, &l, &a, &k, 4); free(b); if (!d) { *err = "Questa immagine è rovinata o di un tipo che non conosco."; return NULL; }
  cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, l, a); if (cairo_surface_status(s)) { stbi_image_free(d); *err = "Non c'è abbastanza memoria: chiudi qualche programma."; return NULL; }
  unsigned char *o = cairo_image_surface_get_data(s); int st = cairo_image_surface_get_stride(s);
  for (int y = 0; y < a; y++) { uint32_t *r = (uint32_t *)(o + (size_t)y * st); stbi_uc *q = d + (size_t)y * l * 4; for (int x = 0; x < l; x++, q += 4) { unsigned t = q[3]; r[x] = t << 24 | (q[0] * t / 255) << 16 | (q[1] * t / 255) << 8 | q[2] * t / 255; } }
  cairo_surface_mark_dirty(s); stbi_image_free(d); return s;
}
static cairo_surface_t *miniatura(const char *p, const Elem *e) {
  static struct { char p[512]; time_t t; cairo_surface_t *s; bool no; } m[48]; static int giro;
  for (int i = 0; i < 48; i++) if (m[i].t == e->quando && !strcmp(m[i].p, p)) return m[i].no ? NULL : m[i].s;
  if (e->peso > 12 << 20 || strlen(p) > 500) return NULL;
  int i = giro++ % 48; if (m[i].s) cairo_surface_destroy(m[i].s); snprintf(m[i].p, sizeof m[i].p, "%s", p); m[i].t = e->quando; m[i].s = NULL; m[i].no = true;
  const char *err; cairo_surface_t *g = immagine_carica(p, &err); if (!g) return NULL;
  double l = cairo_image_surface_get_width(g), a = cairo_image_surface_get_height(g), k = fmin(1, 64 / fmax(l, a));
  cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, fmax(1, l * k), fmax(1, a * k)); cairo_t *c = cairo_create(s); cairo_scale(c, k, k); cairo_set_source_surface(c, g, 0, 0); cairo_pattern_set_filter(cairo_get_source(c), CAIRO_FILTER_GOOD); cairo_paint(c); cairo_destroy(c); cairo_surface_destroy(g);
  m[i].s = s; m[i].no = false; return s;
}
static void sfuma(cairo_t *c, double y0, double y1, Colore a, Colore b) { cairo_pattern_t *p = cairo_pattern_create_linear(0, y0, 0, y1); cairo_pattern_add_color_stop_rgba(p, 0, a.r, a.g, a.b, a.a); cairo_pattern_add_color_stop_rgba(p, 1, b.r, b.g, b.b, b.a); cairo_set_source(c, p); cairo_pattern_destroy(p); }
void icona_elem(Fin *f, const char *dir, const Elem *e, double x, double y, double s) {
  if (f->prova) return;
  cairo_t *c = f->c; cairo_save(c); cairo_translate(c, x, y); cairo_scale(c, s / 48, s / 48);
  if (e->speciale == SP_PC) { sfuma(c, 6, 36, esa(0x34323d), esa(0x1c1b22)); percorso_tondo(c, (Rett){3, 6, 42, 28}, 4); cairo_fill(c); cairo_set_source_rgb(c, 0.62, 0.61, 0.66); cairo_set_line_width(c, 1.6); percorso_tondo(c, (Rett){4, 7, 40, 26}, 3.5); cairo_stroke(c); cairo_set_source_rgb(c, 0.55, 0.54, 0.58); cairo_rectangle(c, 21, 34, 6, 5); cairo_fill(c); percorso_tondo(c, (Rett){14, 39, 20, 3}, 1.5); cairo_fill(c); }
  else if (e->speciale == SP_CESTINO) {   // un cestino da ufficio in metallo scuro: bocca ovale in prospettiva, rete fitta, luce di lato
    double cx = 24, su = 9.5, giu = 42, r1 = 13.2, r2 = 9.8, e1 = 3.4, e2 = 2.3; bool pieno = e->peso > 0;
    cairo_pattern_t *p = cairo_pattern_create_radial(cx, 43.4, 0, cx, 43.4, 14); cairo_pattern_add_color_stop_rgba(p, 0, 0, 0, 0, 0.42); cairo_pattern_add_color_stop_rgba(p, 1, 0, 0, 0, 0); cairo_save(c); cairo_translate(c, 0, 43.4); cairo_scale(c, 1, 0.2); cairo_translate(c, 0, -43.4); cairo_set_source(c, p); cairo_rectangle(c, cx - 14, 29.4, 28, 28); cairo_fill(c); cairo_restore(c); cairo_pattern_destroy(p);   // l'ombra a terra
#define OVALE(y, rx, ry) { cairo_save(c); cairo_translate(c, cx, y); cairo_scale(c, 1, (ry) / (rx)); cairo_new_sub_path(c); cairo_arc(c, 0, 0, rx, 0, 2 * M_PI); cairo_restore(c); }
#define FIANCO { cairo_new_path(c); cairo_move_to(c, cx - r1, su); cairo_line_to(c, cx - r2, giu); cairo_save(c); cairo_translate(c, cx, giu); cairo_scale(c, 1, e2 / r2); cairo_arc_negative(c, 0, 0, r2, M_PI, 0); cairo_restore(c); cairo_line_to(c, cx + r1, su); cairo_save(c); cairo_translate(c, cx, su); cairo_scale(c, 1, e1 / r1); cairo_arc(c, 0, 0, r1, 0, M_PI); cairo_restore(c); cairo_close_path(c); }
    OVALE(su, r1, e1); cairo_set_source_rgb(c, 0.075, 0.078, 0.09); cairo_fill(c);   // dentro, scuro
    if (pieno) { cairo_save(c); cairo_rectangle(c, 0, 0, 48, su + 1.4); cairo_clip(c); static const double F[3][9] = {{14, 9.5, 17, 3.2, 23.5, 4.6, 24.5, 11, 0.86}, {21.5, 10, 25, 2.2, 31, 5, 29.5, 11.5, 0.95}, {27, 11, 30.5, 5.4, 35, 7.4, 33, 11.5, 0.78}}; for (int i = 0; i < 3; i++) { cairo_move_to(c, F[i][0], F[i][1]); for (int k = 2; k < 8; k += 2) cairo_line_to(c, F[i][k], F[i][k + 1]); cairo_close_path(c); cairo_set_source_rgb(c, F[i][8], F[i][8], F[i][8] * 0.98); cairo_fill_preserve(c); cairo_set_source_rgba(c, 0, 0, 0, 0.18); cairo_set_line_width(c, 0.4); cairo_stroke(c); } cairo_restore(c); }
    FIANCO; p = cairo_pattern_create_linear(cx - r1, 0, cx + r1, 0); static const double L[][2] = {{0, 0.20}, {0.10, 0.36}, {0.24, 0.55}, {0.42, 0.36}, {0.72, 0.22}, {0.92, 0.17}, {1, 0.27}}; for (int i = 0; i < 7; i++) cairo_pattern_add_color_stop_rgba(p, L[i][0], L[i][1], L[i][1] * 1.015, L[i][1] * 1.06, 0.97); cairo_set_source(c, p); cairo_pattern_destroy(p); cairo_fill(c);
    cairo_save(c); FIANCO; cairo_clip(c); cairo_set_line_width(c, 0.55); cairo_set_source_rgba(c, 0, 0, 0, 0.30); for (int i = -14; i <= 14; i++) { double t = sin(i / 14.0 * M_PI / 2); cairo_move_to(c, cx + t * r1, su); cairo_line_to(c, cx + t * r2, giu + 2.4); } cairo_stroke(c);   // la rete: fili piu' fitti verso i bordi, come su un cilindro vero
    cairo_set_source_rgba(c, 0, 0, 0, 0.20); for (double y = su + 5; y < giu + 2; y += 2.1) { double k = (y - su) / (giu - su), rx = r1 + (r2 - r1) * k, ry = e1 + (e2 - e1) * k; cairo_save(c); cairo_translate(c, cx, y - 2); cairo_scale(c, 1, ry / rx); cairo_new_sub_path(c); cairo_arc(c, 0, 0, rx, 0, M_PI); cairo_restore(c); } cairo_stroke(c); cairo_restore(c);
    OVALE(su, r1, e1); p = cairo_pattern_create_linear(cx - r1, 0, cx + r1, 0); cairo_pattern_add_color_stop_rgb(p, 0, 0.42, 0.43, 0.46); cairo_pattern_add_color_stop_rgb(p, 0.28, 0.82, 0.83, 0.86); cairo_pattern_add_color_stop_rgb(p, 0.7, 0.44, 0.45, 0.48); cairo_pattern_add_color_stop_rgb(p, 1, 0.56, 0.57, 0.6); cairo_set_source(c, p); cairo_pattern_destroy(p); cairo_set_line_width(c, 1.15); cairo_stroke(c);   // il bordo di metallo
  }
  else if (e->cartella) { cairo_new_path(c); sfuma(c, 6, 20, esa(0xe08a3c), esa(0xc9702f)); percorso_tondo(c, (Rett){4, 8, 20, 14}, 2); cairo_fill(c); percorso_tondo(c, (Rett){4, 12, 40, 24}, 2); cairo_fill(c); sfuma(c, 15, 41, esa(0xffcb8d), esa(0xffa85a)); percorso_tondo(c, (Rett){4, 16, 40, 25}, 2); cairo_fill(c); cairo_set_source_rgba(c, 1, 1, 1, 0.35); cairo_rectangle(c, 8, 16.2, 32, 1); cairo_fill(c); }
  else {
    char p[PATH_MAX]; snprintf(p, sizeof p, "%s/%s", dir, e->nome); cairo_surface_t *m = e_immagine(e->nome) ? miniatura(p, e) : NULL;
    if (m) { double l = cairo_image_surface_get_width(m), a = cairo_image_surface_get_height(m), k = fmin(40 / l, 40 / a); Rett r = {24 - l * k / 2, 24 - a * k / 2, l * k, a * k}; cairo_save(c); percorso_tondo(c, r, 3); cairo_clip(c); cairo_translate(c, r.x, r.y); cairo_scale(c, k, k); cairo_set_source_surface(c, m, 0, 0); cairo_paint(c); cairo_restore(c); cairo_set_source_rgba(c, 1, 1, 1, 0.25); cairo_set_line_width(c, 1); percorso_tondo(c, r, 3); cairo_stroke(c); }
    else {
      sfuma(c, 4, 44, esa(0xfbf9f4), esa(0xe6e2d9)); cairo_move_to(c, 12, 4); cairo_line_to(c, 29, 4); cairo_line_to(c, 39, 14); cairo_line_to(c, 39, 41); cairo_curve_to(c, 39, 43, 38, 44, 36, 44); cairo_line_to(c, 12, 44); cairo_curve_to(c, 10, 44, 9, 43, 9, 41); cairo_line_to(c, 9, 7); cairo_curve_to(c, 9, 5, 10, 4, 12, 4); cairo_close_path(c); cairo_fill(c);
      cairo_set_source_rgb(c, 0.78, 0.75, 0.7); cairo_move_to(c, 29, 4); cairo_line_to(c, 29, 12); cairo_curve_to(c, 29, 13.3, 29.7, 14, 31, 14); cairo_line_to(c, 39, 14); cairo_close_path(c); cairo_fill(c);
      if (e_windows(e->nome)) { for (int i = 0; i < 4; i++) { Colore k = i == 3 ? T.ok : T.iri[i]; cairo_set_source_rgb(c, k.r * 0.9, k.g * 0.9, k.b * 0.9); percorso_tondo(c, (Rett){16 + i % 2 * 8.6, 20 + i / 2 * 8.6, 7.6, 7.6}, 1.5); cairo_fill(c); } }
      else if (e_immagine(e->nome)) icona_cairo(c, "immagine", 14, 19, 20, esa(0x7a7782), 2);
      else if (e_testo(e->nome)) { cairo_set_source_rgb(c, 0.55, 0.53, 0.58); for (int i = 0; i < 4; i++) { percorso_tondo(c, (Rett){15, 20 + i * 5.2, i == 3 ? 11 : 18, 2}, 1); cairo_fill(c); } }
      else { const char *q = strrchr(e->nome, '.'); if (q && strlen(q) < 6 && strlen(q) > 1) { char b[8]; snprintf(b, sizeof b, "%s", q + 1); for (char *z = b; *z; z++) if (*z >= 'a' && *z <= 'z') *z -= 32; double w = largo(FORTE, 9, b, -1); scrivi_cairo(c, FORTE, 9, 24 - w / 2, 33, esa(0x7a7782), b, -1); } }
    }
  }
  cairo_restore(c);
}

// L'icona di un programma: la cartella, il foglio con la matita, l'ingranaggio; per gli altri un quadrato con l'iniziale.
void icona_app(Fin *f, const char *app, double x, double y, double s) {
  if (f->prova) return;
  if (!strcmp(app, "firefox")) {   // il logo vero, dal pacchetto di Firefox: si rimpicciolisce una volta sola per misura
    static struct { int lato; cairo_surface_t *s; } m[6]; static cairo_surface_t *g; static bool provato; if (!provato) { provato = true; g = cairo_image_surface_create_from_png("/usr/lib/firefox-esr/browser/chrome/icons/default/default128.png"); if (cairo_surface_status(g)) g = NULL; }
    if (g) { int i = 0, l = px(s); while (i < 5 && m[i].s && m[i].lato != l) i++; if (!m[i].s || m[i].lato != l) { if (m[i].s) cairo_surface_destroy(m[i].s); m[i].lato = l; m[i].s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, l, l); cairo_t *c = cairo_create(m[i].s); double k = (double)l / cairo_image_surface_get_width(g); cairo_scale(c, k, k); cairo_set_source_surface(c, g, 0, 0); cairo_pattern_set_filter(cairo_get_source(c), CAIRO_FILTER_BEST); cairo_paint(c); cairo_destroy(c); } cairo_save(f->c); cairo_identity_matrix(f->c); cairo_set_source_surface(f->c, m[i].s, px(x), px(y)); cairo_paint(f->c); cairo_restore(f->c); return; }
  }
  if (negozio_icona(f->c, app, x, y, s)) return;
  if (!strcmp(app, "esplora")) { Elem e = {.cartella = true}; icona_elem(f, "", &e, x, y, s); return; }
  cairo_t *c = f->c; cairo_save(c); cairo_translate(c, x, y); cairo_scale(c, s / 48, s / 48);
  if (!strcmp(app, "blocco")) {
    sfuma(c, 4, 44, esa(0xfbf9f4), esa(0xe2ddd3)); percorso_tondo(c, (Rett){7, 5, 32, 39}, 2.5); cairo_fill(c); cairo_set_source_rgb(c, T.iri[0].r, T.iri[0].g, T.iri[0].b); percorso_tondo(c, (Rett){7, 5, 32, 7}, 2.5); cairo_fill(c);
    cairo_set_source_rgb(c, 0.6, 0.58, 0.63); for (int i = 0; i < 4; i++) { percorso_tondo(c, (Rett){13, 18 + i * 5.5, i == 3 ? 10 : 20, 2}, 1); cairo_fill(c); }
    cairo_translate(c, 44, 24); cairo_rotate(c, M_PI / 4); sfuma(c, 0, 20, esa(0x57b8e8), esa(0x3a8fc0)); percorso_tondo(c, (Rett){-3.2, -3, 6.4, 21}, 1.5); cairo_fill(c); cairo_set_source_rgb(c, 0.95, 0.8, 0.6); cairo_move_to(c, -3.2, 18); cairo_line_to(c, 3.2, 18); cairo_line_to(c, 0, 25); cairo_close_path(c); cairo_fill(c);
  } else {
    sfuma(c, 4, 44, esa(0x4a4854), esa(0x2a2932)); percorso_tondo(c, (Rett){4, 4, 40, 40}, 5); cairo_fill(c);
    if (!strcmp(app, "attivita")) { icona_cairo(c, "attivita", 11, 11, 26, esa(0xf1ede4), 2); } else if (!strcmp(app, "impostazioni")) icona_cairo(c, "impostazioni", 11, 11, 26, esa(0xf1ede4), 2); else if (!strcmp(app, "negozio")) icona_cairo(c, "scarica", 11, 11, 26, esa(0xf1ede4), 2); else { char b[8]; int n = u8_avanti(app, 0, strlen(app)); snprintf(b, sizeof b, "%.*s", n, app); if (b[0] >= 'a' && b[0] <= 'z') b[0] -= 32; scrivi_cairo(c, FORTE, 22, 24 - largo(FORTE, 22, b, -1) / 2, 32, esa(0xf1ede4), b, -1); }
  }
  cairo_restore(c);
}

// ---------------------------------------------------------------- aprire
static bool c_e(const char *p) { return !access(p, X_OK); }
void apri_file(Fin *f, const char *p) {
  const char *n = strrchr(p, '/'); n = n ? n + 1 : p;
  static const char *const web[] = {"pdf", "html", "htm", "svg", "webp", "png", "jpg", "jpeg", "gif", "bmp", "mp4", "webm", "mp3", "ogg", "opus", "wav", "flac", "m4a", NULL};
  if (finisce(n, web)) { char u[PATH_MAX * 3 + 8] = "file://", *o = u + 7; for (const char *q = p; *q && o < u + sizeof u - 4; q++) if (strchr("%#?\"<> ", *q) || (unsigned char)*q >= 0x80) o += sprintf(o, "%%%02X", (unsigned char)*q); else *o++ = *q; *o = 0; if (nx_firefox(u)) avvisa(f, "Apro %.80s con Firefox…", n); else avvisa(f, "Questo tipo di file si apre con Firefox, ma il processore è troppo vecchio"); }
  else if (e_immagine(n)) avvisa(f, "Per ora questa immagine si usa solo come sfondo: tasto destro, “Usa come sfondo”");
  else if (e_windows(n)) {
    if (!c_e("/usr/bin/wine")) { avvisa(f, "I programmi di Windows non sono ancora installati"); return; }
    char d[PATH_MAX]; snprintf(d, sizeof d, "%s", p); const char *a[] = {"/usr/share/nexus/apri-windows", p, NULL}; nx_esegui(a); avvisa(f, "Apro %s… la prima volta ci vuole un po'", n);
  } else if (e_testo(n) || sembra_testo(p)) nx_nexus("blocco", p);
  else avvisa(f, "Non so ancora aprire questo tipo di file");
}
static void apri_elem(Vista *w, int i) {
  Elem *e = &w->v[i]; char p[PATH_MAX];
  if (e->speciale == SP_PC) { w->entra(w, "pc:"); return; }
  if (e->speciale == SP_CESTINO) { w->entra(w, cestino_file()); return; }
  if (w->cestino) { avvisa(w->f, "Per aprirlo, prima ripristinalo"); return; }
  snprintf(p, sizeof p, "%s/%s", w->dir, e->nome); if (e->cartella) w->entra(w, p); else apri_file(w->f, p);
}

// ---------------------------------------------------------------- contenuto
// --- la griglia della scrivania: ogni icona ha la sua casella. Quelle spostate a mano stanno in ~/.config/nexus/scrivania ("colonna riga nome"),
// le altre riempiono i posti liberi dall'alto in basso, come su Windows.
#define CASELLA 100
static int colonne(Vista *w) { return fmax(1, floor((w->zona.l - 16) / CASELLA)); }
static int righe(Vista *w) { return fmax(1, floor((w->zona.a - 16) / CASELLA)); }
static int in_casella(Vista *w, int x, int y, int tranne) { for (int i = 0; i < w->n; i++) if (i != tranne && w->v[i].gx == x && w->v[i].gy == y) return i; return -1; }
static void caselle_sistema(Vista *w) {
  w->griglia_nuova = false; int c = colonne(w), r = righe(w); for (int i = 0; i < w->n; i++) w->v[i].gx = w->v[i].gy = -1;
  char p[600], b[NAME_MAX + 40]; FILE *f = fopen(nx_config("scrivania", p, sizeof p), "r"); while (f && fgets(b, sizeof b, f)) { int x, y, k = 0; b[strcspn(b, "\n")] = 0; if (sscanf(b, "%d %d %n", &x, &y, &k) < 2 || !k) continue; for (int i = 0; i < w->n; i++) if (w->v[i].gx < 0 && !strcmp(w->v[i].nome, b + k) && x >= 0 && y >= 0 && x < c && y < r && in_casella(w, x, y, i) < 0) { w->v[i].gx = x; w->v[i].gy = y; break; } } if (f) fclose(f);
  int k = 0; for (int i = 0; i < w->n; i++) if (w->v[i].gx < 0) { while (k < c * r && in_casella(w, k / r, k % r, i) >= 0) k++; w->v[i].gx = k / r; w->v[i].gy = k % r; k++; }
}
static void caselle_salva(Vista *w) { char p[600], *t = malloc((size_t)w->n * (NAME_MAX + 32) + 1); size_t k = 0; t[0] = 0; for (int i = 0; i < w->n; i++) if (!strchr(w->v[i].nome, '\n')) k += sprintf(t + k, "%d %d %s\n", w->v[i].gx, w->v[i].gy, w->v[i].nome); scrivi_sicuro(nx_config("scrivania", p, sizeof p), t, k); free(t); }
// Sposta le icone scelte di (dx, dy) caselle; se un posto e' occupato si va nel piu' vicino libero.
static void caselle_sposta(Vista *w, int dx, int dy) {
  int c = colonne(w), r = righe(w), x[400], y[400], n = w->n < 400 ? w->n : 400; for (int i = 0; i < n; i++) if (w->v[i].scelto) { x[i] = (int)fmax(0, fmin(c - 1, w->v[i].gx + dx)); y[i] = (int)fmax(0, fmin(r - 1, w->v[i].gy + dy)); } for (int i = 0; i < n; i++) if (w->v[i].scelto) w->v[i].gx = -1;
  for (int i = 0; i < n; i++) if (w->v[i].scelto) { int mx = x[i], my = y[i], meglio = 1 << 30; for (int a = 0; a < c; a++) for (int b = 0; b < r; b++) { int d = (a - x[i]) * (a - x[i]) + (b - y[i]) * (b - y[i]); if (d < meglio && in_casella(w, a, b, i) < 0) { meglio = d; mx = a; my = b; } } w->v[i].gx = mx; w->v[i].gy = my; }
  caselle_salva(w);
}
static void prepara_mostra(Vista *w) {
  free(w->mostra); w->mostra = malloc((w->n + 1) * sizeof(int)); w->n_mostra = 0;
  for (int i = 0; i < w->n; i++) if (!w->filtro[0] || strcasestr(w->v[i].nome, w->filtro)) w->mostra[w->n_mostra++] = i;
}
void vista_rileggi(Vista *w) {
  Elem *v; int n = elenca(w->dir, &v); w->errore = n < 0 ? spiega(-n) : NULL; if (n < 0) { n = 0; v = NULL; }
  for (int i = 0; i < n; i++) for (int k = 0; k < w->n; k++) if (w->v[k].scelto && !w->v[k].speciale && !strcmp(w->v[k].nome, v[i].nome)) { v[i].scelto = true; break; }
  if (w->modo == SCRIVANIA) {   // sul desktop ci sono sempre anche "Questo PC" e il cestino
    Elem *q = calloc(n + 2, sizeof *q); if (n) memcpy(q + 2, v, n * sizeof *q); free(v); v = q; n += 2; strcpy(q[0].nome, "Questo PC"); q[0].speciale = SP_PC; q[0].cartella = true; strcpy(q[1].nome, "Cestino"); q[1].speciale = SP_CESTINO; q[1].cartella = true;
    Elem *c; int m = elenca(cestino_file(), &c); q[1].peso = m > 0 ? m : 0; free(c); for (int i = 0; i < 2 && i < w->n; i++) q[i].scelto = w->v[i].scelto;
  }
  free(w->v); w->v = v; w->n = n; w->rinomina = -1; w->tira = w->sopra_a = -1; w->tirando = false; w->griglia_nuova = true; if (w->ancora >= n) w->ancora = -1; if (w->fuoco >= n) w->fuoco = -1;
  if (w->da_rinominare[0]) { for (int i = 0; i < n; i++) { bool s = !strcmp(v[i].nome, w->da_rinominare) && !v[i].speciale; if (s) { w->rinomina = i; w->ancora = w->fuoco = i; campo_metti(&w->nome, v[i].nome); const char *p = strrchr(v[i].nome, '.'); w->nome.cur = p && p != v[i].nome && !v[i].cartella ? p - v[i].nome : (int)strlen(v[i].nome); w->f->fuoco = &w->nome; } v[i].scelto = s; } if (w->rinomina < 0 && w->f->fuoco == &w->nome) w->f->fuoco = NULL; w->da_rinominare[0] = 0; }
  prepara_mostra(w); w->f->sporca = true;
}
void vista_filtra(Vista *w, const char *t) { snprintf(w->filtro, sizeof w->filtro, "%s", t); prepara_mostra(w); w->s.y = 0; }
static void cambiato(void *d) { Vista *w = d; char b[4096]; while (read(w->guarda, b, sizeof b) > 0) {} if (w->rinomina >= 0) snprintf(w->da_rinominare, sizeof w->da_rinominare, "%s", w->v[w->rinomina].nome); char t[1024]; int c = w->nome.cur, s = w->nome.sel; bool r = w->rinomina >= 0; snprintf(t, sizeof t, "%s", w->nome.t); vista_rileggi(w); if (r && w->rinomina >= 0) { snprintf(w->nome.t, sizeof w->nome.t, "%s", t); w->nome.cur = c; w->nome.sel = s; } }
void vista_cartella(Vista *w, const char *dir) {
  for (int i = 0; i < w->n; i++) w->v[i].scelto = false;
  if (w->f->fuoco == &w->nome) w->f->fuoco = NULL;
  if (w->segno >= 0) inotify_rm_watch(w->guarda, w->segno);
  snprintf(w->dir, sizeof w->dir, "%s", dir); w->cestino = !strcmp(dir, cestino_file()); w->filtro[0] = 0; w->s.y = 0; w->ancora = w->fuoco = -1; w->segno = inotify_add_watch(w->guarda, dir, IN_CREATE | IN_DELETE | IN_MOVED_FROM | IN_MOVED_TO | IN_CLOSE_WRITE | IN_ATTRIB);
  if (w->modo == SCRIVANIA) inotify_add_watch(w->guarda, cestino_file(), IN_CREATE | IN_DELETE | IN_MOVED_FROM | IN_MOVED_TO);
  vista_rileggi(w);
}
void vista_nuova(Vista *w, Fin *f, int modo, void (*entra)(Vista *, const char *)) { memset(w, 0, sizeof *w); w->f = f; w->modo = modo; w->entra = entra; w->rinomina = w->ancora = w->fuoco = w->segno = w->tira = w->sopra_a = -1; w->guarda = inotify_init1(IN_NONBLOCK | IN_CLOEXEC); nx_fd(w->guarda, cambiato, w); }
int vista_scelti(Vista *w, long long *peso) { int n = 0; if (peso) *peso = 0; for (int i = 0; i < w->n; i++) if (w->v[i].scelto) { n++; if (peso && !w->v[i].cartella) *peso += w->v[i].peso; } return n; }

// ---------------------------------------------------------------- comandi
static char **percorsi(Vista *w, int *n) { char **v = malloc((w->n + 1) * sizeof *v); *n = 0; for (int i = 0; i < w->n; i++) if (w->v[i].scelto && !w->v[i].speciale) { char p[PATH_MAX]; snprintf(p, sizeof p, "%s/%s", w->dir, w->v[i].nome); v[(*n)++] = strdup(p); } return v; }
static void libera(char **v, int n) { for (int i = 0; i < n; i++) free(v[i]); free(v); }
static void op_fatta(void *d, const char *e) { Vista *w = d; w->lavora = false; vista_rileggi(w); if (e) avvisa(w->f, "%s", e); }
static void lancia(Vista *w, int tipo, char **v, int n, const char *dest) { if (!n) return; if (w->lavora) { avvisa(w->f, "Aspetta che finisca l'operazione in corso"); return; } w->lavora = operazione(tipo, v, n, dest, op_fatta, w); if (!w->lavora) avvisa(w->f, "Non ci sono riuscito. Riprova."); w->f->sporca = true; }
bool vista_puo_incollare(void) { return !access(TAGLI, R_OK); }
static Vista *in_attesa;   // la vista che ha aperto la finestrella di conferma
static void conferma_elimina(Fin *f, int k, const char *t) { if (k) return; Vista *w = in_attesa; int n; char **v = percorsi(w, &n); lancia(w, ELIMINA, v, n, NULL); libera(v, n); }
static void conferma_svuota(Fin *f, int k, const char *t) {
  if (k) return;
  Vista *w = in_attesa; Elem *e; int n = elenca(cestino_file(), &e); if (n <= 0) return; char **v = malloc(n * sizeof *v), p[PATH_MAX]; for (int i = 0; i < n; i++) { snprintf(p, sizeof p, "%s/%s", cestino_file(), e[i].nome); v[i] = strdup(p); }
  lancia(w, ELIMINA, v, n, NULL); libera(v, n); free(e);
}
void vista_comando(Vista *w, int k) {
  Fin *f = w->f; const char *e; char nome[NAME_MAX + 1]; int n; long long peso; int scelti = vista_scelti(w, &peso), primo = -1; for (int i = 0; i < w->n; i++) if (w->v[i].scelto) { primo = i; break; }
  switch (k) {
    case V_NUOVA_CARTELLA: case V_NUOVO_TESTO:
      e = crea(w->dir, k == V_NUOVA_CARTELLA ? "Nuova cartella" : "Nuovo documento.txt", k == V_NUOVA_CARTELLA, nome, sizeof nome); if (e) { avvisa(f, "%s", e); return; }
      w->filtro[0] = 0; snprintf(w->da_rinominare, sizeof w->da_rinominare, "%s", nome); vista_rileggi(w); break;
    case V_APRI: if (scelti <= 8) for (int i = 0; i < w->n; i++) if (w->v[i].scelto) { apri_elem(w, i); if (scelti == 1 || i >= w->n) break; } break;
    case V_BLOCCO: case V_SFONDO: if (primo >= 0) { char p[PATH_MAX], q[PATH_MAX + 8]; snprintf(p, sizeof p, "%s/%s", w->dir, w->v[primo].nome); if (k == V_BLOCCO) nx_nexus("blocco", p); else { snprintf(q, sizeof q, "foto:%s", p); sfondo_salva(q); } } break;
    case V_TUTTO: for (int i = 0; i < w->n_mostra; i++) w->v[w->mostra[i]].scelto = true; break;
    case V_TAGLIA: case V_COPIA: { char **v = percorsi(w, &n); if (n) { size_t cap = 16; for (int i = 0; i < n; i++) cap += strlen(v[i]) + 1; char *t = malloc(cap); strcpy(t, k == V_TAGLIA ? "taglia\n" : "copia\n"); size_t q = strlen(t); for (int i = 0; i < n; i++) if (!strchr(v[i], '\n')) q += sprintf(t + q, "%s\n", v[i]); unlink(TAGLI); int d = open(TAGLI, O_CREAT | O_EXCL | O_WRONLY | O_NOFOLLOW, 0600); if (d >= 0) { if (write(d, t, q) < 0) {} close(d); } free(t); avvisa(f, n == 1 ? "%s un elemento: ora vai dove vuoi metterlo e premi Incolla" : "%s più elementi: ora vai dove vuoi metterli e premi Incolla", k == V_TAGLIA ? "Tagliato" : "Copiato"); } libera(v, n); break; }
    case V_INCOLLA: { size_t l; char *t = leggi_tutto(TAGLI, 8 << 20, &l, &e); if (!t) { avvisa(f, "Non c'è niente da incollare"); return; } bool taglia_ = !strncmp(t, "taglia\n", 7); char **v = malloc((l + 1) * sizeof *v), *s = NULL; n = 0; strtok_r(t, "\n", &s); for (char *p; (p = strtok_r(NULL, "\n", &s));) v[n++] = p; if (w->cestino) avvisa(f, "Nel cestino non si incolla"); else { lancia(w, taglia_ ? SPOSTA : COPIA, v, n, w->dir); if (taglia_) unlink(TAGLI); } free(v); free(t); break; }
    case V_RINOMINA: if (primo >= 0 && !w->v[primo].speciale && !w->cestino) { snprintf(w->da_rinominare, sizeof w->da_rinominare, "%s", w->v[primo].nome); vista_rileggi(w); } break;
    case V_CESTINA: if (w->cestino) { vista_comando(w, V_ELIMINA); return; } { char **v = percorsi(w, &n); lancia(w, CESTINA, v, n, NULL); libera(v, n); } break;
    case V_ELIMINA: { char **v = percorsi(w, &n); libera(v, n); if (!n) break; char t[400]; in_attesa = w; if (n == 1) { const char *z = ""; for (int i = 0; i < w->n; i++) if (w->v[i].scelto && !w->v[i].speciale) z = w->v[i].nome; snprintf(t, sizeof t, "“%.200s” sparirà per sempre: non si potrà recuperare.", z); } else snprintf(t, sizeof t, "%d elementi spariranno per sempre: non si potranno recuperare.", n); dialogo_apri(f, "Eliminare per sempre?", t, NULL, "Elimina", "Annulla", NULL, 1, conferma_elimina); break; }
    case V_RIPRISTINA: { char **v = percorsi(w, &n); lancia(w, RIPRISTINA, v, n, NULL); libera(v, n); break; }
    case V_SVUOTA: in_attesa = w; dialogo_apri(f, "Svuotare il cestino?", "Tutto quello che c'è dentro sparirà per sempre.", NULL, "Svuota", "Annulla", NULL, 1, conferma_svuota); break;
    case V_AGGIORNA: vista_rileggi(w); break;
    case V_RIORDINA: { char p[600]; unlink(nx_config("scrivania", p, sizeof p)); w->griglia_nuova = true; break; }
    case V_ASPETTO: nx_nexus("impostazioni", NULL); break;
    case V_PROPRIETA: if (primo >= 0) { Elem *q = &w->v[primo]; char a[40], b[60], t[500]; peso_umano(q->peso, a, sizeof a); strftime(b, sizeof b, "%d/%m/%Y alle %H:%M", localtime(&q->quando)); snprintf(t, sizeof t, "%s\nModificato il %s\nSi trova in %.300s", q->cartella ? "Cartella" : a, b, w->dir); dialogo_apri(f, q->nome, t, NULL, "Va bene", NULL, NULL, 0, NULL); } break;
  }
  f->sporca = true;
}
static Vista *del_menu; static void scelto_menu(Fin *f, int id) { vista_comando(del_menu, id); }
static void menu_vista(Vista *w, int su) {
  Voce v[20]; int n = 0; del_menu = w; Elem *e = su >= 0 ? &w->v[su] : NULL; int k = vista_scelti(w, NULL); bool inc = vista_puo_incollare();
  if (e && e->speciale) { v[n++] = (Voce){"Apri", "cartella", NULL, V_APRI, 0, 0}; if (e->speciale == SP_CESTINO) v[n++] = (Voce){"Svuota il cestino", "cestino", NULL, V_SVUOTA, !e->peso, 1}; }
  else if (w->cestino) { if (e) { v[n++] = (Voce){"Ripristina", "annulla", NULL, V_RIPRISTINA, 0, 0}; v[n++] = (Voce){"Elimina per sempre", "cestino", "Canc", V_ELIMINA, 0, 1}; } else v[n++] = (Voce){"Svuota il cestino", "cestino", NULL, V_SVUOTA, !w->n, 1}; }
  else if (e) {
    v[n++] = (Voce){"Apri", e->cartella ? "cartella" : "apri", "Invio", V_APRI, 0, 0};
    if (!e->cartella && k == 1 && !e_windows(e->nome)) { if (e_immagine(e->nome)) v[n++] = (Voce){"Usa come sfondo", "immagine", NULL, V_SFONDO, 0, 0}; else v[n++] = (Voce){"Modifica il testo", "matita", NULL, V_BLOCCO, 0, 0}; }
    v[n++] = (Voce){0}; v[n++] = (Voce){"Taglia", "forbici", "Ctrl+X", V_TAGLIA, 0, 0}; v[n++] = (Voce){"Copia", "copia", "Ctrl+C", V_COPIA, 0, 0}; v[n++] = (Voce){0};
    v[n++] = (Voce){"Rinomina", "matita", "F2", V_RINOMINA, k != 1, 0}; v[n++] = (Voce){"Sposta nel cestino", "cestino", "Canc", V_CESTINA, 0, 1}; v[n++] = (Voce){0}; v[n++] = (Voce){"Proprietà", "info", NULL, V_PROPRIETA, k != 1, 0};
  } else {
    v[n++] = (Voce){"Nuova cartella", "cartella", NULL, V_NUOVA_CARTELLA, 0, 0}; v[n++] = (Voce){"Nuovo documento di testo", "foglio", NULL, V_NUOVO_TESTO, 0, 0}; v[n++] = (Voce){0};
    v[n++] = (Voce){"Incolla", "incolla", "Ctrl+V", V_INCOLLA, !inc, 0}; v[n++] = (Voce){"Aggiorna", "ricarica", "F5", V_AGGIORNA, 0, 0};
    if (w->modo == SCRIVANIA) { v[n++] = (Voce){"Riordina le icone", "griglia", NULL, V_RIORDINA, 0, 0}; v[n++] = (Voce){0}; v[n++] = (Voce){"Personalizza", "impostazioni", NULL, V_ASPETTO, 0, 0}; }
  }
  menu_apri(w->f, w->f->mx, w->f->my, v, n, scelto_menu);
}
static void fine_rinomina(Vista *w, bool tieni) {
  int i = w->rinomina; if (i < 0) return; w->rinomina = -1; if (w->f->fuoco == &w->nome) w->f->fuoco = NULL; w->f->sporca = true; if (!tieni) return;
  char nuovo[1024]; snprintf(nuovo, sizeof nuovo, "%s", w->nome.t); size_t l = strlen(nuovo); while (l && nuovo[l - 1] == ' ') nuovo[--l] = 0; const char *e = rinomina(w->dir, w->v[i].nome, nuovo);
  if (e) avvisa(w->f, "%s", e); else { snprintf(w->v[i].nome, sizeof w->v[i].nome, "%.255s", nuovo); if (w->modo == SCRIVANIA) caselle_salva(w); vista_rileggi(w); }
}

// ---------------------------------------------------------------- disegno e mouse
// Il posto dell'elemento numero k. Scrivania: a colonne, dall'alto in basso, come su Windows.
static Rett posto(Vista *w, int k) {
  Rett z = w->zona;
  if (w->modo == ELENCO) return (Rett){z.x + 8, z.y + 30 + k * 36 - w->s.y, z.l - 22, 36};
  double l = w->modo == SCRIVANIA ? 100 : 112, a = w->modo == SCRIVANIA ? 100 : 116;
  if (w->modo == SCRIVANIA) { Elem *e = &w->v[w->mostra[k]]; return (Rett){z.x + 10 + e->gx * l, z.y + 10 + e->gy * a, l - 6, a - 6}; }
  int c = fmax(1, floor((z.l - 24) / l)); double q = floor((z.l - 24) / c); return (Rett){z.x + 10 + k % c * q, z.y + 8 + k / c * a - w->s.y, q - 6, a - 6};
}
static int per_riga(Vista *w) { return w->modo == ELENCO ? 1 : w->modo == SCRIVANIA ? (int)fmax(1, floor((w->zona.a - 16) / 100)) : (int)fmax(1, floor((w->zona.l - 24) / 112)); }
static double alto_tutto(Vista *w) { if (w->modo == ELENCO) return 38 + w->n_mostra * 36; if (w->modo == SCRIVANIA) return 0; int c = per_riga(w); return 16 + (w->n_mostra + c - 1) / c * 116.0; }
// Il nome sotto l'icona, su due righe al massimo, centrato.
static void nome_sotto(Fin *f, Rett r, const char *t, Colore c, bool ombra) {
  double lar = r.l - 6; int n = strlen(t), i = 0, sp = 0; double w = 0; while (i < n) { int k = u8_avanti(t, i, n); double q = largo(SANS, 12.5, t + i, k - i); if (w + q > lar) break; w += q; i = k; if (t[i - 1] == ' ' || t[i - 1] == '-' || t[i - 1] == '_') sp = i; }
  char a[260]; for (int g = ombra ? 0 : 1; g < 2; g++) { Colore k = g ? c : velo(esa(0), 0.7); double o = g ? 0 : 1; if (i >= n) { scrivi_in(f, SANS, 12.5, (Rett){r.x + 3, r.y + o, lar, 17}, CENTRO, k, t); continue; } int m = sp ? sp : i; snprintf(a, sizeof a, "%.*s", m, t); scrivi_in(f, SANS, 12.5, (Rett){r.x + 3, r.y + o, lar, 17}, CENTRO, k, a); scrivi_in(f, SANS, 12.5, (Rett){r.x + 3, r.y + 16 + o, lar, 17}, CENTRO, k, t + m); }
}
// Quanto spazio prende l'icona che segue il mouse mentre la si trascina (con il numerino di quante sono).
static Rett in_volo(Vista *w) {
  Fin *f = w->f; Rett r = {f->mx - 24, f->my - 12, 64, 52}; if (w->modo != ELENCO) for (int k = 0; k < w->n_mostra; k++) if (w->mostra[k] == w->tira) { Rett q = posto(w, k); double x = fmin(r.x, f->mx - w->tx + q.x), y = fmin(r.y, f->my - w->ty + q.y); r = (Rett){x, y, fmax(r.x + r.l, f->mx - w->tx + q.x + q.l) - x, fmax(r.y + r.a, f->my - w->ty + q.y + q.a) - y}; }
  return r;
}
static void sporca_icona(Vista *w, int i) { for (int k = 0; k < w->n_mostra; k++) if (w->mostra[k] == i) sporca_zona(w->f, posto(w, k)); }
static void mouse_e_tasti(Vista *w) {
  Fin *f = w->f; bool libero = !(f->sopra_attivo && !f->in_sopra); if (!libero) { w->lazo = false; return; }
  bool in = f->dentro && dentro(w->zona, f->mx, f->my); int su = -1; for (int k = 0; in && k < w->n_mostra; k++) if (dentro(posto(w, k), f->mx, f->my)) { su = k; break; }
  if (f->fuoco == &w->nome && w->rinomina >= 0) {   // si sta scrivendo un nome
    if (premuto(f, XK_Return, 0) || premuto(f, XK_KP_Enter, 0)) { fine_rinomina(w, true); return; }
    if (premuto(f, XK_Escape, 0)) { fine_rinomina(w, false); return; }
    return;
  }
  if (w->rinomina >= 0 && f->fuoco != &w->nome) fine_rinomina(w, true);
  bool ct = f->mod & ControlMask, sh = f->mod & ShiftMask;
  if (in && (f->giu || f->giu_destro)) {
    int i = su >= 0 ? w->mostra[su] : -1; f->fuoco = NULL;
    if (i >= 0) {
      if (f->giu && f->doppio && !ct && !sh) { apri_elem(w, i); f->doppio = false; f->giu = false; return; }
      if (sh && w->ancora >= 0 && f->giu) { int a = 0, b = su; for (int k = 0; k < w->n_mostra; k++) if (w->mostra[k] == w->ancora) a = k; if (a > b) { int t = a; a = b; b = t; } for (int k = 0; k < w->n_mostra; k++) w->v[w->mostra[k]].scelto = k >= a && k <= b; }
      else if (ct && f->giu) { w->v[i].scelto = !w->v[i].scelto; w->ancora = i; }
      else { if (!w->v[i].scelto) { for (int k = 0; k < w->n; k++) w->v[k].scelto = false; w->v[i].scelto = true; } w->ancora = i; if (f->giu) { w->tira = i; w->tirando = false; w->tx = f->mx; w->ty = f->my; } }
      w->fuoco = i;
    } else { if (!ct && !sh) for (int k = 0; k < w->n; k++) w->v[k].scelto = false; if (f->giu) { w->lazo = true; w->lx = f->mx; w->ly = f->my + w->s.y; } }
    if (f->giu_destro) menu_vista(w, i);
    f->sporca = true;
  }
  if (w->tira >= 0) {   // si sta trascinando un'icona (o quelle scelte)
    if (!w->tirando && f->premuto && hypot(f->mx - w->tx, f->my - w->ty) > 7 && !w->cestino) w->tirando = true;
    if (w->tirando) { static Rett prima; int s0 = w->sopra_a; w->sopra_a = su >= 0 && w->v[w->mostra[su]].cartella && !w->v[w->mostra[su]].scelto && w->v[w->mostra[su]].speciale != SP_PC ? w->mostra[su] : -1; if (w->sopra_a != s0) { sporca_icona(w, s0); sporca_icona(w, w->sopra_a); } sporca_zona(f, prima); prima = in_volo(w); sporca_zona(f, prima); }
    if (f->su || !f->premuto) {
      int t = w->tira; w->tira = -1; bool mossa = w->tirando; w->tirando = false; f->sporca = true;
      if (!mossa) { if (vista_scelti(w, NULL) > 1 && !ct && !sh) for (int k = 0; k < w->n; k++) w->v[k].scelto = k == t; }
      else if (w->sopra_a >= 0) { Elem *e = &w->v[w->sopra_a]; if (e->speciale == SP_CESTINO) vista_comando(w, V_CESTINA); else { int n; char **v = percorsi(w, &n), p[PATH_MAX]; snprintf(p, sizeof p, "%s/%s", w->dir, e->nome); if (n) avvisa(f, n == 1 ? "Spostato in %.80s" : "Spostati in %.80s", e->nome); lancia(w, SPOSTA, v, n, p); libera(v, n); } }
      else if (w->modo == SCRIVANIA && in) caselle_sposta(w, (int)round((f->mx - w->tx) / CASELLA), (int)round((f->my - w->ty) / CASELLA));
      w->sopra_a = -1; return;
    }
  }
  if (w->lazo) {   // il riquadro per scegliere trascinando
    double x0 = fmin(w->lx, f->mx), x1 = fmax(w->lx, f->mx), y0 = fmin(w->ly - w->s.y, f->my), y1 = fmax(w->ly - w->s.y, f->my);
    if (x1 - x0 > 4 || y1 - y0 > 4) for (int k = 0; k < w->n_mostra; k++) { Rett r = posto(w, k); bool s = r.x < x1 && r.x + r.l > x0 && r.y < y1 && r.y + r.a > y0; if (s != w->v[w->mostra[k]].scelto) { w->v[w->mostra[k]].scelto = s; sporca_zona(f, r); } }
    static double px0, py0, px1, py1; if (f->giu) { px0 = px1 = x0; py0 = py1 = y0; } double ax = fmin(px0, x0), bx = fmax(px1, x1), ay = fmin(py0, y0), by = fmax(py1, y1);   // cambiano solo le strisce tra i bordi di prima e quelli di adesso
    sporca_zona(f, (Rett){ax, ay, fmax(px0, x0) - ax + 1, by - ay}); sporca_zona(f, (Rett){fmin(px1, x1) - 1, ay, bx - fmin(px1, x1) + 1, by - ay}); sporca_zona(f, (Rett){ax, ay, bx - ax, fmax(py0, y0) - ay + 1}); sporca_zona(f, (Rett){ax, fmin(py1, y1) - 1, bx - ax, by - fmin(py1, y1) + 1}); px0 = x0; px1 = x1; py0 = y0; py1 = y1;
    if (f->su || !f->premuto) { w->lazo = false; f->sporca = true; }
  }
  if (f->fuoco || !f->tasto) return;
  if (premuto(f, XK_F2, 0)) vista_comando(w, V_RINOMINA); else if (premuto(f, XK_Delete, 0)) vista_comando(w, V_CESTINA); else if (premuto(f, XK_Delete, ShiftMask)) vista_comando(w, V_ELIMINA);
  else if (premuto(f, XK_c, ControlMask)) vista_comando(w, V_COPIA); else if (premuto(f, XK_x, ControlMask)) vista_comando(w, V_TAGLIA); else if (premuto(f, XK_v, ControlMask)) vista_comando(w, V_INCOLLA);
  else if (premuto(f, XK_a, ControlMask)) vista_comando(w, V_TUTTO); else if (premuto(f, XK_d, ControlMask)) vista_comando(w, V_CESTINA); else if (premuto(f, XK_Insert, ControlMask)) vista_comando(w, V_COPIA); else if (premuto(f, XK_Insert, ShiftMask)) vista_comando(w, V_INCOLLA); else if (premuto(f, XK_Return, Mod1Mask)) vista_comando(w, V_PROPRIETA);
  else if (premuto(f, XK_Menu, 0) || premuto(f, XK_F10, ShiftMask)) { int i = w->fuoco >= 0 && w->fuoco < w->n && w->v[w->fuoco].scelto ? w->fuoco : -1; Rett r = {w->zona.x + 40, w->zona.y + 40, 0, 0}; for (int k = 0; k < w->n_mostra; k++) if (i >= 0 && w->mostra[k] == i) r = posto(w, k); f->mx = r.x + 40; f->my = r.y + 40; menu_vista(w, i); } else if (premuto(f, XK_F5, 0)) vista_comando(w, V_AGGIORNA); else if (premuto(f, XK_n, ControlMask | ShiftMask)) vista_comando(w, V_NUOVA_CARTELLA);
  else if (premuto(f, XK_Return, 0) || premuto(f, XK_KP_Enter, 0)) vista_comando(w, V_APRI);
  else if (w->n_mostra) {
    int d = 0, r = per_riga(w); KeySym t = f->tasto; if (t == XK_Left) d = w->modo == SCRIVANIA ? -r : w->modo == ELENCO ? 0 : -1; else if (t == XK_Right) d = w->modo == SCRIVANIA ? r : w->modo == ELENCO ? 0 : 1; else if (t == XK_Up) d = w->modo == SCRIVANIA ? -1 : -r; else if (t == XK_Down) d = w->modo == SCRIVANIA ? 1 : r;
    int ora = -1; for (int k = 0; k < w->n_mostra; k++) if (w->mostra[k] == w->fuoco) ora = k;
    if (d && ora >= 0 && w->modo == SCRIVANIA) {   // con le icone sparse si va alla piu' vicina in quella direzione
      Elem *e = &w->v[w->fuoco]; int ax = t == XK_Left ? -1 : t == XK_Right ? 1 : 0, ay = t == XK_Up ? -1 : t == XK_Down ? 1 : 0, meglio = 1 << 30, q = ora; for (int k = 0; k < w->n_mostra; k++) { Elem *o = &w->v[w->mostra[k]]; int dx = o->gx - e->gx, dy = o->gy - e->gy, av = dx * ax + dy * ay, lato = abs(dx * ay) + abs(dy * ax); if (av > 0 && av + lato * 3 < meglio) { meglio = av + lato * 3; q = k; } } d = q - ora; if (!d) { f->tasto = 0; return; } }
    int vai = -1; if (d) vai = ora < 0 ? 0 : ora + d; else if (t == XK_Home) vai = 0; else if (t == XK_End) vai = w->n_mostra - 1;
    else if (!(f->mod & (ControlMask | Mod1Mask)) && (unsigned char)f->testo[0] > 32) for (int k = 1; k <= w->n_mostra && vai < 0; k++) { int q = (fmax(ora, 0) + k); q %= w->n_mostra; if (!strncasecmp(w->v[w->mostra[q]].nome, f->testo, strlen(f->testo))) vai = q; }   // scrivere una lettera salta al nome
    if (vai >= 0 && vai < w->n_mostra) { for (int k = 0; k < w->n; k++) w->v[k].scelto = false; w->fuoco = w->ancora = w->mostra[vai]; w->v[w->fuoco].scelto = true; Rett q = posto(w, vai); if (q.y < w->zona.y + 4) w->s.y -= w->zona.y + 8 - q.y; if (q.y + q.a > w->zona.y + w->zona.a) w->s.y += q.y + q.a - w->zona.y - w->zona.a + 8; f->tasto = 0; f->sporca = true; }
  }
}
void vista_giro(Vista *w, Rett z) {
  Fin *f = w->f; if (w->modo == SCRIVANIA && (w->griglia_nuova || w->zona.l != z.l || w->zona.a != z.a)) { w->zona = z; caselle_sistema(w); } w->zona = z; if (w->modo != SCRIVANIA) scorrevole(f, z, &w->s, alto_tutto(w));
  if (f->prova) {
    if (w->rinomina >= 0) for (int k = 0; k < w->n_mostra; k++) if (w->mostra[k] == w->rinomina) { Rett r = posto(w, k); if (f->fuoco == &w->nome && (premuto(f, XK_Return, 0) || premuto(f, XK_KP_Enter, 0))) { fine_rinomina(w, true); return; } if (f->fuoco == &w->nome && premuto(f, XK_Escape, 0)) { fine_rinomina(w, false); return; } Rett q = w->modo == ELENCO ? (Rett){r.x + 38, r.y + 3, fmin(320, r.l - 50), 30} : (Rett){fmax(w->zona.x + 5, r.x - 14), r.y + r.a - 34, r.l + 28, 30}; bool in = dentro(q, f->mx, f->my); campo(f, q, &w->nome, "", NULL); if (in && (f->giu || f->premuto)) return; }
    mouse_e_tasti(w); if (f->dentro && dentro(z, f->mx, f->my)) for (int k = 0; k < w->n_mostra; k++) if (sopra(f, posto(w, k))) break;
    return;
  }
  taglia(f, z);
  if (w->errore || (!w->n_mostra && w->modo != SCRIVANIA)) { const char *t = w->errore ? w->errore : w->filtro[0] ? "Nessun elemento con questo nome" : w->cestino ? "Il cestino è vuoto" : "Questa cartella è vuota"; icona(f, w->cestino ? "cestino" : "cartella", z.x + z.l / 2 - 18, z.y + z.a / 2 - 50, 36, velo(T.tenue, 0.5)); scrivi_in(f, MEDIO, 14.5, (Rett){z.x + 20, z.y + z.a / 2 - 4, z.l - 40, 24}, CENTRO, T.tenue, t); }
  double cq = z.x + z.l - 300; bool largo_ = z.l > 520;
  for (int k = 0; k < w->n_mostra; k++) {
    Rett r = posto(w, k); if (r.y + r.a < z.y || r.y > z.y + z.a || !da_rifare(f, r)) continue;
    Elem *e = &w->v[w->mostra[k]]; bool s = sopra(f, r), sc = w->modo == SCRIVANIA; Colore ct = sc && !T.chiaro ? esa(0xf6f3ec) : T.testo;
    if (w->tirando && w->mostra[k] == w->sopra_a) { riemp(f, r, 9, velo(T.testo, 0.2)); contorno(f, r, 9, T.testo, 1.5); } else if (e->scelto) { riemp(f, r, 9, velo(sc && !T.chiaro ? esa(0xffffff) : T.testo, 0.14)); contorno(f, r, 9, velo(sc && !T.chiaro ? esa(0xffffff) : T.testo, 0.2), 1); } else if (s) riemp(f, r, 9, velo(T.testo, 0.07));
    if (w->modo == ELENCO) {
      icona_elem(f, w->dir, e, r.x + 8, r.y + 6, 24); if (w->rinomina != w->mostra[k]) scrivi_in(f, SANS, 13.5, (Rett){r.x + 42, r.y, (largo_ ? cq : r.x + r.l) - r.x - 50, 36}, SINISTRA, T.testo, e->nome);
      if (largo_) { char b[60]; struct tm *t = localtime(&e->quando); strftime(b, sizeof b, "%d/%m/%Y  %H:%M", t); scrivi_in(f, SANS, 12.5, (Rett){cq, r.y, 140, 36}, SINISTRA, T.tenue, b); if (!e->cartella) { peso_umano(e->peso, b, sizeof b); scrivi_in(f, SANS, 12.5, (Rett){cq + 150, r.y, 116, 36}, DESTRA, T.tenue, b); } }
    } else { double q = sc ? 48 : 56; icona_elem(f, w->dir, e, round(r.x + (r.l - q) / 2), r.y + 6, q); if (w->rinomina != w->mostra[k]) nome_sotto(f, (Rett){r.x, r.y + q + 8, r.l, 34}, e->nome, ct, sc && !T.chiaro); }
  }
  if (w->modo == ELENCO && w->n_mostra) { fondo(f, (Rett){z.x, z.y, z.l, 28}, FONDO); scrivi_in(f, MEDIO, 12, (Rett){z.x + 50, z.y, 200, 28}, SINISTRA, T.tenue, "Nome"); if (largo_) { scrivi_in(f, MEDIO, 12, (Rett){cq, z.y, 140, 28}, SINISTRA, T.tenue, "Modificato"); scrivi_in(f, MEDIO, 12, (Rett){cq + 150, z.y, 116, 28}, DESTRA, T.tenue, "Peso"); } }
  if (w->rinomina >= 0) for (int k = 0; k < w->n_mostra; k++) if (w->mostra[k] == w->rinomina) { Rett r = posto(w, k); campo(f, w->modo == ELENCO ? (Rett){r.x + 38, r.y + 3, fmin(320, r.l - 50), 30} : (Rett){fmax(w->zona.x + 5, r.x - 14), r.y + r.a - 34, r.l + 28, 30}, &w->nome, "", NULL); }
  if (w->tirando) { cairo_push_group(f->c); int q = 0; double ox = 0, oy = 0; for (int k = 0; k < w->n_mostra; k++) if (w->mostra[k] == w->tira) { Rett r = posto(w, k); ox = f->mx - w->tx + r.x; oy = f->my - w->ty + r.y; double m = w->modo == ELENCO ? 24 : w->modo == SCRIVANIA ? 48 : 56; icona_elem(f, w->dir, &w->v[w->tira], w->modo == ELENCO ? f->mx + 8 : round(ox + (r.l - m) / 2), w->modo == ELENCO ? f->my + 4 : oy + 6, m); if (w->modo == ELENCO) { ox = f->mx - 20; oy = f->my - 8; } } q = vista_scelti(w, NULL); if (q > 1) { char b[8]; snprintf(b, sizeof b, "%d", q); Rett r = {f->mx + 10, f->my + 14, 26, 22}; riemp(f, r, 9, T.tasto); scrivi_in(f, FORTE, 12.5, r, CENTRO, T.tasto_testo, b); } cairo_pop_group_to_source(f->c); cairo_paint_with_alpha(f->c, 0.75); }
  if (w->lazo) { Rett r = {fmin(w->lx, f->mx), fmin(w->ly - w->s.y, f->my), fabs(f->mx - w->lx), fabs(f->my - w->ly + w->s.y)}; riemp(f, r, 3, velo(T.testo, 0.1)); contorno(f, r, 3, velo(T.testo, 0.45), 1); }
  ritaglio_fine(f);
  if (w->lavora) { Rett r = {z.x + z.l / 2 - 90, z.y + z.a - 50, 180, 34}; riemp(f, r, 17, T.superficie2); contorno(f, r, 17, T.bordo, 1); scrivi_in(f, MEDIO, 13, r, CENTRO, T.testo, "Un momento…"); }
}
