"""Cross-check the IDA control flow against the original Steam PE. This reads files only."""
from pathlib import Path
import argparse
import struct
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "enemy-material-sources-20261208" / "native"))
from original_pe import OriginalPE

def verify(image):
    pe = OriginalPE(image)
    def integer(rva): return struct.unpack("<i", pe.read(rva, 4))[0]
    def target(rva):
        assert pe.read(rva, 1) in (b"\xe8", b"\xe9"), hex(rva)
        return rva + 5 + integer(rva + 1)
    def expect(rva, value):
        raw = bytes.fromhex(value)
        assert pe.read(rva, len(raw)) == raw, hex(rva)
    # Ability 407 indexes a two-stage original jump table.
    case = pe.read(0x401AC8 + 407 - 391, 1)[0]
    entry = integer(0x401A5C + 4*case)
    expect(entry,"48 8b 05")
    assert entry + 7 + integer(entry + 3) == 0x2AE5760
    expect(entry+7,"f3 0f 10 80 60 01 00 00 f3 0f 58 43 6c f3 0f 11 43 6c")
    assert target(0x40151A) == target(0x401548) == 0x401730
    expect(0x3E9545,"48 89 05")
    assert 0x3E954C + integer(0x3E9548) == 0x2AE5760
    assert target(0x3DC303) == 0x3D7470
    expect(0x3DC308,"f3 0f 58 70 6c ff c7 83 ff 03")
    expect(0x3DC1CC,"c1 ea 09")
    expect(0x3DC2C3,"c1 e8 0a")
    assert 0x3DC19B + integer(0x3DC196) == 0x2A24E40
    expect(0x3DC345,"0f b7 4b 02 f3 48 0f 2a c2")
    expect(0x3DC359,"f3 0f 59 ce")
    expect(0x3DC362,"0f 2f c8 76 11")
    expect(0x3DC378,"48 83 c3 04")
    assert struct.unpack("<Q",pe.read(0x787E80+16,8))[0] == 0x14053DBA0
    assert target(0x53DC07) == 0x3DC170
    assert target(0x42C982) == 0x3B6170 and target(0x3B622B) == 0x3DC170
    print("Verified original ability dispatch, party accumulation, ordinary item gates, reaction and death paths, and per-slot comparison.")

if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game_exe",type=Path)
    verify(parser.parse_args().game_exe)
