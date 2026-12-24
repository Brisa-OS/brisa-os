################################################################################
# brisa-notas — Brisa Notas (C1, docs/28): notas rápidas em .txt (/root/Notas), busca, lixeira, salva sozinho.
# 0.1 21/12/2026. notas-teste: teste automático no tablet (uinput/XTest; relatório /tmp/notas-teste.txt). App da loja.
################################################################################
BRISA_NOTAS_VERSION = 0.1
BRISA_NOTAS_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-notas/src
BRISA_NOTAS_SITE_METHOD = local
BRISA_NOTAS_LICENSE = GPL-3.0+
BRISA_NOTAS_DEPENDENCIES = xlib_libX11 xlib_libXtst xlib_libXi cairo host-pkgconf
define BRISA_NOTAS_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/notas $(@D)/notas.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/notas-teste $(@D)/notas-teste.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo x11 xtst xi) -lm $(TARGET_LDFLAGS)
endef
define BRISA_NOTAS_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/notas $(TARGET_DIR)/usr/bin/notas
	$(INSTALL) -D -m 0755 $(@D)/notas-teste $(TARGET_DIR)/usr/bin/notas-teste
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-notas/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/notas.txt || exit 1; \
	done
endef
$(eval $(generic-package))
