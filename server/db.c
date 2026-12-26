#define _POSIX_C_SOURCE 200809L
#include "db.h"

#include <pthread.h>
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/*
 * One serialized connection shared by all worker threads. Every public
 * function takes g_mu, so statements and multi-step operations never interleave.
 * Traffic here is a personal blog, so this is plenty and keeps the code simple.
 */
static sqlite3 *g_db;
static pthread_mutex_t g_mu = PTHREAD_MUTEX_INITIALIZER;

#define LOCK() pthread_mutex_lock(&g_mu)
#define UNLOCK() pthread_mutex_unlock(&g_mu)

static const char *SCHEMA =
    "CREATE TABLE IF NOT EXISTS meta ("
    "  key TEXT PRIMARY KEY, value TEXT NOT NULL);"
    "CREATE TABLE IF NOT EXISTS users ("
    "  id INTEGER PRIMARY KEY,"
    "  username TEXT NOT NULL UNIQUE,"
    "  password_hash TEXT NOT NULL,"
    "  created_at INTEGER NOT NULL);"
    "CREATE TABLE IF NOT EXISTS sessions ("
    "  token_hash TEXT PRIMARY KEY,"
    "  user_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,"
    "  expires_at INTEGER NOT NULL);"
    "CREATE TABLE IF NOT EXISTS posts ("
    "  id INTEGER PRIMARY KEY,"
    "  slug TEXT NOT NULL UNIQUE,"
    "  title TEXT NOT NULL,"
    "  summary TEXT NOT NULL DEFAULT '',"
    "  body TEXT NOT NULL DEFAULT '',"
    "  published INTEGER NOT NULL DEFAULT 0,"
    "  created_at INTEGER NOT NULL,"
    "  updated_at INTEGER NOT NULL);"
    "CREATE TABLE IF NOT EXISTS projects ("
    "  id INTEGER PRIMARY KEY,"
    "  name TEXT NOT NULL,"
    "  blurb TEXT NOT NULL DEFAULT '',"
    "  tags TEXT NOT NULL DEFAULT '',"
    "  href TEXT,"
    "  sort_order INTEGER NOT NULL DEFAULT 0,"
    "  created_at INTEGER NOT NULL);";

static void log_err(const char *what) {
    fprintf(stderr, "db: %s: %s\n", what, g_db ? sqlite3_errmsg(g_db) : "no connection");
}

static const char *txt(sqlite3_stmt *s, int col) {
    const unsigned char *t = sqlite3_column_text(s, col);
    return t ? (const char *)t : "";
}

/* Map an SQLite step result to a DB_* code for writes. */
static int write_result(int rc) {
    if (rc == SQLITE_DONE) return DB_OK;
    if ((rc & 0xff) == SQLITE_CONSTRAINT) return DB_CONFLICT;
    log_err("write");
    return DB_ERR;
}

/* ---------- first-run content ---------- */

static void seed_defaults(void) {
    char *err = NULL;
    sqlite3_stmt *s = NULL;
    int seeded = 0;

    if (sqlite3_prepare_v2(g_db, "SELECT 1 FROM meta WHERE key='seeded'", -1, &s, NULL) == SQLITE_OK) {
        seeded = sqlite3_step(s) == SQLITE_ROW;
    }
    sqlite3_finalize(s);
    if (seeded) return;

    long long now = (long long)time(NULL);
    char sql[2048];
    snprintf(sql, sizeof sql,
        "INSERT INTO posts(slug,title,summary,body,published,created_at,updated_at) VALUES("
        "'hello-world','Hello, world','First post on the new site.',"
        "'# Hello, world\n\nThis site is served by a small C server backed by SQLite. "
        "Posts are written in markdown from the admin panel.',1,%lld,%lld);"
        "INSERT INTO projects(name,blurb,tags,href,sort_order,created_at) VALUES("
        "'clawdia','Minimal backend framework written from scratch: decorator-based routing, "
        "middleware chaining and a built-in PostgreSQL ORM.',"
        "'typescript · node.js · postgresql','https://github.com/tahamansoor/clawdia',0,%lld);"
        "INSERT INTO projects(name,blurb,tags,href,sort_order,created_at) VALUES("
        "'this-site','Portfolio and blog served by a small C server with SQLite.',"
        "'react · c · sqlite',NULL,1,%lld);"
        "INSERT INTO meta(key,value) VALUES('seeded','1');",
        now, now, now, now);
    if (sqlite3_exec(g_db, sql, NULL, NULL, &err) != SQLITE_OK) {
        fprintf(stderr, "db: seeding failed: %s\n", err ? err : "?");
        sqlite3_free(err);
    }
}

/* ---------- lifecycle ---------- */

int db_open(const char *path) {
    char *err = NULL;
    if (sqlite3_open_v2(path, &g_db,
                        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX,
                        NULL) != SQLITE_OK) {
        log_err("open");
        return -1;
    }
    sqlite3_busy_timeout(g_db, 5000);
    if (sqlite3_exec(g_db, "PRAGMA journal_mode=WAL; PRAGMA foreign_keys=ON; PRAGMA synchronous=NORMAL;",
                     NULL, NULL, &err) != SQLITE_OK ||
        sqlite3_exec(g_db, SCHEMA, NULL, NULL, &err) != SQLITE_OK) {
        fprintf(stderr, "db: setup failed: %s\n", err ? err : "?");
        sqlite3_free(err);
        return -1;
    }
    seed_defaults();
    return 0;
}

void db_close(void) {
    LOCK();
    if (g_db) {
        sqlite3_close(g_db);
        g_db = NULL;
    }
    UNLOCK();
}

/* ---------- users and sessions ---------- */

int db_user_count(void) {
    int n = -1;
    sqlite3_stmt *s;
    LOCK();
    if (sqlite3_prepare_v2(g_db, "SELECT COUNT(*) FROM users", -1, &s, NULL) == SQLITE_OK) {
        if (sqlite3_step(s) == SQLITE_ROW) n = sqlite3_column_int(s, 0);
        sqlite3_finalize(s);
    }
    UNLOCK();
    return n;
}

int db_user_create(const char *username, const char *hash) {
    sqlite3_stmt *s;
    int rc = DB_ERR;
    LOCK();
    if (sqlite3_prepare_v2(g_db,
            "INSERT INTO users(username,password_hash,created_at) VALUES(?,?,?)", -1, &s, NULL) == SQLITE_OK) {
        sqlite3_bind_text(s, 1, username, -1, SQLITE_STATIC);
        sqlite3_bind_text(s, 2, hash, -1, SQLITE_STATIC);
        sqlite3_bind_int64(s, 3, (long long)time(NULL));
        rc = write_result(sqlite3_step(s));
        sqlite3_finalize(s);
    }
    UNLOCK();
    return rc;
}

int db_user_get(const char *username, char *hash_out, size_t hash_len, long long *id_out) {
    sqlite3_stmt *s;
    int rc = -1;
    LOCK();
    if (sqlite3_prepare_v2(g_db, "SELECT id,password_hash FROM users WHERE username=?", -1, &s, NULL) == SQLITE_OK) {
        sqlite3_bind_text(s, 1, username, -1, SQLITE_STATIC);
        int st = sqlite3_step(s);
        if (st == SQLITE_ROW) {
            *id_out = sqlite3_column_int64(s, 0);
            snprintf(hash_out, hash_len, "%s", txt(s, 1));
            rc = 1;
        } else if (st == SQLITE_DONE) {
            rc = 0;
        }
        sqlite3_finalize(s);
    }
    UNLOCK();
    return rc;
}

int db_session_create(const char *token_hash, long long user_id, long long expires_at) {
    sqlite3_stmt *s;
    int rc = DB_ERR;
    LOCK();
    if (sqlite3_prepare_v2(g_db,
            "INSERT INTO sessions(token_hash,user_id,expires_at) VALUES(?,?,?)", -1, &s, NULL) == SQLITE_OK) {
        sqlite3_bind_text(s, 1, token_hash, -1, SQLITE_STATIC);
        sqlite3_bind_int64(s, 2, user_id);
        sqlite3_bind_int64(s, 3, expires_at);
        rc = write_result(sqlite3_step(s));
        sqlite3_finalize(s);
    }
    UNLOCK();
    return rc;
}

int db_session_lookup(const char *token_hash, long long now, long long *user_id,
                      char *username_out, size_t username_len) {
    sqlite3_stmt *s;
    int rc = -1;
    LOCK();
    if (sqlite3_prepare_v2(g_db,
            "SELECT u.id,u.username FROM sessions s JOIN users u ON u.id=s.user_id "
            "WHERE s.token_hash=? AND s.expires_at>?", -1, &s, NULL) == SQLITE_OK) {
        sqlite3_bind_text(s, 1, token_hash, -1, SQLITE_STATIC);
        sqlite3_bind_int64(s, 2, now);
        int st = sqlite3_step(s);
        if (st == SQLITE_ROW) {
            *user_id = sqlite3_column_int64(s, 0);
            snprintf(username_out, username_len, "%s", txt(s, 1));
            rc = 1;
        } else if (st == SQLITE_DONE) {
            rc = 0;
        }
        sqlite3_finalize(s);
    }
    UNLOCK();
    return rc;
}

int db_session_delete(const char *token_hash) {
    sqlite3_stmt *s;
    int rc = DB_ERR;
    LOCK();
    if (sqlite3_prepare_v2(g_db, "DELETE FROM sessions WHERE token_hash=?", -1, &s, NULL) == SQLITE_OK) {
        sqlite3_bind_text(s, 1, token_hash, -1, SQLITE_STATIC);
        rc = write_result(sqlite3_step(s));
        sqlite3_finalize(s);
    }
    UNLOCK();
    return rc;
}

void db_sessions_purge(long long now) {
    sqlite3_stmt *s;
    LOCK();
    if (sqlite3_prepare_v2(g_db, "DELETE FROM sessions WHERE expires_at<=?", -1, &s, NULL) == SQLITE_OK) {
        sqlite3_bind_int64(s, 1, now);
        sqlite3_step(s);
        sqlite3_finalize(s);
    }
    UNLOCK();
}

/* ---------- posts ---------- */

/* columns: id, slug, title, summary, body, published, created_at, updated_at */
static cJSON *post_row(sqlite3_stmt *s, int with_body) {
    cJSON *o = cJSON_CreateObject();
    if (!o) return NULL;
    cJSON_AddNumberToObject(o, "id", (double)sqlite3_column_int64(s, 0));
    cJSON_AddStringToObject(o, "slug", txt(s, 1));
    cJSON_AddStringToObject(o, "title", txt(s, 2));
    cJSON_AddStringToObject(o, "summary", txt(s, 3));
    if (with_body) cJSON_AddStringToObject(o, "body", txt(s, 4));
    cJSON_AddBoolToObject(o, "published", sqlite3_column_int(s, 5) != 0);
    cJSON_AddNumberToObject(o, "created_at", (double)sqlite3_column_int64(s, 6));
    cJSON_AddNumberToObject(o, "updated_at", (double)sqlite3_column_int64(s, 7));
    return o;
}

cJSON *db_posts_list(int include_drafts) {
    sqlite3_stmt *s;
    cJSON *arr = cJSON_CreateArray();
    LOCK();
    if (sqlite3_prepare_v2(g_db,
            "SELECT id,slug,title,summary,'',published,created_at,updated_at FROM posts "
            "WHERE (?1 OR published=1) ORDER BY created_at DESC, id DESC", -1, &s, NULL) == SQLITE_OK) {
        sqlite3_bind_int(s, 1, include_drafts ? 1 : 0);
        while (sqlite3_step(s) == SQLITE_ROW) cJSON_AddItemToArray(arr, post_row(s, 0));
        sqlite3_finalize(s);
    } else {
        log_err("posts_list");
    }
    UNLOCK();
    return arr;
}

static cJSON *post_one(const char *sql, const char *slug, long long id, int include_drafts) {
    sqlite3_stmt *s;
    cJSON *o = NULL;
    LOCK();
    if (sqlite3_prepare_v2(g_db, sql, -1, &s, NULL) == SQLITE_OK) {
        if (slug) {
            sqlite3_bind_text(s, 1, slug, -1, SQLITE_STATIC);
            sqlite3_bind_int(s, 2, include_drafts ? 1 : 0);
        } else {
            sqlite3_bind_int64(s, 1, id);
        }
        if (sqlite3_step(s) == SQLITE_ROW) o = post_row(s, 1);
        sqlite3_finalize(s);
    } else {
        log_err("post_one");
    }
    UNLOCK();
    return o;
}

cJSON *db_post_by_slug(const char *slug, int include_drafts) {
    return post_one("SELECT id,slug,title,summary,body,published,created_at,updated_at FROM posts "
                    "WHERE slug=?1 AND (?2 OR published=1)", slug, 0, include_drafts);
}

cJSON *db_post_by_id(long long id) {
    return post_one("SELECT id,slug,title,summary,body,published,created_at,updated_at FROM posts "
                    "WHERE id=?1", NULL, id, 1);
}

int db_post_insert(const post_in *p, long long *id_out) {
    sqlite3_stmt *s;
    int rc = DB_ERR;
    long long now = (long long)time(NULL);
    LOCK();
    if (sqlite3_prepare_v2(g_db,
            "INSERT INTO posts(slug,title,summary,body,published,created_at,updated_at) "
            "VALUES(?,?,?,?,?,?,?)", -1, &s, NULL) == SQLITE_OK) {
        sqlite3_bind_text(s, 1, p->slug, -1, SQLITE_STATIC);
        sqlite3_bind_text(s, 2, p->title, -1, SQLITE_STATIC);
        sqlite3_bind_text(s, 3, p->summary, -1, SQLITE_STATIC);
        sqlite3_bind_text(s, 4, p->body, -1, SQLITE_STATIC);
        sqlite3_bind_int(s, 5, p->published ? 1 : 0);
        sqlite3_bind_int64(s, 6, now);
        sqlite3_bind_int64(s, 7, now);
        rc = write_result(sqlite3_step(s));
        if (rc == DB_OK && id_out) *id_out = sqlite3_last_insert_rowid(g_db);
        sqlite3_finalize(s);
    } else {
        log_err("post_insert");
    }
    UNLOCK();
    return rc;
}

int db_post_update(long long id, const post_in *p) {
    sqlite3_stmt *s;
    int rc = DB_ERR;
    LOCK();
    if (sqlite3_prepare_v2(g_db,
            "UPDATE posts SET slug=?,title=?,summary=?,body=?,published=?,updated_at=? WHERE id=?",
            -1, &s, NULL) == SQLITE_OK) {
        sqlite3_bind_text(s, 1, p->slug, -1, SQLITE_STATIC);
        sqlite3_bind_text(s, 2, p->title, -1, SQLITE_STATIC);
        sqlite3_bind_text(s, 3, p->summary, -1, SQLITE_STATIC);
        sqlite3_bind_text(s, 4, p->body, -1, SQLITE_STATIC);
        sqlite3_bind_int(s, 5, p->published ? 1 : 0);
        sqlite3_bind_int64(s, 6, (long long)time(NULL));
        sqlite3_bind_int64(s, 7, id);
        rc = write_result(sqlite3_step(s));
        if (rc == DB_OK && sqlite3_changes(g_db) == 0) rc = DB_NOT_FOUND;
        sqlite3_finalize(s);
    } else {
        log_err("post_update");
    }
    UNLOCK();
    return rc;
}

int db_post_delete(long long id) {
    sqlite3_stmt *s;
    int rc = DB_ERR;
    LOCK();
    if (sqlite3_prepare_v2(g_db, "DELETE FROM posts WHERE id=?", -1, &s, NULL) == SQLITE_OK) {
        sqlite3_bind_int64(s, 1, id);
        rc = write_result(sqlite3_step(s));
        if (rc == DB_OK && sqlite3_changes(g_db) == 0) rc = DB_NOT_FOUND;
        sqlite3_finalize(s);
    }
    UNLOCK();
    return rc;
}

/* ---------- projects ---------- */

/* columns: id, name, blurb, tags, href, sort_order, created_at */
static cJSON *project_row(sqlite3_stmt *s) {
    cJSON *o = cJSON_CreateObject();
    if (!o) return NULL;
    cJSON_AddNumberToObject(o, "id", (double)sqlite3_column_int64(s, 0));
    cJSON_AddStringToObject(o, "name", txt(s, 1));
    cJSON_AddStringToObject(o, "blurb", txt(s, 2));
    cJSON_AddStringToObject(o, "tags", txt(s, 3));
    if (sqlite3_column_type(s, 4) == SQLITE_NULL) cJSON_AddNullToObject(o, "href");
    else cJSON_AddStringToObject(o, "href", txt(s, 4));
    cJSON_AddNumberToObject(o, "sort_order", sqlite3_column_int(s, 5));
    cJSON_AddNumberToObject(o, "created_at", (double)sqlite3_column_int64(s, 6));
    return o;
}

cJSON *db_projects_list(void) {
    sqlite3_stmt *s;
    cJSON *arr = cJSON_CreateArray();
    LOCK();
    if (sqlite3_prepare_v2(g_db,
            "SELECT id,name,blurb,tags,href,sort_order,created_at FROM projects "
            "ORDER BY sort_order, id", -1, &s, NULL) == SQLITE_OK) {
        while (sqlite3_step(s) == SQLITE_ROW) cJSON_AddItemToArray(arr, project_row(s));
        sqlite3_finalize(s);
    } else {
        log_err("projects_list");
    }
    UNLOCK();
    return arr;
}

cJSON *db_project_by_id(long long id) {
    sqlite3_stmt *s;
    cJSON *o = NULL;
    LOCK();
    if (sqlite3_prepare_v2(g_db,
            "SELECT id,name,blurb,tags,href,sort_order,created_at FROM projects WHERE id=?",
            -1, &s, NULL) == SQLITE_OK) {
        sqlite3_bind_int64(s, 1, id);
        if (sqlite3_step(s) == SQLITE_ROW) o = project_row(s);
        sqlite3_finalize(s);
    }
    UNLOCK();
    return o;
}

static void bind_href(sqlite3_stmt *s, int i, const char *href) {
    if (href) sqlite3_bind_text(s, i, href, -1, SQLITE_STATIC);
    else sqlite3_bind_null(s, i);
}

int db_project_insert(const project_in *p, long long *id_out) {
    sqlite3_stmt *s;
    int rc = DB_ERR;
    LOCK();
    if (sqlite3_prepare_v2(g_db,
            "INSERT INTO projects(name,blurb,tags,href,sort_order,created_at) VALUES(?,?,?,?,?,?)",
            -1, &s, NULL) == SQLITE_OK) {
        sqlite3_bind_text(s, 1, p->name, -1, SQLITE_STATIC);
        sqlite3_bind_text(s, 2, p->blurb, -1, SQLITE_STATIC);
        sqlite3_bind_text(s, 3, p->tags, -1, SQLITE_STATIC);
        bind_href(s, 4, p->href);
        sqlite3_bind_int(s, 5, p->sort_order);
        sqlite3_bind_int64(s, 6, (long long)time(NULL));
        rc = write_result(sqlite3_step(s));
        if (rc == DB_OK && id_out) *id_out = sqlite3_last_insert_rowid(g_db);
        sqlite3_finalize(s);
    } else {
        log_err("project_insert");
    }
    UNLOCK();
    return rc;
}

int db_project_update(long long id, const project_in *p) {
    sqlite3_stmt *s;
    int rc = DB_ERR;
    LOCK();
    if (sqlite3_prepare_v2(g_db,
            "UPDATE projects SET name=?,blurb=?,tags=?,href=?,sort_order=? WHERE id=?",
            -1, &s, NULL) == SQLITE_OK) {
        sqlite3_bind_text(s, 1, p->name, -1, SQLITE_STATIC);
        sqlite3_bind_text(s, 2, p->blurb, -1, SQLITE_STATIC);
        sqlite3_bind_text(s, 3, p->tags, -1, SQLITE_STATIC);
        bind_href(s, 4, p->href);
        sqlite3_bind_int(s, 5, p->sort_order);
        sqlite3_bind_int64(s, 6, id);
        rc = write_result(sqlite3_step(s));
        if (rc == DB_OK && sqlite3_changes(g_db) == 0) rc = DB_NOT_FOUND;
        sqlite3_finalize(s);
    } else {
        log_err("project_update");
    }
    UNLOCK();
    return rc;
}

int db_project_delete(long long id) {
    sqlite3_stmt *s;
    int rc = DB_ERR;
    LOCK();
    if (sqlite3_prepare_v2(g_db, "DELETE FROM projects WHERE id=?", -1, &s, NULL) == SQLITE_OK) {
        sqlite3_bind_int64(s, 1, id);
        rc = write_result(sqlite3_step(s));
        if (rc == DB_OK && sqlite3_changes(g_db) == 0) rc = DB_NOT_FOUND;
        sqlite3_finalize(s);
    }
    UNLOCK();
    return rc;
}
