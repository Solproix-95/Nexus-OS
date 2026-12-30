#define _GNU_SOURCE
#include "file.h"
#include "nx.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/fs.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

const char *spiega(int e) {
  switch (e) {
    case 0: return NULL;
    case EACCES: case EPERM: return "Non hai il permesso di farlo qui.";
    case ENOSPC: case EDQUOT: return "Lo spazio è finito: elimina qualcosa e riprova.";
    case EROFS: return "Questo disco si può solo leggere.";
    case EEXIST: case ENOTEMPTY: return "C'è già un elemento con questo nome.";
    case ENOENT: return "Non c'è più: forse è stato spostato o eliminato.";
    case ENAMETOOLONG: return "Il nome è troppo lungo.";
    case EIO: return "Il disco non risponde bene: controlla che sia collegato.";
    case EBUSY: return "È in uso: chiudi i programmi che lo usano e riprova.";
    default: return "Non ci sono riuscito. Riprova.";
  }
}
const char *casa(const char *sotto, char *b, size_t n) { const char *c = getenv("HOME"); if (!c) c = "/home/utente"; if (sotto && *sotto) snprintf(b, n, "%s/%s", c, sotto); else snprintf(b, n, "%s", c); return b; }
const char *cestino_file(void) { static char p[600]; char d[600]; casa(".local", d, sizeof d); mkdir(d, 0700); casa(".local/share", d, sizeof d); mkdir(d, 0700); casa(".local/share/Trash", d, sizeof d); mkdir(d, 0700); casa(".local/share/Trash/info", d, sizeof d); mkdir(d, 0700); casa(".local/share/Trash/files", p, sizeof p); mkdir(p, 0700); return p; }

// Confronta due nomi come li ordinerebbe una persona: senza maiuscole, e con i numeri interi (2 viene prima di 10).
int confronta_nomi(const char *a, const char *b) {
  const char *a0 = a, *b0 = b;
  while (*a && *b) {
    if (*a >= '0' && *a <= '9' && *b >= '0' && *b <= '9') {
      while (*a == '0') a++;
      while (*b == '0') b++;
      const char *p = a, *q = b; while (*p >= '0' && *p <= '9') p++; while (*q >= '0' && *q <= '9') q++;
      if (p - a != q - b) return p - a < q - b ? -1 : 1;
      int d = strncmp(a, b, p - a); if (d) return d; a = p; b = q; continue;
    }
    unsigned char x = *a, y = *b; if (x >= 'A' && x <= 'Z') x += 32; if (y >= 'A' && y <= 'Z') y += 32;
    if (x != y) return x < y ? -1 : 1;
    a++; b++;
  }
  if (*a || *b) return *a ? 1 : -1;
  return strcmp(a0, b0);
}
static int ordina(const void *a, const void *b) { const Elem *x = a, *y = b; if (x->cartella != y->cartella) return x->cartella ? -1 : 1; return confronta_nomi(x->nome, y->nome); }
int elenca(const char *dir, Elem **v) {
  *v = NULL; DIR *d = opendir(dir); if (!d) return -errno; int n = 0, cap = 0; struct dirent *e;
  while ((e = readdir(d))) {
    if (e->d_name[0] == '.') continue;   // i file nascosti restano nascosti
    if (n == cap) { cap = cap ? cap * 2 : 64; Elem *q = realloc(*v, cap * sizeof **v); if (!q) break; *v = q; }
    Elem *k = &(*v)[n]; memset(k, 0, sizeof *k); snprintf(k->nome, sizeof k->nome, "%s", e->d_name); struct stat s;
    if (!fstatat(dirfd(d), e->d_name, &s, 0) || !fstatat(dirfd(d), e->d_name, &s, AT_SYMLINK_NOFOLLOW)) { k->cartella = S_ISDIR(s.st_mode); k->peso = s.st_size; k->quando = s.st_mtime; }
    n++;
  }
  closedir(d); if (n) qsort(*v, n, sizeof **v, ordina); return n;
}
void nome_libero(const char *dir, const char *nome, char *fuori, size_t n) {
  char p[PATH_MAX], base[NAME_MAX + 1], est[NAME_MAX + 1] = ""; struct stat s; snprintf(base, sizeof base, "%s", nome); snprintf(fuori, n, "%s", nome);
  char *q = strrchr(base, '.'); if (q && q != base) { snprintf(est, sizeof est, "%s", q); *q = 0; }
  for (int i = 2; i < 10000; i++) { snprintf(p, sizeof p, "%s/%s", dir, fuori); if (lstat(p, &s) && errno == ENOENT) return; snprintf(fuori, n, "%.200s (%d)%.40s", base, i, est); }
}
static const char *nome_valido(const char *n) {
  if (!*n || !strcmp(n, ".") || !strcmp(n, "..")) return "Scrivi un nome.";
  if (strchr(n, '/')) return "Il nome non può contenere la barra /";
  if (*n == '.') return "Il nome non può iniziare con un punto.";
  for (const char *p = n; *p; p++) if ((unsigned char)*p < 32) return "Il nome contiene un segno che non si può usare.";
  return strlen(n) > NAME_MAX ? "Il nome è troppo lungo." : NULL;
}
const char *crea(const char *dir, const char *nome, bool cartella, char *creato, size_t n) {
  const char *e = nome_valido(nome); if (e) return e;
  char p[PATH_MAX]; nome_libero(dir, nome, creato, n); snprintf(p, sizeof p, "%s/%s", dir, creato);
  if (cartella) return mkdir(p, 0755) ? spiega(errno) : NULL;
  int d = open(p, O_CREAT | O_EXCL | O_WRONLY, 0644); if (d < 0) return spiega(errno); close(d); return NULL;
}
// Rinomina senza mai coprire un altro file: lo garantisce il kernel; dove non sa farlo (vecchie chiavette) si controlla prima.
static int sposta_solo_se_libero(const char *a, const char *b) {
  if (!syscall(SYS_renameat2, AT_FDCWD, a, AT_FDCWD, b, RENAME_NOREPLACE)) return 0;
  if (errno != EINVAL && errno != ENOSYS) return errno;
  struct stat s; if (!lstat(b, &s)) return EEXIST; return rename(a, b) ? errno : 0;
}
const char *rinomina(const char *dir, const char *da, const char *a) {
  if (!strcmp(da, a)) return NULL; const char *e = nome_valido(a); if (e) return e;
  char p[PATH_MAX], q[PATH_MAX]; snprintf(p, sizeof p, "%s/%s", dir, da); snprintf(q, sizeof q, "%s/%s", dir, a); struct stat s, t; if ((e = protetto(p))) return e;
  if (!strcasecmp(da, a) && !lstat(p, &s) && !lstat(q, &t) && s.st_ino == t.st_ino && s.st_dev == t.st_dev) return rename(p, q) ? spiega(errno) : NULL;   // solo maiuscole, su una chiavetta
  return spiega(sposta_solo_se_libero(p, q));
}

// ---------------------------------------------------------------- copiare, spostare, eliminare
static int copia_uno(const char *da, const char *a);
static int copia_file(const char *da, const char *a, const struct stat *s) {
  int e = 0, i = open(da, O_RDONLY | O_CLOEXEC); if (i < 0) return errno;
  int o = open(a, O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC, (s->st_mode & 0777) | 0200); if (o < 0) { e = errno; close(i); return e; }
  static char b[256 * 1024]; ssize_t n;
  while (!e && (n = read(i, b, sizeof b)) != 0) { if (n < 0) { if (errno != EINTR) e = errno; continue; } for (ssize_t k = 0; k < n && !e;) { ssize_t w = write(o, b + k, n - k); if (w < 0) { if (errno != EINTR) e = errno; } else k += w; } }
  struct timespec t[2] = {s->st_atim, s->st_mtim}; if (!e) futimens(o, t);
  if (!e && fsync(o) && errno != EINVAL) e = errno;
  if (close(o) && !e) e = errno;
  close(i); if (e) unlink(a); return e;   // una copia a meta' non si lascia in giro
}
static int copia_cartella(const char *da, const char *a, const struct stat *s) {
  if (mkdir(a, 0700)) return errno; DIR *d = opendir(da); if (!d) return errno; int e = 0; struct dirent *x;
  while (!e && (x = readdir(d))) { if (!strcmp(x->d_name, ".") || !strcmp(x->d_name, "..")) continue; char p[PATH_MAX], q[PATH_MAX]; if (snprintf(p, sizeof p, "%s/%s", da, x->d_name) >= PATH_MAX || snprintf(q, sizeof q, "%s/%s", a, x->d_name) >= PATH_MAX) e = ENAMETOOLONG; else e = copia_uno(p, q); }
  closedir(d); if (!e) { chmod(a, s->st_mode & 0777); struct timespec t[2] = {s->st_atim, s->st_mtim}; utimensat(AT_FDCWD, a, t, 0); } return e;
}
static int copia_uno(const char *da, const char *a) {
  struct stat s; if (lstat(da, &s)) return errno;
  if (S_ISDIR(s.st_mode)) return copia_cartella(da, a, &s);
  if (S_ISLNK(s.st_mode)) { char l[PATH_MAX]; ssize_t n = readlink(da, l, sizeof l - 1); if (n < 0) return errno; l[n] = 0; return symlink(l, a) ? errno : 0; }
  if (S_ISREG(s.st_mode)) return copia_file(da, a, &s);
  return 0;   // prese e simili: non sono file dell'utente
}
static int elimina_uno(const char *p) {
  struct stat s; if (lstat(p, &s)) return errno;
  if (!S_ISDIR(s.st_mode)) return unlink(p) ? errno : 0;
  DIR *d = opendir(p); if (!d) return errno; int e = 0; struct dirent *x;
  while (!e && (x = readdir(d))) { if (!strcmp(x->d_name, ".") || !strcmp(x->d_name, "..")) continue; char q[PATH_MAX]; if (snprintf(q, sizeof q, "%s/%s", p, x->d_name) >= PATH_MAX) e = ENAMETOOLONG; else e = elimina_uno(q); }
  closedir(d); return e ? e : rmdir(p) ? errno : 0;
}
// Da un disco all'altro si copia tutto, e solo se la copia e' riuscita si toglie l'originale.
static int sposta_uno(const char *da, const char *a) {
  int e = sposta_solo_se_libero(da, a); if (e != EXDEV) return e;
  if ((e = copia_uno(da, a))) { struct stat s; if (e != EEXIST && !lstat(a, &s)) elimina_uno(a); return e; }
  sync(); return elimina_uno(da);
}
static const char *dentro_se_stessa(const char *p, const char *dest) { char a[PATH_MAX], b[PATH_MAX]; struct stat s; if (lstat(p, &s) || !S_ISDIR(s.st_mode) || !realpath(p, a) || !realpath(dest, b)) return NULL; size_t n = strlen(a); return !strncmp(a, b, n) && (b[n] == '/' || !b[n]) ? "Una cartella non si può mettere dentro se stessa." : NULL; }
static const char *cestina(const char *p) {
  const char *c = cestino_file(), *nome = strrchr(p, '/'); char libero[NAME_MAX + 1], info[PATH_MAX], q[PATH_MAX]; if (!nome) return spiega(ENOENT);
  nome_libero(c, nome + 1, libero, sizeof libero); casa(".local/share/Trash/info", info, sizeof info); snprintf(info + strlen(info), sizeof info - strlen(info), "/%s.trashinfo", libero);
  FILE *f = fopen(info, "w"); if (!f) return spiega(errno); time_t t = time(NULL); char g[40]; strftime(g, sizeof g, "%Y-%m-%dT%H:%M:%S", localtime(&t));
  fprintf(f, "[Trash Info]\nPath=%s\nDeletionDate=%s\n", p, g); if (fclose(f)) { unlink(info); return spiega(ENOSPC); }
  snprintf(q, sizeof q, "%s/%s", c, libero); int e = sposta_uno(p, q); if (e) unlink(info); return spiega(e);
}
static void info_di(const char *p, char *info, size_t n) { char d[600]; casa(".local/share/Trash/info", d, sizeof d); const char *nome = strrchr(p, '/'); snprintf(info, n, "%s/%s.trashinfo", d, nome ? nome + 1 : p); }
static const char *ripristina(const char *p) {
  char info[PATH_MAX], riga[PATH_MAX + 8], dove[PATH_MAX] = "", dir[PATH_MAX], nome[NAME_MAX + 1], q[PATH_MAX]; info_di(p, info, sizeof info);
  FILE *f = fopen(info, "r"); if (f) { while (fgets(riga, sizeof riga, f)) if (!strncmp(riga, "Path=", 5)) { riga[strcspn(riga, "\n")] = 0; snprintf(dove, sizeof dove, "%s", riga + 5); } fclose(f); }
  if (dove[0] != '/') { casa("Desktop", dir, sizeof dir); snprintf(dove, sizeof dove, "%s%s", dir, strrchr(p, '/')); }
  snprintf(dir, sizeof dir, "%s", dove); char *b = strrchr(dir, '/'); *b = 0; struct stat s; if (stat(dir, &s)) casa("Desktop", dir, sizeof dir);   // la cartella di prima non c'e' piu'
  nome_libero(dir, strrchr(dove, '/') + 1, nome, sizeof nome); snprintf(q, sizeof q, "%s/%s", dir, nome); int e = sposta_uno(p, q); if (!e) unlink(info); return spiega(e);
}
// Sul disco di un altro Windows le cartelle di sistema non si toccano: senza, quel Windows non partirebbe piu'.
static bool uno_di(const char *n, size_t l, const char *const *v) { for (; *v; v++) if (strlen(*v) == l && !strncasecmp(n, *v, l)) return true; return false; }
const char *protetto(const char *p) {
  static const char *const SIS[] = {"windows", "winnt", "system volume information", "program files", "program files (x86)", "programmi", "programdata", "boot", "recovery", "ntldr", "ntdetect.com", "boot.ini", "bootfont.bin", "bootmgr", "pagefile.sys", "hiberfil.sys", "swapfile.sys", "io.sys", "msdos.sys", "config.sys", "autoexec.bat", NULL};
  static const char *const UT[] = {"documents and settings", "users", NULL}, *const PR[] = {"ntuser.dat", "ntuser.ini", "ntuser.dat.log", "dati applicazioni", "application data", "appdata", "impostazioni locali", "local settings", NULL}; static const char no[] = "Fa parte di Windows: senza, Windows non parte più.";
  if (strncmp(p, "/media/", 7)) return NULL; const char *d = strchr(p + 7, '/'); if (!d) return no; char r[PATH_MAX]; snprintf(r, sizeof r, "%.*s", (int)(d - p), p); DIR *k = opendir(r); bool win = false; struct dirent *x; while (k && (x = readdir(k))) if (!strcasecmp(x->d_name, "windows") || !strcasecmp(x->d_name, "winnt")) win = true; if (k) closedir(k); if (!win) return NULL;
  const char *c[3] = {0}; size_t l[3] = {0}; int n = 0; for (const char *q = d; *q;) { while (*q == '/') q++; size_t m = strcspn(q, "/"); if (!m) break; if (n < 3) { c[n] = q; l[n] = m; } n++; q += m; }
  if (!n || uno_di(c[0], l[0], SIS)) return no; if (uno_di(c[0], l[0], UT) && (n < 3 || uno_di(c[2], l[2], PR))) return "È la cartella di un utente di Windows: aprila e scegli i file dentro."; return NULL;
}
const char *operazione_qui(int tipo, char **v, int n, const char *dest) {
  const char *e = NULL;
  for (int i = 0; i < n && !e; i++) {
    const char *nome = strrchr(v[i], '/'); if (!nome || !nome[1]) continue; if (tipo != COPIA && (e = protetto(v[i]))) break;
    if (tipo == CESTINA) e = cestina(v[i]);
    else if (tipo == RIPRISTINA) e = ripristina(v[i]);
    else if (tipo == ELIMINA) { char info[PATH_MAX]; info_di(v[i], info, sizeof info); e = spiega(elimina_uno(v[i])); if (!e && !strncmp(v[i], cestino_file(), strlen(cestino_file()))) unlink(info); }
    else {
      if ((e = dentro_se_stessa(v[i], dest))) break;
      char dir[PATH_MAX], libero[NAME_MAX + 1], q[PATH_MAX]; snprintf(dir, sizeof dir, "%s", v[i]); dir[nome - v[i]] = 0;
      if (tipo == SPOSTA && !strcmp(dir, dest)) continue;   // e' gia' li'
      nome_libero(dest, nome + 1, libero, sizeof libero); snprintf(q, sizeof q, "%s/%s", dest, libero);
      if (tipo == SPOSTA) e = spiega(sposta_uno(v[i], q)); else { int k = copia_uno(v[i], q); struct stat s; if (k && k != EEXIST && !lstat(q, &s)) elimina_uno(q); e = spiega(k); }
    }
  }
  return e;
}
typedef struct { int fd; pid_t pid; void (*fatto)(void *, const char *); void *dati; } Op;
static void op_finita(void *d) { Op *o = d; char b[256]; ssize_t n = read(o->fd, b, sizeof b - 1); nx_fd(o->fd, NULL, NULL); close(o->fd); int st; waitpid(o->pid, &st, 0); b[n > 0 ? n : 0] = 0; const char *e = n > 0 ? b : !WIFEXITED(st) ? spiega(-1) : NULL; if (o->fatto) o->fatto(o->dati, e); free(o); }
bool operazione(int tipo, char **v, int n, const char *dest, void (*fatto)(void *, const char *), void *dati) {
  int p[2]; if (pipe2(p, O_CLOEXEC)) return false; pid_t k = fork(); if (k < 0) { close(p[0]); close(p[1]); return false; }
  if (!k) { close(p[0]); const char *e = operazione_qui(tipo, v, n, dest); sync(); if (e && write(p[1], e, strlen(e)) < 0) {} _exit(0); }
  close(p[1]); Op *o = malloc(sizeof *o); *o = (Op){p[0], k, fatto, dati}; nx_fd(p[0], op_finita, o); return true;
}

// ---------------------------------------------------------------- leggere e scrivere un file intero
// Prima scrive una copia accanto e la mette al sicuro sul disco, poi prende il posto del file: se manca la corrente resta quello di prima.
const char *scrivi_sicuro(const char *perc, const char *t, size_t n) {
  char vero[PATH_MAX], q[PATH_MAX]; if (!realpath(perc, vero)) snprintf(vero, sizeof vero, "%s", perc);
  struct stat s; bool c = !stat(vero, &s); if (c && access(vero, W_OK)) return spiega(errno);
  char dir[PATH_MAX]; snprintf(dir, sizeof dir, "%s", vero); char *b = strrchr(dir, '/'); if (!b) return spiega(ENOENT); *b = 0;
  snprintf(q, sizeof q, "%s/.nexus-%d.tmp", dir, getpid()); int d = open(q, O_CREAT | O_EXCL | O_WRONLY, c ? s.st_mode & 0777 : 0644), e = 0; if (d < 0) return spiega(errno);
  for (size_t k = 0; k < n && !e;) { ssize_t w = write(d, t + k, n - k); if (w < 0) { if (errno != EINTR) e = errno; } else k += w; }
  if (!e && fsync(d)) e = errno;
  if (close(d) && !e) e = errno;
  if (!e && rename(q, vero)) e = errno;
  if (e) unlink(q); else { d = open(dir, O_RDONLY | O_DIRECTORY); if (d >= 0) { fsync(d); close(d); } }
  return spiega(e);
}
char *leggi_tutto(const char *perc, size_t max, size_t *n, const char **err) {
  *err = NULL; *n = 0; int d = open(perc, O_RDONLY | O_CLOEXEC); struct stat s; if (d < 0) { *err = spiega(errno); return NULL; }
  if (fstat(d, &s) || S_ISDIR(s.st_mode)) { *err = "Questa è una cartella, non un file."; close(d); return NULL; }
  if ((size_t)s.st_size > max) { *err = "Il file è troppo grande per essere aperto qui."; close(d); return NULL; }
  char *b = malloc(s.st_size + 1); if (!b) { *err = "Non c'è abbastanza memoria: chiudi qualche programma."; close(d); return NULL; }
  while (*n < (size_t)s.st_size) { ssize_t k = read(d, b + *n, s.st_size - *n); if (k < 0) { if (errno == EINTR) continue; *err = spiega(errno); free(b); close(d); return NULL; } if (!k) break; *n += k; }
  b[*n] = 0; close(d); return b;
}
void peso_umano(long long b, char *t, size_t n) {
  if (b < 1000) { snprintf(t, n, "%lld byte", b); return; } const char *u[] = {"KB", "MB", "GB", "TB"}; double v = b / 1024.0; int i = 0; while (v >= 1000 && i < 3) { v /= 1024; i++; }
  snprintf(t, n, v < 10 && i ? "%.1f %s" : "%.0f %s", v, u[i]); for (char *p = t; *p; p++) if (*p == '.') *p = ',';
}
bool finisce(const char *nome, const char *const *est) { const char *p = strrchr(nome, '.'); if (!p) return false; for (; *est; est++) if (!strcasecmp(p + 1, *est)) return true; return false; }
bool e_immagine(const char *n) { static const char *const e[] = {"png", "jpg", "jpeg", "bmp", "gif", "tga", "ppm", NULL}; return finisce(n, e); }
bool e_testo(const char *n) { static const char *const e[] = {"txt", "md", "log", "csv", "ini", "conf", "json", "xml", "html", "css", "js", "ts", "c", "h", "py", "sh", "bat", "rs", "yml", "yaml", "nfo", "srt", NULL}; return finisce(n, e); }
bool e_windows(const char *n) { static const char *const e[] = {"exe", "msi", NULL}; return finisce(n, e); }
bool sembra_testo(const char *p) { char b[4096]; int d = open(p, O_RDONLY | O_CLOEXEC | O_NONBLOCK); if (d < 0) return false; ssize_t n = read(d, b, sizeof b); close(d); return n >= 0 && !memchr(b, 0, n); }

// ---------------------------------------------------------------- il nome di chi usa il PC (schermata d'entrata, Start, Impostazioni)
void nome_utente(char *b, size_t n) { char p[600]; b[0] = 0; FILE *f = fopen(nx_config("nome", p, sizeof p), "r"); if (f) { if (fgets(b, n, f)) b[strcspn(b, "\n")] = 0; else b[0] = 0; fclose(f); } }
void nome_utente_salva(const char *t) { char b[128], p[600]; size_t k = 0; while (*t == ' ') t++; for (; *t && k < 60; t++) if ((unsigned char)*t >= 32 && *t != 127) b[k++] = *t; while (k && ((unsigned char)b[k - 1] & 0xC0) == 0x80 && *t) k--; while (k && b[k - 1] == ' ') k--; b[k] = 0; scrivi_sicuro(nx_config("nome", p, sizeof p), b, k); }
