#define _POSIX_C_SOURCE 200809L
#include "auth.h"

#include <pthread.h>
#include <sodium.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "db.h"

/* Used to burn the same time for unknown usernames as for wrong passwords. */
static char g_dummy_hash[crypto_pwhash_STRBYTES];

int auth_init(void) {
    if (sodium_init() < 0) return -1;
    return auth_hash_password("not-a-real-password", g_dummy_hash, sizeof g_dummy_hash);
}

int auth_hash_password(const char *password, char *out, size_t out_len) {
    if (out_len < crypto_pwhash_STRBYTES) return -1;
    return crypto_pwhash_str(out, password, strlen(password), crypto_pwhash_OPSLIMIT_INTERACTIVE,
                             crypto_pwhash_MEMLIMIT_INTERACTIVE);
}

int auth_verify(const char *username, const char *password, long long *user_id) {
    char hash[crypto_pwhash_STRBYTES];
    long long id = 0;
    int found = db_user_get(username, hash, sizeof hash, &id);
    if (found != 1) {
        crypto_pwhash_str_verify(g_dummy_hash, password, strlen(password));
        return 0;
    }
    if (crypto_pwhash_str_verify(hash, password, strlen(password)) != 0) return 0;
    *user_id = id;
    return 1;
}

/* Only the SHA-256 of a token is stored, so a leaked database cannot be replayed as sessions. */
static void token_digest(const char *token, char out[crypto_hash_sha256_BYTES * 2 + 1]) {
    unsigned char h[crypto_hash_sha256_BYTES];
    crypto_hash_sha256(h, (const unsigned char *)token, strlen(token));
    sodium_bin2hex(out, crypto_hash_sha256_BYTES * 2 + 1, h, sizeof h);
}

int auth_session_start(long long user_id, char *token_out) {
    unsigned char raw[32];
    char digest[crypto_hash_sha256_BYTES * 2 + 1];
    randombytes_buf(raw, sizeof raw);
    sodium_bin2hex(token_out, TOKEN_HEX_LEN + 1, raw, sizeof raw);
    sodium_memzero(raw, sizeof raw);
    token_digest(token_out, digest);
    return db_session_create(digest, user_id, (long long)time(NULL) + SESSION_TTL) == DB_OK ? 0 : -1;
}

int auth_session_check(const char *token, long long *user_id, char *username, size_t username_len) {
    char digest[crypto_hash_sha256_BYTES * 2 + 1];
    if (strlen(token) != TOKEN_HEX_LEN) return 0;
    token_digest(token, digest);
    return db_session_lookup(digest, (long long)time(NULL), user_id, username, username_len) == 1;
}

void auth_session_end(const char *token) {
    char digest[crypto_hash_sha256_BYTES * 2 + 1];
    token_digest(token, digest);
    db_session_delete(digest);
}

/* ---------- login throttling ---------- */

#define RL_SLOTS 256
#define RL_MAX_FAILS 5
#define RL_WINDOW 900 /* seconds */

static struct {
    char ip[64];
    int fails;
    time_t start;
} g_rl[RL_SLOTS];
static pthread_mutex_t g_rl_mu = PTHREAD_MUTEX_INITIALIZER;

/* Caller holds g_rl_mu. Returns the slot tracking ip: an existing one, else a free one, else the stalest. */
static int rl_slot(const char *ip, time_t now) {
    int free_slot = -1, stalest = 0;
    for (int i = 0; i < RL_SLOTS; i++) {
        if (g_rl[i].fails > 0 && now - g_rl[i].start > RL_WINDOW) g_rl[i].fails = 0;
        if (g_rl[i].fails > 0 && strcmp(g_rl[i].ip, ip) == 0) return i;
        if (g_rl[i].fails == 0 && free_slot < 0) free_slot = i;
        if (g_rl[i].start < g_rl[stalest].start) stalest = i;
    }
    int i = free_slot >= 0 ? free_slot : stalest;
    snprintf(g_rl[i].ip, sizeof g_rl[i].ip, "%s", ip);
    g_rl[i].fails = 0;
    g_rl[i].start = now;
    return i;
}

int auth_rate_ok(const char *ip) {
    time_t now = time(NULL);
    pthread_mutex_lock(&g_rl_mu);
    int i = rl_slot(ip, now);
    int ok = g_rl[i].fails < RL_MAX_FAILS;
    pthread_mutex_unlock(&g_rl_mu);
    return ok;
}

void auth_rate_fail(const char *ip) {
    time_t now = time(NULL);
    pthread_mutex_lock(&g_rl_mu);
    int i = rl_slot(ip, now);
    if (g_rl[i].fails == 0) g_rl[i].start = now;
    g_rl[i].fails++;
    pthread_mutex_unlock(&g_rl_mu);
}

void auth_rate_clear(const char *ip) {
    time_t now = time(NULL);
    pthread_mutex_lock(&g_rl_mu);
    int i = rl_slot(ip, now);
    g_rl[i].fails = 0;
    pthread_mutex_unlock(&g_rl_mu);
}
