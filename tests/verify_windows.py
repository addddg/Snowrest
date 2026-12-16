"""Check the new Windows binaries without requiring Apple build products."""
import struct
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
DIST=ROOT/"dist/1.1.0"
U=struct.unpack_from

def verify_windows():
    for arch,cpu in [("x64",0x8664),("x86",0x14c),("arm64",0xaa64)]:
        data=(DIST/f"Windows-{arch}/Snowrest.exe").read_bytes()
        pe=U("<I",data,60)[0]
        assert data[pe:pe+4]==b"PE\0\0"
        assert U("<H",data,pe+4)[0]==cpu
        assert U("<H",data,pe+92)[0]==2, "must be Windows GUI"
        assert b"asInvoker" in data and b"PerMonitorV2" in data
        assert b"\x89PNG\r\n\x1a\n" in data
        assert b"libstdc++-6.dll" not in data and b"libgcc_s" not in data
        assert b"c:\\users\\" not in data.lower() and b"d:\\users\\" not in data.lower()
        assert data.count(b"\x89PNG\r\n\x1a\n")>=6
        assert "1.1.0".encode("utf-16le") in data
        for name in ("idle","step","cheer","sleep","float"):
            assert (ROOT/"assets/pets"/(name+".png")).read_bytes() in data
        for enc in ("utf-8","utf-16le"):
            for item in (str(ROOT),str(Path.home())):
                assert item.encode(enc).lower() not in data.lower()
        print(f"OK   Windows {arch} GUI, {len(data)} bytes, DPI and asInvoker manifest")

if __name__=="__main__":
    verify_windows()
