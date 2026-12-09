SCUMMVM_LURE_VERSION = 1
SCUMMVM_LURE_SOURCE = lure-1.1.zip
SCUMMVM_LURE_SITE = https://downloads.scummvm.org/frs/extras/Lure%20of%20the%20Temptress
SCUMMVM_LURE_LICENSE = freeware
define SCUMMVM_LURE_EXTRACT_CMDS
	$(UNZIP) -q -o $(SCUMMVM_LURE_DL_DIR)/$(SCUMMVM_LURE_SOURCE) -x "__MACOSX/*" -d $(@D)/dados
endef
define SCUMMVM_LURE_INSTALL_TARGET_CMDS
	mkdir -p $(TARGET_DIR)/usr/share/scummvm-jogos/scummvm-lure
	find $(@D)/dados -type f ! -iname "*.txt" ! -iname "*.pdf" ! -iname "*.doc" ! -iname "README" -exec cp {} $(TARGET_DIR)/usr/share/scummvm-jogos/scummvm-lure/ \;
endef
$(eval $(generic-package))
