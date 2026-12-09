LOJA_VERSION = 1.0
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
endef
$(eval $(generic-package))
