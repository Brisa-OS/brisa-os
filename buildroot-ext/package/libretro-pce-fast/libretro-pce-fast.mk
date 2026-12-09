LIBRETRO_PCE_FAST_VERSION = 2e08e70fdb558ad865b738d48ffab5b03c4716e7
LIBRETRO_PCE_FAST_SITE = https://github.com/libretro/beetle-pce-fast-libretro.git
LIBRETRO_PCE_FAST_SITE_METHOD = git
LIBRETRO_PCE_FAST_LICENSE = GPL-2.0+ (ver o repositório)
define LIBRETRO_PCE_FAST_BUILD_CMDS
	$(TARGET_CONFIGURE_OPTS) $(MAKE) CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" -C $(@D) -f Makefile platform="unix"
endef
define LIBRETRO_PCE_FAST_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $$(find $(@D) -name "mednafen_pce_fast_libretro.so" | head -1) $(TARGET_DIR)/usr/lib/libretro/mednafen_pce_fast_libretro.so
endef
$(eval $(generic-package))
