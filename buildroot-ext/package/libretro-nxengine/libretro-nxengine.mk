LIBRETRO_NXENGINE_VERSION = fd1c0686f8b4c0aea9b5addbc077e3ad7da23bb7
LIBRETRO_NXENGINE_SITE = https://github.com/libretro/nxengine-libretro.git
LIBRETRO_NXENGINE_SITE_METHOD = git
LIBRETRO_NXENGINE_LICENSE = GPL-3.0 (ver o repositório)
define LIBRETRO_NXENGINE_BUILD_CMDS
	$(TARGET_CONFIGURE_OPTS) $(MAKE) CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" -C $(@D) -f Makefile platform="unix"
endef
define LIBRETRO_NXENGINE_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $$(find $(@D) -name "nxengine_libretro.so" | head -1) $(TARGET_DIR)/usr/lib/libretro/nxengine_libretro.so
endef
$(eval $(generic-package))
