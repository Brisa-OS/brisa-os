WOLF3D_SHAREWARE_VERSION = 1.4
WOLF3D_SHAREWARE_SOURCE = Wolfenstein%203D%20v1.4%20%28Shareware%29.zip
WOLF3D_SHAREWARE_SITE = https://buildbot.libretro.com/assets/cores/Wolfenstein%203D
WOLF3D_SHAREWARE_LICENSE = Apogee/id shareware (distribuição gratuita permitida)
define WOLF3D_SHAREWARE_EXTRACT_CMDS
	$(UNZIP) -o -j -d $(@D) $(WOLF3D_SHAREWARE_DL_DIR)/$(WOLF3D_SHAREWARE_SOURCE)
endef
define WOLF3D_SHAREWARE_INSTALL_TARGET_CMDS
	for f in AUDIOHED AUDIOT GAMEMAPS MAPHEAD VGADICT VGAGRAPH VGAHEAD VSWAP; do \
		$(INSTALL) -D -m 0644 $(@D)/$$f.WL1 $(TARGET_DIR)/usr/share/games/wolf3d/$$(echo $$f | tr A-Z a-z).wl1 || exit 1; done
endef
$(eval $(generic-package))
