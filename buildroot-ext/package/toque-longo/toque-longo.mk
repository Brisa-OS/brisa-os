TOQUE_LONGO_VERSION = 2.1
TOQUE_LONGO_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/toque-longo/src
TOQUE_LONGO_SITE_METHOD = local
TOQUE_LONGO_LICENSE = GPL-3.0+
TOQUE_LONGO_DEPENDENCIES = xlib_libX11 xlib_libXtst cairo
define TOQUE_LONGO_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/toque-longo $(@D)/toque-longo.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11 xtst) -lm $(TARGET_LDFLAGS)
endef
define TOQUE_LONGO_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/toque-longo $(TARGET_DIR)/usr/bin/toque-longo
endef
$(eval $(generic-package))
