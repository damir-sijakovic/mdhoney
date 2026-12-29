# mdhoney build. Usage: make -j$(nproc) | make check | make install [PREFIX=dir] [DESTDIR=dir] | make clean

BUILD  ?= build
# Install for the current user, or system-wide when run as root (sudo make install).
ifeq ($(shell id -u),0)
PREFIX ?= /usr/local
else
PREFIX ?= $(HOME)/.local
endif
BINDIR ?= $(PREFIX)/bin
DATADIR ?= $(PREFIX)/share
MANDIR  ?= $(DATADIR)/man

VERSION  := $(shell cat VERSION)
MAN_FILE := $(DESTDIR)$(MANDIR)/man1/mdhoney.1

DESKTOP_FILE := $(DESTDIR)$(DATADIR)/applications/mdhoney.desktop
METAINFO     := io.github.damir_sijakovic.mdhoney.metainfo.xml
META_FILE    := $(DESTDIR)$(DATADIR)/metainfo/$(METAINFO)
ICON_THEME   := $(DESTDIR)$(DATADIR)/icons/hicolor
ICON_FILE    := $(ICON_THEME)/scalable/apps/mdhoney.svg

# Refresh the desktop's caches, where they are in use. Skipped for staged (DESTDIR) installs.
define refresh_caches
	@if [ -z "$(DESTDIR)" ]; then \
		update-desktop-database -q "$(DATADIR)/applications" 2>/dev/null || true; \
		if [ -f "$(ICON_THEME)/icon-theme.cache" ]; then \
			gtk-update-icon-cache -qtf "$(ICON_THEME)" 2>/dev/null || true; \
		fi; \
	fi
endef

CFLAGS   ?= -O3 -DNDEBUG
CXXFLAGS ?= -O3 -DNDEBUG
PKG_CONFIG ?= pkg-config
PKGS := glfw3 glesv2 fontconfig dbus-1

LITEHTML := third_party/litehtml
GUMBO    := $(LITEHTML)/src/gumbo/src
NANOVGX  := third_party/nanovgx
MD4C     := third_party/md4c

# Where the program finds its last-resort fonts. Packages point this at their own copy.
FONT_DIR ?= $(CURDIR)/$(NANOVGX)/example

APP_SRC      := $(wildcard src/*.cpp)
LITEHTML_SRC := $(wildcard $(LITEHTML)/src/*.cpp)
GUMBO_SRC    := $(wildcard $(GUMBO)/*.c)
MD4C_SRC     := $(wildcard $(MD4C)/*.c)
NANOVGX_SRC  := $(NANOVGX)/src/nanovgx.c

SRC := $(APP_SRC) $(LITEHTML_SRC) $(GUMBO_SRC) $(MD4C_SRC) $(NANOVGX_SRC)
OBJ := $(SRC:%=$(BUILD)/obj/%.o)
BIN := $(BUILD)/mdhoney

# Cleaning needs no development packages, so only look for them when building.
ifneq ($(filter-out clean uninstall,$(or $(MAKECMDGOALS),all)),)
ifneq ($(shell $(PKG_CONFIG) --exists $(PKGS) && echo ok),ok)
$(error Missing pkg-config or one of: $(PKGS). See "Build" in README.md)
endif
PKG_CFLAGS := $(shell $(PKG_CONFIG) --cflags $(PKGS))
PKG_LIBS   := $(shell $(PKG_CONFIG) --libs $(PKGS))
endif

LITEHTML_INC := -I$(LITEHTML)/src -I$(LITEHTML)/include -I$(GUMBO)

# Flags for each component. Warnings are only on for our own code.
$(BUILD)/obj/src/%: FLAGS = -std=gnu++17 -Wall -Wextra -Isrc -I$(NANOVGX)/example \
	$(LITEHTML_INC) -I$(NANOVGX)/src -I$(MD4C) $(PKG_CFLAGS) \
	-DNANOVGX_EXAMPLE_DIR='"$(FONT_DIR)"' -DMDHONEY_VERSION='"$(VERSION)"'
$(BUILD)/obj/$(LITEHTML)/src/%: FLAGS = -std=gnu++17 -w $(LITEHTML_INC) -I$(LITEHTML)/include/litehtml
$(BUILD)/obj/$(GUMBO)/%:        FLAGS = -std=gnu99 -w -I$(GUMBO)
$(BUILD)/obj/$(NANOVGX)/%:      FLAGS = -w -I$(NANOVGX)/src
$(BUILD)/obj/$(MD4C)/%:         FLAGS = -w -I$(MD4C)

.PHONY: all check install uninstall clean
.DELETE_ON_ERROR:

all: $(BIN)

check: $(BIN)
	tests/check.sh $(BIN)

$(BUILD)/obj/src/main.cpp.o: VERSION

$(BIN): $(OBJ)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ -o $@ $(PKG_LIBS) $(LDLIBS) -lm

# -MMD -MP writes a .d file per object, so header changes trigger rebuilds.
$(BUILD)/obj/%.cpp.o: %.cpp Makefile
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(FLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/obj/%.c.o: %.c Makefile
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(FLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

install: $(BIN)
	install -Dm755 $(BIN) $(DESTDIR)$(BINDIR)/mdhoney
	install -Dm644 resources/icon.svg $(ICON_FILE)
	install -Dm644 resources/mdhoney.desktop $(DESKTOP_FILE)
	install -Dm644 resources/$(METAINFO) $(META_FILE)
	install -Dm644 resources/mdhoney.1 $(MAN_FILE)
	sed -i 's|@VERSION@|$(VERSION)|' $(MAN_FILE)
	# Full path, so the launcher works even if BINDIR is not on the desktop session's PATH.
	sed -i 's|^Exec=mdhoney|Exec=$(BINDIR)/mdhoney|' $(DESKTOP_FILE)
	$(refresh_caches)

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/mdhoney $(ICON_FILE) $(DESKTOP_FILE) $(META_FILE) $(MAN_FILE)
	$(refresh_caches)

clean:
	rm -rf $(BUILD)/obj $(BIN) $(BUILD)/deb $(BUILD)/rpm

-include $(OBJ:.o=.d)
