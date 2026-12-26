STANDBY_TELA_VERSION = 1.1
STANDBY_TELA_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/standby-tela/src
STANDBY_TELA_SITE_METHOD = local
STANDBY_TELA_LICENSE = GPL-3.0+
STANDBY_TELA_DEPENDENCIES = xlib_libX11
define STANDBY_TELA_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -o $(@D)/standby-tela $(@D)/standby-tela.c $(TARGET_LDFLAGS) -lX11
endef
define STANDBY_TELA_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/standby-tela $(TARGET_DIR)/usr/bin/standby-tela
endef
$(eval $(generic-package))
