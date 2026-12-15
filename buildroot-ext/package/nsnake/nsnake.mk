# lote 3 de jogos (12/12)
NSNAKE_VERSION = d018237c22beabb99ec727e73c3e04e580edcebf
NSNAKE_SITE = $(call github,alexdantas,nSnake,$(NSNAKE_VERSION))
NSNAKE_LICENSE = GPL-3.0
NSNAKE_LICENSE_FILES = COPYING
NSNAKE_DEPENDENCIES = ncurses
define NSNAKE_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" CDEBUG="$(TARGET_CXXFLAGS)" \
		LDFLAGS="$(TARGET_LDFLAGS) -lncurses"
endef
define NSNAKE_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $$(find $(@D)/bin -type f -name nsnake | head -1) $(TARGET_DIR)/usr/bin/nsnake
endef
$(eval $(generic-package))
