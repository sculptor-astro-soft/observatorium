# Sculptor Observatorium — la suite de escritorio de Sculptor Astro Soft (GPL v3).
#
#   ./install.sh          baja, compila, prueba e instala todas las apps (ver ./install.sh --help)
#   make install          lo mismo, con PREFIX=...
#   make uninstall        desinstala las apps y los datos comunes (pregunta; ver ./uninstall.sh --help)
#   make dist             tarball con las fuentes de todas las apps, para instalar sin red
#   make install-data     solo los datos comunes: fuentes, ícono y el menú «Sculptor Observatorium»
#   make check            prueba el repo de la suite (apps.txt, install.sh, el menú)
#   make deb              paquetes Debian sculptor-<app> y el metapaquete sculptor-observatorium
#
# GNU make (gmake en los BSD), sin install -D.

VERSION  := $(shell cat VERSION)
PREFIX   ?= /usr/local
MENUDIR  ?= /etc/xdg/menus/applications-merged
DESTDIR  ?=
SHARE     = $(DESTDIR)$(PREFIX)/share
DATADIR   = $(SHARE)/sculptor-astro-soft
# las líneas de apps.txt que no empiezan con # (\043): sin escribir # en el Makefile, que lo tomaría como comentario
APPS     := $(shell awk 'NF >= 3 && substr($$1, 1, 1) != "\043" { print $$1 }' apps.txt)
DISTNAME  = sculptor-observatorium-$(VERSION)
ICON_SIZES = 16 22 24 32 48 64 128 256

# lo que es de la suite (lo demás de make dist son las fuentes de las apps)
SUITE_FILES = README.md LICENSE VERSION apps.txt install.sh uninstall.sh Makefile .gitignore \
              data tools packaging tests app

.PHONY: help install uninstall install-data uninstall-data fetch dist check deb icon clean

help:
	@sed -n '3,11p' Makefile | sed 's/^# \{0,1\}//'

install:
	./install.sh --prefix=$(PREFIX) $(if $(DESTDIR),--destdir=$(DESTDIR)) --menudir=$(MENUDIR) $(APPS_ONLY)

uninstall:
	./uninstall.sh --prefix=$(PREFIX) --menudir=$(MENUDIR) $(APPS_ONLY)

# Los datos que comparten todas las apps.  No dependen de cuáles estén instaladas: el menú nombra
# a todas las de apps.txt y muestra las que encuentre.
install-data:
	mkdir -p $(DATADIR)/fonts $(DATADIR)/icons $(SHARE)/desktop-directories $(DESTDIR)$(MENUDIR)
	install -m 644 data/fonts/* $(DATADIR)/fonts/
	install -m 644 data/icons/* $(DATADIR)/icons/
	for s in $(ICON_SIZES); do mkdir -p $(SHARE)/icons/hicolor/$${s}x$${s}/apps; \
	  install -m 644 data/icons/sculptor-astro-soft-$$s.png \
	    $(SHARE)/icons/hicolor/$${s}x$${s}/apps/sculptor-astro-soft.png; done
	mkdir -p $(SHARE)/icons/hicolor/scalable/apps
	install -m 644 data/icons/sculptor-astro-soft.svg $(SHARE)/icons/hicolor/scalable/apps/
	install -m 644 data/sculptor-astro-soft.directory $(SHARE)/desktop-directories/
	sh tools/menu.sh apps.txt > $(DESTDIR)$(MENUDIR)/sculptor-astro-soft.menu
	chmod 644 $(DESTDIR)$(MENUDIR)/sculptor-astro-soft.menu

uninstall-data:
	rm -rf $(DATADIR)
	rm -f $(SHARE)/desktop-directories/sculptor-astro-soft.directory
	rm -f $(DESTDIR)$(MENUDIR)/sculptor-astro-soft.menu
	for s in $(ICON_SIZES); do rm -f $(SHARE)/icons/hicolor/$${s}x$${s}/apps/sculptor-astro-soft.png; done
	rm -f $(SHARE)/icons/hicolor/scalable/apps/sculptor-astro-soft.svg

fetch:
	./install.sh --fetch

# El tarball lleva la suite y, en src/<app>, cada app en la ref de apps.txt (sin .git, con
# src/<app>/.observatorium-ref), así install.sh la usa sin red.
dist: fetch
	rm -rf build/$(DISTNAME) && mkdir -p build/$(DISTNAME)/src
	tar cf - $(SUITE_FILES) | (cd build/$(DISTNAME) && tar xf -)
	@$(MAKE) -s -C build/$(DISTNAME)/app clean >/dev/null; rm -f build/$(DISTNAME)/app/.observatorium-prefix
	@for a in $(APPS); do \
	  ref=$$(awk -v a=$$a '$$1 == a { print $$3; exit }' apps.txt); \
	  [ $$ref != app ] || continue; \
	  if [ -d src/$$a/.git ]; then \
	    git -C src/$$a archive --prefix=$$a/ $$ref | (cd build/$(DISTNAME)/src && tar xf -) || exit 1; \
	  else \
	    cp -R src/$$a build/$(DISTNAME)/src/ || exit 1; \
	    $(MAKE) -s -C build/$(DISTNAME)/src/$$a clean >/dev/null 2>&1; \
	    rm -f build/$(DISTNAME)/src/$$a/.observatorium-prefix; \
	  fi; \
	  echo $$ref > build/$(DISTNAME)/src/$$a/.observatorium-ref; \
	  echo "  $$a $$ref"; \
	done
	mkdir -p dist
	cd build && tar cf - $(DISTNAME) | gzip -9 > ../dist/$(DISTNAME).tar.gz
	rm -rf build/$(DISTNAME)
	@echo "dist/$(DISTNAME).tar.gz"

check:
	sh tests/test_suite.sh

deb:
	sh packaging/debian/build-debs.sh $(APPS_ONLY)

# Redibuja el ícono de la constelación de Sculptor (necesita rsvg-convert)
icon:
	python3 tools/sculptor_icon.py data/icons
	rm -f data/icons/app_icon_img.h

clean:
	rm -rf build dist
