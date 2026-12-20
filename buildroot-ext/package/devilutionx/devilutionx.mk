################################################################################
# devilutionx — motor do Diablo/Hellfire (19/12/2026). Os dados do jogo original NÃO vêm aqui:
# o lançador (receita "devilutionx", jogo-diablo) procura em /mnt/cartao/Jogos/Diablo e no Início.
# Fonte: o tarball "src" oficial (traz libmpq, libsmackerdec, SDL_audiolib, simpleini e o devilutionx.mpq
# pré-gerado com as traduções): nada é baixado durante a compilação (FETCHCONTENT_FULLY_DISCONNECTED).
################################################################################
DEVILUTIONX_VERSION = 1.5.5
DEVILUTIONX_SITE = https://github.com/diasurgical/DevilutionX/releases/download/$(DEVILUTIONX_VERSION)
DEVILUTIONX_SOURCE = devilutionx-src.tar.xz
DEVILUTIONX_LICENSE = Sustainable Use License 1.0
DEVILUTIONX_LICENSE_FILES = LICENSE.md
DEVILUTIONX_SUPPORTS_IN_SOURCE_BUILD = NO
DEVILUTIONX_DEPENDENCIES = sdl2 sdl2_image libpng fmt zlib bzip2 cairo xlib_libX11
# só um jogador (NONET: sem libsodium/asio/ZeroTier, mais leve); sem LTO (o plugin do gcc cruzado não é garantido);
# sem testes e sem Discord; bibliotecas do sistema onde o Buildroot tem (SDL2, SDL2_image, fmt, zlib, bzip2)
DEVILUTIONX_CONF_OPTS = -DNONET=ON -DBUILD_TESTING=OFF -DDISABLE_LTO=ON -DDISCORD_INTEGRATION=OFF \
	-DFETCHCONTENT_FULLY_DISCONNECTED=ON -DPIE=OFF \
	-DDEVILUTIONX_SYSTEM_SDL2=ON -DDEVILUTIONX_SYSTEM_SDL_IMAGE=ON -DDEVILUTIONX_SYSTEM_LIBFMT=ON \
	-DDEVILUTIONX_SYSTEM_ZLIB=ON -DDEVILUTIONX_SYSTEM_BZIP2=ON \
	-DDEVILUTIONX_SYSTEM_SDL_AUDIOLIB=OFF -DDEVILUTIONX_SYSTEM_SIMPLEINI=OFF \
	-DDEVILUTIONX_STATIC_SDL_AUDIOLIB=ON -DDEVILUTIONX_STATIC_SIMPLEINI=ON \
	-DCMAKE_DISABLE_FIND_PACKAGE_Gettext=ON

# o sdl2_image-config.cmake do SDL2_image 2.8 (autotools) traz libdir "/usr/lib" ABSOLUTO: no cross-compile o
# devilutionx linkava o /usr/lib/libSDL2_image.so do notebook (build 20261219-2233 quebrou). O finder do próprio
# DevilutionX tenta o CONFIG primeiro; aqui ele vai direto ao pkg-config, que devolve o caminho do staging.
define DEVILUTIONX_SDL_IMAGE_PELO_PKGCONFIG
	sed -i 's|^find_package(SDL2_image CONFIG)|# Brisa OS: sem o CONFIG (libdir absoluto do host)|' $(@D)/CMake/finders/FindSDL2_image.cmake
	grep -q '^# Brisa OS: sem o CONFIG' $(@D)/CMake/finders/FindSDL2_image.cmake
endef
DEVILUTIONX_POST_PATCH_HOOKS += DEVILUTIONX_SDL_IMAGE_PELO_PKGCONFIG

# tela nativa "faltam os arquivos do jogo" (estacao.h)
define DEVILUTIONX_TELA_DADOS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum \
		-o $(@D)/diablo-dados $(BR2_EXTERNAL_AINOL_PATH)/package/devilutionx/src/diablo-dados.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
endef
DEVILUTIONX_POST_BUILD_HOOKS += DEVILUTIONX_TELA_DADOS

# atalhos, ícones, metainfo e o README do próprio jogo ficam fora (a loja cria o atalho dela)
DEVILUTIONX_SEM_EXTRAS = usr/share/applications/devilutionx.desktop usr/share/applications/devilutionx-hellfire.desktop \
	usr/share/icons/hicolor/512x512/apps/devilutionx.png usr/share/icons/hicolor/512x512/apps/devilutionx-hellfire.png \
	usr/share/metainfo/devilutionx.metainfo.xml usr/share/diasurgical/devilutionx/README.txt

define DEVILUTIONX_INSTALA_EXTRAS
	$(INSTALL) -D -m 0755 $(@D)/diablo-dados $(TARGET_DIR)/usr/bin/diablo-dados
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/devilutionx/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/diablo.txt || exit 1; \
	done
	cd $(TARGET_DIR) && rm -f $(DEVILUTIONX_SEM_EXTRAS)
endef
DEVILUTIONX_POST_INSTALL_TARGET_HOOKS += DEVILUTIONX_INSTALA_EXTRAS

$(eval $(cmake-package))
