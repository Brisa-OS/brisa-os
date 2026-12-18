GALERIA_VERSION = 1.1
GALERIA_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/galeria/src
GALERIA_SITE_METHOD = local
GALERIA_LICENSE = GPL-3.0+
GALERIA_DEPENDENCIES = xlib_libX11 cairo imlib2
define GALERIA_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/imagens $(@D)/galeria.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11 imlib2) -lm $(TARGET_LDFLAGS)
endef
define GALERIA_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/imagens $(TARGET_DIR)/usr/bin/imagens
	# catálogos de tradução (15/12, docs/19-idiomas.md) → /usr/share/estacao/idiomas/<código>/imagens.txt
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/galeria/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/imagens.txt || exit 1; \
	done
endef
$(eval $(generic-package))
