################################################################################
# brisa-fontes — Fontes extras (24/12/2026, docs/36 §8.2 e §13). SÓ PARA A LOJA (receita "fontes"), nunca na imagem.
# Baixa os mesmos arquivos dos pacotes dejavu, liberation e cantarell do Buildroot, mas NÃO depende deles: o
# dejavu está na imagem (o post-fakeroot.sh deixa só Sans e Sans Mono) e o liberation/cantarell levariam todas as
# variantes. Aqui entram só regular + negrito de 4 famílias (~3 MB, ~1,5 MB no pacote), com as licenças.
# A lista para o seletor (Configurações → Aparência → Fonte) é a fontes.lista desta pasta (formato no docs/36).
################################################################################
BRISA_FONTES_VERSION = 1.0
BRISA_FONTES_SOURCE = dejavu-fonts-ttf-2.37.tar.bz2
BRISA_FONTES_SITE = https://sourceforge.net/projects/dejavu/files/dejavu/2.37
BRISA_FONTES_EXTRA_DOWNLOADS = \
	https://github.com/liberationfonts/liberation-fonts/files/7261482/liberation-fonts-ttf-2.1.5.tar.gz \
	https://download.gnome.org/sources/cantarell-fonts/0.0/cantarell-fonts-0.0.25.tar.xz
BRISA_FONTES_EXTRACT_DEPENDENCIES = $(BR2_XZCAT_HOST_DEPENDENCY)
BRISA_FONTES_LICENSE = Bitstream-Vera (DejaVu; mudanças da DejaVu em domínio público), OFL-1.1 (Liberation, Cantarell)
BRISA_FONTES_LICENSE_FILES = LICENSE liberation/LICENSE cantarell/COPYING

define BRISA_FONTES_EXTRACT_CMDS
	$(BZCAT) $(BRISA_FONTES_DL_DIR)/dejavu-fonts-ttf-2.37.tar.bz2 | $(TAR) -x --strip-components=1 -C $(@D)
	mkdir -p $(@D)/liberation $(@D)/cantarell
	$(ZCAT) $(BRISA_FONTES_DL_DIR)/liberation-fonts-ttf-2.1.5.tar.gz | $(TAR) -x --strip-components=1 -C $(@D)/liberation
	$(XZCAT) $(BRISA_FONTES_DL_DIR)/cantarell-fonts-0.0.25.tar.xz | $(TAR) -x --strip-components=1 -C $(@D)/cantarell
endef

BRISA_FONTES_DIR_ALVO = $(TARGET_DIR)/usr/share/fonts/brisa-extras
define BRISA_FONTES_INSTALL_TARGET_CMDS
	mkdir -p $(BRISA_FONTES_DIR_ALVO)/licencas
	$(INSTALL) -m 0644 $(@D)/ttf/DejaVuSansCondensed.ttf $(@D)/ttf/DejaVuSansCondensed-Bold.ttf \
		$(@D)/ttf/DejaVuSerif.ttf $(@D)/ttf/DejaVuSerif-Bold.ttf \
		$(@D)/liberation/LiberationSans-Regular.ttf $(@D)/liberation/LiberationSans-Bold.ttf \
		$(@D)/cantarell/otf/Cantarell-Regular.otf $(@D)/cantarell/otf/Cantarell-Bold.otf \
		$(BRISA_FONTES_DIR_ALVO)/
	$(INSTALL) -m 0644 $(@D)/LICENSE $(BRISA_FONTES_DIR_ALVO)/licencas/DejaVu-LICENSE
	$(INSTALL) -m 0644 $(@D)/liberation/LICENSE $(BRISA_FONTES_DIR_ALVO)/licencas/Liberation-LICENSE
	$(INSTALL) -m 0644 $(@D)/cantarell/COPYING $(BRISA_FONTES_DIR_ALVO)/licencas/Cantarell-COPYING
	$(INSTALL) -D -m 0644 $(BRISA_FONTES_PKGDIR)/fontes.lista $(TARGET_DIR)/usr/share/estacao/fontes.lista
endef

$(eval $(generic-package))
