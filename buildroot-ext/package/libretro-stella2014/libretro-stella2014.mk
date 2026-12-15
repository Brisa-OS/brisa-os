################################################################################
# Núcleo libretro stella2014 (14/12): Atari 2600 leve (Stella de 2014), para aparelhos fracos. O Stella 6.7
# (app "stella") fazia só 26 fps no A13 a 1 GHz, mesmo sem o controle (docs/17).
################################################################################
LIBRETRO_STELLA2014_VERSION = 7d1361e407e63f29e52892655069e5fb4096e691
LIBRETRO_STELLA2014_SITE = https://github.com/libretro/stella2014-libretro.git
LIBRETRO_STELLA2014_SITE_METHOD = git
LIBRETRO_STELLA2014_LICENSE = GPL-2.0+
define LIBRETRO_STELLA2014_BUILD_CMDS
	$(TARGET_CONFIGURE_OPTS) $(MAKE) CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" -C $(@D) platform="unix"
endef
define LIBRETRO_STELLA2014_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $$(find $(@D) -name "stella2014_libretro.so" | head -1) $(TARGET_DIR)/usr/lib/libretro/stella2014_libretro.so
endef
$(eval $(generic-package))
