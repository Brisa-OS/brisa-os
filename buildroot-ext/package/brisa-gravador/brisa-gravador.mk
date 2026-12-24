################################################################################
# brisa-gravador — Brisa Gravador de voz (C6, docs/28): microfone → OGG Vorbis 16 kHz mono em /root/Gravacoes;
# ouvir/pausar, renomear, apagar. 0.1 21/12/2026. gravador-teste: teste automático (/tmp/gravador-teste.txt). App da loja.
################################################################################
BRISA_GRAVADOR_VERSION = 0.2
BRISA_GRAVADOR_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-gravador/src
BRISA_GRAVADOR_SITE_METHOD = local
BRISA_GRAVADOR_LICENSE = GPL-3.0+
BRISA_GRAVADOR_DEPENDENCIES = xlib_libX11 xlib_libXtst xlib_libXi cairo alsa-lib libvorbis libogg host-pkgconf
define BRISA_GRAVADOR_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/gravador $(@D)/gravador.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11 alsa vorbisenc vorbisfile vorbis ogg) -lm $(TARGET_LDFLAGS)
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-unused-function -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/gravador-teste $(@D)/gravador-teste.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo x11 xtst xi) -lm $(TARGET_LDFLAGS)
endef
define BRISA_GRAVADOR_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/gravador $(TARGET_DIR)/usr/bin/gravador
	$(INSTALL) -D -m 0755 $(@D)/gravador-teste $(TARGET_DIR)/usr/bin/gravador-teste
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-gravador/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/gravador.txt || exit 1; \
	done
endef
$(eval $(generic-package))
