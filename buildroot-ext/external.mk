include $(sort $(wildcard $(BR2_EXTERNAL_AINOL_PATH)/package/*/*.mk))

# MuPDF sem as fontes embutidas extras (CJK, Noto, SIL): a libmupdf caía de ~46 MB para alguns MB.
# Variável na linha de comando do make tem precedência sobre o XCFLAGS do ambiente.
MUPDF_MAKE_OPTS += XCFLAGS="$(TARGET_CFLAGS) -DTOFU -DTOFU_CJK -DTOFU_SIL -DTOFU_NOTO"
