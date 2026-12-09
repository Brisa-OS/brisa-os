ARQUIVOS_VERSION = 1.0
ARQUIVOS_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/arquivos/src
ARQUIVOS_SITE_METHOD = local
ARQUIVOS_LICENSE = GPL-3.0+
ARQUIVOS_DEPENDENCIES = xlib_libX11 cairo
define ARQUIVOS_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/arquivos $(@D)/arquivos.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
endef
define ARQUIVOS_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/arquivos $(TARGET_DIR)/usr/bin/arquivos
endef
$(eval $(generic-package))
