TECLAS_VERSION = 1.0
TECLAS_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/teclas/src
TECLAS_SITE_METHOD = local
TECLAS_LICENSE = GPL-3.0+
define TECLAS_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -o $(@D)/teclas $(@D)/teclas.c $(TARGET_LDFLAGS)
endef
define TECLAS_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/teclas $(TARGET_DIR)/usr/bin/teclas
endef
$(eval $(generic-package))
