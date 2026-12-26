#ifndef STATIC_H
#define STATIC_H

#include <civetweb.h>

/* root is the built React app (dist/). Returns 0 on success. */
int static_init(const char *root);

/* Serves a file from the root, or index.html for client-side routes. Returns the status sent. */
int static_serve(struct mg_connection *c);

#endif
