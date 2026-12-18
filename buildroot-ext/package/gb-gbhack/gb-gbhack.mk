# RPG para a loja (15/12, no lugar do Brogue): ROM homebrew de licença livre, para o núcleo gambatte.
# Fonte: espelho do Homebrew Hub (github.com/gbdev/database), fixado num commit; hash em gb-gbhack.hash.
GB_GBHACK_VERSION = d345ef2a03a97ede6977c7130e7055e065afa87d
GB_GBHACK_SOURCE = gbhack.gbc
GB_GBHACK_SITE = https://raw.githubusercontent.com/gbdev/database/$(GB_GBHACK_VERSION)/entries/gbhack
GB_GBHACK_LICENSE = MIT
define GB_GBHACK_EXTRACT_CMDS
	cp $(GB_GBHACK_DL_DIR)/gbhack.gbc $(@D)/
endef
define GB_GBHACK_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0644 $(@D)/gbhack.gbc $(TARGET_DIR)/usr/share/games/gameboy/gbhack.gbc
endef
$(eval $(generic-package))
