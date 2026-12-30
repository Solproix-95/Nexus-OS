#define _GNU_SOURCE
// Gestione attivita' (Ctrl+Maiusc+Esc): i programmi aperti e quanto consumano, i grafici, e i componenti del PC.
#include "file.h"
#include "vista.h"
#include <dirent.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <unistd.h>
#define MAXP 600
#define PASSI 60
typedef struct { int pid, padre; unsigned long long cpu; long kb; char com[32], nome[64], app[24]; uid_t uid; int gruppo; bool kernel; } Proc;
typedef struct { char nome[80], app[24]; int pid, n; double cpu; long kb; bool mio, fisso; } Gruppo;
static Fin *f; static int pagina, quale; static Scorri s; static Proc p[MAXP], vecchi[MAXP]; static int np, nv; static Gruppo g[80]; static int ng, scelto_pid; static bool per_ram = true;
static unsigned long long tot0, idle0, dl0, ds0, rr0, rt0; static double st_cpu[PASSI], st_ram[PASSI], st_disco[PASSI], st_rete[PASSI], leggo, scrivo, ricevo, invio, temp; static long m_tot, m_lib, sw_tot, sw_lib; static int in_chiusura; static double chiusura_fine; static char *elenco;

static void comanda(const char *t) { int d = open("/run/nexus/comandi", O_WRONLY | O_NONBLOCK | O_CLOEXEC); if (d < 0) return; if (write(d, t, strlen(t)) < 0) {} close(d); }
static size_t leggi(const char *nome, char *b, size_t n) { int d = open(nome, O_RDONLY | O_CLOEXEC); if (d < 0) { *b = 0; return 0; } ssize_t k = read(d, b, n - 1); close(d); b[k > 0 ? k : 0] = 0; return k > 0 ? k : 0; }
// Il nome che capisce una persona, al posto di quello del processo.
static void battezza(Proc *q, const char *cmd, size_t n) {
  const char *a1 = cmd + strlen(cmd) + 1; if (a1 >= cmd + n) a1 = ""; const char *b = strrchr(cmd, '/'); b = b ? b + 1 : cmd; static const char *const N[][3] = {{"esplora", "Gestione file", "esplora"}, {"blocco", "Editor di testo", "blocco"}, {"impostazioni", "Impostazioni", "impostazioni"}, {"attivita", "Gestione attività", "attivita"}};
  if (!strcmp(b, "nexus")) { snprintf(q->nome, sizeof q->nome, "Desktop e barra"); snprintf(q->app, sizeof q->app, "scrivania"); for (int i = 0; i < 4; i++) if (!strcmp(a1, N[i][0])) { snprintf(q->nome, sizeof q->nome, "%s", N[i][1]); snprintf(q->app, sizeof q->app, "%s", N[i][2]); } }
  else if (!strncmp(b, "firefox", 7)) { strcpy(q->nome, "Firefox"); strcpy(q->app, "firefox"); } else if (!strcmp(b, "Xorg")) strcpy(q->nome, "Schermo (Xorg)"); else snprintf(q->nome, sizeof q->nome, "%s", q->com);
}
static void processi(double tempo) {
  memcpy(vecchi, p, sizeof(Proc) * np); nv = np; np = 0; DIR *d = opendir("/proc"); struct dirent *e; char b[4096], v[80]; if (!d) return;
  while ((e = readdir(d)) && np < MAXP) {
    if (e->d_name[0] < '1' || e->d_name[0] > '9') continue; Proc *q = &p[np]; memset(q, 0, sizeof *q); q->pid = atoi(e->d_name); snprintf(v, sizeof v, "/proc/%d/stat", q->pid); struct stat st; if (!leggi(v, b, sizeof b) || stat(v, &st)) continue; q->uid = st.st_uid;
    char *a = strchr(b, '('), *z = strrchr(b, ')'); if (!a || !z) continue; snprintf(q->com, sizeof q->com, "%.*s", (int)(z - a - 1), a + 1); unsigned long long u, sy; if (sscanf(z + 2, "%*c %d %*d %*d %*d %*d %*u %*u %*u %*u %*u %llu %llu", &q->padre, &u, &sy) != 3) continue; q->cpu = u + sy;
    snprintf(v, sizeof v, "/proc/%d/statm", q->pid); long tutto, res, con; leggi(v, b, sizeof b); if (sscanf(b, "%ld %ld %ld", &tutto, &res, &con) == 3) q->kb = (res - con) * (sysconf(_SC_PAGESIZE) / 1024);   // solo la memoria sua, senza quella in comune
    q->gruppo = -1; for (int i = 0; i < nv; i++) if (vecchi[i].pid == q->pid && !strcmp(vecchi[i].com, q->com)) { memcpy(q->nome, vecchi[i].nome, sizeof q->nome); memcpy(q->app, vecchi[i].app, sizeof q->app); q->kernel = vecchi[i].kernel; break; }
    if (!q->nome[0]) { snprintf(v, sizeof v, "/proc/%d/cmdline", q->pid); size_t n = leggi(v, b, sizeof b); q->kernel = !n; if (n) battezza(q, b, n); else snprintf(q->nome, sizeof q->nome, "%s", q->com); } np++;
  }
  closedir(d); ng = 0; Gruppo ker = {.nome = "Kernel di Linux", .fisso = true}, ser = {.nome = "Servizi di sistema", .fisso = true}; uid_t io = getuid();
  for (int i = 0; i < np; i++) {
    Proc *q = &p[i]; double c = 0; for (int k = 0; k < nv; k++) if (vecchi[k].pid == q->pid && q->cpu >= vecchi[k].cpu) { c = tempo > 0 ? (q->cpu - vecchi[k].cpu) * 100.0 / tempo : 0; break; }
    if (q->kernel) { ker.cpu += c; ker.n++; continue; } if (q->uid != io && strcmp(q->com, "Xorg") && strcmp(q->app, "scrivania")) { ser.cpu += c; ser.kb += q->kb; ser.n++; continue; }
    // i pezzi di Firefox (uno per scheda) si contano insieme al programma
    int capo = i; for (int giri = 0; giri < 6; giri++) { int k = 0; while (k < np && p[k].pid != p[capo].padre) k++; if (k < np && !strcmp(p[k].app, "firefox")) capo = k; else break; }
    int j = 0; while (j < ng && g[j].pid != p[capo].pid) j++; if (j == ng) { if (ng >= 76) continue; memset(&g[ng], 0, sizeof *g); g[ng].pid = p[capo].pid; snprintf(g[ng].nome, sizeof g->nome, "%s", p[capo].nome); snprintf(g[ng].app, sizeof g->app, "%s", p[capo].app); g[ng].mio = p[capo].uid == io && strcmp(p[capo].app, "scrivania"); g[ng].fisso = !g[ng].mio; ng++; } g[j].cpu += c; g[j].kb += q->kb; g[j].n++;
  }
  g[ng++] = ser; g[ng++] = ker; for (int i = 1; i < ng; i++) for (int k = i; k > 0; k--) { Gruppo *a = &g[k - 1], *b2 = &g[k]; bool meglio = a->fisso != b2->fisso ? a->fisso : per_ram ? b2->kb > a->kb : b2->cpu > a->cpu + 0.05; if (!meglio) break; Gruppo t = *a; *a = *b2; *b2 = t; }
}
static void spingi(double *v, double x) { memmove(v, v + 1, (PASSI - 1) * sizeof *v); v[PASSI - 1] = x; }
static void misura(void *x) {
  static double prima; double ora = nx_ora(), sec = prima ? (ora - prima) / 1000 : 1; prima = ora; char b[8192]; leggi("/proc/stat", b, sizeof b); unsigned long long v[8] = {0}, tot = 0; sscanf(b, "cpu %llu %llu %llu %llu %llu %llu %llu %llu", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7); for (int i = 0; i < 8; i++) tot += v[i]; unsigned long long idle = v[3] + v[4]; double dt = tot - tot0; spingi(st_cpu, tot0 && dt > 0 ? 100 * (1 - (idle - idle0) / dt) : 0);
  leggi("/proc/meminfo", b, sizeof b); char *q; if ((q = strstr(b, "MemTotal:"))) m_tot = atol(q + 9); if ((q = strstr(b, "MemAvailable:"))) m_lib = atol(q + 13); if ((q = strstr(b, "SwapTotal:"))) sw_tot = atol(q + 10); if ((q = strstr(b, "SwapFree:"))) sw_lib = atol(q + 9); spingi(st_ram, m_tot ? 100.0 * (m_tot - m_lib) / m_tot : 0);
  FILE *h = fopen("/proc/diskstats", "r"); unsigned long long dl = 0, ds = 0, rr = 0, rt = 0; char r[400], n[40]; while (h && fgets(r, sizeof r, h)) { unsigned long long a, c; if (sscanf(r, "%*d %*d %39s %*u %*u %llu %*u %*u %*u %llu", n, &a, &c) == 3 && ((!strncmp(n, "sd", 2) && strlen(n) == 3) || (!strncmp(n, "nvme", 4) && !strchr(n, 'p')) || (!strncmp(n, "mmcblk", 6) && !strchr(n, 'p')))) { dl += a * 512; ds += c * 512; } } if (h) fclose(h);
  h = fopen("/proc/net/dev", "r"); while (h && fgets(r, sizeof r, h)) { char *c = strchr(r, ':'); if (!c) continue; *c = 0; q = r; while (*q == ' ') q++; if (!strcmp(q, "lo")) continue; unsigned long long a, t; if (sscanf(c + 1, "%llu %*u %*u %*u %*u %*u %*u %*u %llu", &a, &t) == 2) { rr += a; rt += t; } } if (h) fclose(h);
  if (tot0) { leggo = dl >= dl0 ? (dl - dl0) / sec : 0; scrivo = ds >= ds0 ? (ds - ds0) / sec : 0; ricevo = rr >= rr0 ? (rr - rr0) / sec : 0; invio = rt >= rt0 ? (rt - rt0) / sec : 0; } dl0 = dl; ds0 = ds; rr0 = rr; rt0 = rt; spingi(st_disco, leggo + scrivo); spingi(st_rete, ricevo + invio);
  temp = 0; for (int i = 0; i < 8 && !temp; i++) { char w[80], y[40]; snprintf(w, sizeof w, "/sys/class/hwmon/hwmon%d/name", i); leggi(w, y, sizeof y); if (strncmp(y, "coretemp", 8) && strncmp(y, "k8temp", 6) && strncmp(y, "k10temp", 7) && strncmp(y, "acpitz", 6)) continue; snprintf(w, sizeof w, "/sys/class/hwmon/hwmon%d/temp1_input", i); leggi(w, y, sizeof y); temp = atof(y) / 1000; } if (!temp) { leggi("/sys/class/thermal/thermal_zone0/temp", b, 40); temp = atof(b) / 1000; }
  static int giri; if (giri++ % 2 == 0 || !np) { static unsigned long long t0; processi(t0 ? (double)(tot - t0) : 0); t0 = tot; } tot0 = tot; idle0 = idle;
  if (in_chiusura && nx_ora() > chiusura_fine) { if (!kill(in_chiusura, 0)) kill(in_chiusura, SIGKILL); in_chiusura = 0; }   // non ha voluto chiudersi con le buone
  f->sporca = true;
}
static void termina(Fin *x, int k, const char *t) { if (k) return; if (kill(scelto_pid, SIGTERM)) { avvisa(f, "È già chiuso"); return; } in_chiusura = scelto_pid; chiusura_fine = nx_ora() + 3000; }
static void chiedi_termina(Gruppo *q) { scelto_pid = q->pid; char t[200]; snprintf(t, sizeof t, "Chiudere “%s” per forza?", q->nome); dialogo_apri(f, t, "Quello che non hai salvato in quel programma si perde.", NULL, "Termina", "Annulla", NULL, 1, termina); }
static void colora_uso(Rett r, double q) { if (q > 0.002) riemp(f, r, 6, velo(T.testo, 0.05 + 0.22 * fmin(1, q))); }
static void pag_processi(Rett z) {
  double c1 = z.x + z.l - 300, y = z.y + 14; Gruppo *sel = NULL; for (int i = 0; i < ng; i++) if (g[i].pid && g[i].pid == scelto_pid) sel = &g[i]; char b[60];
  scrivi_in(f, TITOLI, 23, (Rett){z.x + 20, y, 300, 34}, SINISTRA, T.testo, "Programmi aperti"); if (tasto_spento(f, (Rett){z.x + z.l - 134, y, 114, 34}, "x", "Termina", CONTORNO, !sel || !sel->mio) || (sel && sel->mio && premuto(f, XK_Delete, 0))) chiedi_termina(sel); y += 48;
  Rett hc = {c1, y, 90, 28}, hm = {c1 + 100, y, 110, 28}; scrivi_in(f, MEDIO, 12, (Rett){z.x + 58, y, 200, 28}, SINISTRA, T.tenue, "Nome"); scrivi_in(f, MEDIO, 12, hc, DESTRA, per_ram ? T.tenue : T.testo, per_ram ? "Processore" : "Processore ↓"); scrivi_in(f, MEDIO, 12, hm, DESTRA, per_ram ? T.testo : T.tenue, per_ram ? "Memoria ↓" : "Memoria"); if (cliccato(f, hc)) { per_ram = false; processi(0); } if (cliccato(f, hm)) { per_ram = true; processi(0); } y += 28;
  Rett q = {z.x, y, z.l, z.y + z.a - y}; scorrevole(f, q, &s, ng * 40 + 12); taglia(f, q); y -= s.y;
  for (int i = 0; i < ng; i++, y += 40) {
    if (y + 40 < q.y || y > q.y + q.a) continue; Rett r = {z.x + 10, y, z.l - 26, 38}; bool su = r.y + r.a > q.y && sopra(f, r); if (g[i].pid && g[i].pid == scelto_pid) { prescelto(f, r, 9); } else if (su) riemp(f, r, 9, velo(T.testo, 0.06)); if (f->prova && f->giu && su) { scelto_pid = g[i].pid; f->sporca = true; }
    if (g[i].app[0] && strcmp(g[i].app, "scrivania")) icona_app(f, g[i].app, z.x + 22, y + 7, 24); else icona(f, g[i].fisso ? "cpu" : "griglia", z.x + 25, y + 10, 18, T.tenue); if (g[i].n > 1) snprintf(b, sizeof b, "%.40s  (%d)", g[i].nome, g[i].n); else snprintf(b, sizeof b, "%.50s", g[i].nome); scrivi_in(f, SANS, 13.5, (Rett){z.x + 58, y, c1 - z.x - 60, 38}, SINISTRA, g[i].fisso ? T.tenue : T.testo, b);
    colora_uso((Rett){c1 + 20, y + 4, 76, 30}, g[i].cpu / 100); colora_uso((Rett){c1 + 116, y + 4, 100, 30}, m_tot ? (double)g[i].kb / m_tot : 0); snprintf(b, sizeof b, "%.1f%%", g[i].cpu); for (char *k = b; *k; k++) if (*k == '.') *k = ','; scrivi_in(f, MONO, 12.5, (Rett){c1, y, 90, 38}, DESTRA, T.testo, b); if (g[i].kb) peso_umano((long long)g[i].kb * 1024, b, sizeof b); else strcpy(b, "–"); scrivi_in(f, MONO, 12.5, (Rett){c1 + 100, y, 110, 38}, DESTRA, T.testo, b);
    if (g[i].mio && su) { if (tasto(f, (Rett){z.x + z.l - 58, y + 5, 28, 28}, "x", NULL, PIATTO)) { chiedi_termina(&g[i]); break; } }
  }
  ritaglio_fine(f);
}
// Il grafico dell'ultimo minuto.
static void grafico(Rett r, const double *v, double max, Colore c) {
  riemp(f, r, 10, velo(T.testo, 0.04)); if (f->prova) return; cairo_t *k = f->c; cairo_save(k); percorso_tondo(k, r, 4); cairo_clip(k); cairo_set_line_width(k, 1); cairo_set_source_rgba(k, T.testo.r, T.testo.g, T.testo.b, 0.07); for (int i = 1; i < 4; i++) { cairo_move_to(k, r.x, round(r.y + r.a * i / 4) + 0.5); cairo_line_to(k, r.x + r.l, round(r.y + r.a * i / 4) + 0.5); } for (int i = 1; i < 6; i++) { cairo_move_to(k, round(r.x + r.l * i / 6) + 0.5, r.y); cairo_line_to(k, round(r.x + r.l * i / 6) + 0.5, r.y + r.a); } cairo_stroke(k);
  for (int g2 = 0; g2 < 2; g2++) { cairo_new_path(k); for (int i = 0; i < PASSI; i++) cairo_line_to(k, r.x + r.l * i / (PASSI - 1), r.y + r.a - 2 - (r.a - 6) * fmin(1, v[i] / max)); if (!g2) { cairo_line_to(k, r.x + r.l, r.y + r.a); cairo_line_to(k, r.x, r.y + r.a); cairo_close_path(k); cairo_set_source_rgba(k, c.r, c.g, c.b, 0.18); cairo_fill(k); } else { cairo_set_source_rgb(k, c.r, c.g, c.b); cairo_set_line_width(k, 1.8); cairo_set_line_join(k, CAIRO_LINE_JOIN_ROUND); cairo_stroke(k); } } cairo_restore(k); contorno(f, r, 10, velo(T.testo, 0.12), 1);
}
static double tetto(const double *v) { double m = 100 * 1024; for (int i = 0; i < PASSI; i++) while (v[i] > m) m *= 2; return m; }
static void velocita(double v, char *t, size_t n) { peso_umano((long long)v, t, n); size_t k = strlen(t); snprintf(t + k, n - k, "/s"); }
static void pag_prestazioni(Rett z) {
  static const char *const N[] = {"Processore", "Memoria", "Disco", "Rete"}; const double *v[] = {st_cpu, st_ram, st_disco, st_rete}; double mx[] = {100, 100, tetto(st_disco), tetto(st_rete)}; Colore c[] = {T.testo, T.testo, T.testo, T.testo}; char b[4][60], a1[40], a2[40]; snprintf(b[0], 60, "%.0f%%", st_cpu[PASSI - 1]); peso_umano((long long)(m_tot - m_lib) * 1024, a1, sizeof a1); snprintf(b[1], 60, "%.0f%% · %s", st_ram[PASSI - 1], a1); velocita(leggo + scrivo, b[2], 60); velocita(ricevo + invio, b[3], 60);
  double lw = z.l > 560 ? 190 : 150; for (int i = 0; i < 4; i++) { Rett r = {z.x + 12, z.y + 14 + i * 74, lw, 66}; if (quale == i) { prescelto(f, r, 10); } else if (sopra(f, r)) riemp(f, r, 10, velo(T.testo, 0.06)); Rett m = {r.x + 8, r.y + 10, 58, 46}; grafico(m, v[i], mx[i], c[i]); scrivi_in(f, MEDIO, 13.5, (Rett){r.x + 74, r.y + 12, lw - 78, 20}, SINISTRA, T.testo, N[i]); scrivi_in(f, SANS, 12, (Rett){r.x + 74, r.y + 32, lw - 78, 20}, SINISTRA, T.tenue, b[i]); if (cliccato(f, r)) quale = i; }
  double x = z.x + lw + 32, l = z.l - lw - 54, y = z.y + 14; scrivi_in(f, TITOLI, 23, (Rett){x, y, l, 34}, SINISTRA, T.testo, N[quale]); scrivi_in(f, FORTE, 17, (Rett){x, y, l, 34}, DESTRA, c[quale], b[quale]); y += 44; double h = fmax(120, fmin(250, z.a - 256)); grafico((Rett){x, y, l, h}, v[quale], mx[quale], c[quale]); y += h + 6; velocita(mx[quale], a1, sizeof a1); scrivi_in(f, SANS, 11.5, (Rett){x, y, l, 18}, SINISTRA, T.tenue, "Ultimo minuto"); scrivi_in(f, SANS, 11.5, (Rett){x, y, l, 18}, DESTRA, T.tenue, quale < 2 ? "100%" : a1); y += 30;
  if (quale == 0) {   // le tre modalita' (le stesse di Alt+F)
    static const char *const P[][2] = {{"risparmio", "Risparmio"}, {"bilanciata", "Bilanciate"}, {"massime", "Massime"}}; char o[24]; leggi("/run/nexus/prestazioni", o, sizeof o); o[strcspn(o, "\n")] = 0; double w = fmin(110, (l - 12) / 3); for (int i = 0; i < 3; i++) if (tasto(f, (Rett){x + i * (w + 6), y, w, 32}, NULL, P[i][1], !strcmp(o, P[i][0]) ? ACCESO : CONTORNO)) { char t[60]; snprintf(t, sizeof t, "prestazioni %s\n", P[i][0]); comanda(t); } scrivi_in(f, MONO, 11, (Rett){x, y, l, 32}, DESTRA, T.tenue, l > 440 ? "Alt+F" : ""); y += 46;
  }
  char r[6][2][60]; int n = 0;
#define VOCE(a, ...) { snprintf(r[n][0], 60, a); snprintf(r[n++][1], 60, __VA_ARGS__); }
  if (quale == 0) { char w[2048]; leggi("/proc/uptime", w, sizeof w); long up = atol(w); int thr = 0; for (int i = 0; i < np; i++) thr += !p[i].kernel; VOCE("Programmi in moto", "%d", thr) VOCE("Acceso da", "%ld h %02ld min", up / 3600, up / 60 % 60) if (temp > 0) VOCE("Temperatura", "%.0f °C", temp) leggi("/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq", w, sizeof w); if (atol(w)) VOCE("Velocità adesso", "%.2f GHz", atof(w) / 1e6) }
  else if (quale == 1) { peso_umano((long long)m_tot * 1024, a1, sizeof a1); VOCE("In tutto", "%s", a1) peso_umano((long long)m_lib * 1024, a1, sizeof a1); VOCE("Libera", "%s", a1) peso_umano((long long)(sw_tot - sw_lib) * 1024, a1, sizeof a1); peso_umano((long long)sw_tot * 1024, a2, sizeof a2); VOCE("Compressa", "%s di %s", a1, a2) }
  else if (quale == 2) { velocita(leggo, a1, sizeof a1); VOCE("Legge", "%s", a1) velocita(scrivo, a1, sizeof a1); VOCE("Scrive", "%s", a1) } else { velocita(ricevo, a1, sizeof a1); VOCE("Riceve", "%s", a1) velocita(invio, a1, sizeof a1); VOCE("Invia", "%s", a1) }
  for (int i = 0; i < n; i++) { double q = x + i % 2 * (l / 2), w = y + i / 2 * 46; scrivi_in(f, SANS, 12, (Rett){q, w, l / 2, 18}, SINISTRA, T.tenue, r[i][0]); scrivi_in(f, MEDIO, 15, (Rett){q, w + 17, l / 2 - 8, 22}, SINISTRA, T.testo, r[i][1]); }
}
static void salva_elenco(void) {
  char d[600], n[300], q[1000], *t = malloc(65536); size_t k = snprintf(t, 65536, "Componenti di questo PC (Nexus OS " VERSIONE ")\n\n"); char *c = strdup(elenco), *sv = NULL; for (char *r = strtok_r(c, "\n", &sv); r && k < 65000; r = strtok_r(NULL, "\n", &sv)) { char *w = r, *a = strsep(&w, "|"), *b = strsep(&w, "|"), *e = strsep(&w, "|"); if (e) k += snprintf(t + k, 65536 - k, "%s: %s\n    %s%s\n", a, b, e, w && !strcmp(w, "manca") ? "  [manca il driver]" : ""); } casa("Documenti", d, sizeof d); const char *er = crea(d, "Componenti del PC.txt", false, n, sizeof n); if (!er) { snprintf(q, sizeof q, "%s/%s", d, n); er = scrivi_sicuro(q, t, k); } avvisa(f, "%s", er ? er : "Salvato nei Documenti"); free(c); free(t);
}
static void pag_componenti(Rett z) {
  static const char *const I[][2] = {{"PC", "pc"}, {"Processore", "cpu"}, {"Memoria", "ram"}, {"Scheda madre", "scheda"}, {"Chipset", "scheda"}, {"Scheda video", "immagine"}, {"Schermo", "scrivania"}, {"Disco", "disco"}, {"Lettore CD", "cd"}, {"Rete", "rete"}, {"Suono", "musica"}, {"TV e video", "video"}, {"Videocamera", "video"}, {"Bluetooth", "attivita"}, {"Mouse e tastiera", "tastiera"}, {"Stampante", "documento"}, {"Batteria", "batteria"}, {"Modem", "rete"}, {"Dispositivi USB", "usb"}, {"Controller", "server"}};
  if (!elenco) { size_t n; const char *e; elenco = leggi_tutto("/run/nexus/componenti", 1 << 20, &n, &e); } double y = z.y + 14; scrivi_in(f, TITOLI, 23, (Rett){z.x + 20, y, z.l - 300, 34}, SINISTRA, T.testo, "Componenti del PC"); if (tasto(f, (Rett){z.x + z.l - 210, y, 150, 34}, "salva", "Salva l'elenco", CONTORNO) && elenco) salva_elenco(); if (tasto(f, (Rett){z.x + z.l - 54, y, 34, 34}, "ricarica", NULL, CONTORNO)) { comanda("componenti\n"); avvisa(f, "Cerco di nuovo…"); } y += 48;
  Rett q = {z.x, y, z.l, z.y + z.a - y}; static double alto = 600; scorrevole(f, q, &s, alto); if (!elenco) { scrivi_in(f, SANS, 14, (Rett){z.x, y + 60, z.l, 30}, CENTRO, T.tenue, "Sto riconoscendo i componenti…"); return; } taglia(f, q); double y0 = y -= s.y; int trovati = 0;
  for (size_t i = 0; i < sizeof I / sizeof *I; i++) {
    bool primo = true; for (const char *r = elenco; *r;) {
      const char *fine = strchrnul(r, '\n'); size_t n = strlen(I[i][0]); if (!strncmp(r, I[i][0], n) && r[n] == '|') {
        char b[900]; snprintf(b, sizeof b, "%.*s", (int)(fine - r), r); char *w = b, *nome, *det, *st; strsep(&w, "|"); nome = strsep(&w, "|"); det = strsep(&w, "|"); st = w ? w : ""; if (primo) { y += trovati ? 10 : 0; icona(f, I[i][1], z.x + 22, y + 11, 20, T.testo); scrivi_in(f, FORTE, 13.5, (Rett){z.x + 54, y, 150, 42}, SINISTRA, T.testo, I[i][0]); riemp(f, (Rett){z.x + 20, y - 2, z.l - 44, 1}, 0, T.bordo); primo = false; } trovati++;
        double x = z.x + (z.l > 560 ? 200 : 170), l = z.l - (x - z.x) - 30; bool m = !strcmp(st, "manca"); scrivi_in(f, MEDIO, 13.5, (Rett){x, y + 3, l - (m ? 120 : 0), 20}, SINISTRA, T.testo, nome ? nome : ""); scrivi_in(f, SANS, 12.5, (Rett){x, y + 21, l, 18}, SINISTRA, T.tenue, det ? det : ""); if (m) scrivi_in(f, MEDIO, 12.5, (Rett){x, y + 3, l, 20}, DESTRA, T.attenzione, "manca il driver"); y += 44; }
      r = *fine ? fine + 1 : fine;
    }
  }
  alto = y - y0 + 20; ritaglio_fine(f);
}
static void disegna(Fin *x) {
  static const char *const N[][2] = {{"Programmi", "griglia"}, {"Prestazioni", "attivita"}, {"Componenti", "cpu"}}; double lat = f->l < 700 ? 54 : 168; fondo(f, (Rett){0, 0, f->l, f->a}, FONDO); fondo(f, (Rett){0, 0, lat, f->a}, LATO); riemp(f, (Rett){lat - 1, 0, 1, f->a}, 0, T.bordo);
  for (int i = 0; i < 3; i++) { Rett r = {8, 14 + i * 40, lat - 16, 36}; bool sc = pagina == i; if (sc) { prescelto(f, r, 9); } else if (sopra(f, r)) riemp(f, r, 9, velo(T.testo, 0.06)); icona(f, N[i][1], r.x + 10, r.y + 9, 18, sc ? T.testo : T.tenue); if (lat > 60) scrivi_in(f, sc ? MEDIO : SANS, 14, (Rett){r.x + 38, r.y, r.l - 42, 36}, SINISTRA, T.testo, N[i][0]); if (cliccato(f, r)) { pagina = i; s.y = 0; } }
  if (premuto(f, XK_Tab, ControlMask)) { pagina = (pagina + 1) % 3; s.y = 0; } Rett z = {lat, 0, f->l - lat, f->a}; if (pagina == 0) pag_processi(z); else if (pagina == 1) pag_prestazioni(z); else pag_componenti(z);
}
static void rileggi_componenti(void *d) { static time_t t; struct stat st; if (!stat("/run/nexus/componenti", &st) && st.st_mtime != t) { t = st.st_mtime; free(elenco); elenco = NULL; f->sporca = true; } }
static void vai_a(int i) { pagina = i % 3; }
int attivita(const char *quale_) { if (nx_unico("attivita", quale_ ? atoi(quale_) : -1)) return 0; if (quale_) pagina = atoi(quale_) % 3; f = fin_nuova("Gestione attività", "attivita", 840, 560, NORMALE, disegna, NULL); nx_unico_sono(f, "attivita", vai_a); misura(NULL); nx_ogni(1000, misura, NULL); nx_ogni(1500, rileggi_componenti, NULL); fin_mostra(f, true); nx_ciclo(); return 0; }
