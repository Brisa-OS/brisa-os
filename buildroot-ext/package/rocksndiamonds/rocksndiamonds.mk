# lote 3 de jogos (12/12). Os dados (fases clássicas, gráficos, sons) vêm no próprio pacote.
ROCKSNDIAMONDS_VERSION = 4.4.2.4
ROCKSNDIAMONDS_SOURCE = rocksndiamonds-$(ROCKSNDIAMONDS_VERSION)-linux.tar.gz
ROCKSNDIAMONDS_SITE = https://www.artsoft.org/RELEASES/linux/rocksndiamonds
ROCKSNDIAMONDS_LICENSE = GPL-2.0
ROCKSNDIAMONDS_LICENSE_FILES = COPYING
ROCKSNDIAMONDS_DEPENDENCIES = sdl2 sdl2_image sdl2_mixer sdl2_net zlib
ROCKSNDIAMONDS_DADOS = /usr/share/games/rocksndiamonds
define ROCKSNDIAMONDS_BUILD_CMDS
	rm -f $(@D)/rocksndiamonds
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D)/src TARGET=sdl2 CC="$(TARGET_CC)" OPTIONS="$(TARGET_CFLAGS)" \
		BASE_PATH="$(ROCKSNDIAMONDS_DADOS)" \
		SYS_CFLAGS="-DTARGET_SDL2 $$($(STAGING_DIR)/usr/bin/sdl2-config --cflags)" \
		SYS_LDFLAGS="-lSDL2_image -lSDL2_mixer -lSDL2_net $$($(STAGING_DIR)/usr/bin/sdl2-config --libs) -lm -lz"
endef
define ROCKSNDIAMONDS_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/rocksndiamonds $(TARGET_DIR)/usr/bin/rocksndiamonds
	mkdir -p $(TARGET_DIR)$(ROCKSNDIAMONDS_DADOS)
	for d in conf docs graphics levels music sounds; do cp -a $(@D)/$$d $(TARGET_DIR)$(ROCKSNDIAMONDS_DADOS)/; done
endef
$(eval $(generic-package))
