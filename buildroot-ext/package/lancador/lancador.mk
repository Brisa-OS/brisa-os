LANCADOR_VERSION = 3.5
LANCADOR_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/lancador/src
LANCADOR_SITE_METHOD = local
LANCADOR_LICENSE = GPL-3.0+
LANCADOR_DEPENDENCIES = xlib_libX11 xlib_libXtst xlib_libXi cairo imlib2
define LANCADOR_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/lancador $(@D)/lancador.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11 imlib2) -lm $(TARGET_LDFLAGS)
	# lancador-teste (22/12): avisos na barra/cortina, temperatura, volume lembrado, repouso
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-unused-function -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/lancador-teste $(@D)/lancador-teste.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo x11 xtst xi) -lm $(TARGET_LDFLAGS)
	# casca-toque-teste (24/12): dois toques e toque × rolagem na tela inicial (lançador e Clássica)
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-unused-function -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/casca-toque-teste $(@D)/casca-toque-teste.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo x11 xtst xi) -lm $(TARGET_LDFLAGS)
endef
define LANCADOR_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/lancador $(TARGET_DIR)/usr/bin/lancador
	$(INSTALL) -D -m 0755 $(@D)/lancador-teste $(TARGET_DIR)/usr/bin/lancador-teste
	$(INSTALL) -D -m 0755 $(@D)/casca-toque-teste $(TARGET_DIR)/usr/bin/casca-toque-teste
	# catálogos de tradução (15/12, docs/19-idiomas.md) → /usr/share/estacao/idiomas/<código>/lancador.txt
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/lancador/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/lancador.txt || exit 1; \
	done
endef
$(eval $(generic-package))
