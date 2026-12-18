LOJA_VERSION = 3.1
LOJA_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/loja/src
LOJA_SITE_METHOD = local
LOJA_LICENSE = GPL-3.0+
LOJA_DEPENDENCIES = xlib_libX11 cairo
define LOJA_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/loja $(@D)/loja.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
endef
define LOJA_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/loja $(TARGET_DIR)/usr/bin/loja
	# catálogos de tradução (15/12, docs/19-idiomas.md) → /usr/share/estacao/idiomas/<código>/loja.txt
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/loja/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/loja.txt || exit 1; \
	done
endef
$(eval $(generic-package))
