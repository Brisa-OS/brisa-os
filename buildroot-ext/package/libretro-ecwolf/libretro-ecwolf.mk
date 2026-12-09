LIBRETRO_ECWOLF_VERSION = 0cccd9a85d7ffa33fb695691a8a5db246606518c
LIBRETRO_ECWOLF_SITE = https://github.com/libretro/ecwolf.git
LIBRETRO_ECWOLF_SITE_METHOD = git
LIBRETRO_ECWOLF_LICENSE = GPL-2.0+ (ver o repositório)
define LIBRETRO_ECWOLF_BUILD_CMDS
	$(TARGET_CONFIGURE_OPTS) $(MAKE) CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" -C $(@D)/src/libretro platform="unix"
endef
define LIBRETRO_ECWOLF_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $$(find $(@D) -name "ecwolf_libretro.so" | head -1) $(TARGET_DIR)/usr/lib/libretro/ecwolf_libretro.so
endef
$(eval $(generic-package))
