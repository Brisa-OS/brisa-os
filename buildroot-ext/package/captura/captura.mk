CAPTURA_VERSION = 1.0
CAPTURA_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/captura/src
CAPTURA_SITE_METHOD = local
CAPTURA_LICENSE = GPL-3.0+
CAPTURA_DEPENDENCIES = xlib_libX11 cairo
define CAPTURA_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/captura $(@D)/captura.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo x11) -lm $(TARGET_LDFLAGS)
	$(TARGET_CC) $(TARGET_CFLAGS) -O2 -Wall -o $(@D)/redesenha $(@D)/redesenha.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs x11) $(TARGET_LDFLAGS)
endef
define CAPTURA_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/captura $(TARGET_DIR)/usr/bin/captura
	$(INSTALL) -D -m 0755 $(@D)/redesenha $(TARGET_DIR)/usr/bin/redesenha
endef
$(eval $(generic-package))
