SCUMMVM_DRASCULA_VERSION = 1
SCUMMVM_DRASCULA_SOURCE = drascula-1.0.zip
SCUMMVM_DRASCULA_SITE = https://downloads.scummvm.org/frs/extras/Drascula_%20The%20Vampire%20Strikes%20Back
SCUMMVM_DRASCULA_EXTRA_DOWNLOADS = drascula-audio-2.0.zip
SCUMMVM_DRASCULA_LICENSE = freeware
define SCUMMVM_DRASCULA_EXTRACT_CMDS
	$(UNZIP) -q -o $(SCUMMVM_DRASCULA_DL_DIR)/$(SCUMMVM_DRASCULA_SOURCE) -x "__MACOSX/*" -d $(@D)/dados
	$(UNZIP) -q -o $(SCUMMVM_DRASCULA_DL_DIR)/drascula-audio-2.0.zip -x "__MACOSX/*" -d $(@D)/dados
endef
define SCUMMVM_DRASCULA_INSTALL_TARGET_CMDS
	mkdir -p $(TARGET_DIR)/usr/share/scummvm-jogos/scummvm-drascula
	find $(@D)/dados -type f ! -iname "*.txt" ! -iname "*.pdf" ! -iname "*.doc" ! -iname "README" -exec cp {} $(TARGET_DIR)/usr/share/scummvm-jogos/scummvm-drascula/ \;
endef
$(eval $(generic-package))
