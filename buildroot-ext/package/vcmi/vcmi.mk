################################################################################
# vcmi — motor livre do Heroes of Might and Magic III (19/12/2026). Os dados do jogo original NÃO vêm aqui:
# o lançador (receita "vcmi", jogo-heroes3) procura em /mnt/cartao/Jogos/Heroes3 e no Início.
# Só o cliente (o servidor roda dentro dele); sem launcher/editor (Qt), sem vídeos (FFmpeg), sem Lua/ERM,
# sem as IAs MMAI (onnxruntime) e Nullkiller2: ficam Nullkiller (mapa), BattleAI e StupidAI (combate).
################################################################################
VCMI_VERSION = 1.7.5
VCMI_SITE = $(call github,vcmi,vcmi,$(VCMI_VERSION))
VCMI_LICENSE = GPL-2.0+
VCMI_LICENSE_FILES = license.txt
VCMI_SUPPORTS_IN_SOURCE_BUILD = NO
# o FuzzyLite é submódulo (o tarball do GitHub vem sem ele): commit fixado pela tag 1.7.5
VCMI_FL = 13b3122f5c353c0389ed4e66041d548c44ec9df6
VCMI_EXTRA_DOWNLOADS = https://github.com/fuzzylite/fuzzylite/archive/$(VCMI_FL)/fuzzylite-$(VCMI_FL).tar.gz
define VCMI_FUZZYLITE
	rm -rf $(@D)/AI/FuzzyLite && mkdir -p $(@D)/AI/FuzzyLite
	gzip -dc $(VCMI_DL_DIR)/fuzzylite-$(VCMI_FL).tar.gz | tar -x --strip-components=1 -C $(@D)/AI/FuzzyLite
endef
VCMI_POST_EXTRACT_HOOKS += VCMI_FUZZYLITE
VCMI_DEPENDENCIES = boost zlib minizip-zlib tbb libsquish sdl2 sdl2_image sdl2_mixer sdl2_ttf cairo xlib_libX11
VCMI_CONF_OPTS = -DENABLE_LAUNCHER=OFF -DENABLE_EDITOR=OFF -DENABLE_SERVER=OFF -DENABLE_LOBBY=OFF \
	-DENABLE_VIDEO=OFF -DENABLE_LUA=OFF -DENABLE_ERM=OFF -DENABLE_TEST=OFF -DENABLE_DISCORD=OFF \
	-DENABLE_MMAI=OFF -DENABLE_NULLKILLER2_AI=OFF -DENABLE_TRANSLATIONS=OFF -DENABLE_INNOEXTRACT=OFF \
	-DENABLE_GITVERSION=OFF -DENABLE_GOLDMASTER=ON -DENABLE_PCH=OFF -DENABLE_CCACHE=OFF \
	-DENABLE_COLORIZED_COMPILER_OUTPUT=OFF -DFORCE_BUNDLED_FL=ON -DCOPY_CONFIG_ON_BUILD=OFF \
	-DCMAKE_INSTALL_BINDIR=bin -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_DATAROOTDIR=share
# sem -g: o libvcmi passa de 100 MB com símbolos (o Buildroot já remove na instalação, mas a compilação pesa)
VCMI_CONF_OPTS += -DCMAKE_BUILD_TYPE=Release
# 21/12 REV 4: a REV 3 caía (SIGSEGV no 1º turno da IA, PlayerState::getHeroes); voltou à compilação da REV 2
# (Release do Buildroot = -O2 -DNDEBUG, vfpv3). O -mfpu=neon segue suspeito (bisseção no docs/03); não religar sem teste.

# tela nativa "faltam os arquivos do jogo" (estacao.h)
define VCMI_TELA_DADOS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum \
		-o $(@D)/heroes3-dados $(BR2_EXTERNAL_AINOL_PATH)/package/vcmi/src/heroes3-dados.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
endef
VCMI_POST_BUILD_HOOKS += VCMI_TELA_DADOS

# o atalho e os ícones do próprio jogo ficam fora (a loja cria o atalho dela)
define VCMI_INSTALA_EXTRAS
	$(INSTALL) -D -m 0755 $(@D)/heroes3-dados $(TARGET_DIR)/usr/bin/heroes3-dados
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/vcmi/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/heroes3.txt || exit 1; \
	done
	rm -rf $(TARGET_DIR)/usr/share/applications/vcmi*.desktop $(TARGET_DIR)/usr/share/icons/hicolor/*/apps/vcmi*
	rm -f $(TARGET_DIR)/usr/share/metainfo/eu.vcmi.VCMI.metainfo.xml
	# o libvcmi mora em usr/lib/vcmi (RPATH do binário); o link em usr/lib deixa o ld.so e o "loja.py verificar"
	# acharem a biblioteca pelo caminho padrão
	ln -sf vcmi/libvcmi.so $(TARGET_DIR)/usr/lib/libvcmi.so
	# sem o Nullkiller2 (ENABLE_NULLKILLER2_AI=OFF, mais pesado): a IA de aventura padrão passa a ser o Nullkiller.
	# Com o padrão do VCMI 1.7 (Nullkiller2) o jogo abortava ao terminar de carregar o mapa (Alan, 20/12:
	# "Cannot open dynamic library libNullkiller2.so", SIGABRT na thread runNetwork)
	sed -i 's/"default" : "Nullkiller2"/"default" : "Nullkiller"/' $(TARGET_DIR)/usr/share/vcmi/config/schemas/settings.json
	! grep -q '"default" : "Nullkiller2"' $(TARGET_DIR)/usr/share/vcmi/config/schemas/settings.json
endef
VCMI_POST_INSTALL_TARGET_HOOKS += VCMI_INSTALA_EXTRAS

# 21/12 (Alan: "maior e mais leve"): padrões do tablet no esquema de configuração. Valem só para chaves que o
# settings.json do jogador NÃO tem (o VCMI completa com os padrões do esquema), então não sobrescrevem a escolha dele:
#   mapa com zoom 125% (tileZoom 40; a pinça continua), fontes TTF 1,2x, escala fixa 80% (o máximo em 800x480 com o
#   mínimo lógico 800x600), 20 q/s, batalha mais rápida (speedFactor 4) sem sombra do mouse nem alcance destacado.
# IA Nullkiller (todas as dificuldades): busca mais curta por turno (main 10->5, scout 5->3, maxPass 30->15).
VCMI_ESQ = $(TARGET_DIR)/usr/share/vcmi/config/schemas/settings.json
VCMI_NKAI = $(TARGET_DIR)/usr/share/vcmi/config/ai/nkai/nkai-settings.json
define VCMI_PADROES_TABLET
	sed -i -e '/"tileZoom" : {/,/default/ s/"default" : 32/"default" : 40/' \
	       -e '/"fontScalingFactor" : {/,/default/ s/"default" : 1$$/"default" : 1.2/' \
	       -e '/"targetfps" : {/,/default/ s/"default" : 60/"default" : 20/' \
	       -e 's/"default" : \[ { "domain" : "global", "level" : "trace" }, { "domain" : "rng", "level" : "info" } \]/"default" : [ { "domain" : "global", "level" : "info" }, { "domain" : "rng", "level" : "info" } ]/' $(VCMI_ESQ)
	grep -q '"default" : \[ { "domain" : "global", "level" : "info" }' $(VCMI_ESQ)
	for k in '"tileZoom" : {' '"fontScalingFactor" : {' '"targetfps" : {'; do \
		grep -A3 -F "$$k" $(VCMI_ESQ) | grep -qE '"default" : (40|1.2|20)$$' || { echo "vcmi: padrão não aplicado: $$k"; exit 1; }; done
	# REV 4: fora a escala 80%, a batalha rápida e os limites do NK1 da REV 3 (suspeitos do crash; docs/03 21/12)
endef
VCMI_POST_INSTALL_TARGET_HOOKS += VCMI_PADROES_TABLET

$(eval $(cmake-package))
