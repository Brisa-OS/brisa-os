SOBRE_VERSION = 2.0
SOBRE_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/sobre/src
SOBRE_SITE_METHOD = local
SOBRE_LICENSE = GPL-3.0+
SOBRE_DEPENDENCIES = xlib_libX11 cairo
define SOBRE_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/sobre $(@D)/sobre.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
endef
define SOBRE_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/sobre $(TARGET_DIR)/usr/bin/sobre
	# catálogos de tradução (15/12, docs/19-idiomas.md): idiomas/<código>.txt → /usr/share/estacao/idiomas/<código>/sobre.txt
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/sobre/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/sobre.txt || exit 1; \
	done
endef
$(eval $(generic-package))
