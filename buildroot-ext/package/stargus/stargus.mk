################################################################################
# stargus — scripts livres do StarCraft para o Stratagus (19/12/2026). Nada é compilado do Stargus aqui:
# o startool (extrator dos dados do CD) roda num PC (ver projetos/brisa-jogos/starcraft/LEIA-ME.md).
# O tablet recebe só os scripts (que precisam casar com a versão do Stratagus) e a tela "faltam os
# arquivos" (starcraft-dados). O lançador (receita "starcraft", jogo-starcraft) junta os scripts com os
# dados extraídos no cartão (Jogos/StarCraft).
################################################################################
STARGUS_VERSION = b6b90dceb7d327909987580d680b8241bedd568b
STARGUS_SITE = $(call github,Wargus,stargus,$(STARGUS_VERSION))
STARGUS_LICENSE = GPL-2.0
STARGUS_LICENSE_FILES = COPYING
STARGUS_DEPENDENCIES = stratagus cairo xlib_libX11

STARGUS_DIR_ALVO = /usr/share/games/stratagus/stargus

define STARGUS_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum \
		-o $(@D)/starcraft-dados $(BR2_EXTERNAL_AINOL_PATH)/package/stargus/src/starcraft-dados.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
endef

define STARGUS_INSTALL_TARGET_CMDS
	$(INSTALL) -d $(TARGET_DIR)$(STARGUS_DIR_ALVO)
	cp -a $(@D)/scripts $(TARGET_DIR)$(STARGUS_DIR_ALVO)/
	$(INSTALL) -D -m 0644 $(@D)/contrib/fog.png $(TARGET_DIR)$(STARGUS_DIR_ALVO)/contrib/fog.png
	$(INSTALL) -D -m 0644 $(@D)/contrib/transparent.png $(TARGET_DIR)$(STARGUS_DIR_ALVO)/contrib/transparent.png
	$(INSTALL) -D -m 0644 $(@D)/mpqlist.txt $(TARGET_DIR)$(STARGUS_DIR_ALVO)/mpqlist.txt
	$(INSTALL) -D -m 0755 $(@D)/starcraft-dados $(TARGET_DIR)/usr/bin/starcraft-dados
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/stargus/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/starcraft.txt || exit 1; \
	done
endef

$(eval $(generic-package))
