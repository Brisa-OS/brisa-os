# lote 3 de jogos (12/12): ROM homebrew de licença livre, para o núcleo gambatte
GB_LIBBET_VERSION = 0.08
GB_LIBBET_SOURCE = libbet.gb
GB_LIBBET_SITE = https://github.com/pinobatch/libbet/releases/download/v0.08
GB_LIBBET_LICENSE = Zlib
define GB_LIBBET_EXTRACT_CMDS
	cp $(GB_LIBBET_DL_DIR)/libbet.gb $(@D)/
endef
define GB_LIBBET_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0644 $(@D)/libbet.gb $(TARGET_DIR)/usr/share/games/gameboy/libbet.gb
endef
$(eval $(generic-package))
