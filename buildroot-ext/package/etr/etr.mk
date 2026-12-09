# 0.6.0 (08/12): a 0.8.4 (SFML) travou o tablet inteiro com a tela piscando; a 0.6.0 é a última com SDL 1.2,
# sem SFML/OpenAL, mais leve.
ETR_VERSION = 0.6.0
ETR_SOURCE = etr-$(ETR_VERSION).tar.xz
ETR_SITE = https://downloads.sourceforge.net/project/extremetuxracer/releases/$(ETR_VERSION)
ETR_LICENSE = GPL-2.0+
ETR_LICENSE_FILES = COPYING
ETR_DEPENDENCIES = sdl sdl_image sdl_mixer freetype libglu host-pkgconf
ETR_CONF_ENV = SDL_CONFIG="$(STAGING_DIR)/usr/bin/sdl-config"
ETR_CONF_OPTS = --with-sdl-prefix=$(STAGING_DIR)/usr
$(eval $(autotools-package))
