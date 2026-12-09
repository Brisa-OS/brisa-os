FREEDOOM_VERSION = 0.13.0
FREEDOOM_SOURCE = freedoom-$(FREEDOOM_VERSION).zip
FREEDOOM_SITE = https://github.com/freedoom/freedoom/releases/download/v$(FREEDOOM_VERSION)
FREEDOOM_LICENSE = BSD-3-Clause
define FREEDOOM_EXTRACT_CMDS
	$(UNZIP) -q $(FREEDOOM_DL_DIR)/$(FREEDOOM_SOURCE) -d $(@D)
endef
define FREEDOOM_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0644 $(@D)/freedoom-$(FREEDOOM_VERSION)/freedoom1.wad $(TARGET_DIR)/usr/share/games/doom/freedoom1.wad
	$(INSTALL) -D -m 0644 $(@D)/freedoom-$(FREEDOOM_VERSION)/freedoom2.wad $(TARGET_DIR)/usr/share/games/doom/freedoom2.wad
endef
$(eval $(generic-package))
