XMOTO_VERSION = 0.6.3
XMOTO_SITE = $(call github,xmoto,xmoto,v$(XMOTO_VERSION))
XMOTO_LICENSE = GPL-2.0+
XMOTO_LICENSE_FILES = COPYING
XMOTO_SUPPORTS_IN_SOURCE_BUILD = NO
XMOTO_DEPENDENCIES = sdl2 sdl2_mixer sdl2_net sdl2_ttf libcurl jpeg libpng libxml2 sqlite zlib libgl libglu host-gettext
XMOTO_CONF_OPTS = -DUSE_OPENGL=ON -DUSE_GETTEXT=ON -DPREFER_SYSTEM_Lua=OFF -DPREFER_SYSTEM_BZip2=OFF -DPREFER_SYSTEM_XDG=OFF
# o xmoto.bin (dados) é gerado rodando o próprio xmoto: no cross-compile usamos um empacotador em Python (mesmo formato XBI3)
define XMOTO_EMPACOTADOR_HOST
	sed -i 's|COMMAND xmoto --pack xmoto.bin|COMMAND python3 $(BR2_EXTERNAL_AINOL_PATH)/package/xmoto/xmoto-pack.py xmoto.bin|' $(@D)/bin/CMakeLists.txt
	grep -q xmoto-pack.py $(@D)/bin/CMakeLists.txt
endef
XMOTO_POST_PATCH_HOOKS += XMOTO_EMPACOTADOR_HOST
# o atalho do próprio jogo fica fora: a loja cria o dela (com ícone e o controle virtual)
define XMOTO_SEM_ATALHO
	rm -f $(TARGET_DIR)/usr/share/applications/xmoto.desktop $(TARGET_DIR)/usr/share/pixmaps/xmoto.png
endef
XMOTO_POST_INSTALL_TARGET_HOOKS += XMOTO_SEM_ATALHO
$(eval $(cmake-package))
