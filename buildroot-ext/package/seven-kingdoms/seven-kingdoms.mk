################################################################################
# seven-kingdoms — Seven Kingdoms: Ancient Adversaries (Enlight, 1997), código e dados livres (GPL-2.0,
# liberados pela Enlight em 2009; projeto 7kfans). O jogo inteiro (campanhas, tutorial, enciclopédia) vem no
# pacote: não precisa de arquivos do Alan. Sem multijogador (enet/curl; no ARM o configure já desliga).
# Toque: patch 0001 (segurar = botão direito, SK_TOQUE=1 pelo lançador jogo-7kaa).
################################################################################
SEVEN_KINGDOMS_VERSION = 2.15.5
SEVEN_KINGDOMS_SOURCE = 7kaa-$(SEVEN_KINGDOMS_VERSION).tar.xz
SEVEN_KINGDOMS_SITE = https://github.com/the3dfxdude/7kaa/releases/download/v$(SEVEN_KINGDOMS_VERSION)
SEVEN_KINGDOMS_LICENSE = GPL-2.0
SEVEN_KINGDOMS_LICENSE_FILES = COPYING
SEVEN_KINGDOMS_DEPENDENCIES = sdl2 openal host-pkgconf host-localedef
SEVEN_KINGDOMS_CONF_ENV = SDL2_CONFIG="$(STAGING_DIR)/usr/bin/sdl2-config"
# tradução em português do Brasil (pt_BR.gmo pronto no tarball; gettext/iconv do glibc, sem libintl à parte).
# O Buildroot passa --disable-nls (BR2_SYSTEM_ENABLE_NLS desligado): o --enable-nls abaixo vem depois e vale.
SEVEN_KINGDOMS_CONF_OPTS = --disable-multiplayer --disable-enet --disable-curl --enable-nls \
	--with-sdl-prefix="$(STAGING_DIR)/usr" --with-sdl-exec-prefix="$(STAGING_DIR)/usr"

# locales próprios (LOCPATH do lançador): a imagem só tem C.UTF-8 no locale-archive, e o gettext do glibc ignora o
# LANGUAGE com C/C.UTF-8. Gera C.UTF-8 (inteiro) e só o LC_MESSAGES do pt_BR.UTF-8 (~0,4 MB), com o localedef
# do próprio glibc da imagem (host-localedef).
SEVEN_KINGDOMS_LOC = $(@D)/brisa-loc/usr/lib/locale
define SEVEN_KINGDOMS_LOCALES
	mkdir -p $(SEVEN_KINGDOMS_LOC) $(TARGET_DIR)/usr/share/7kaa/locales/pt_BR.utf8
	for l in C.UTF-8 pt_BR.UTF-8; do \
		I18NPATH=$(STAGING_DIR)/usr/share/i18n:/usr/share/i18n $(HOST_DIR)/bin/localedef --prefix=$(@D)/brisa-loc \
			--$(call LOWERCASE,$(BR2_ENDIAN))-endian --no-archive -i $${l%%.*} -f UTF-8 $$l || exit 1; \
	done
	cp -a $(SEVEN_KINGDOMS_LOC)/C.utf8 $(TARGET_DIR)/usr/share/7kaa/locales/
	cp -a $(SEVEN_KINGDOMS_LOC)/pt_BR.utf8/LC_MESSAGES $(SEVEN_KINGDOMS_LOC)/pt_BR.utf8/LC_IDENTIFICATION \
		$(TARGET_DIR)/usr/share/7kaa/locales/pt_BR.utf8/
endef
SEVEN_KINGDOMS_POST_INSTALL_TARGET_HOOKS += SEVEN_KINGDOMS_LOCALES

# o manual/README e os ícones de desktop do jogo ficam fora (a loja cria o atalho dela)
# traduções: o "locale purge" da imagem (só C/en_US) apaga /usr/share/locale/pt_BR no fim do build; ficam dentro
# da pasta do jogo e o lançador aponta com SKLOCALE.
define SEVEN_KINGDOMS_TIRA_EXTRAS
	mkdir -p $(TARGET_DIR)/usr/share/7kaa/locale
	for m in $(TARGET_DIR)/usr/share/locale/*/LC_MESSAGES/7kaa.mo; do \
		[ -f "$$m" ] || continue; l=$$(basename $$(dirname $$(dirname $$m))); \
		$(INSTALL) -D -m 0644 $$m $(TARGET_DIR)/usr/share/7kaa/locale/$$l/LC_MESSAGES/7kaa.mo && rm -f $$m; \
	done
	rm -rf $(TARGET_DIR)/usr/share/doc/7kaa $(TARGET_DIR)/usr/share/applications/7kaa.desktop \
		$(TARGET_DIR)/usr/share/icons/hicolor/*/apps/7kaa.* $(TARGET_DIR)/usr/share/metainfo/*7kaa*
endef
SEVEN_KINGDOMS_POST_INSTALL_TARGET_HOOKS += SEVEN_KINGDOMS_TIRA_EXTRAS

$(eval $(autotools-package))
