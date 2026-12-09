SCUMMVM_BASS_VERSION = 1
SCUMMVM_BASS_SOURCE = bass-cd-1.2.zip
SCUMMVM_BASS_SITE = https://downloads.scummvm.org/frs/extras/Beneath%20a%20Steel%20Sky
SCUMMVM_BASS_LICENSE = freeware
define SCUMMVM_BASS_EXTRACT_CMDS
	$(UNZIP) -q -o $(SCUMMVM_BASS_DL_DIR)/$(SCUMMVM_BASS_SOURCE) -x "__MACOSX/*" -d $(@D)/dados
endef
define SCUMMVM_BASS_INSTALL_TARGET_CMDS
	mkdir -p $(TARGET_DIR)/usr/share/scummvm-jogos/scummvm-bass
	find $(@D)/dados -type f ! -iname "*.txt" ! -iname "*.pdf" ! -iname "*.doc" ! -iname "README" -exec cp {} $(TARGET_DIR)/usr/share/scummvm-jogos/scummvm-bass/ \;
endef
$(eval $(generic-package))
