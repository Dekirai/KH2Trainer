"""Reproduce bounded command menu/shortcut evidence against the original PE."""
from pathlib import Path
import hashlib, json, struct, re
from capstone import Cs, CS_ARCH_X86, CS_MODE_64

root = Path(__file__).resolve().parent
e = json.loads((root / 'evidence.json').read_text(encoding='utf-8'))
pe_bytes = Path(e['originalPath']).read_bytes()
assert hashlib.sha256(pe_bytes).hexdigest() == e['originalSha256']
pe = struct.unpack_from('<I', pe_bytes, 60)[0]
sect = pe + 24 + struct.unpack_from('<H', pe_bytes, pe + 20)[0]
sections = [struct.unpack_from('<4I', pe_bytes, sect + i * 40 + 8)
            for i in range(struct.unpack_from('<H', pe_bytes, pe + 6)[0])]
base = int(e['imageBase'], 16)

def disk(addr, length):
    rva = addr - base
    for _, va, size, pos in sections:
        if va <= rva and rva - va + length <= size:
            return pe_bytes[pos + rva - va:pos + rva - va + length]
    raise AssertionError(('not disk-backed', hex(addr), length))

def raw(data):
    return bytes(int(x, 16) for x in data.split())

decoder = Cs(CS_ARCH_X86, CS_MODE_64)
instruction_count = byte_count = 0
bodies = {}
for f in e['functions']:
    start = int(f['addr'], 16)
    data = raw(f['original_bytes'])
    assert len(data) == int(f['size'], 16) and data == disk(start, len(data))
    asm, pc = f['disassembly'], f['pseudocode']
    assert asm['cursor'] == {'done': True}
    assert not pc['truncated'] and pc['cursor'] == {'done': True}
    assert pc['line_count'] == pc['total_lines']
    rows = asm['asm']['lines']
    assert len(rows) == asm['instruction_count'] == asm['total_instructions']
    addresses = [int(r['addr'], 16) for r in rows]
    assert addresses == sorted(set(addresses)) and addresses[0] == start
    covered = set()
    native = {}
    for addr in addresses:
        insns = list(decoder.disasm(data[addr - start:], addr, count=1))
        assert len(insns) == 1 and insns[0].address == addr
        ins = insns[0]
        assert addr + ins.size <= start + len(data)
        span = set(range(addr - start, addr - start + ins.size))
        assert not span.intersection(covered)
        covered.update(span)
        native[addr] = (ins.mnemonic, ins.op_str)
    assert covered == set(range(len(data))), (f['addr'], sorted(set(range(len(data))) - covered))
    bodies[start] = native
    instruction_count += len(rows)
    byte_count += len(data)

for entry in e['data']:
    data = raw(entry['data'])
    assert data == disk(int(entry['addr'], 16), len(data))

table = struct.unpack('<6Q', disk(0x1405c4c68, 48))
assert table[2:5] == (0x1403f29e0, 0x1403f2470, 0x1403f22e0)

# These anchors are independently decoded from retail bytes. They substantiate
# the specific claims, without treating a pseudocode call graph as execution.
anchors = {
    0x14040215e: ('call', '0x140401d60'),
    0x140402163: ('mov', 'byte ptr [rdi + 5], al'),
    0x1403b0fc2: ('call', '0x140402130'),
    0x1403b18fa: ('call', '0x140402130'),
    0x1403f2b9d: ('call', '0x1403b1840'),
    0x1403f2c4c: ('call', '0x1403b0f20'),
    0x1403f2fbc: ('call', '0x1403b0f20'),
    0x1403b1312: ('call', '0x1403b21d0'),
    0x1403b13c8: ('call', '0x1403b21d0'),
    0x1403b21eb: ('cmp', 'byte ptr [r8 + rdx*4 + 0x19], 4'),
    0x1403b21f1: ('jb', '0x1403b2225'),
    0x1403b2228: ('call', 'qword ptr [rax + 0x20]'),
    0x1403b2379: ('call', 'qword ptr [rax + 0x10]'),
    0x1403b252d: ('call', 'qword ptr [rax + 0x18]'),
}
instructions = {addr: ins for body in bodies.values() for addr, ins in body.items()}
for addr, expected in anchors.items():
    assert instructions.get(addr) == expected, (hex(addr), instructions.get(addr), expected)

# Runtime code pins must contain precisely these complete bodies; absolute
# vtable pointers are compared as relocated RVAs by production CodeReady().
pins_path = root.parents[2] / 'src/KH2Trainer.Bridge/CommandChallengePins.inl'
pins_source = pins_path.read_text(encoding='utf-8-sig')
pins = {}
for match in re.finditer(r'constexpr BYTE pin_([0-9A-Fa-f]+)\[\]=\{(.*?)\};', pins_source, re.S):
    addr = base + int(match[1], 16)
    data = bytes(int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{2})', match[2]))
    assert addr not in pins and data == disk(addr, len(data))
    pins[addr] = len(data)
assert pins == {int(f['addr'], 16): int(f['size'], 16) for f in e['functions']}
rv = re.search(r'kVtableRvas\[\]=\{(.*?)\};', pins_source)
assert rv and tuple(base + int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]+)', rv[1])) == table
# No raw code pin spans a loader relocation. PE32+ relocation directory index 5.
reloc_rva, reloc_length = struct.unpack_from('<II', pe_bytes, pe + 24 + 112 + 5 * 8)
relocs = disk(base + reloc_rva, reloc_length)
offset = relocation_count = 0
while offset < len(relocs):
    page, block_size = struct.unpack_from('<II', relocs, offset)
    assert block_size >= 8 and block_size % 2 == 0 and offset + block_size <= len(relocs)
    for value in struct.unpack_from('<' + 'H' * ((block_size - 8) // 2), relocs, offset + 8):
        kind, within = value >> 12, value & 4095
        if kind == 0: continue
        assert kind in (3, 10), kind
        address, width = base + page + within, 8 if kind == 10 else 4
        assert not any(address < start + length and start < address + width for start, length in pins.items())
        relocation_count += 1
    offset += block_size

result = {
    'passed': True, 'originalSha256': e['originalSha256'],
    'functions': len(bodies), 'instructions': instruction_count,
    'bodyBytes': byte_count, 'dataBytes': 48, 'semanticAnchors': len(anchors),
    'runtimeCodePins': len(pins), 'relocationRecordsChecked': relocation_count,
    'scope': 'Complete bounded IDA bodies, original-PE byte equality and instruction boundaries; no live game or Twitch execution.'
}
(root / 'verification.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
print(json.dumps(result, indent=2))
