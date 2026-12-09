PAINEL_VERSION = 1.0
PAINEL_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/painel/src
PAINEL_SITE_METHOD = local
PAINEL_LICENSE = GPL-3.0+
PAINEL_DEPENDENCIES = xlib_libX11 cairo
define PAINEL_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/painel $(@D)/painel.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
endef
define PAINEL_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/painel $(TARGET_DIR)/usr/bin/painel
	$(INSTALL) -D -m 0755 $(@D)/painel-roda $(TARGET_DIR)/usr/bin/painel-roda
	$(INSTALL) -D -m 0755 $(@D)/pergunta $(TARGET_DIR)/usr/bin/pergunta
	$(INSTALL) -D -m 0755 $(@D)/rede-local $(TARGET_DIR)/usr/bin/rede-local
endef
$(eval $(generic-package))
