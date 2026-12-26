#ifndef API_H
#define API_H

#include <civetweb.h>

/* Handles every request under /api. Always sends a response and returns its status. */
int api_handle(struct mg_connection *c);

#endif
