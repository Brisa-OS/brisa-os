ALTERNADOR_VERSION = 1.0
ALTERNADOR_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/alternador/src
ALTERNADOR_SITE_METHOD = local
ALTERNADOR_LICENSE = GPL-3.0+
ALTERNADOR_DEPENDENCIES = xlib_libX11 cairo
define ALTERNADOR_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/alternador $(@D)/alternador.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
endef
define ALTERNADOR_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/alternador $(TARGET_DIR)/usr/bin/alternador
endef
$(eval $(generic-package))
