#include "sfondo.h"
#include "file.h"
const char *const NOMI_TINTE[N_TINTE] = {"Nexus", "Tramonto", "Oceano", "Bosco", "Lavanda", "Pesca", "Grafite", "Tinta unita"};

void sfondo_leggi(char *t, size_t n) { char p[600]; snprintf(t, n, "tinta:0"); FILE *f = fopen(nx_config("sfondo", p, sizeof p), "r"); if (!f) return; if (fgets(t, n, f)) t[strcspn(t, "\n")] = 0; fclose(f); if (!t[0]) snprintf(t, n, "tinta:0"); }
void sfondo_salva(const char *s) { char p[600]; nx_config("sfondo", p, sizeof p); if (!scrivi_sicuro(p, s, strlen(s))) tema_salva(T.chiaro, T.tonalita); }

// Una macchia di colore che sfuma nel nulla.
static void macchia(cairo_t *c, double x, double y, double r, Colore k, double alfa) {
  cairo_pattern_t *p = cairo_pattern_create_radial(x, y, 0, x, y, r); for (int i = 0; i <= 8; i++) { double t = i / 8.0, q = 1 - t; cairo_pattern_add_color_stop_rgba(p, t, k.r, k.g, k.b, alfa * q * q * (3 - 2 * q)); }
  cairo_set_source(c, p); cairo_pattern_destroy(p); cairo_paint(c);
}
bool sfondo_disegna(cairo_t *c, double l, double a, const char *s) {
  int n = 0; bool ok = true;
  if (!strncmp(s, "foto:", 5)) {
    const char *e; cairo_surface_t *g = immagine_carica(s + 5, &e);
    if (g) { double w = cairo_image_surface_get_width(g), h = cairo_image_surface_get_height(g), k = fmax(l / w, a / h); cairo_save(c); cairo_translate(c, (l - w * k) / 2, (a - h * k) / 2); cairo_scale(c, k, k); cairo_set_source_surface(c, g, 0, 0); cairo_pattern_set_filter(cairo_get_source(c), CAIRO_FILTER_GOOD); cairo_paint(c); cairo_restore(c); cairo_surface_destroy(g); return true; }
    ok = false;
  } else if (!strncmp(s, "tinta:", 6)) n = atoi(s + 6);
  if (n < 0 || n >= N_TINTE) n = 0;
  // le macchie di ogni tinta: x, y, raggio (in parti dello schermo) e colore
  static const struct { double x, y, r; unsigned c; } M[N_TINTE][3] = {
      {{0.12, 1.02, 0.75, 0xff5f86}, {0.55, 1.12, 0.7, 0xffb46a}, {0.95, 0.95, 0.75, 0x6fd3ff}}, {{0.5, 1.1, 0.9, 0xff7a3c}, {0.15, 0.8, 0.6, 0xd8325f}, {0.9, 0.85, 0.55, 0xffc46a}},
      {{0.2, 0.1, 0.8, 0x1f6fb8}, {0.85, 0.9, 0.85, 0x18a5b8}, {0.5, 0.55, 0.5, 0x3a4fc0}}, {{0.15, 0.95, 0.85, 0x2f8a5a}, {0.85, 0.2, 0.7, 0x1f6b6a}, {0.7, 1.0, 0.6, 0x9ab84a}},
      {{0.2, 0.15, 0.8, 0x7c6cf0}, {0.85, 0.9, 0.8, 0xc06ad8}, {0.5, 0.6, 0.5, 0x5b8ae0}}, {{0.15, 0.2, 0.8, 0xff9a7a}, {0.9, 0.8, 0.85, 0xffc98a}, {0.5, 1.0, 0.6, 0xff7a9a}},
      {{0.5, 0.0, 0.9, 0x55535e}, {0.1, 1.0, 0.7, 0x34323c}, {0.9, 1.0, 0.7, 0x44424c}}, {{0}, {0}, {0}}};
  Colore b = n == N_TINTE - 1 ? T.sfondo : T.chiaro ? mescola(T.sfondo, esa(0xffffff), 0.8) : mescola(T.sfondo, esa(0x000000), 0.95);
  cairo_set_source_rgb(c, b.r, b.g, b.b); cairo_paint(c); double m = fmax(l, a);
  for (int i = 0; i < 3; i++) if (M[n][i].r > 0) macchia(c, M[n][i].x * l, M[n][i].y * a, M[n][i].r * m, esa(M[n][i].c), T.chiaro ? 0.5 : 0.42);
  // un granello di disturbo: senza, sulle sfumature scure si vedono le "strisce"
  cairo_surface_t *g = cairo_get_target(c); if (n != N_TINTE - 1 && cairo_surface_get_type(g) == CAIRO_SURFACE_TYPE_IMAGE) {
    cairo_surface_flush(g); unsigned char *d = cairo_image_surface_get_data(g); int st = cairo_image_surface_get_stride(g), w = cairo_image_surface_get_width(g), h = cairo_image_surface_get_height(g); uint32_t z = 2463534242u;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { z ^= z << 13; z ^= z >> 17; z ^= z << 5; int k = (int)(z % 5) - 2; unsigned char *q = d + (size_t)y * st + x * 4; for (int i = 0; i < 3; i++) { int v = q[i] + k; q[i] = v < 0 ? 0 : v > 255 ? 255 : v; } }
    cairo_surface_mark_dirty(g);
  }
  return ok;
}
