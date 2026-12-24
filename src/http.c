#include "http.h"
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static long now_ms(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

static int parse_url(const char *url, char *host, size_t hn, char *port, size_t pn, const char **path) {
  const char *p = url;
  if (!strncmp(p, "http://", 7)) p += 7;
  else if (strstr(p, "://")) return -1; // nur http
  const char *slash = strchr(p, '/');
  const char *end = slash ? slash : p + strlen(p);
  const char *colon = memchr(p, ':', end - p);
  size_t hl = (colon ? colon : end) - p;
  if (hl == 0 || hl >= hn) return -1;
  memcpy(host, p, hl);
  host[hl] = 0;
  if (colon) {
    size_t pl = end - colon - 1;
    if (pl == 0 || pl >= pn) return -1;
    memcpy(port, colon + 1, pl);
    port[pl] = 0;
  } else snprintf(port, pn, "80");
  *path = slash ? slash : "/";
  return 0;
}

static int connect_to(const char *host, const char *port, int timeout_ms) {
  struct addrinfo hints = { 0 }, *res = NULL;
  hints.ai_family = AF_UNSPEC;
  hints.ai_socktype = SOCK_STREAM;
  if (getaddrinfo(host, port, &hints, &res) != 0) return -1;
  int fd = -1;
  for (struct addrinfo *ai = res; ai; ai = ai->ai_next) {
    fd = socket(ai->ai_family, ai->ai_socktype | SOCK_CLOEXEC, ai->ai_protocol);
    if (fd < 0) continue;
    int fl = fcntl(fd, F_GETFL);
    fcntl(fd, F_SETFL, fl | O_NONBLOCK);
    int r = connect(fd, ai->ai_addr, ai->ai_addrlen);
    if (r < 0 && errno == EINPROGRESS) {
      struct pollfd pf = { .fd = fd, .events = POLLOUT };
      if (poll(&pf, 1, timeout_ms) == 1) {
        int err = 0;
        socklen_t el = sizeof err;
        getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &el);
        r = err ? -1 : 0;
      } else r = -1;
    }
    if (r == 0) {
      fcntl(fd, F_SETFL, fl);
      break;
    }
    close(fd);
    fd = -1;
  }
  freeaddrinfo(res);
  return fd;
}

http_res_t http_request(const char *method, const char *url, const char *body, const char *ctype, int timeout_ms) {
  return http_request_ex(method, url, body, ctype, NULL, timeout_ms);
}

http_res_t http_request_ex(const char *method, const char *url, const char *body, const char *ctype, const char *headers, int timeout_ms) {
  http_res_t res = { 0 };
  char host[128], port[8];
  const char *path;
  if (parse_url(url, host, sizeof host, port, sizeof port, &path) != 0) return res;
  long deadline = now_ms() + timeout_ms;
  int fd = connect_to(host, port, timeout_ms);
  if (fd < 0) return res;

  size_t blen = body ? strlen(body) : 0;
  char head[2048];
  int hl = snprintf(head, sizeof head,
                    "%s %s HTTP/1.0\r\nHost: %s:%s\r\nUser-Agent: PrintDock-Screen\r\nAccept: application/json\r\n"
                    "Connection: close\r\nContent-Length: %zu\r\n%s%s%s%s\r\n",
                    method, path, host, port, blen, ctype ? "Content-Type: " : "", ctype ? ctype : "", ctype ? "\r\n" : "", headers ? headers : "");
  if (hl <= 0 || (size_t)hl >= sizeof head || send(fd, head, hl, MSG_NOSIGNAL) != hl || (blen && send(fd, body, blen, MSG_NOSIGNAL) != (ssize_t)blen)) {
    close(fd);
    return res;
  }

  size_t cap = 16384, len = 0;
  char *buf = malloc(cap);
  for (;;) {
    long left = deadline - now_ms();
    if (left <= 0) break;
    struct pollfd pf = { .fd = fd, .events = POLLIN };
    if (poll(&pf, 1, (int)left) != 1) break;
    if (len + 4096 + 1 > cap) {
      if (cap > 8 * 1024 * 1024) break;
      cap *= 2;
      buf = realloc(buf, cap);
    }
    ssize_t n = recv(fd, buf + len, cap - len - 1, 0);
    if (n <= 0) break;
    len += n;
  }
  close(fd);
  buf[len] = 0;

  char *sep = strstr(buf, "\r\n\r\n");
  if (!sep || strncmp(buf, "HTTP/", 5) != 0) {
    free(buf);
    return res;
  }
  const char *sp = strchr(buf, ' ');
  res.status = sp ? atoi(sp + 1) : 0;
  size_t off = sep + 4 - buf;
  res.len = len - off;
  res.body = malloc(res.len + 1);
  memcpy(res.body, buf + off, res.len);
  res.body[res.len] = 0;
  free(buf);
  return res;
}

void http_free(http_res_t *r) {
  free(r->body);
  r->body = NULL;
  r->len = 0;
}

void url_encode_path(const char *in, char *out, size_t n) {
  static const char hex[] = "0123456789ABCDEF";
  size_t o = 0;
  for (const unsigned char *p = (const unsigned char *)in; *p && o + 4 < n; p++) {
    if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || strchr("-_.~/", *p)) out[o++] = *p;
    else {
      out[o++] = '%';
      out[o++] = hex[*p >> 4];
      out[o++] = hex[*p & 15];
    }
  }
  out[o] = 0;
}

void url_encode(const char *in, char *out, size_t n) {
  static const char hex[] = "0123456789ABCDEF";
  size_t o = 0;
  for (const unsigned char *p = (const unsigned char *)in; *p && o + 4 < n; p++) {
    if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || strchr("-_.~", *p)) out[o++] = *p;
    else {
      out[o++] = '%';
      out[o++] = hex[*p >> 4];
      out[o++] = hex[*p & 15];
    }
  }
  out[o] = 0;
}
