from hashlib import sha256
from pathlib import Path
import struct


class OriginalPE:
    def __init__(self, path):
        self.data = Path(path).read_bytes()
        if sha256(self.data).hexdigest() != '9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed':
            raise ValueError("Unexpected KH2 original executable")
        dos = struct.unpack_from('<I', self.data, 0x3c)[0]
        count = struct.unpack_from('<H', self.data, dos+6)[0]
        start = dos+24+struct.unpack_from('<H', self.data, dos+20)[0]
        self.sections = []
        for i in range(count):
            entry = start+i*40
            length, rva, size, offset = struct.unpack_from('<4I', self.data, entry+8)
            flags = struct.unpack_from('<I', self.data, entry+36)[0]
            self.sections.append((rva, size, offset, length, flags))

    def read(self, rva, size):
        for section, raw_size, file_offset, _, _ in self.sections:
            if section <= rva and rva+size <= section+raw_size:
                pos = file_offset+rva-section
                return self.data[pos:pos+size]
        raise ValueError(f"No file-backed section at {rva:x}")
