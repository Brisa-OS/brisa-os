CONFIG_WIFI_VERSION = 1.0
CONFIG_WIFI_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/config-wifi/src
CONFIG_WIFI_SITE_METHOD = local
CONFIG_WIFI_LICENSE = GPL-3.0+
CONFIG_WIFI_DEPENDENCIES = libgtk2
define CONFIG_WIFI_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -o $(@D)/config-wifi $(@D)/config-wifi.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs gtk+-2.0) $(TARGET_LDFLAGS)
endef
define CONFIG_WIFI_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/config-wifi $(TARGET_DIR)/usr/bin/config-wifi
endef
$(eval $(generic-package))
