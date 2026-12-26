#define _POSIX_C_SOURCE 200809L
#include "http.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static int g_trust_proxy;
static int g_cookie_secure = 1;

void http_config(int trust_proxy, int cookie_secure) {
    g_trust_proxy = trust_proxy;
    g_cookie_secure = cookie_secure;
}

int http_cookie_secure(void) { return g_cookie_secure; }

static const char *status_text(int s) {
    switch (s) {
    case 200: return "OK";
    case 201: return "Created";
    case 204: return "No Content";
    case 400: return "Bad Request";
    case 401: return "Unauthorized";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 409: return "Conflict";
    case 411: return "Length Required";
    case 413: return "Payload Too Large";
    case 415: return "Unsupported Media Type";
    case 429: return "Too Many Requests";
    default: return "Internal Server Error";
    }
}

void http_send(struct mg_connection *c, int status, const char *ctype, const char *cache,
               const char *extra, const void *body, size_t len, int head_only) {
    mg_printf(c,
              "HTTP/1.1 %d %s\r\n"
              "Content-Type: %s\r\n"
              "Content-Length: %zu\r\n"
              "Cache-Control: %s\r\n"
              "%s"
              "%s"
              "Connection: close\r\n\r\n",
              status, status_text(status), ctype, len, cache ? cache : "no-store",
              SEC_HEADERS, extra ? extra : "");
    if (!head_only && body && len) mg_write(c, body, len);
}

void http_json(struct mg_connection *c, int status, cJSON *obj, const char *extra) {
    char *s = obj ? cJSON_PrintUnformatted(obj) : NULL;
    if (!s) {
        cJSON_Delete(obj);
        http_send(c, 500, "application/json", "no-store", NULL, "{\"error\":\"internal error\"}", 26, 0);
        return;
    }
    http_send(c, status, "application/json; charset=utf-8", "no-store", extra, s, strlen(s), 0);
    free(s);
    cJSON_Delete(obj);
}

void http_error(struct mg_connection *c, int status, const char *msg) {
    cJSON *o = cJSON_CreateObject();
    if (o) cJSON_AddStringToObject(o, "error", msg);
    http_json(c, status, o, NULL);
}

int http_read_json(struct mg_connection *c, cJSON **out) {
    const struct mg_request_info *ri = mg_get_request_info(c);
    const char *ct = mg_get_header(c, "Content-Type");
    if (!ct || strncasecmp(ct, "application/json", 16) != 0) {
        http_error(c, 415, "content type must be application/json");
        return -1;
    }
    long long cl = ri->content_length;
    if (cl < 0) {
        http_error(c, 411, "content length required");
        return -1;
    }
    if (cl == 0 || cl > MAX_BODY) {
        http_error(c, cl == 0 ? 400 : 413, cl == 0 ? "empty body" : "body too large");
        return -1;
    }
    char *buf = malloc((size_t)cl + 1);
    if (!buf) {
        http_error(c, 500, "out of memory");
        return -1;
    }
    size_t got = 0;
    while (got < (size_t)cl) {
        int n = mg_read(c, buf + got, (size_t)cl - got);
        if (n <= 0) break;
        got += (size_t)n;
    }
    if (got != (size_t)cl) {
        free(buf);
        http_error(c, 400, "incomplete body");
        return -1;
    }
    buf[cl] = '\0';
    cJSON *j = cJSON_Parse(buf);
    free(buf);
    if (!j || !cJSON_IsObject(j)) {
        cJSON_Delete(j);
        http_error(c, 400, "invalid JSON");
        return -1;
    }
    *out = j;
    return 0;
}

int http_cookie(const struct mg_connection *c, const char *name, char *out, size_t n) {
    const char *h = mg_get_header(c, "Cookie");
    size_t nl = strlen(name);
    if (!h || n == 0) return 0;
    while (*h) {
        while (*h == ' ' || *h == ';') h++;
        if (strncmp(h, name, nl) == 0 && h[nl] == '=') {
            h += nl + 1;
            size_t i = 0;
            while (h[i] && h[i] != ';') i++;
            if (i == 0 || i >= n) return 0;
            memcpy(out, h, i);
            out[i] = '\0';
            return 1;
        }
        while (*h && *h != ';') h++;
    }
    return 0;
}

int http_same_origin(const struct mg_connection *c) {
    const char *origin = mg_get_header(c, "Origin");
    if (!origin) return 1;
    const char *host = mg_get_header(c, "Host");
    if (!host) return 0;
    const char *p = strstr(origin, "://");
    p = p ? p + 3 : origin;
    return strcasecmp(p, host) == 0;
}

void http_client_ip(const struct mg_connection *c, char *out, size_t n) {
    const char *ip = mg_get_request_info(c)->remote_addr;
    if (g_trust_proxy) {
        /* the last entry is the one our own proxy appended */
        const char *xff = mg_get_header(c, "X-Forwarded-For");
        if (xff && *xff) {
            const char *last = strrchr(xff, ',');
            last = last ? last + 1 : xff;
            while (*last == ' ') last++;
            if (*last) ip = last;
        }
    }
    snprintf(out, n, "%s", ip ? ip : "unknown");
}
