// Kleiner HTTP/1.0-Client ohne TLS (für Moonraker im Heimnetz bzw. auf demselben Gerät)
#pragma once
#include <stddef.h>

typedef struct {
  int status;      // HTTP-Status, 0 = keine Verbindung
  char *body;      // mit malloc, nullterminiert (vom Aufrufer freigeben)
  size_t len;
} http_res_t;

// method "GET"/"POST"; body darf NULL sein (dann ohne Inhalt); timeout in ms
http_res_t http_request(const char *method, const char *url, const char *body, const char *content_type, int timeout_ms);
// wie http_request, mit zusätzlichen Kopfzeilen (jede mit "\r\n" abgeschlossen, z. B. "X-Api-Key: …\r\n")
http_res_t http_request_ex(const char *method, const char *url, const char *body, const char *content_type, const char *headers, int timeout_ms);
void http_free(http_res_t *r);

// URL-Kodierung für Abfrageparameter
void url_encode(const char *in, char *out, size_t n);
// wie url_encode, lässt aber „/“ stehen (Dateipfade in der URL)
void url_encode_path(const char *in, char *out, size_t n);
