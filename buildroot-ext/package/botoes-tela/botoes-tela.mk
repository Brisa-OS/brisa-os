BOTOES_TELA_VERSION = 2.0
BOTOES_TELA_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/botoes-tela/src
BOTOES_TELA_SITE_METHOD = local
BOTOES_TELA_LICENSE = GPL-3.0+
BOTOES_TELA_DEPENDENCIES = xlib_libX11 xlib_libXft cairo
define BOTOES_TELA_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -o $(@D)/botoes-tela $(@D)/botoes-tela.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs xft x11 cairo cairo-xlib) -lm $(TARGET_LDFLAGS)
endef
define BOTOES_TELA_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/botoes-tela $(TARGET_DIR)/usr/bin/botoes-tela
endef
$(eval $(generic-package))
