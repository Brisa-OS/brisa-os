################################################################################
# freeciv — estratégia por turnos estilo Civilization (19/12/2026), dados livres (vêm no pacote).
# Só o cliente SDL2 (toque = mouse, interface própria, sem GTK/Qt) e o servidor local (o cliente o inicia
# sozinho em "Começar novo jogo"). Lua 5.4 e tolua embutidos (o tolua precisa rodar no notebook para gerar
# os bindings: compilado aqui com o compilador do host). Sem ICU (patch 0001), sem readline, sem
# ferramentas (ruledit/manual/ruleup), sem modpack installer.
################################################################################
FREECIV_VERSION = 3.2.7
FREECIV_SOURCE = freeciv-$(FREECIV_VERSION).tar.xz
FREECIV_SITE = https://files.freeciv.org/stable
FREECIV_LICENSE = GPL-2.0+
FREECIV_LICENSE_FILES = COPYING
FREECIV_DEPENDENCIES = sdl2 sdl2_image sdl2_ttf sdl2_mixer freetype zlib libcurl sqlite host-pkgconf
# bibliotecas que o meson acha sozinho se estiverem no staging: declaradas para o build ser previsível
# (armadilha da dependência implícita, CLAUDE.md)
ifeq ($(BR2_PACKAGE_BZIP2),y)
FREECIV_DEPENDENCIES += bzip2
endif
ifeq ($(BR2_PACKAGE_XZ),y)
FREECIV_DEPENDENCIES += xz
endif
ifeq ($(BR2_PACKAGE_ZSTD),y)
FREECIV_DEPENDENCIES += zstd
endif

FREECIV_LUA54 = $(@D)/dependencies/lua-5.4/src
FREECIV_TOLUA = $(@D)/dependencies/tolua-5.2
define FREECIV_TOLUA_HOST
	mkdir -p $(@D)/host-tolua
	$(HOSTCC) -O2 -w -DLUA_USE_POSIX -I$(FREECIV_LUA54) -I$(FREECIV_TOLUA)/include \
		-o $(@D)/host-tolua/tolua $(FREECIV_TOLUA)/src/bin/tolua.c $(FREECIV_TOLUA)/src/bin/toluabind.c \
		$(FREECIV_TOLUA)/src/lib/*.c \
		$$(ls $(FREECIV_LUA54)/*.c | grep -v -e '/lua\.c$$' -e '/luac\.c$$' -e '/onelua\.c$$') -lm
endef
FREECIV_PRE_CONFIGURE_HOOKS += FREECIV_TOLUA_HOST
FREECIV_CONF_ENV = PATH=$(@D)/host-tolua:$(BR_PATH)

# traduções fora de /usr/share/locale (o BR2_ENABLE_LOCALE_PURGE apagaria o pt_BR): localeprefix
# 20/12: no tablet tudo roda como root, e o freeciv recusa ("Erro fatal: você está tentando me executar como
# superusuário!"); ALWAYS_ROOT é o que o próprio freeciv usa no Windows/Haiku (teste automatizado: jogos-teste)
FREECIV_CFLAGS = $(TARGET_CFLAGS) -DALWAYS_ROOT
FREECIV_CONF_OPTS = -Dclients=sdl2 -Dfcmp=[] -Dtools=[] -Dserver=enabled -Daudio=sdl2 \
	-Dnls=true -Dlocaleprefix=/usr/share/freeciv -Dreadline=false -Dmwand=false -Dsyslua=false \
	-Djson-protocol=false -Dsvgflags=false -Dgitrev=false -Dappimage=false

# leve: só as regras clássicas (classic, civ2civ3 = padrão) e os conjuntos de peças mais usados
# (amplio2 isométrico = padrão, trident visto de cima); fora cenários, ícones de desktop e manuais e as
# fontes chinesa/japonesa/coreana do tema (25 MB; o tablet usa pt/en com a DejaVu)
FREECIV_SEM_EXTRAS = \
	usr/share/freeciv/alien usr/share/freeciv/civ1 usr/share/freeciv/civ2 usr/share/freeciv/sandbox \
	usr/share/freeciv/multiplayer usr/share/freeciv/webperimental usr/share/freeciv/goldkeep \
	usr/share/freeciv/scenarios usr/share/freeciv/cimpletoon usr/share/freeciv/hexemplio \
	usr/share/freeciv/isophex usr/share/freeciv/isotrident usr/share/freeciv/alio usr/share/freeciv/hex2t \
	usr/share/freeciv/toonhex usr/share/freeciv/stub \
	usr/share/freeciv/cimpletoon.tilespec usr/share/freeciv/hexemplio.tilespec usr/share/freeciv/isophex.tilespec \
	usr/share/freeciv/isotrident.tilespec usr/share/freeciv/alio.tilespec usr/share/freeciv/hex2t.tilespec \
	usr/share/freeciv/toonhex.tilespec \
	usr/share/freeciv/alien.ruleset usr/share/freeciv/civ1.ruleset usr/share/freeciv/civ2.ruleset \
	usr/share/freeciv/sandbox.ruleset usr/share/freeciv/multiplayer.ruleset usr/share/freeciv/goldkeep.ruleset \
	usr/share/freeciv/webperimental.ruleset usr/share/freeciv/stub.ruleset \
	usr/share/freeciv/alien.modpack usr/share/freeciv/civ1.modpack usr/share/freeciv/civ2.modpack \
	usr/share/freeciv/sandbox.modpack usr/share/freeciv/multiplayer.modpack usr/share/freeciv/ruledit \
	usr/share/freeciv/themes/gui-sdl2/human/fireflysung.ttf usr/share/freeciv/themes/gui-sdl2/human/COPYING.fireflysung \
	usr/share/freeciv/themes/gui-sdl2/human/sazanami-gothic.ttf usr/share/freeciv/themes/gui-sdl2/human/COPYING.sazanami \
	usr/share/freeciv/themes/gui-sdl2/human/UnDotum.ttf usr/share/freeciv/themes/gui-sdl2/human/COPYING.UnDotum \
	usr/share/applications/org.freeciv.* usr/share/metainfo/org.freeciv.* \
	usr/share/icons/hicolor/*/apps/freeciv-* usr/share/pixmaps/freeciv-* \
	usr/share/man/man6/freeciv-* usr/share/doc/freeciv
# o meson instala os .mo em /usr/share/locale (o LOCALE_PURGE apaga o pt_BR), mas o binário procura em
# LOCALEDIR = /usr/share/freeciv/share/locale: move só o português (core + nations) e descarta o resto
FREECIV_IDIOMAS = pt_BR pt
define FREECIV_TIRA_EXTRAS
	cd $(TARGET_DIR) && rm -rf $(FREECIV_SEM_EXTRAS)
	for l in $(FREECIV_IDIOMAS); do \
		for d in freeciv-core freeciv-nations; do \
			if [ -f $(TARGET_DIR)/usr/share/locale/$$l/LC_MESSAGES/$$d.mo ]; then \
				$(INSTALL) -D -m 0644 $(TARGET_DIR)/usr/share/locale/$$l/LC_MESSAGES/$$d.mo \
					$(TARGET_DIR)/usr/share/freeciv/share/locale/$$l/LC_MESSAGES/$$d.mo || exit 1; \
			fi; \
		done; \
	done
	cd $(TARGET_DIR)/usr/share/locale && rm -f */LC_MESSAGES/freeciv-core.mo \
		*/LC_MESSAGES/freeciv-nations.mo */LC_MESSAGES/freeciv-ruledit.mo
endef
FREECIV_POST_INSTALL_TARGET_HOOKS += FREECIV_TIRA_EXTRAS

$(eval $(meson-package))
