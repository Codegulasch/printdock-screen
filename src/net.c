#include "net.h"
#include <arpa/inet.h>
#include <dirent.h>
#include <net/if.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include <linux/wireless.h>

static void find_wifi_if(char *out, size_t n) {
  DIR *d = opendir("/sys/class/net");
  snprintf(out, n, "wlan0");
  if (!d) return;
  struct dirent *e;
  while ((e = readdir(d))) {
    if (e->d_name[0] == '.') continue;
    char p[300];
    struct stat st;
    snprintf(p, sizeof p, "/sys/class/net/%s/wireless", e->d_name);
    if (stat(p, &st) == 0) {
      snprintf(out, n, "%s", e->d_name);
      break;
    }
  }
  closedir(d);
}

void wifi_read(wifi_t *w) {
  memset(w, 0, sizeof *w);
  find_wifi_if(w->ifname, sizeof w->ifname);
  char p[128], buf[32] = "";
  snprintf(p, sizeof p, "/sys/class/net/%s/operstate", w->ifname);
  FILE *f = fopen(p, "r");
  if (!f) return;
  w->present = true;
  if (fgets(buf, sizeof buf, f)) w->up = !strncmp(buf, "up", 2);
  fclose(f);

  // Signal: /proc/net/wireless  "wlan0: 0000   58.  -52.  -256 ..."
  f = fopen("/proc/net/wireless", "r");
  if (f) {
    char line[256];
    while (fgets(line, sizeof line, f)) {
      char *c = strchr(line, ':');
      if (!c) continue;
      *c = 0;
      char *name = line;
      while (*name == ' ') name++;
      if (strcmp(name, w->ifname)) continue;
      unsigned st;
      float link = 0, level = 0;
      if (sscanf(c + 1, "%x %f %f", &st, &link, &level) >= 3) {
        (void)link; // die „Link“-Spalte des U1-Treibers ist nicht auf 70 skaliert
        w->dbm = (int)level;
        if (w->dbm > 0) w->dbm -= 256; // manche Treiber melden den Pegel ohne Vorzeichen
        // Signal aus dBm: -50 dBm und besser = 100 %, -100 dBm = 0 %
        w->quality = 2 * (w->dbm + 100);
        if (w->quality > 100) w->quality = 100;
        if (w->quality < 0) w->quality = 0;
      }
    }
    fclose(f);
  }

  int fd = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
  if (fd < 0) return;
  struct iwreq wr;
  memset(&wr, 0, sizeof wr);
  char essid[IW_ESSID_MAX_SIZE + 1] = "";
  snprintf(wr.ifr_name, sizeof wr.ifr_name, "%s", w->ifname);
  wr.u.essid.pointer = essid;
  wr.u.essid.length = IW_ESSID_MAX_SIZE;
  if (ioctl(fd, SIOCGIWESSID, &wr) == 0) {
    essid[wr.u.essid.length < IW_ESSID_MAX_SIZE ? wr.u.essid.length : IW_ESSID_MAX_SIZE] = 0;
    snprintf(w->ssid, sizeof w->ssid, "%s", essid);
  }
  struct ifreq ir;
  memset(&ir, 0, sizeof ir);
  snprintf(ir.ifr_name, sizeof ir.ifr_name, "%s", w->ifname);
  if (ioctl(fd, SIOCGIFADDR, &ir) == 0) {
    struct sockaddr_in *sa = (struct sockaddr_in *)&ir.ifr_addr;
    inet_ntop(AF_INET, &sa->sin_addr, w->ip, sizeof w->ip);
  }
  close(fd);
  if (!w->ssid[0] || !w->ip[0]) w->up = false;
}
