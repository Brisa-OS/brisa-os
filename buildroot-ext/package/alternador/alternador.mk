ALTERNADOR_VERSION = 1.3
ALTERNADOR_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/alternador/src
ALTERNADOR_SITE_METHOD = local
ALTERNADOR_LICENSE = GPL-3.0+
ALTERNADOR_DEPENDENCIES = xlib_libX11 xlib_libXtst xlib_libXi cairo
define ALTERNADOR_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/alternador $(@D)/alternador.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
	# teste automático do fechamento (22/12)
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-unused-function -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/alternador-teste $(@D)/alternador-teste.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo x11 xtst xi) -lm $(TARGET_LDFLAGS)
endef
define ALTERNADOR_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/alternador $(TARGET_DIR)/usr/bin/alternador
	$(INSTALL) -D -m 0755 $(@D)/alternador-teste $(TARGET_DIR)/usr/bin/alternador-teste
	# catálogos de tradução (15/12, docs/19-idiomas.md) → /usr/share/estacao/idiomas/<código>/alternador.txt
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/alternador/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/alternador.txt || exit 1; \
	done
endef
$(eval $(generic-package))
