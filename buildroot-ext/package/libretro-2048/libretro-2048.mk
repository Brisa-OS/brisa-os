# lote 3 de jogos (12/12)
LIBRETRO_2048_VERSION = 39333f7b13dc4daea7c151d9c38d22b961246343
LIBRETRO_2048_SITE = https://github.com/libretro/libretro-2048.git
LIBRETRO_2048_SITE_METHOD = git
LIBRETRO_2048_GIT_SUBMODULES = YES
LIBRETRO_2048_LICENSE = Unlicense
define LIBRETRO_2048_BUILD_CMDS
	$(TARGET_CONFIGURE_OPTS) $(MAKE) CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" -C $(@D) -f Makefile.libretro platform="unix"
endef
define LIBRETRO_2048_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $$(find $(@D) -name "2048_libretro.so" | head -1) $(TARGET_DIR)/usr/lib/libretro/2048_libretro.so
endef
$(eval $(generic-package))
