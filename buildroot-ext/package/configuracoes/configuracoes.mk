CONFIGURACOES_VERSION = 1.0
CONFIGURACOES_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/configuracoes/src
CONFIGURACOES_SITE_METHOD = local
CONFIGURACOES_LICENSE = GPL-3.0+
CONFIGURACOES_DEPENDENCIES = xlib_libX11 cairo imlib2
define CONFIGURACOES_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/configuracoes $(@D)/configuracoes.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11 imlib2) -lm $(TARGET_LDFLAGS)
endef
define CONFIGURACOES_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/configuracoes $(TARGET_DIR)/usr/bin/configuracoes
endef
$(eval $(generic-package))
