CAVESTORY_DATA_VERSION = 1.0
CAVESTORY_DATA_SOURCE = Cave%20Story%20%28En%29.zip
CAVESTORY_DATA_SITE = https://buildbot.libretro.com/assets/cores/Cave%20Story
CAVESTORY_DATA_LICENSE = freeware (Studio Pixel), tradução em inglês da Aeon Genesis
define CAVESTORY_DATA_EXTRACT_CMDS
	$(UNZIP) -o -d $(@D) $(CAVESTORY_DATA_DL_DIR)/$(CAVESTORY_DATA_SOURCE)
endef
define CAVESTORY_DATA_INSTALL_TARGET_CMDS
	mkdir -p $(TARGET_DIR)/usr/share/games/cavestory
	cp -a "$(@D)/Cave Story (en)/." $(TARGET_DIR)/usr/share/games/cavestory/
endef
$(eval $(generic-package))
