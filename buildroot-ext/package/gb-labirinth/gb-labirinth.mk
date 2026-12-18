# RPG para a loja (15/12, no lugar do Brogue): ROM homebrew de licença livre, para o núcleo gambatte.
# Fonte: espelho do Homebrew Hub (github.com/gbdev/database), fixado num commit; hash em gb-labirinth.hash.
GB_LABIRINTH_VERSION = d345ef2a03a97ede6977c7130e7055e065afa87d
GB_LABIRINTH_SOURCE = Labirinth.gbc
GB_LABIRINTH_SITE = https://raw.githubusercontent.com/gbdev/database/$(GB_LABIRINTH_VERSION)/entries/labirinth
GB_LABIRINTH_LICENSE = CC-BY-SA-4.0
define GB_LABIRINTH_EXTRACT_CMDS
	cp $(GB_LABIRINTH_DL_DIR)/Labirinth.gbc $(@D)/
endef
define GB_LABIRINTH_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0644 $(@D)/Labirinth.gbc $(TARGET_DIR)/usr/share/games/gameboy/Labirinth.gbc
endef
$(eval $(generic-package))
