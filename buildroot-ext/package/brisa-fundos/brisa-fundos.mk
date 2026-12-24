################################################################################
# brisa-fundos — Planos de fundo (23/12/2026, docs/34 §10). SÓ PARA A LOJA (receita "fundos"), nunca na imagem.
# As imagens vêm de privado/fundos/imagens (fora do GitHub): o scripts/03 copia para $WORK/privado-fundos.
# Sem a pasta (PUBLICO=1, cópia do GitHub), o pacote sai vazio (só o LEIA-ME).
# Direitos: imagens baixadas sem licença clara (uso particular) + Hubble (NASA/ESA, CC BY 4.0): não redistribuir.
################################################################################
BRISA_FUNDOS_VERSION = 1.0
BRISA_FUNDOS_SITE = $(BR2_EXTERNAL_AINOL_PATH)/../privado-fundos
BRISA_FUNDOS_SITE_METHOD = local
BRISA_FUNDOS_LICENSE = Proprietary (uso particular), CC-BY-4.0 (Hubble)
BRISA_FUNDOS_REDISTRIBUTE = NO
define BRISA_FUNDOS_INSTALL_TARGET_CMDS
	mkdir -p $(TARGET_DIR)/usr/share/brisa-fundos
	if [ -d $(@D)/imagens ]; then \
		$(INSTALL) -m 0644 $(@D)/imagens/[0-9]*.jpg $(@D)/imagens/creditos.txt $(TARGET_DIR)/usr/share/brisa-fundos/ && \
		p=$$(head -1 $(@D)/imagens/creditos.txt | cut -f1) && p=$${p%.jpg} && \
		ln -sf $$p.jpg $(TARGET_DIR)/usr/share/brisa-fundos/padrao.jpg && \
		ln -sf $$p-retrato.jpg $(TARGET_DIR)/usr/share/brisa-fundos/padrao-retrato.jpg; \
	else echo "brisa-fundos: sem privado-fundos/imagens (cópia pública): pacote vazio" > $(TARGET_DIR)/usr/share/brisa-fundos/LEIA-ME; fi
endef
$(eval $(generic-package))
