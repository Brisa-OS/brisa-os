QUAKE_SHAREWARE_VERSION = 1.06
QUAKE_SHAREWARE_SOURCE = Quake%20%28Shareware%29.zip
QUAKE_SHAREWARE_SITE = https://buildbot.libretro.com/assets/cores/Quake
QUAKE_SHAREWARE_LICENSE = id Software shareware (distribuição gratuita permitida)
define QUAKE_SHAREWARE_EXTRACT_CMDS
	$(UNZIP) -o -d $(@D) $(QUAKE_SHAREWARE_DL_DIR)/$(QUAKE_SHAREWARE_SOURCE)
endef
define QUAKE_SHAREWARE_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0644 $(@D)/Quake/PAK0.PAK $(TARGET_DIR)/usr/share/games/quake/id1/pak0.pak
endef
$(eval $(generic-package))
