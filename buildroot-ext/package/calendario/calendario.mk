CALENDARIO_VERSION = 1.0
CALENDARIO_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/calendario/src
CALENDARIO_SITE_METHOD = local
CALENDARIO_LICENSE = GPL-3.0+
CALENDARIO_DEPENDENCIES = xlib_libX11 cairo
define CALENDARIO_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/calendario $(@D)/calendario.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
endef
define CALENDARIO_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/calendario $(TARGET_DIR)/usr/bin/calendario
endef
$(eval $(generic-package))
