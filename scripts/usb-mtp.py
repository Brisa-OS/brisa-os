#!/usr/bin/env python3
"""usb-mtp.py (24/12, A14): cliente MTP mínimo pela libmtp do notebook (sem sudo, sem montar nada), para os testes dos
modos USB do tablet (scripts/teste-usb.sh). Acha o tablet (0525:a4a7), lista os armazenamentos e, se pedido, envia um
arquivo para uma pasta e o traz de volta.
  usb-mtp.py lista
  usb-mtp.py envia ARQ "Cartão/Downloads"     → imprime "enviado <id>" e "trazido <sha256>"
LIBMTP_DEBUG=4 (USB) / 1 (PTP) para depurar. Saída 0 = ok; 2 = tablet não achado; 3 = não abriu; 4 = falha na cópia.
"""
import ctypes as C, ctypes.util, hashlib, os, sys, tempfile

lib = C.CDLL(ctypes.util.find_library("mtp") or "libmtp.so.9")

class Entry(C.Structure):
    _fields_ = [("vendor", C.c_char_p), ("vendor_id", C.c_uint16), ("product", C.c_char_p),
                ("product_id", C.c_uint16), ("device_flags", C.c_uint32)]
class Raw(C.Structure):
    _fields_ = [("device_entry", Entry), ("bus_location", C.c_uint32), ("devnum", C.c_uint8)]
class Storage(C.Structure): pass
Storage._fields_ = [("id", C.c_uint32), ("StorageType", C.c_uint16), ("FilesystemType", C.c_uint16),
                    ("AccessCapability", C.c_uint16), ("MaxCapacity", C.c_uint64), ("FreeSpaceInBytes", C.c_uint64),
                    ("FreeSpaceInObjects", C.c_uint64), ("StorageDescription", C.c_char_p),
                    ("VolumeIdentifier", C.c_char_p), ("next", C.POINTER(Storage)), ("prev", C.POINTER(Storage))]
class File(C.Structure): pass
File._fields_ = [("item_id", C.c_uint32), ("parent_id", C.c_uint32), ("storage_id", C.c_uint32),
                 ("filename", C.c_char_p), ("filesize", C.c_uint64), ("modificationdate", C.c_long),
                 ("filetype", C.c_int), ("next", C.POINTER(File))]

lib.LIBMTP_Init.restype = None
lib.LIBMTP_Detect_Raw_Devices.argtypes = [C.POINTER(C.POINTER(Raw)), C.POINTER(C.c_int)]
lib.LIBMTP_Open_Raw_Device_Uncached.restype = C.c_void_p
lib.LIBMTP_Open_Raw_Device_Uncached.argtypes = [C.POINTER(Raw)]
lib.LIBMTP_Get_Storage.argtypes = [C.c_void_p, C.c_int]
lib.LIBMTP_Get_Files_And_Folders.restype = C.POINTER(File)
lib.LIBMTP_Get_Files_And_Folders.argtypes = [C.c_void_p, C.c_uint32, C.c_uint32]
lib.LIBMTP_Send_File_From_File.argtypes = [C.c_void_p, C.c_char_p, C.POINTER(File), C.c_void_p, C.c_void_p]
lib.LIBMTP_Get_File_To_File.argtypes = [C.c_void_p, C.c_uint32, C.c_char_p, C.c_void_p, C.c_void_p]
lib.LIBMTP_Delete_Object.argtypes = [C.c_void_p, C.c_uint32]
lib.LIBMTP_Release_Device.argtypes = [C.c_void_p]
lib.LIBMTP_new_file_t.restype = C.POINTER(File)
lib.LIBMTP_Dump_Errorstack.argtypes = [C.c_void_p]

# struct LIBMTP_mtpdevice_t: object_bitsize(u8), params*, usbinfo*, storage* (o resto não interessa)
class Dev(C.Structure):
    _fields_ = [("object_bitsize", C.c_uint8), ("params", C.c_void_p), ("usbinfo", C.c_void_p),
                ("storage", C.POINTER(Storage))]

def sha(p):
    return hashlib.sha256(open(p, "rb").read()).hexdigest()

def abre():
    lib.LIBMTP_Init()
    devs = C.POINTER(Raw)(); n = C.c_int(0)
    lib.LIBMTP_Detect_Raw_Devices(C.byref(devs), C.byref(n))
    for i in range(n.value):
        e = devs[i].device_entry
        if e.vendor_id == 0x0525 and e.product_id == 0xa4a7:
            d = lib.LIBMTP_Open_Raw_Device_Uncached(C.byref(devs[i]))
            if not d:
                print("não abriu o dispositivo MTP"); sys.exit(3)
            return d
    print("tablet MTP não achado (%d dispositivos MTP)" % n.value); sys.exit(2)

def armazenamentos(d):
    lib.LIBMTP_Get_Storage(d, 0)
    s = C.cast(d, C.POINTER(Dev)).contents.storage; out = []
    while s:
        st = s.contents
        out.append((st.id, (st.StorageDescription or b"").decode(), st.MaxCapacity, st.FreeSpaceInBytes))
        s = st.next
    return out

def acha_pasta(d, sid, caminho):
    pai = 0xFFFFFFFF
    for parte in [p for p in caminho.split("/") if p]:
        f = lib.LIBMTP_Get_Files_And_Folders(d, sid, pai); achou = None
        while f:
            if f.contents.filename and f.contents.filename.decode() == parte and f.contents.filetype == 0:
                achou = f.contents.item_id
            f = f.contents.next
        if achou is None:
            return None
        pai = achou
    return pai

def main():
    if len(sys.argv) < 2:
        print(__doc__); return 1
    d = abre()
    st = armazenamentos(d)
    for sid, nome, cap, livre in st:
        print("armazenamento %08x %s %d MB livres de %d MB" % (sid, nome, livre >> 20, cap >> 20))
    if sys.argv[1] == "envia":
        arq, destino = sys.argv[2], sys.argv[3]
        nome_st, _, resto = destino.partition("/")
        sid = next((s[0] for s in st if s[1] == nome_st), None)
        if sid is None:
            print("armazenamento %s não existe" % nome_st); return 4
        pasta = acha_pasta(d, sid, resto) if resto else 0
        if pasta is None:
            print("pasta %s não existe" % resto); return 4
        f = lib.LIBMTP_new_file_t()
        f.contents.filename = os.path.basename(arq).encode()
        f.contents.filesize = os.path.getsize(arq)
        f.contents.parent_id = pasta if resto else 0
        f.contents.storage_id = sid
        f.contents.filetype = 44  # LIBMTP_FILETYPE_UNKNOWN
        r = lib.LIBMTP_Send_File_From_File(d, arq.encode(), f, None, None)
        if r != 0:
            lib.LIBMTP_Dump_Errorstack(d); print("falha ao enviar"); return 4
        print("enviado %d" % f.contents.item_id)
        tmp = tempfile.mktemp(prefix="usb-mtp-volta-")
        r = lib.LIBMTP_Get_File_To_File(d, f.contents.item_id, tmp.encode(), None, None)
        if r != 0:
            lib.LIBMTP_Dump_Errorstack(d); print("falha ao trazer"); return 4
        print("trazido %s" % sha(tmp)); os.unlink(tmp)
    lib.LIBMTP_Release_Device(d)
    return 0

if __name__ == "__main__":
    sys.exit(main())
