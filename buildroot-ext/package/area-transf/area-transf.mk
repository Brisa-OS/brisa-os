AREA_TRANSF_VERSION = 1.0
AREA_TRANSF_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/area-transf/src
AREA_TRANSF_SITE_METHOD = local
AREA_TRANSF_LICENSE = GPL-3.0+
AREA_TRANSF_DEPENDENCIES = xlib_libX11 xlib_libXfixes
define AREA_TRANSF_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -o $(@D)/area-transf $(@D)/area-transf.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs x11 xfixes) $(TARGET_LDFLAGS)
endef
define AREA_TRANSF_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/area-transf $(TARGET_DIR)/usr/bin/area-transf
endef
$(eval $(generic-package))
