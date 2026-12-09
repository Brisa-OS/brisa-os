GALERIA_VERSION = 1.0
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
endef
$(eval $(generic-package))
