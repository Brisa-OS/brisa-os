BROGUE_CE_VERSION = 1.16
BROGUE_CE_SITE = $(call github,tmewett,BrogueCE,v$(BROGUE_CE_VERSION))
BROGUE_CE_LICENSE = AGPL-3.0
BROGUE_CE_LICENSE_FILES = LICENSE.txt
BROGUE_CE_DEPENDENCIES = sdl2 sdl2_image
define BROGUE_CE_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) CC="$(TARGET_CC)" CFLAGS="$(TARGET_CFLAGS)" \
		SDL_CONFIG="$(STAGING_DIR)/usr/bin/sdl2-config" DATADIR=/usr/share/brogue RELEASE=YES bin/brogue
endef
define BROGUE_CE_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/bin/brogue $(TARGET_DIR)/usr/bin/brogue
	mkdir -p $(TARGET_DIR)/usr/share/brogue
	cp -a $(@D)/bin/assets $(TARGET_DIR)/usr/share/brogue/
endef
$(eval $(generic-package))
