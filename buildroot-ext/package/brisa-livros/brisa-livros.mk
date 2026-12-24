################################################################################
# brisa-livros — Brisa Livros (C5, docs/28): leitor de EPUB/FB2/CBZ em tela cheia que lembra a página (libmupdf).
# 0.1 21/12/2026. livros-teste: teste automático no tablet (uinput; cria EPUB/CBZ de teste; /tmp/livros-teste.txt).
# App da loja; a libmupdf é a mesma do app "Documentos PDF" (vira biblioteca compartilhada bib-mupdf).
################################################################################
BRISA_LIVROS_VERSION = 0.2
BRISA_LIVROS_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-livros/src
BRISA_LIVROS_SITE_METHOD = local
BRISA_LIVROS_LICENSE = AGPL-3.0+
BRISA_LIVROS_DEPENDENCIES = xlib_libX11 xlib_libXtst xlib_libXi cairo mupdf host-pkgconf
define BRISA_LIVROS_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/livros $(@D)/livros.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lmupdf -lm $(TARGET_LDFLAGS)
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-unused-function -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/livros-teste $(@D)/livros-teste.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo x11 xtst xi) -lm $(TARGET_LDFLAGS)
endef
define BRISA_LIVROS_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/livros $(TARGET_DIR)/usr/bin/livros
	$(INSTALL) -D -m 0755 $(@D)/livros-teste $(TARGET_DIR)/usr/bin/livros-teste
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-livros/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/livros.txt || exit 1; \
	done
endef
$(eval $(generic-package))
