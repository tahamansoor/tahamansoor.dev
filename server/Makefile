CC ?= cc
PKGS := sqlite3 libsodium libcjson civetweb
CFLAGS ?= -O2 -g
CFLAGS += -std=c11 -Wall -Wextra -Wpedantic -Wshadow -Wformat=2 -D_FORTIFY_SOURCE=2 -fstack-protector-strong \
          $(shell pkg-config --cflags $(PKGS))
LDLIBS += $(shell pkg-config --libs $(PKGS)) -lpthread

SRC := main.c db.c auth.c http.c api.c static.c
OBJ := $(SRC:.c=.o)
BIN := blog-server

$(BIN): $(OBJ)
	$(CC) $(LDFLAGS) -o $@ $(OBJ) $(LDLIBS)

%.o: %.c $(wildcard *.h)
	$(CC) $(CFLAGS) -c -o $@ $<

# Local dev: plain-http cookies, data in ../data
run: $(BIN)
	@mkdir -p ../data
	DB_PATH=../data/blog.db STATIC_DIR=../dist COOKIE_SECURE=0 \
	ADMIN_USER=$${ADMIN_USER:-admin} ADMIN_PASS=$${ADMIN_PASS:-change-me-please-123} ./$(BIN)

clean:
	rm -f $(OBJ) $(BIN)

.PHONY: run clean
