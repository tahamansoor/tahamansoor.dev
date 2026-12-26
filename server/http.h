#ifndef HTTP_H
#define HTTP_H

#include <civetweb.h>
#include <cjson/cJSON.h>
#include <stddef.h>

#define MAX_BODY (256 * 1024)

/* Sent with every response we write ourselves. */
#define SEC_HEADERS                                                              \
    "X-Content-Type-Options: nosniff\r\n"                                        \
    "X-Frame-Options: DENY\r\n"                                                  \
    "Referrer-Policy: same-origin\r\n"                                           \
    "Content-Security-Policy: default-src 'self'; img-src 'self' data:; "        \
    "style-src 'self' 'unsafe-inline'; frame-ancestors 'none'\r\n"

void http_config(int trust_proxy, int cookie_secure);
int http_cookie_secure(void);

/* extra: zero or more complete header lines ending in \r\n, or NULL */
void http_send(struct mg_connection *c, int status, const char *ctype, const char *cache,
               const char *extra, const void *body, size_t len, int head_only);

/* Sends obj as JSON and frees it. */
void http_json(struct mg_connection *c, int status, cJSON *obj, const char *extra);
void http_error(struct mg_connection *c, int status, const char *msg);

/* Parses a JSON body. Returns 0 on success; on failure it has already replied and returns -1. */
int http_read_json(struct mg_connection *c, cJSON **out);

int http_cookie(const struct mg_connection *c, const char *name, char *out, size_t n);
/* 1 if there is no Origin header or it matches Host. */
int http_same_origin(const struct mg_connection *c);
void http_client_ip(const struct mg_connection *c, char *out, size_t n);

#endif
