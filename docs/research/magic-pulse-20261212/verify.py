"""Verify the MP action paths and byte pins against the supported Steam PE, without starting it."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import sys

HERE = Path(__file__).resolve().parent
BRIDGE = HERE.parents[2] / "src/KH2Trainer.Bridge"
sys.path.insert(0, str(HERE.parent / "enemy-material-sources-20261208/native"))
from original_pe import OriginalPE

LINKS = {
    0x3B1EEB:0x3D7F30, 0x3B2318:0x3D7F30, 0x3A8A3B:0x3D6FC0, 0x3D71E2:0x3A9DD0,
    0x3C617A:0x3D7E90, 0x3D7EA5:0x3D3CF0, 0x3D3D91:0x3C0890, 0x3D3D78:0x3C20A0,
    0x3C0903:0x3C0CD0, 0x3C0E27:0x3C0CD0,
}
PINS = {
    0x3D3CF0:('PlayerHealthPins.inl','pin_3d3cf0'),
    0x3C0890:('PlayerHealthPins.inl','pin_3c0890'),
    0x3C0CD0:('PlayerHealthPins.inl','pin_3c0cd0'),
    0x3C0DE0:('MagicTimerPin.inl','TimerCode'),
}

def require(condition, what):
    if not condition:
        raise ValueError(what)

def verify(exe):
    pe = OriginalPE(exe)
    rows = json.loads((HERE/'observed-spans.json').read_text(encoding="utf-8-sig"))
    blocks = {}
    for row in rows:
        addr = int(row['rva'],16)
        data = pe.read(addr,row['size'])
        require(hashlib.sha256(data).hexdigest()==row['sha256'],f'Body mismatch {addr:x}')
        blocks[addr] = data
    require(len(blocks)==len(rows)==22,'Expected 22 distinct observations')
    for origin,target in LINKS.items():
        data = pe.read(origin,5)
        require(data[0]==(0xe9 if origin==0x3c0e27 else 0xe8) and
                origin + 5 + struct.unpack_from('<i',data,1)[0]==target and target in blocks and
                any(addr<=origin and origin+5<=addr+len(code) for addr,code in blocks.items()),
                f'Unexpected edge {origin:x} to {target:x}')
    for addr,(file,symbol) in PINS.items():
        text = (BRIDGE/file).read_text(encoding='utf-8-sig')
        body = re.search(r'\b'+symbol+r'\[\]\s*=\s*\{([^}]+)\}',text)
        require(body and bytes(int(c,0) for c in body[1].split(',') if c.strip())==blocks[addr],
                f'Runtime pin mismatch {addr:x}')
    require(pe.read(0x3d3d62,10)==bytes.fromhex('8b918001000003d77923'), 'Signed MP branch')
    require(pe.read(0x3c0df0,8)==bytes.fromhex('f30f5889bc010000'), 'XMM1 signed adjustment')
    require(pe.read(0x3c0e09,8)==bytes.fromhex('f30f1181bc010000'), 'Remaining timer write')
    print("Verified 22 MP observations, 10 direct links, 4 complete runtime pins and 3 ABI checks.")

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('exe',type=Path)
    verify(parser.parse_args().exe)
