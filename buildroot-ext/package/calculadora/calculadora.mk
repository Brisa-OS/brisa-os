CALCULADORA_VERSION = 1.0
CALCULADORA_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/calculadora/src
CALCULADORA_SITE_METHOD = local
CALCULADORA_LICENSE = GPL-3.0+
CALCULADORA_DEPENDENCIES = xlib_libX11 cairo
define CALCULADORA_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/calculadora $(@D)/calculadora.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
endef
define CALCULADORA_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/calculadora $(TARGET_DIR)/usr/bin/calculadora
endef
$(eval $(generic-package))
