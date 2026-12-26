"""Validate and package a PicoCalc motherboard BIOS for F4. Never open a serial port or a block device."""
from pathlib import Path
from struct import pack, unpack_from
from zlib import crc32

def package(data, version):
    if not (268 <= len(data) <= 47*1024 and len(data)%2==0):
        raise ValueError("outside slot")
    v=unpack_from('<59I',data)
    if v[0]!=0x20005000 or not all(v[n] for n in (1,15,39,47,48)):
        raise ValueError("stack or vector table")
    if any(not (a&1 and 0x800410c<=a<0x8004000+len(data)) for a in v[1:] if a):
        raise ValueError("image not linked for this slot")
    h=pack('<4sBBHIII', b'PCR1',0x41,1,version,0x08004000,len(data),crc32(data))
    return h+pack('<I',crc32(h))+data

if __name__=="__main__":
    import sys
    d=Path(sys.argv[1])
    app=(d/'app.bin').read_bytes()
    (d/'UPDATE.PCR').write_bytes(package(app,0x1907))
    print("RD7",len(app),"B, free",48128-len(app),"B, PCR",24+len(app),"B")
