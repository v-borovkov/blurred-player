VERSION ?= 0.1.0
CC ?= gcc
PKG_CONFIG ?= pkg-config

PREFIX ?= /usr/local
BINDIR ?= $(PREFIX)/bin
DATADIR ?= $(PREFIX)/share/blurred_player
APPDIR ?= $(PREFIX)/share/applications
ICONDIR ?= $(PREFIX)/share/icons/hicolor/scalable/apps

CFLAGS ?= -O2 -g
WARN_FLAGS := -std=c17 -Wall -Wextra -Wpedantic
GTK_CFLAGS := $(shell $(PKG_CONFIG) --cflags gtk4 gio-2.0 gmodule-2.0)
GTK_LIBS := $(shell $(PKG_CONFIG) --libs gtk4 gio-2.0 gmodule-2.0) -lm

ALL_CFLAGS := $(CFLAGS) $(WARN_FLAGS) $(GTK_CFLAGS) -DDATADIR=\"$(DATADIR)\"

TARGET := blurred_player
TEST_TARGET := test_player

LIB_SRCS := src/blurred_theme.c \
            src/player_ui.c \
            src/player_squircle.c \
            src/player_files.c

APP_SRCS := src/main.c $(LIB_SRCS)
TEST_SRCS := tests/test_main.c $(LIB_SRCS)

.PHONY: all sanitize test install uninstall clean

all: $(TARGET)

$(TARGET): $(APP_SRCS) src/player.h src/blurred_theme.h
	$(CC) $(ALL_CFLAGS) $(LDFLAGS) -o $@ $(APP_SRCS) $(GTK_LIBS)

sanitize:
	$(MAKE) clean
	$(MAKE) CFLAGS="-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer" LDFLAGS="-fsanitize=address,undefined" $(TARGET) $(TEST_TARGET)

$(TEST_TARGET): $(TEST_SRCS) src/player.h src/blurred_theme.h
	$(CC) $(ALL_CFLAGS) $(LDFLAGS) -o $@ $(TEST_SRCS) $(GTK_LIBS)

test: $(TEST_TARGET)
	LSAN_OPTIONS=suppressions=tests/lsan.supp G_SLICE=always-malloc xvfb-run -a ./$(TEST_TARGET)

install: $(TARGET)
	install -Dm755 $(TARGET) $(DESTDIR)$(BINDIR)/$(TARGET)
	install -Dm644 src/player.css $(DESTDIR)$(DATADIR)/player.css
	install -Dm644 blurred_player.desktop $(DESTDIR)$(APPDIR)/blurred_player.desktop
	install -Dm644 blurred_player.svg $(DESTDIR)$(ICONDIR)/blurred_player.svg

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/$(TARGET)
	rm -rf $(DESTDIR)$(DATADIR)
	rm -f $(DESTDIR)$(APPDIR)/blurred_player.desktop
	rm -f $(DESTDIR)$(ICONDIR)/blurred_player.svg

clean:
	rm -f $(TARGET) $(TEST_TARGET)
