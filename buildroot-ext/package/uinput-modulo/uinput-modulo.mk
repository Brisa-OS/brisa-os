################################################################################
# uinput-modulo: /dev/uinput como módulo, sem trocar o kernel (15/12).
# O kernel da NAND (#3, 29/11) não tem CONFIG_INPUT_UINPUT; trocar o kernel exige o cabo. Sem MODVERSIONS e sem
# assinatura, um módulo compilado contra a mesma árvore (6.12.119) carrega no kernel em uso. O fonte é o próprio
# drivers/input/misc/uinput.c da árvore do Buildroot, compilado fora da árvore (kernel-module).
################################################################################
UINPUT_MODULO_VERSION = 1.0
UINPUT_MODULO_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/uinput-modulo/src
UINPUT_MODULO_SITE_METHOD = local
UINPUT_MODULO_LICENSE = GPL-2.0
UINPUT_MODULO_DEPENDENCIES = linux
define UINPUT_MODULO_COPIA_FONTE
	sed 's|"../input-compat.h"|"input-compat.h"|' $(LINUX_DIR)/drivers/input/misc/uinput.c > $(@D)/uinput.c
	cp $(LINUX_DIR)/drivers/input/input-compat.h $(@D)/
endef
UINPUT_MODULO_PRE_BUILD_HOOKS += UINPUT_MODULO_COPIA_FONTE
# carregado no boot pelo S30modules (lista de módulos)
$(eval $(kernel-module))
$(eval $(generic-package))
