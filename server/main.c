#define _POSIX_C_SOURCE 200809L
#include <civetweb.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>

#include <sodium.h>

#include "api.h"
#include "auth.h"
#include "db.h"
#include "http.h"
#include "static.h"

static volatile sig_atomic_t g_stop;

static void on_signal(int sig) {
    (void)sig;
    g_stop = 1;
}

static const char *env(const char *name, const char *fallback) {
    const char *v = getenv(name);
    return (v && *v) ? v : fallback;
}

static int env_flag(const char *name, int fallback) {
    const char *v = getenv(name);
    if (!v || !*v) return fallback;
    return strcmp(v, "0") != 0 && strcasecmp(v, "false") != 0 && strcasecmp(v, "no") != 0;
}

static int root_handler(struct mg_connection *c, void *cbdata) {
    (void)cbdata;
    const char *uri = mg_get_request_info(c)->local_uri;
    if (strcmp(uri, "/api") == 0 || strncmp(uri, "/api/", 5) == 0) return api_handle(c);
    return static_serve(c);
}

/* Creates the first admin from ADMIN_USER / ADMIN_PASS when the user table is empty. */
static int seed_admin(void) {
    int n = db_user_count();
    if (n < 0) return -1;
    if (n > 0) return 0;

    const char *user = getenv("ADMIN_USER");
    const char *pass = getenv("ADMIN_PASS");
    if (!user || !*user || !pass || !*pass) {
        fprintf(stderr, "warning: no users exist and ADMIN_USER / ADMIN_PASS are not set; "
                        "the admin panel will be unreachable\n");
        return 0;
    }
    if (strlen(pass) < 12) {
        fprintf(stderr, "error: ADMIN_PASS must be at least 12 characters\n");
        return -1;
    }
    char hash[crypto_pwhash_STRBYTES];
    if (auth_hash_password(pass, hash, sizeof hash) != 0) {
        fprintf(stderr, "error: could not hash ADMIN_PASS\n");
        return -1;
    }
    if (db_user_create(user, hash) != DB_OK) {
        fprintf(stderr, "error: could not create admin user\n");
        return -1;
    }
    fprintf(stderr, "created admin user '%s'\n", user);
    return 0;
}

int main(void) {
    const char *bind_addr = env("BIND", "127.0.0.1");
    const char *port = env("PORT", "8080");
    const char *db_path = env("DB_PATH", "./data/blog.db");
    const char *static_dir = env("STATIC_DIR", "../dist");

    http_config(env_flag("TRUST_PROXY", 0), env_flag("COOKIE_SECURE", 1));

    if (auth_init() != 0) {
        fprintf(stderr, "error: could not initialise libsodium\n");
        return 1;
    }
    if (db_open(db_path) != 0) {
        fprintf(stderr, "error: could not open database at %s (does its directory exist?)\n", db_path);
        return 1;
    }
    if (seed_admin() != 0) return 1;
    if (static_init(static_dir) != 0) {
        fprintf(stderr, "error: static directory %s not found (run `npm run build`)\n", static_dir);
        return 1;
    }

    char listen[128];
    snprintf(listen, sizeof listen, "%s:%s", bind_addr, port);
    const char *options[] = {
        "listening_ports", listen,
        "document_root", static_dir,
        "num_threads", "8",
        "request_timeout_ms", "10000",
        "enable_keep_alive", "no",
        "enable_directory_listing", "no",
        NULL,
    };

    mg_init_library(0);
    struct mg_context *ctx = mg_start(NULL, NULL, options);
    if (!ctx) {
        fprintf(stderr, "error: could not start HTTP server on %s\n", listen);
        db_close();
        return 1;
    }
    mg_set_request_handler(ctx, "/**", root_handler, NULL);

    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_signal;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    fprintf(stderr, "listening on http://%s  (db: %s, static: %s)\n", listen, db_path, static_dir);

    unsigned tick = 0;
    while (!g_stop) {
        sleep(1);
        if (++tick % 300 == 0) db_sessions_purge((long long)time(NULL));
    }

    fprintf(stderr, "shutting down\n");
    mg_stop(ctx);
    mg_exit_library();
    db_close();
    return 0;
}
