LIBRETRO_TYRQUAKE_VERSION = 956701d7ddddeb57f3ace660482c053c78c07418
LIBRETRO_TYRQUAKE_SITE = https://github.com/libretro/tyrquake.git
LIBRETRO_TYRQUAKE_SITE_METHOD = git
LIBRETRO_TYRQUAKE_LICENSE = GPL-2.0+ (ver o repositório)
define LIBRETRO_TYRQUAKE_BUILD_CMDS
	$(TARGET_CONFIGURE_OPTS) $(MAKE) CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" -C $(@D) -f Makefile platform="unix"
endef
define LIBRETRO_TYRQUAKE_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $$(find $(@D) -name "tyrquake_libretro.so" | head -1) $(TARGET_DIR)/usr/lib/libretro/tyrquake_libretro.so
endef
$(eval $(generic-package))
