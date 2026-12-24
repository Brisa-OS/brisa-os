ARQUIVOS_VERSION = 2.4
ARQUIVOS_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/arquivos/src
ARQUIVOS_SITE_METHOD = local
ARQUIVOS_LICENSE = GPL-3.0+
ARQUIVOS_DEPENDENCIES = xlib_libX11 cairo
define ARQUIVOS_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/arquivos $(@D)/arquivos.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
endef
define ARQUIVOS_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/arquivos $(TARGET_DIR)/usr/bin/arquivos
	# catálogos de tradução (15/12, docs/19-idiomas.md) → /usr/share/estacao/idiomas/<código>/arquivos.txt
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/arquivos/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/arquivos.txt || exit 1; \
	done
endef
$(eval $(generic-package))
