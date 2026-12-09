OPENTTD_VERSION = 15.3
OPENTTD_SOURCE = openttd-$(OPENTTD_VERSION)-source.tar.xz
OPENTTD_SITE = https://cdn.openttd.org/openttd-releases/$(OPENTTD_VERSION)
OPENTTD_LICENSE = GPL-2.0
OPENTTD_LICENSE_FILES = COPYING.md
# gráficos e sons livres (OpenGFX/OpenSFX) vão junto: o jogo não abre sem um conjunto básico
OPENTTD_EXTRA_DOWNLOADS = https://cdn.openttd.org/opengfx-releases/8.0/opengfx-8.0-all.zip \
	https://cdn.openttd.org/opensfx-releases/1.0.3/opensfx-1.0.3-all.zip
OPENTTD_SUPPORTS_IN_SOURCE_BUILD = NO
OPENTTD_DEPENDENCIES = zlib xz lzo libpng freetype fontconfig sdl2 libcurl libgl
OPENTTD_CONF_OPTS = -DHOST_BINARY_DIR=$(@D)/host-tools -DOPTION_INSTALL_FHS=ON -DCMAKE_INSTALL_BINDIR=bin \
	-DCMAKE_DISABLE_FIND_PACKAGE_ICU=ON -DCMAKE_DISABLE_FIND_PACKAGE_Harfbuzz=ON \
	-DCMAKE_DISABLE_FIND_PACKAGE_Fluidsynth=ON -DCMAKE_DISABLE_FIND_PACKAGE_OpusFile=ON \
	-DCMAKE_DISABLE_FIND_PACKAGE_Allegro=ON -DCMAKE_DISABLE_FIND_PACKAGE_Grfcodec=ON
# cross-compile: o strgen/settingsgen precisam rodar no notebook (build nativo só das ferramentas)
define OPENTTD_FERRAMENTAS_HOST
	mkdir -p $(@D)/host-tools
	cd $(@D)/host-tools && $(HOST_MAKE_ENV) $(BR2_CMAKE) $(@D) -DOPTION_TOOLS_ONLY=ON -DCMAKE_BUILD_TYPE=Release \
		-DCMAKE_C_COMPILER="$(HOSTCC_NOCCACHE)" -DCMAKE_CXX_COMPILER="$(HOSTCXX_NOCCACHE)"
	$(HOST_MAKE_ENV) $(BR2_CMAKE) --build $(@D)/host-tools --target tools -j$(PARALLEL_JOBS)
endef
OPENTTD_PRE_CONFIGURE_HOOKS += OPENTTD_FERRAMENTAS_HOST
define OPENTTD_CONJUNTOS_BASICOS
	mkdir -p $(TARGET_DIR)/usr/share/games/openttd/baseset
	$(UNZIP) -o -d $(TARGET_DIR)/usr/share/games/openttd/baseset $(OPENTTD_DL_DIR)/opengfx-8.0-all.zip
	$(UNZIP) -o -d $(TARGET_DIR)/usr/share/games/openttd/baseset $(OPENTTD_DL_DIR)/opensfx-1.0.3-all.zip
endef
OPENTTD_POST_INSTALL_TARGET_HOOKS += OPENTTD_CONJUNTOS_BASICOS
# o atalho do próprio jogo fica fora: a loja cria o dela (com ícone e o controle virtual)
define OPENTTD_SEM_ATALHO
	rm -f $(TARGET_DIR)/usr/share/applications/openttd.desktop $(TARGET_DIR)/usr/share/pixmaps/openttd.png
endef
OPENTTD_POST_INSTALL_TARGET_HOOKS += OPENTTD_SEM_ATALHO
$(eval $(cmake-package))
