CC := gcc
CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -O2 -Iinclude

# Prefer MariaDB over MySQL
MARIADB_CFLAGS := $(shell mariadb_config --cflags 2>/dev/null)
MARIADB_LIBS := $(shell mariadb_config --libs 2>/dev/null)
ifeq ($(strip $(MARIADB_CFLAGS)),)
MARIADB_CFLAGS := $(shell pkg-config --cflags mariadb 2>/dev/null)
endif
ifeq ($(strip $(MARIADB_LIBS)),)
MARIADB_LIBS := $(shell pkg-config --libs mariadb 2>/dev/null)
endif
ifeq ($(strip $(MARIADB_LIBS)),)
MARIADB_LIBS := -lmariadb
endif

CFLAGS += $(MARIADB_CFLAGS)
LDLIBS := $(MARIADB_LIBS) -lcrypto -lpthread -lrt

OBJDIR := obj
BINDIR := bin
COMMON_OBJ := $(OBJDIR)/db.o $(OBJDIR)/util.o

PROGRAMS := $(BINDIR)/hello.cgi $(BINDIR)/create_admin

.PHONY: all clean install

all: $(PROGRAMS)

$(OBJDIR):
	mkdir -p $(OBJDIR)

$(BINDIR):
	mkdir -p $(BINDIR)

$(OBJDIR)/db.o: src/db.c include/db.h | $(OBJDIR)
	$(CC) $(CFLAGS) -c src/db.c -o $@

$(OBJDIR)/util.o: src/util.c include/util.h | $(OBJDIR)
	$(CC) $(CFLAGS) -c src/util.c -o $@

$(BINDIR)/hello.cgi: src/hello.c $(COMMON_OBJ) | $(BINDIR)
	$(CC) $(CFLAGS) src/hello.c $(COMMON_OBJ) -o $@ $(LDLIBS)

$(BINDIR)/create_admin: src/create_admin.c $(COMMON_OBJ) | $(BINDIR)
	$(CC) $(CFLAGS) src/create_admin.c $(COMMON_OBJ) -o $@ $(LDLIBS)

install: all
	install -d /usr/lib/cgi-bin
	install -m 0755 $(BINDIR)/hello.cgi /usr/lib/cgi-bin/hello.cgi
	install -d /var/www/html
	cp -a web/. /var/www/html/

clean:
	rm -rf $(OBJDIR) $(BINDIR)
