################################################################################
# carga (06/12): energia — tela de carga com o tablet desligado (modo-carga), aviso na tela (aviso),
# guarda da bateria (aviso 5%, desliga 3%), desligar (apaga a marca do AXP), watchdog.
################################################################################
CARGA_VERSION = 1.0
CARGA_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/carga/src
CARGA_SITE_METHOD = local
CARGA_LICENSE = GPL-3.0+
CARGA_DEPENDENCIES = xlib_libX11 cairo
define CARGA_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -o $(@D)/modo-carga $(@D)/modo-carga.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo) -lm $(TARGET_LDFLAGS)
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/aviso $(@D)/aviso.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo x11) -lm $(TARGET_LDFLAGS)
endef
define CARGA_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/modo-carga $(TARGET_DIR)/usr/sbin/modo-carga
	$(INSTALL) -D -m 0755 $(@D)/aviso $(TARGET_DIR)/usr/bin/aviso
	$(INSTALL) -D -m 0755 $(@D)/desligar $(TARGET_DIR)/usr/bin/desligar
	$(INSTALL) -D -m 0755 $(@D)/guarda-bateria $(TARGET_DIR)/usr/sbin/guarda-bateria
	$(INSTALL) -D -m 0755 $(@D)/S03carga $(TARGET_DIR)/etc/init.d/S03carga
	$(INSTALL) -D -m 0755 $(@D)/S04watchdog $(TARGET_DIR)/etc/init.d/S04watchdog
	$(INSTALL) -D -m 0755 $(@D)/S97bateria $(TARGET_DIR)/etc/init.d/S97bateria
	$(INSTALL) -D -m 0755 $(@D)/vigia-boot $(TARGET_DIR)/usr/sbin/vigia-boot
	$(INSTALL) -D -m 0755 $(@D)/S99vigia $(TARGET_DIR)/etc/init.d/S99vigia
endef
$(eval $(generic-package))
