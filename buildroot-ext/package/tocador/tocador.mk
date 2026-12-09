TOCADOR_VERSION = 1.0
TOCADOR_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/tocador/src
TOCADOR_SITE_METHOD = local
TOCADOR_LICENSE = GPL-3.0+
TOCADOR_DEPENDENCIES = xlib_libX11 cairo
define TOCADOR_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/tocador $(@D)/tocador.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
endef
define TOCADOR_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/tocador $(TARGET_DIR)/usr/bin/tocador
endef
$(eval $(generic-package))
