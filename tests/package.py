"""Linux host integration test: python3 tests/package.py vendor.zip"""
import ctypes as c
import hashlib
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zipfile

root = Path(__file__).resolve().parents[1]
board = "bdwlan_wcn785x_2p0_ncm865.elf"
u8p = c.POINTER(c.c_uint8)

class Span(c.Structure):
    _fields_ = [("bytes", u8p), ("size", c.c_size_t)]

class Mapping(c.Structure):
    _fields_ = [("cpu", u8p), ("capacity", c.c_size_t), ("address", c.c_uint64)]

def check_image(prepare, data):
    segment = 512 * 1024
    chunks = [data[i:i+segment] for i in range(0, len(data), segment)]
    buffers = [(c.c_uint8 * len(chunk))() for chunk in chunks]
    maps = (Mapping * len(chunks))(*[
        Mapping(buf, len(buf), 0x100000000 + 2 * segment * i)
        for i, buf in enumerate(buffers)])
    image = Span((c.c_uint8 * len(data)).from_buffer_copy(data), len(data))
    vector = (c.c_uint8 * (16 * len(chunks)))()
    maps[-1].capacity -= 1
    assert prepare(image, maps, len(maps), vector, len(vector)) != 0
    assert not any(vector) and not any(buffers[0])
    maps[-1].capacity += 1
    assert prepare(image, maps, len(maps), vector, len(vector)) == 0
    for i, (buf, chunk) in enumerate(zip(buffers, chunks)):
        assert bytes(buf) == chunk
        assert struct.unpack_from("<QQ", vector, 16*i) == (maps[i].address, len(chunk))
    return len(chunks), len(chunks[-1])

with zipfile.ZipFile(sys.argv[1]) as archive, tempfile.TemporaryDirectory() as work:
    lib = Path(work) / "bhie.so"
    subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-fPIC",
                    "-shared", str(root/"src/bhie.c"), "-o", str(lib)], check=True)
    prepare = c.CDLL(str(lib)).WcnPrepareBhie
    prepare.argtypes = [Span, c.POINTER(Mapping), c.c_size_t, u8p, c.c_size_t]
    prepare.restype = c.c_int
    name = "New/Wlan/"
    fw = archive.read(name + "wlanfw20.mbn")
    bdf = archive.read(name + board)
    print(name, "segments / final length:", check_image(prepare, fw))
    print("firmware sha256:", hashlib.sha256(fw).hexdigest())
    print("board sha256:", hashlib.sha256(bdf).hexdigest())
