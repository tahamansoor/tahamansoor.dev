#define _XOPEN_SOURCE 700
#include "static.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "http.h"

#define MAX_FILE (8 * 1024 * 1024)

static char g_root[PATH_MAX];
static size_t g_root_len;

static const struct {
    const char *ext;
    const char *type;
} MIME[] = {
    {".html", "text/html; charset=utf-8"},
    {".js", "text/javascript; charset=utf-8"},
    {".mjs", "text/javascript; charset=utf-8"},
    {".css", "text/css; charset=utf-8"},
    {".json", "application/json"},
    {".map", "application/json"},
    {".svg", "image/svg+xml"},
    {".png", "image/png"},
    {".jpg", "image/jpeg"},
    {".jpeg", "image/jpeg"},
    {".gif", "image/gif"},
    {".webp", "image/webp"},
    {".ico", "image/x-icon"},
    {".woff2", "font/woff2"},
    {".woff", "font/woff"},
    {".txt", "text/plain; charset=utf-8"},
    {".xml", "application/xml"},
    {".webmanifest", "application/manifest+json"},
};

static const char *mime_for(const char *path) {
    const char *dot = strrchr(path, '.');
    if (dot)
        for (size_t i = 0; i < sizeof MIME / sizeof MIME[0]; i++)
            if (strcasecmp(dot, MIME[i].ext) == 0) return MIME[i].type;
    return "application/octet-stream";
}

int static_init(const char *root) {
    if (!realpath(root, g_root)) return -1;
    g_root_len = strlen(g_root);
    return 0;
}

/* Sends the file at want if it is a regular file inside the root. Returns 1 if it replied. */
static int try_send(struct mg_connection *c, const char *want, int head) {
    char real[PATH_MAX];
    struct stat st;

    if (!realpath(want, real)) return 0;
    /* symlinks and any remaining tricks must still resolve inside the root */
    if (strncmp(real, g_root, g_root_len) != 0 || (real[g_root_len] != '/' && real[g_root_len] != '\0'))
        return 0;
    if (stat(real, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size > MAX_FILE) return 0;

    FILE *f = fopen(real, "rb");
    if (!f) return 0;
    size_t size = (size_t)st.st_size;
    char *buf = malloc(size ? size : 1);
    if (!buf || fread(buf, 1, size, f) != size) {
        free(buf);
        fclose(f);
        return 0;
    }
    fclose(f);

    const char *name = strrchr(real, '/');
    name = name ? name + 1 : real;
    const char *cache = "public, max-age=3600";
    if (strcmp(name, "index.html") == 0) cache = "no-cache";
    else if (strncmp(real + g_root_len, "/assets/", 8) == 0) cache = "public, max-age=31536000, immutable";

    http_send(c, 200, mime_for(real), cache, NULL, buf, size, head);
    free(buf);
    return 1;
}

int static_serve(struct mg_connection *c) {
    const struct mg_request_info *ri = mg_get_request_info(c);
    int head = strcmp(ri->request_method, "HEAD") == 0;
    if (!head && strcmp(ri->request_method, "GET") != 0) {
        http_error(c, 405, "method not allowed");
        return 405;
    }

    const char *uri = ri->local_uri;
    size_t ul = strlen(uri);
    if (ul == 0 || uri[0] != '/' || strstr(uri, "..") || strchr(uri, '\\') || ul > 1024) {
        http_error(c, 400, "bad path");
        return 400;
    }

    char want[PATH_MAX];
    snprintf(want, sizeof want, "%s%s%s", g_root, uri, uri[ul - 1] == '/' ? "index.html" : "");
    if (try_send(c, want, head)) return 200;

    /* Client-side routes (no file extension) get the app shell; a missing asset is a real 404. */
    const char *last = strrchr(uri, '/');
    if (!strchr(last, '.')) {
        snprintf(want, sizeof want, "%s/index.html", g_root);
        if (try_send(c, want, head)) return 200;
    }
    http_error(c, 404, "not found");
    return 404;
}
