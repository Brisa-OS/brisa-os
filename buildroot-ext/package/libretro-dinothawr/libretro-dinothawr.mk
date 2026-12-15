# lote 3 de jogos (12/12)
LIBRETRO_DINOTHAWR_VERSION = 62d3e1ecf85f0feea01cad6809a80303a87e8a28
LIBRETRO_DINOTHAWR_SITE = https://github.com/libretro/Dinothawr.git
LIBRETRO_DINOTHAWR_SITE_METHOD = git
LIBRETRO_DINOTHAWR_GIT_SUBMODULES = YES
LIBRETRO_DINOTHAWR_LICENSE = Dinothawr (código: redistribuição livre, não comercial; dados: CC-BY-NC-SA-3.0)
define LIBRETRO_DINOTHAWR_BUILD_CMDS
	$(TARGET_CONFIGURE_OPTS) $(MAKE) CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" -C $(@D) -f Makefile platform="unix"
endef
define LIBRETRO_DINOTHAWR_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $$(find $(@D) -name "dinothawr_libretro.so" | head -1) $(TARGET_DIR)/usr/lib/libretro/dinothawr_libretro.so
endef
LIBRETRO_DINOTHAWR_LICENSE_FILES = LICENSE
# os dados do jogo (fases, arte, música) ficam na pasta dinothawr/ do repositório; o núcleo abre dinothawr.game
define LIBRETRO_DINOTHAWR_INSTALL_DADOS
	mkdir -p $(TARGET_DIR)/usr/share/games/dinothawr
	cp -a $(@D)/dinothawr/. $(TARGET_DIR)/usr/share/games/dinothawr/
endef
LIBRETRO_DINOTHAWR_POST_INSTALL_TARGET_HOOKS += LIBRETRO_DINOTHAWR_INSTALL_DADOS
$(eval $(generic-package))
