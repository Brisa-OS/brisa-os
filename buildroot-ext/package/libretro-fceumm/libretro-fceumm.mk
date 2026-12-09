LIBRETRO_FCEUMM_VERSION = fb919fb6fa881aaa6279b765d480220579e5c606
LIBRETRO_FCEUMM_SITE = https://github.com/libretro/libretro-fceumm.git
LIBRETRO_FCEUMM_SITE_METHOD = git
LIBRETRO_FCEUMM_LICENSE = GPL-2.0+ (ver o repositório)
define LIBRETRO_FCEUMM_BUILD_CMDS
	$(TARGET_CONFIGURE_OPTS) $(MAKE) CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" -C $(@D) -f Makefile.libretro platform="unix"
endef
define LIBRETRO_FCEUMM_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $$(find $(@D) -name "fceumm_libretro.so" | head -1) $(TARGET_DIR)/usr/lib/libretro/fceumm_libretro.so
endef
$(eval $(generic-package))
