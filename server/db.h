#ifndef DB_H
#define DB_H

#include <cjson/cJSON.h>
#include <stddef.h>

typedef struct {
    const char *slug;
    const char *title;
    const char *summary;
    const char *body;
    int published;
} post_in;

typedef struct {
    const char *name;
    const char *blurb;
    const char *tags;
    const char *href; /* may be NULL */
    int sort_order;
} project_in;

/* Result codes for write operations. */
enum { DB_OK = 0, DB_CONFLICT = 1, DB_NOT_FOUND = 2, DB_ERR = -1 };

int db_open(const char *path);
void db_close(void);

/* users and sessions */
int db_user_count(void);
int db_user_create(const char *username, const char *hash);
/* 1 = found, 0 = no such user, -1 = error */
int db_user_get(const char *username, char *hash_out, size_t hash_len, long long *id_out);
int db_session_create(const char *token_hash, long long user_id, long long expires_at);
/* 1 = valid session, 0 = missing or expired, -1 = error */
int db_session_lookup(const char *token_hash, long long now, long long *user_id,
                      char *username_out, size_t username_len);
int db_session_delete(const char *token_hash);
void db_sessions_purge(long long now);

/* posts: list functions return a JSON array, getters a JSON object or NULL */
cJSON *db_posts_list(int include_drafts);
cJSON *db_post_by_slug(const char *slug, int include_drafts);
cJSON *db_post_by_id(long long id);
int db_post_insert(const post_in *p, long long *id_out);
int db_post_update(long long id, const post_in *p);
int db_post_delete(long long id);

/* projects */
cJSON *db_projects_list(void);
cJSON *db_project_by_id(long long id);
int db_project_insert(const project_in *p, long long *id_out);
int db_project_update(long long id, const project_in *p);
int db_project_delete(long long id);

#endif
