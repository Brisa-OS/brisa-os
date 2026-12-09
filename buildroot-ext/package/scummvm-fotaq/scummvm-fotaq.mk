SCUMMVM_FOTAQ_VERSION = 1
SCUMMVM_FOTAQ_SOURCE = FOTAQ_Talkie-1.1.zip
SCUMMVM_FOTAQ_SITE = https://downloads.scummvm.org/frs/extras/Flight%20of%20the%20Amazon%20Queen
SCUMMVM_FOTAQ_LICENSE = freeware
define SCUMMVM_FOTAQ_EXTRACT_CMDS
	$(UNZIP) -q -o $(SCUMMVM_FOTAQ_DL_DIR)/$(SCUMMVM_FOTAQ_SOURCE) -x "__MACOSX/*" -d $(@D)/dados
endef
define SCUMMVM_FOTAQ_INSTALL_TARGET_CMDS
	mkdir -p $(TARGET_DIR)/usr/share/scummvm-jogos/scummvm-fotaq
	find $(@D)/dados -type f ! -iname "*.txt" ! -iname "*.pdf" ! -iname "*.doc" ! -iname "README" -exec cp {} $(TARGET_DIR)/usr/share/scummvm-jogos/scummvm-fotaq/ \;
endef
$(eval $(generic-package))
