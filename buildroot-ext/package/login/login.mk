################################################################################
# login (Brisa Entrada, 15/12, PROTÓTIPO): tela de entrada no boot, direto no /dev/fb0 (sem X): escolhe a
# interface (Leve/Mobile) e o idioma, lembra a última escolha e entra sozinha em N s. Estudo e integração
# planejada: docs/21-login-e-vertentes.md. Ainda NÃO entra no build (sem "source" no buildroot-ext/Config.in).
################################################################################
LOGIN_VERSION = 0.1
LOGIN_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/login/src
LOGIN_SITE_METHOD = local
LOGIN_LICENSE = GPL-3.0+
LOGIN_DEPENDENCIES = cairo
define LOGIN_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/login $(@D)/login.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo) -lm $(TARGET_LDFLAGS)
endef
define LOGIN_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/login $(TARGET_DIR)/usr/sbin/brisa-entrada
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/login/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/login.txt || exit 1; \
	done
endef
$(eval $(generic-package))
