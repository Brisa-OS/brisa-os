MENU_INICIAR_VERSION = 2.1
MENU_INICIAR_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/menu-iniciar/src
MENU_INICIAR_SITE_METHOD = local
MENU_INICIAR_LICENSE = GPL-3.0+
MENU_INICIAR_DEPENDENCIES = xlib_libX11 cairo
define MENU_INICIAR_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/menu-iniciar $(@D)/menu-iniciar.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
endef
define MENU_INICIAR_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/menu-iniciar $(TARGET_DIR)/usr/bin/menu-iniciar
	# catálogos de tradução (15/12, docs/19-idiomas.md) → /usr/share/estacao/idiomas/<código>/menu-iniciar.txt
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/menu-iniciar/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/menu-iniciar.txt || exit 1; \
	done
endef
$(eval $(generic-package))
