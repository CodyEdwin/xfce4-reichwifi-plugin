CC ?= cc
AR ?= ar
PKG_CONFIG ?= pkg-config
PREFIX ?= /usr
LIBDIR ?= $(PREFIX)/lib
BINDIR ?= $(PREFIX)/bin
DATADIR ?= $(PREFIX)/share
ICONDIR ?= $(DATADIR)/icons/hicolor/scalable/apps
APPSDIR ?= $(DATADIR)/applications
PANEL_PLUGIN_DIR ?= $(LIBDIR)/xfce4/panel/plugins
PANEL_DESKTOP_DIR ?= $(DATADIR)/xfce4/panel/plugins
DOCDIR ?= $(DATADIR)/doc/reichwifi
DESTDIR ?=

VERSION := $(shell cat VERSION)
CORE_PKGS := gtk+-3.0 libnm
PANEL_PKGS := libxfce4panel-2.0
CORE_CFLAGS := $(shell $(PKG_CONFIG) --cflags $(CORE_PKGS))
CORE_LIBS := $(shell $(PKG_CONFIG) --libs $(CORE_PKGS))
PANEL_CFLAGS := $(shell $(PKG_CONFIG) --cflags $(PANEL_PKGS))
PANEL_LIBS := $(shell $(PKG_CONFIG) --libs $(PANEL_PKGS))

CPPFLAGS += -D_GNU_SOURCE -DRW_VERSION=\"$(VERSION)\"
CFLAGS ?= -O2 -g
WARNINGS := -Wall -Wextra -Werror -Wpedantic -Wshadow -Wstrict-prototypes \
	-Wmissing-prototypes -Wold-style-definition -Wpointer-arith -Wcast-align \
	-Wwrite-strings -Wformat=2 -Wundef -Wvla -Wno-unused-parameter
ALL_CFLAGS := -std=c11 -fPIC $(CFLAGS) $(WARNINGS) $(CPPFLAGS) $(CORE_CFLAGS)
# libxfce4panel's registration macros are GNU-variadic and not -Wpedantic clean.
PLUGIN_CFLAGS := -std=c11 -fPIC $(CFLAGS) $(filter-out -Wpedantic,$(WARNINGS)) \
	$(CPPFLAGS) $(CORE_CFLAGS) $(PANEL_CFLAGS)

CORE_SRCS := \
	src/wifi-model.c \
	src/wifi-security.c \
	src/wifi-connection.c \
	src/wifi-errors.c \
	src/wifi-snapshot.c \
	src/wifi-backend.c \
	src/wifi-theme.c \
	src/wifi-widgets.c \
	src/wifi-prompt.c \
	src/wifi-networks-view.c \
	src/wifi-profiles-view.c \
	src/wifi-browser.c
CORE_OBJS := $(patsubst src/%.c,build/core/%.o,$(CORE_SRCS))
CORE_LIB := build/libreichwifi-core.a

BROWSER_OBJ := build/app/reichwifi-app.o
PLUGIN_OBJ := build/plugin/wifi-plugin.o
TEST_SRCS := tests/test-model.c src/wifi-model.c src/wifi-security.c
TEST_BIN := build/test-model
TEST_ASAN_BIN := build/test-model-asan
TEST_CONNECTION_SRCS := tests/test-connection.c src/wifi-connection.c \
	src/wifi-model.c src/wifi-security.c
TEST_CONNECTION_BIN := build/test-connection
TEST_CONNECTION_ASAN_BIN := build/test-connection-asan
TEST_ERRORS_SRCS := tests/test-errors.c src/wifi-errors.c
TEST_ERRORS_BIN := build/test-errors
TEST_ERRORS_ASAN_BIN := build/test-errors-asan

ICONS := $(wildcard assets/icons/*.svg)

.PHONY: all clean test test-asan install uninstall dist

all: libreichwifi.so reichwifi-browser

build/core/%.o: src/%.c
	@mkdir -p $(@D)
	$(CC) $(ALL_CFLAGS) -c $< -o $@

build/app/%.o: src/%.c
	@mkdir -p $(@D)
	$(CC) $(ALL_CFLAGS) -c $< -o $@

build/plugin/%.o: src/%.c
	@mkdir -p $(@D)
	$(CC) $(PLUGIN_CFLAGS) -c $< -o $@

$(CORE_LIB): $(CORE_OBJS)
	@mkdir -p $(@D)
	$(AR) rcs $@ $^

libreichwifi.so: $(PLUGIN_OBJ) $(CORE_LIB)
	$(CC) $(LDFLAGS) -shared -o $@ $(PLUGIN_OBJ) $(CORE_LIB) $(PANEL_LIBS) $(CORE_LIBS) -lm

reichwifi-browser: $(BROWSER_OBJ) $(CORE_LIB)
	$(CC) $(LDFLAGS) -o $@ $(BROWSER_OBJ) $(CORE_LIB) $(CORE_LIBS) -lm

$(TEST_BIN): $(TEST_SRCS) src/wifi-model.h src/wifi-security.h
	@mkdir -p $(@D)
	$(CC) -std=c11 -fPIC $(CFLAGS) $(WARNINGS) $(CPPFLAGS) -Isrc $(CORE_CFLAGS) $(TEST_SRCS) -o $@ $(CORE_LIBS)

$(TEST_ASAN_BIN): $(TEST_SRCS) src/wifi-model.h src/wifi-security.h
	@mkdir -p $(@D)
	$(CC) -std=c11 -fPIC -O1 -g $(WARNINGS) $(CPPFLAGS) -Isrc $(CORE_CFLAGS) \
		-fsanitize=address,undefined -fno-omit-frame-pointer $(TEST_SRCS) -o $@ $(CORE_LIBS)

$(TEST_CONNECTION_BIN): $(TEST_CONNECTION_SRCS) src/wifi-connection.h src/wifi-model.h src/wifi-security.h
	@mkdir -p $(@D)
	$(CC) -std=c11 -fPIC $(CFLAGS) $(WARNINGS) $(CPPFLAGS) -Isrc $(CORE_CFLAGS) $(TEST_CONNECTION_SRCS) -o $@ $(CORE_LIBS)

$(TEST_CONNECTION_ASAN_BIN): $(TEST_CONNECTION_SRCS) src/wifi-connection.h src/wifi-model.h src/wifi-security.h
	@mkdir -p $(@D)
	$(CC) -std=c11 -fPIC -O1 -g $(WARNINGS) $(CPPFLAGS) -Isrc $(CORE_CFLAGS) \
		-fsanitize=address,undefined -fno-omit-frame-pointer $(TEST_CONNECTION_SRCS) -o $@ $(CORE_LIBS)

$(TEST_ERRORS_BIN): $(TEST_ERRORS_SRCS) src/wifi-errors.h
	@mkdir -p $(@D)
	$(CC) -std=c11 -fPIC $(CFLAGS) $(WARNINGS) $(CPPFLAGS) -Isrc $(CORE_CFLAGS) $(TEST_ERRORS_SRCS) -o $@ $(CORE_LIBS)

$(TEST_ERRORS_ASAN_BIN): $(TEST_ERRORS_SRCS) src/wifi-errors.h
	@mkdir -p $(@D)
	$(CC) -std=c11 -fPIC -O1 -g $(WARNINGS) $(CPPFLAGS) -Isrc $(CORE_CFLAGS) \
		-fsanitize=address,undefined -fno-omit-frame-pointer $(TEST_ERRORS_SRCS) -o $@ $(CORE_LIBS)

test: $(TEST_BIN) $(TEST_CONNECTION_BIN) $(TEST_ERRORS_BIN)
	./$(TEST_BIN)
	./$(TEST_CONNECTION_BIN)
	./$(TEST_ERRORS_BIN)

test-asan: $(TEST_ASAN_BIN) $(TEST_CONNECTION_ASAN_BIN) $(TEST_ERRORS_ASAN_BIN)
	ASAN_OPTIONS=detect_leaks=1 ./$(TEST_ASAN_BIN)
	ASAN_OPTIONS=detect_leaks=1 ./$(TEST_CONNECTION_ASAN_BIN)
	ASAN_OPTIONS=detect_leaks=1 ./$(TEST_ERRORS_ASAN_BIN)

install: all
	install -d $(DESTDIR)$(PANEL_PLUGIN_DIR) $(DESTDIR)$(PANEL_DESKTOP_DIR) \
		$(DESTDIR)$(BINDIR) $(DESTDIR)$(APPSDIR) $(DESTDIR)$(ICONDIR) $(DESTDIR)$(DOCDIR)
	install -m 755 libreichwifi.so $(DESTDIR)$(PANEL_PLUGIN_DIR)/libreichwifi.so
	install -m 644 assets/reichwifi-plugin.desktop $(DESTDIR)$(PANEL_DESKTOP_DIR)/reichwifi.desktop
	install -m 755 reichwifi-browser $(DESTDIR)$(BINDIR)/reichwifi-browser
	install -m 644 assets/reichwifi.desktop $(DESTDIR)$(APPSDIR)/reichwifi.desktop
	install -m 644 $(ICONS) $(DESTDIR)$(ICONDIR)/
	install -m 644 README.md CHANGELOG.md LICENSE $(DESTDIR)$(DOCDIR)/
	-gtk-update-icon-cache -f -q $(DESTDIR)$(DATADIR)/icons/hicolor
	-update-desktop-database -q $(DESTDIR)$(APPSDIR)

uninstall:
	rm -f $(DESTDIR)$(PANEL_PLUGIN_DIR)/libreichwifi.so
	rm -f $(DESTDIR)$(PANEL_DESKTOP_DIR)/reichwifi.desktop
	rm -f $(DESTDIR)$(BINDIR)/reichwifi-browser
	rm -f $(DESTDIR)$(APPSDIR)/reichwifi.desktop
	rm -f $(addprefix $(DESTDIR)$(ICONDIR)/,$(notdir $(ICONS)))
	-rmdir $(DESTDIR)$(DOCDIR)
	-gtk-update-icon-cache -f -q $(DESTDIR)$(DATADIR)/icons/hicolor
	-update-desktop-database -q $(DESTDIR)$(APPSDIR)

dist:
	./scripts/package.sh

clean:
	rm -rf build libreichwifi.so reichwifi-browser
