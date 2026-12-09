################################################################################
# DOSBox 0.74-3 (29/11): SDL 1.2 (biblioteca já compartilhada na loja), núcleo dinâmico ARM.
# 02/12: com OpenGL (GLX do Mesa/lima) para escalar a tela de 720x400 na área acima do teclado (800x250);
# sem isso (output=surface) o prompt ficava atrás do teclado
################################################################################
DOSBOX_VERSION = 0.74-3
DOSBOX_SITE = http://downloads.sourceforge.net/project/dosbox/dosbox/$(DOSBOX_VERSION)
DOSBOX_LICENSE = GPL-2.0+
DOSBOX_LICENSE_FILES = COPYING
DOSBOX_DEPENDENCIES = sdl libpng zlib libgl
# sem SDL_net (rede IPX/modem do DOS): o configure achava a lib no staging sem declará-la e o DOSBox quebrava
# no tablet quando a bib-sdl_net não estava instalada (02/12)
DOSBOX_CONF_ENV = ac_cv_path_SDL_CONFIG=$(STAGING_DIR)/usr/bin/sdl-config ac_cv_header_SDL_net_h=no
DOSBOX_CONF_OPTS = --enable-opengl --enable-core-inline --enable-dynrec --disable-alsa-midi \
	--with-sdl-prefix=$(STAGING_DIR)/usr
$(eval $(autotools-package))
