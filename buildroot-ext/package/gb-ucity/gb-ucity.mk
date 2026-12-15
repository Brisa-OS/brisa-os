# lote 3 de jogos (12/12): ROM homebrew de licença livre, para o núcleo gambatte
GB_UCITY_VERSION = 1.3
GB_UCITY_SOURCE = ucity.gbc
GB_UCITY_SITE = https://github.com/AntonioND/ucity/releases/download/v1.3
GB_UCITY_LICENSE = GPL-3.0
define GB_UCITY_EXTRACT_CMDS
	cp $(GB_UCITY_DL_DIR)/ucity.gbc $(@D)/
endef
define GB_UCITY_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0644 $(@D)/ucity.gbc $(TARGET_DIR)/usr/share/games/gameboy/ucity.gbc
endef
$(eval $(generic-package))
