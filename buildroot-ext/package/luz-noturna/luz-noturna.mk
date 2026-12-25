################################################################################
# luz-noturna — Brisa Luz noturna (C8, docs/28): tons quentes e brilho por horário. 0.1 21/12/2026.
# O xrandr --gamma não funciona no A13 (sun4i-drm sem tabela de gamma): usa a matriz de correção de cor do display
# backend pelo /dev/mem (detalhes no luz-noturna.c). Vai NA IMAGEM: serviço + teste (luz-noturna-teste).
################################################################################
LUZ_NOTURNA_VERSION = 0.1
LUZ_NOTURNA_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/luz-noturna/src
LUZ_NOTURNA_SITE_METHOD = local
LUZ_NOTURNA_LICENSE = GPL-3.0+
define LUZ_NOTURNA_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -o $(@D)/luz-noturna $(@D)/luz-noturna.c $(TARGET_LDFLAGS)
endef
define LUZ_NOTURNA_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/luz-noturna $(TARGET_DIR)/usr/bin/luz-noturna
	$(INSTALL) -D -m 0755 $(@D)/luz-noturna-teste $(TARGET_DIR)/usr/bin/luz-noturna-teste
	$(INSTALL) -D -m 0755 $(BR2_EXTERNAL_AINOL_PATH)/package/luz-noturna/S90luz-noturna $(TARGET_DIR)/etc/init.d/S90luz-noturna
	# ícone de cortina (24/12, docs/36 §10.3; gerado por scripts/icones-cortina.py)
	$(INSTALL) -D -m 0644 $(BR2_EXTERNAL_AINOL_PATH)/package/luz-noturna/extra/cortina/sistema/luz.png $(TARGET_DIR)/usr/share/estacao/cortina/sistema/luz.png
endef
$(eval $(generic-package))
