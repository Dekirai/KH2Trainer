"""Compare the three shipping byte arrays to the installed retail resources."""
import argparse
import hashlib
import re
import struct
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game_root", type=Path)
    args = parser.parse_args()
    data = args.game_root / "Modding/openkh/data/kh2"
    source = (Path(__file__).resolve().parents[3] / "src/KH2Trainer.Bridge/JafarRouteSnapshot.inl").read_text()
    pins = {
        name: bytes.fromhex(" ".join(re.findall(r"0x([A-F0-9]{2})", body)))
        for name, body in re.findall(r"constexpr BYTE (\w+)\[\] = \{([^}]+)\}", source)
    }
    objects = (data / "00objentry.bin").read_bytes()
    assert hashlib.sha256(objects).hexdigest() == "bdff8d46bdb71512792c3bdf352b8c7e1ca8c9aa1ab3c481f0f50f7259ad93a5"
    version, row_count = struct.unpack_from("<II", objects)
    assert (version, row_count) == (3, 1900)
    matches = [row for row, in struct.iter_unpack("96s", objects[8:8 + 96 * row_count])
               if struct.unpack_from("<I", row)[0] == 1593]
    assert matches == [pins["JafarObject"]]
    for language in ("us", "gr", "fr", "it", "sp"):
        room = (data / "ard" / language / "al14.ard").read_bytes()
        count = struct.unpack_from("<I", room, 4)[0]
        groups = {tag: room[offset:offset+size] for kind, _, tag, offset, size
                  in struct.iter_unpack("<HH4sII", room[16:16+count*16]) if kind == 12}
        for tag, name, serial, count in [(b"b_62", "CarpetPath", 381, 14), (b"b_63", "ShortPath", 493, 3)]:
            group = groups[tag]
            header = struct.pack("<HHI", serial, count, 0)
            assert group.count(header) == 1
            start = group.index(header)
            assert group[start:start + 8 + count * 12] == pins[name]
    print("Verified original object 1593 and both complete room 14 walk paths in all five locales.")


if __name__ == "__main__":
    main()
