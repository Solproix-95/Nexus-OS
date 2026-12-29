#define _GNU_SOURCE
// I tasti "Fn+F" e "Prestazioni" di certi portatili: Xorg non li vede (hanno un numero troppo alto), quindi si leggono direttamente dalla tastiera.
// Lo lancia l'amministratore; se nessuna tastiera ha quei tasti si chiude subito. Non guarda nessun altro tasto.
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>
#ifndef KEY_PERFORMANCE
#define KEY_PERFORMANCE 0x2bd
#endif
static bool nostro(int k) { return k == KEY_FN_F || k == KEY_PERFORMANCE; }
int tasti(void) {
  struct pollfd p[16]; int n = 0; DIR *d = opendir("/dev/input"); struct dirent *e; if (!d) return 0;
  while ((e = readdir(d)) && n < 16) { if (strncmp(e->d_name, "event", 5)) continue; char q[300]; snprintf(q, sizeof q, "/dev/input/%s", e->d_name); int f = open(q, O_RDONLY | O_CLOEXEC | O_NONBLOCK); if (f < 0) continue; unsigned char b[KEY_CNT / 8 + 1] = {0}; ioctl(f, EVIOCGBIT(EV_KEY, sizeof b), b); if ((b[KEY_FN_F / 8] >> KEY_FN_F % 8 & 1) || (b[KEY_PERFORMANCE / 8] >> KEY_PERFORMANCE % 8 & 1)) p[n++] = (struct pollfd){f, POLLIN, 0}; else close(f); }
  closedir(d); if (!n) return 0;
  while (poll(p, n, -1) > 0) for (int i = 0; i < n; i++) if (p[i].revents) { struct input_event v; ssize_t k; while ((k = read(p[i].fd, &v, sizeof v)) == sizeof v) if (v.type == EV_KEY && v.value == 1 && nostro(v.code)) { int c = open("/run/nexus/comandi", O_WRONLY | O_NONBLOCK | O_CLOEXEC); if (c >= 0) { if (write(c, "prestazioni prossima\n", 21) < 0) {} close(c); } } if (k == 0 || (p[i].revents & (POLLERR | POLLHUP))) p[i].fd = -1; }
  return 0;
}
