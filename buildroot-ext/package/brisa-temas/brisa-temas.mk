################################################################################
# brisa-temas — Temas (24/12/2026, docs/36 §13 e §21, F5). SÓ PARA A LOJA (receita "temas"), nunca na imagem.
# Pacote só-dado: estilos dos apps em /usr/share/estacao/temas/<nome>.tema, lidos pelo tema_carrega() do estacao.h
# só quando estilo=<nome> os pede (formato no estacao.h, est_tema_le). Hoje: anos90 (o C98 que saiu do código).
# Sem o pacote, Configurações → Aparência → Estilo mostra "Mais estilos na Loja ›" e estilo=anos90 cai no Brisa.
################################################################################
BRISA_TEMAS_VERSION = 1.0
BRISA_TEMAS_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-temas/temas
BRISA_TEMAS_SITE_METHOD = local
BRISA_TEMAS_LICENSE = GPL-3.0+
define BRISA_TEMAS_INSTALL_TARGET_CMDS
	mkdir -p $(TARGET_DIR)/usr/share/estacao/temas
	$(INSTALL) -m 0644 $(@D)/*.tema $(TARGET_DIR)/usr/share/estacao/temas/
endef
$(eval $(generic-package))
