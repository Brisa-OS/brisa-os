################################################################################
# corsixth — motor livre do Theme Hospital (19/12/2026). Os dados do jogo original NÃO vêm aqui:
# o lançador (receita "corsixth", jogo-hospital) procura em /mnt/cartao/Jogos/ThemeHospital e no Início.
################################################################################
CORSIXTH_VERSION = 0.70.3
CORSIXTH_SITE = $(call github,CorsixTH,CorsixTH,v$(CORSIXTH_VERSION))
CORSIXTH_LICENSE = MIT
CORSIXTH_LICENSE_FILES = LICENSE.txt
CORSIXTH_SUPPORTS_IN_SOURCE_BUILD = NO
# Lua 5.4 (o LuaJIT no ARM de 32 bits exige gcc-multilib no notebook; fica como melhoria, docs/03)
CORSIXTH_DEPENDENCIES = lua lpeg luafilesystem sdl2 sdl2_mixer freetype libpng zlib cairo xlib_libX11
# sem vídeos (o CorsixTH 0.70 exige FFmpeg >= 5.1; o nosso é 4.4), sem MIDI por dispositivo (RtMidi),
# sem procurar atualização (curl). Fonte para os acentos: DejaVu da imagem.
CORSIXTH_CONF_OPTS = -DWITH_MOVIES=OFF -DWITH_UPDATE_CHECK=OFF -DWITH_MIDI_DEVICE=OFF -DWITH_LUAJIT=OFF \
	-DSEARCH_LOCAL_DATADIRS=OFF -DUSE_SOURCE_DATADIRS=OFF -DBUILD_ANIMVIEW=OFF -DBUILD_TOOLS=OFF \
	-DENABLE_UNIT_TESTS=OFF -DFETCH_SOUNDFONT=OFF -DFETCH_UNICODE_FONT=OFF \
	-DWITH_FONT=/usr/share/fonts/dejavu/DejaVuSans.ttf \
	-DCMAKE_DISABLE_FIND_PACKAGE_RtMidi=ON -DCMAKE_DISABLE_FIND_PACKAGE_FFmpeg=ON

# tela nativa "faltam os arquivos do jogo" (estacao.h)
define CORSIXTH_TELA_DADOS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum \
		-o $(@D)/hospital-dados $(BR2_EXTERNAL_AINOL_PATH)/package/corsixth/src/hospital-dados.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
endef
CORSIXTH_POST_BUILD_HOOKS += CORSIXTH_TELA_DADOS

# o atalho, o ícone svg, o metainfo e o manual do próprio jogo ficam fora do pacote (a loja cria o atalho dela)
CORSIXTH_SEM_EXTRAS = usr/share/applications/com.corsixth.corsixth.desktop \
	usr/share/metainfo/com.corsixth.corsixth.metainfo.xml \
	usr/share/icons/hicolor/scalable/apps/corsix-th.svg usr/share/man/man6/corsix-th.6

define CORSIXTH_INSTALA_EXTRAS
	$(INSTALL) -D -m 0755 $(@D)/hospital-dados $(TARGET_DIR)/usr/bin/hospital-dados
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/corsixth/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/hospital.txt || exit 1; \
	done
	cd $(TARGET_DIR) && rm -f $(CORSIXTH_SEM_EXTRAS)
endef
CORSIXTH_POST_INSTALL_TARGET_HOOKS += CORSIXTH_INSTALA_EXTRAS

$(eval $(cmake-package))
