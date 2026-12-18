COBRINHA_VERSION = 1.1
COBRINHA_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/cobrinha/src
COBRINHA_SITE_METHOD = local
COBRINHA_LICENSE = GPL-3.0+
COBRINHA_DEPENDENCIES = xlib_libX11 cairo
define COBRINHA_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/cobrinha $(@D)/cobrinha.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
endef
define COBRINHA_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/cobrinha $(TARGET_DIR)/usr/bin/cobrinha
	# catálogos de tradução (15/12, docs/19-idiomas.md) → /usr/share/estacao/idiomas/<código>/cobrinha.txt
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/cobrinha/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/cobrinha.txt || exit 1; \
	done
endef
$(eval $(generic-package))
