# lote 3 de jogos (12/12)
LIBRETRO_MRBOOM_VERSION = 92d4edc59cfb2ee184c34bc7ebbe97eb3dbbefd2
LIBRETRO_MRBOOM_SITE = https://github.com/libretro/mrboom-libretro.git
LIBRETRO_MRBOOM_SITE_METHOD = git
LIBRETRO_MRBOOM_GIT_SUBMODULES = YES
LIBRETRO_MRBOOM_LICENSE = MIT
define LIBRETRO_MRBOOM_BUILD_CMDS
	$(TARGET_CONFIGURE_OPTS) $(MAKE) CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" -C $(@D) -f Makefile platform="unix"
endef
define LIBRETRO_MRBOOM_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $$(find $(@D) -name "mrboom_libretro.so" | head -1) $(TARGET_DIR)/usr/lib/libretro/mrboom_libretro.so
endef
$(eval $(generic-package))
