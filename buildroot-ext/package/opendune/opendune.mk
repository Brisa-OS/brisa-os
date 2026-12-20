################################################################################
# opendune — motor livre do Dune II (Westwood, 1992) (19/12/2026). Os dados do jogo original NÃO vêm aqui:
# o lançador (receita "opendune", jogo-dune2) procura em /mnt/cartao/Jogos/Dune2 e no Início.
# Sem música (o Dune II toca MIDI/MT-32: precisaria do FluidSynth + banco de sons, pesado no A13);
# efeitos e vozes pelo SDL2. Tela 320x200 escalada pelo SDL na tela inteira (patch 0001).
################################################################################
OPENDUNE_VERSION = 5b3905d59e80c85ef0e0e6d8123b9934b0da29ac
OPENDUNE_SITE = $(call github,OpenDUNE,OpenDUNE,$(OPENDUNE_VERSION))
OPENDUNE_LICENSE = GPL-2.0
OPENDUNE_LICENSE_FILES = COPYING
# sdl2_image: o configure acha pelo pkg-config e liga sozinho (ícone da janela); declarado para a loja levar
OPENDUNE_DEPENDENCIES = sdl2 sdl2_image cairo xlib_libX11

# configure próprio (estilo OpenTTD), não autotools
define OPENDUNE_CONFIGURE_CMDS
	cd $(@D) && $(TARGET_MAKE_ENV) CFLAGS="$(TARGET_CFLAGS)" LDFLAGS="$(TARGET_LDFLAGS)" ./configure \
		--os=UNIX --cc-host="$(TARGET_CC)" --cc-build="$(HOSTCC_NOCCACHE)" \
		--with-sdl2="$(STAGING_DIR)/usr/bin/sdl2-config" --without-sdl \
		--without-asound --without-pulse --without-oss --without-munt --without-fluid --without-kai \
		--without-makedepend --without-ccache --without-distcc --disable-assert
endef

define OPENDUNE_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D)
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum \
		-o $(@D)/dune2-dados $(BR2_EXTERNAL_AINOL_PATH)/package/opendune/src/dune2-dados.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
endef

define OPENDUNE_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/bin/opendune $(TARGET_DIR)/usr/bin/opendune
	$(INSTALL) -D -m 0755 $(@D)/dune2-dados $(TARGET_DIR)/usr/bin/dune2-dados
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/opendune/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/dune2.txt || exit 1; \
	done
endef

$(eval $(generic-package))
