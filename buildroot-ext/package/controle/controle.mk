CONTROLE_VERSION = 3.2
CONTROLE_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/controle/src
CONTROLE_SITE_METHOD = local
CONTROLE_LICENSE = GPL-3.0+
CONTROLE_DEPENDENCIES = xlib_libX11 xlib_libXtst xlib_libXext cairo
define CONTROLE_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/controle $(@D)/controle.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11 xtst xext) -lm $(TARGET_LDFLAGS)
endef
define CONTROLE_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/controle $(TARGET_DIR)/usr/bin/controle
endef
$(eval $(generic-package))
