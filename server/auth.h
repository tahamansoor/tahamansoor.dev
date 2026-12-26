#ifndef AUTH_H
#define AUTH_H

#include <stddef.h>

#define SESSION_TTL (7 * 24 * 3600)
#define TOKEN_HEX_LEN 64

int auth_init(void);

/* Hashes a password into an argon2id string. out must hold at least 128 bytes. */
int auth_hash_password(const char *password, char *out, size_t out_len);

/* Returns 1 and sets *user_id when the credentials are valid. */
int auth_verify(const char *username, const char *password, long long *user_id);

/* token_out must hold TOKEN_HEX_LEN + 1 bytes. Returns 0 on success. */
int auth_session_start(long long user_id, char *token_out);
/* Returns 1 and fills user_id / username for a valid session token. */
int auth_session_check(const char *token, long long *user_id, char *username, size_t username_len);
void auth_session_end(const char *token);

/* Login throttling per client address. */
int auth_rate_ok(const char *ip);
void auth_rate_fail(const char *ip);
void auth_rate_clear(const char *ip);

#endif
