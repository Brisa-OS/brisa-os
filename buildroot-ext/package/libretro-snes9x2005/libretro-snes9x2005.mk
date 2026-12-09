LIBRETRO_SNES9X2005_VERSION = a79dfe9047e7fec58808aefe48ad2bf499c7af11
LIBRETRO_SNES9X2005_SITE = https://github.com/libretro/snes9x2005.git
LIBRETRO_SNES9X2005_SITE_METHOD = git
LIBRETRO_SNES9X2005_LICENSE = GPL-2.0+ (ver o repositório)
define LIBRETRO_SNES9X2005_BUILD_CMDS
	$(TARGET_CONFIGURE_OPTS) $(MAKE) CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" -C $(@D) -f Makefile platform="unix"
endef
define LIBRETRO_SNES9X2005_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $$(find $(@D) -name "snes9x2005_libretro.so" | head -1) $(TARGET_DIR)/usr/lib/libretro/snes9x2005_libretro.so
endef
$(eval $(generic-package))
