#define _GNU_SOURCE
// In VirtualBox: chiede quanto e' grande la finestra della macchina virtuale e lo scrive in /run/nexus/schermo-virtuale ("1600x900"); il guscio adatta
// lo schermo. Fa da solo il lavoro delle "Guest Additions", ma solo questo. Su un PC vero /dev/vboxguest non c'e' e si chiude subito.
#include <fcntl.h>
#include <linux/vboxguest.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>
#define EVENTO_SCHERMO 4u     // VMMDEV_EVENT_DISPLAY_CHANGE_REQUEST
#define SA_ADATTARSI 4u       // VMMDEV_GUEST_SUPPORTS_GRAPHICS: "questo sistema sa cambiare misura"
#define CHIEDI_MISURA 54u     // VMMDEVREQ_GET_DISPLAY_CHANGE_REQ2
static void testa(struct vbg_ioctl_hdr *h, unsigned dentro, unsigned fuori, unsigned tipo) { memset(h, 0, sizeof *h); h->size_in = dentro; h->size_out = fuori; h->version = VBG_IOCTL_HDR_VERSION; h->type = tipo; }
static void scrivi(unsigned l, unsigned a) { static unsigned pl, pa; if (l < 640 || a < 480 || l > 4096 || a > 2400 || (l == pl && a == pa)) return; pl = l; pa = a; FILE *f = fopen("/run/nexus/schermo-virtuale.n", "w"); if (!f) return; fprintf(f, "%ux%u\n", l, a); fclose(f); chmod("/run/nexus/schermo-virtuale.n", 0644); rename("/run/nexus/schermo-virtuale.n", "/run/nexus/schermo-virtuale"); }
int virtuale(void) {
  int d = open("/dev/vboxguest", O_RDWR | O_CLOEXEC); if (d < 0) return 0;
  struct vbg_ioctl_set_guest_caps c; testa(&c.hdr, sizeof c.hdr + sizeof c.u.in, sizeof c, VBG_IOCTL_HDR_TYPE_DEFAULT); c.u.in.or_mask = SA_ADATTARSI; c.u.in.not_mask = 0; ioctl(d, VBG_IOCTL_CHANGE_GUEST_CAPABILITIES, &c);
  struct vbg_ioctl_change_filter m; testa(&m.hdr, sizeof m, sizeof m.hdr, VBG_IOCTL_HDR_TYPE_DEFAULT); m.u.in.or_mask = EVENTO_SCHERMO; m.u.in.not_mask = 0; ioctl(d, VBG_IOCTL_CHANGE_FILTER_MASK, &m);
  for (unsigned conferma = 0;; conferma = EVENTO_SCHERMO) {
    struct { struct vbg_ioctl_hdr h; __u32 l, a, bpp, conferma, schermo; } r; testa(&r.h, sizeof r, 0, CHIEDI_MISURA); r.l = r.a = r.bpp = r.schermo = 0; r.conferma = conferma; if (!ioctl(d, VBG_IOCTL_VMMDEV_REQUEST(sizeof r), &r) && r.h.rc >= 0 && !r.schermo) scrivi(r.l, r.a);
    struct vbg_ioctl_wait_for_events w; testa(&w.hdr, sizeof w.hdr + sizeof w.u.in, sizeof w, VBG_IOCTL_HDR_TYPE_DEFAULT); w.u.in.timeout_ms = 30000; w.u.in.events = EVENTO_SCHERMO; if (ioctl(d, VBG_IOCTL_WAIT_FOR_EVENTS, &w)) sleep(2);
  }
}
