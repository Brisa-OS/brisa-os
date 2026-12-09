ARMAZENAMENTO_VERSION = 1.0
ARMAZENAMENTO_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/armazenamento/src
ARMAZENAMENTO_SITE_METHOD = local
ARMAZENAMENTO_LICENSE = GPL-3.0+
ARMAZENAMENTO_DEPENDENCIES = xlib_libX11 cairo
define ARMAZENAMENTO_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/armazenamento $(@D)/armazenamento.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
endef
define ARMAZENAMENTO_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/armazenamento $(TARGET_DIR)/usr/bin/armazenamento
endef
$(eval $(generic-package))
