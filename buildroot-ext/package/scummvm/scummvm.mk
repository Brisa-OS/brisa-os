################################################################################
# ScummVM (29/11): só os engines dos jogos gratuitos + scumm; sem OpenGL (o SDL desenha em software:
# basta para jogos de 320x200 e é mais leve no Mali-400), sem nuvem/rede/TTS.
################################################################################
SCUMMVM_VERSION = 2.8.1
SCUMMVM_SOURCE = scummvm-$(SCUMMVM_VERSION).tar.xz
SCUMMVM_SITE = https://downloads.scummvm.org/frs/scummvm/$(SCUMMVM_VERSION)
SCUMMVM_LICENSE = GPL-3.0+
SCUMMVM_LICENSE_FILES = COPYING
SCUMMVM_DEPENDENCIES = sdl2 zlib libpng libvorbis libmad flac freetype

define SCUMMVM_CONFIGURE_CMDS
	cd $(@D) && $(TARGET_CONFIGURE_OPTS) ./configure \
		--host=$(GNU_TARGET_NAME) --prefix=/usr --backend=sdl \
		--with-sdl-prefix=$(STAGING_DIR)/usr \
		--disable-all-engines --enable-engine=sky,queen,lure,drascula,scumm \
		--enable-release --disable-debug \
		--disable-opengl-game --disable-opengl-game-classic --disable-opengl-game-shaders \
		--disable-cloud --disable-libcurl --disable-sdlnet --disable-tts --disable-discord \
		--disable-mt32emu --disable-fluidsynth --disable-eventrecorder --disable-updates
endef
define SCUMMVM_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D)
endef
define SCUMMVM_INSTALL_TARGET_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) DESTDIR=$(TARGET_DIR) install
	rm -rf $(TARGET_DIR)/usr/share/doc/scummvm $(TARGET_DIR)/usr/share/man/man6/scummvm.6
endef
$(eval $(generic-package))
