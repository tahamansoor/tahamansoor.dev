#define _POSIX_C_SOURCE 200809L
#include "api.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "auth.h"
#include "db.h"
#include "http.h"

#define COOKIE_NAME "sid"
#define ERRLEN 96

/* ---------- validation helpers ---------- */

static int slug_ok(const char *s) {
    size_t n = strlen(s);
    if (n == 0 || n > 80) return 0;
    for (; *s; s++)
        if (!((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9') || *s == '-')) return 0;
    return 1;
}

/* Reads a string field. A missing optional field (min == 0) becomes "". Returns 0 and fills err on failure. */
static int get_str(const cJSON *j, const char *key, size_t min, size_t max, const char **out, char *err) {
    const cJSON *it = cJSON_GetObjectItemCaseSensitive(j, key);
    if (!it || cJSON_IsNull(it)) {
        if (min == 0) {
            *out = "";
            return 1;
        }
        snprintf(err, ERRLEN, "%s is required", key);
        return 0;
    }
    if (!cJSON_IsString(it) || !it->valuestring) {
        snprintf(err, ERRLEN, "%s must be a string", key);
        return 0;
    }
    size_t n = strlen(it->valuestring);
    if (n < min || n > max) {
        snprintf(err, ERRLEN, "%s must be %zu-%zu characters", key, min, max);
        return 0;
    }
    *out = it->valuestring;
    return 1;
}

static int validate_post(const cJSON *j, post_in *p, char *err) {
    if (!get_str(j, "slug", 1, 80, &p->slug, err)) return 0;
    if (!slug_ok(p->slug)) {
        snprintf(err, ERRLEN, "slug may only contain a-z, 0-9 and -");
        return 0;
    }
    if (!get_str(j, "title", 1, 200, &p->title, err)) return 0;
    if (!get_str(j, "summary", 0, 500, &p->summary, err)) return 0;
    if (!get_str(j, "body", 0, 200000, &p->body, err)) return 0;
    const cJSON *pub = cJSON_GetObjectItemCaseSensitive(j, "published");
    if (pub && !cJSON_IsBool(pub)) {
        snprintf(err, ERRLEN, "published must be true or false");
        return 0;
    }
    p->published = pub ? cJSON_IsTrue(pub) : 0;
    return 1;
}

static int validate_project(const cJSON *j, project_in *p, char *err) {
    if (!get_str(j, "name", 1, 100, &p->name, err)) return 0;
    if (!get_str(j, "blurb", 0, 500, &p->blurb, err)) return 0;
    if (!get_str(j, "tags", 0, 200, &p->tags, err)) return 0;

    p->href = NULL;
    const cJSON *href = cJSON_GetObjectItemCaseSensitive(j, "href");
    if (href && !cJSON_IsNull(href)) {
        if (!cJSON_IsString(href) || !href->valuestring || strlen(href->valuestring) > 300) {
            snprintf(err, ERRLEN, "href must be a string up to 300 characters");
            return 0;
        }
        /* only web links, so a stored value can never become a javascript: URL */
        if (*href->valuestring &&
            strncmp(href->valuestring, "https://", 8) != 0 && strncmp(href->valuestring, "http://", 7) != 0) {
            snprintf(err, ERRLEN, "href must start with http:// or https://");
            return 0;
        }
        if (*href->valuestring) p->href = href->valuestring;
    }

    p->sort_order = 0;
    const cJSON *so = cJSON_GetObjectItemCaseSensitive(j, "sort_order");
    if (so) {
        if (!cJSON_IsNumber(so) || so->valuedouble < -100000 || so->valuedouble > 100000) {
            snprintf(err, ERRLEN, "sort_order must be a number between -100000 and 100000");
            return 0;
        }
        p->sort_order = (int)so->valuedouble;
    }
    return 1;
}

static int parse_id(const char *s, long long *id) {
    char *end;
    if (!*s) return 0;
    errno = 0;
    long long v = strtoll(s, &end, 10);
    if (errno || *end || v <= 0) return 0;
    *id = v;
    return 1;
}

/* ---------- auth plumbing ---------- */

static long long require_admin(struct mg_connection *c, char *username, size_t un) {
    char tok[TOKEN_HEX_LEN + 8];
    long long uid = 0;
    if (!http_cookie(c, COOKIE_NAME, tok, sizeof tok) || !auth_session_check(tok, &uid, username, un)) {
        http_error(c, 401, "not signed in");
        return 0;
    }
    return uid;
}

static void session_cookie(char *out, size_t n, const char *value, int max_age) {
    snprintf(out, n, "Set-Cookie: " COOKIE_NAME "=%s; HttpOnly; SameSite=Strict; Path=/; Max-Age=%d%s\r\n",
             value, max_age, http_cookie_secure() ? "; Secure" : "");
}

static void json_ok(struct mg_connection *c) {
    cJSON *o = cJSON_CreateObject();
    if (o) cJSON_AddBoolToObject(o, "ok", 1);
    http_json(c, 200, o, NULL);
}

static void db_failed(struct mg_connection *c, int rc, const char *conflict_msg) {
    if (rc == DB_CONFLICT) http_error(c, 409, conflict_msg);
    else if (rc == DB_NOT_FOUND) http_error(c, 404, "not found");
    else http_error(c, 500, "database error");
}

/* ---------- admin: session ---------- */

static void admin_login(struct mg_connection *c) {
    cJSON *j;
    char err[ERRLEN], ip[64];
    const char *user, *pass;

    if (http_read_json(c, &j) != 0) return;
    if (!get_str(j, "username", 1, 64, &user, err) || !get_str(j, "password", 1, 256, &pass, err)) {
        http_error(c, 400, err);
        cJSON_Delete(j);
        return;
    }
    http_client_ip(c, ip, sizeof ip);
    if (!auth_rate_ok(ip)) {
        http_error(c, 429, "too many failed attempts, try again later");
        cJSON_Delete(j);
        return;
    }
    long long uid = 0;
    if (!auth_verify(user, pass, &uid)) {
        auth_rate_fail(ip);
        http_error(c, 401, "invalid username or password");
        cJSON_Delete(j);
        return;
    }
    auth_rate_clear(ip);

    char token[TOKEN_HEX_LEN + 1], cookie[256];
    if (auth_session_start(uid, token) != 0) {
        http_error(c, 500, "could not start session");
        cJSON_Delete(j);
        return;
    }
    session_cookie(cookie, sizeof cookie, token, SESSION_TTL);

    cJSON *o = cJSON_CreateObject();
    if (o) cJSON_AddStringToObject(o, "username", user);
    http_json(c, 200, o, cookie);
    cJSON_Delete(j);
}

static void admin_logout(struct mg_connection *c) {
    char tok[TOKEN_HEX_LEN + 8], cookie[256];
    if (http_cookie(c, COOKIE_NAME, tok, sizeof tok)) auth_session_end(tok);
    session_cookie(cookie, sizeof cookie, "", 0);
    cJSON *o = cJSON_CreateObject();
    if (o) cJSON_AddBoolToObject(o, "ok", 1);
    http_json(c, 200, o, cookie);
}

/* ---------- admin: posts ---------- */

static void post_write(struct mg_connection *c, const char *method, long long id) {
    cJSON *j;
    char err[ERRLEN];
    post_in p;
    int creating = strcmp(method, "POST") == 0;

    if (http_read_json(c, &j) != 0) return;
    if (!validate_post(j, &p, err)) {
        http_error(c, 400, err);
        cJSON_Delete(j);
        return;
    }
    int rc = creating ? db_post_insert(&p, &id) : db_post_update(id, &p);
    cJSON_Delete(j);
    if (rc != DB_OK) {
        db_failed(c, rc, "a post with that slug already exists");
        return;
    }
    http_json(c, creating ? 201 : 200, db_post_by_id(id), NULL);
}

static void admin_posts(struct mg_connection *c, const char *method, const char *rest) {
    long long id;
    if (*rest == '\0') {
        if (!strcmp(method, "GET")) http_json(c, 200, db_posts_list(1), NULL);
        else if (!strcmp(method, "POST")) post_write(c, method, 0);
        else http_error(c, 405, "method not allowed");
        return;
    }
    if (!parse_id(rest, &id)) {
        http_error(c, 404, "not found");
        return;
    }
    if (!strcmp(method, "GET")) {
        cJSON *o = db_post_by_id(id);
        if (o) http_json(c, 200, o, NULL);
        else http_error(c, 404, "not found");
    } else if (!strcmp(method, "PUT")) {
        post_write(c, method, id);
    } else if (!strcmp(method, "DELETE")) {
        int rc = db_post_delete(id);
        if (rc == DB_OK) json_ok(c);
        else db_failed(c, rc, "");
    } else {
        http_error(c, 405, "method not allowed");
    }
}

/* ---------- admin: projects ---------- */

static void project_write(struct mg_connection *c, const char *method, long long id) {
    cJSON *j;
    char err[ERRLEN];
    project_in p;
    int creating = strcmp(method, "POST") == 0;

    if (http_read_json(c, &j) != 0) return;
    if (!validate_project(j, &p, err)) {
        http_error(c, 400, err);
        cJSON_Delete(j);
        return;
    }
    int rc = creating ? db_project_insert(&p, &id) : db_project_update(id, &p);
    cJSON_Delete(j);
    if (rc != DB_OK) {
        db_failed(c, rc, "conflict");
        return;
    }
    http_json(c, creating ? 201 : 200, db_project_by_id(id), NULL);
}

static void admin_projects(struct mg_connection *c, const char *method, const char *rest) {
    long long id;
    if (*rest == '\0') {
        if (!strcmp(method, "GET")) http_json(c, 200, db_projects_list(), NULL);
        else if (!strcmp(method, "POST")) project_write(c, method, 0);
        else http_error(c, 405, "method not allowed");
        return;
    }
    if (!parse_id(rest, &id)) {
        http_error(c, 404, "not found");
        return;
    }
    if (!strcmp(method, "GET")) {
        cJSON *o = db_project_by_id(id);
        if (o) http_json(c, 200, o, NULL);
        else http_error(c, 404, "not found");
    } else if (!strcmp(method, "PUT")) {
        project_write(c, method, id);
    } else if (!strcmp(method, "DELETE")) {
        int rc = db_project_delete(id);
        if (rc == DB_OK) json_ok(c);
        else db_failed(c, rc, "");
    } else {
        http_error(c, 405, "method not allowed");
    }
}

/* ---------- routing ---------- */

static void admin_route(struct mg_connection *c, const char *method, const char *sub) {
    int mutating = strcmp(method, "GET") != 0;
    /* A cross-site page cannot forge these: the cookie is SameSite=Strict, and we also check Origin. */
    if (mutating && !http_same_origin(c)) {
        http_error(c, 403, "cross-origin request refused");
        return;
    }

    if (!strcmp(sub, "login")) {
        if (strcmp(method, "POST")) http_error(c, 405, "method not allowed");
        else admin_login(c);
        return;
    }
    if (!strcmp(sub, "logout")) {
        if (strcmp(method, "POST")) http_error(c, 405, "method not allowed");
        else admin_logout(c);
        return;
    }

    char username[65];
    if (!require_admin(c, username, sizeof username)) return;

    if (!strcmp(sub, "me")) {
        cJSON *o = cJSON_CreateObject();
        if (o) cJSON_AddStringToObject(o, "username", username);
        http_json(c, 200, o, NULL);
    } else if (!strncmp(sub, "posts", 5) && (sub[5] == '\0' || sub[5] == '/')) {
        admin_posts(c, method, sub[5] ? sub + 6 : sub + 5);
    } else if (!strncmp(sub, "projects", 8) && (sub[8] == '\0' || sub[8] == '/')) {
        admin_projects(c, method, sub[8] ? sub + 9 : sub + 8);
    } else {
        http_error(c, 404, "not found");
    }
}

int api_handle(struct mg_connection *c) {
    const struct mg_request_info *ri = mg_get_request_info(c);
    const char *method = ri->request_method;
    const char *path = ri->local_uri;

    if (!strncmp(path, "/api/admin/", 11)) {
        admin_route(c, method, path + 11);
        return 200;
    }

    if (strcmp(method, "GET") != 0) {
        http_error(c, 405, "method not allowed");
        return 405;
    }

    if (!strcmp(path, "/api/health")) {
        json_ok(c);
    } else if (!strcmp(path, "/api/posts")) {
        http_json(c, 200, db_posts_list(0), NULL);
    } else if (!strncmp(path, "/api/posts/", 11)) {
        const char *slug = path + 11;
        cJSON *o = slug_ok(slug) ? db_post_by_slug(slug, 0) : NULL;
        if (o) http_json(c, 200, o, NULL);
        else http_error(c, 404, "post not found");
    } else if (!strcmp(path, "/api/projects")) {
        http_json(c, 200, db_projects_list(), NULL);
    } else {
        http_error(c, 404, "not found");
    }
    return 200;
}
