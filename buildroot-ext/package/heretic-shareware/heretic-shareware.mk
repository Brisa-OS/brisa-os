HERETIC_SHAREWARE_VERSION = 1.2
HERETIC_SHAREWARE_SOURCE = htic_v12.zip
HERETIC_SHAREWARE_SITE = https://ftp.gwdg.de/pub/misc/ftp.idsoftware.com/idstuff/heretic
HERETIC_SHAREWARE_LICENSE = Raven/id shareware (distribuição eletrônica gratuita, compactada)
define HERETIC_SHAREWARE_EXTRACT_CMDS
	# o WAD vem num arquivo DEICE (LHA em 2 partes); o Buildroot não tem host-p7zip: usa o 7z do notebook
	command -v 7z >/dev/null || { echo "heretic-shareware: precisa do 7z no notebook (p7zip-full)"; exit 1; }
	$(UNZIP) -o -d $(@D) $(HERETIC_SHAREWARE_DL_DIR)/$(HERETIC_SHAREWARE_SOURCE)
	cat $(@D)/HTIC_V12.1 $(@D)/HTIC_V12.2 > $(@D)/htic.lha
	cd $(@D) && 7z e -y htic.lha HERETIC1.WAD >/dev/null
	echo "ae779722390ec32fa37b0d361f7d82f8  $(@D)/HERETIC1.WAD" | md5sum -c -
endef
define HERETIC_SHAREWARE_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0644 $(@D)/HERETIC1.WAD $(TARGET_DIR)/usr/share/games/doom/heretic1.wad
endef
$(eval $(generic-package))
