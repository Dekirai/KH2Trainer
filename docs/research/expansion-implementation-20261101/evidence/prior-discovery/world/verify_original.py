"""Read-only original-byte and independent instruction-boundary verification."""
import hashlib
import json
import struct
from pathlib import Path

from capstone import Cs, CS_ARCH_X86, CS_MODE_64

HERE = Path(__file__).resolve().parent
EXPANSION = HERE.parent
PROVENANCE = json.loads((EXPANSION / 'input/provenance.json').read_text(encoding='utf-8-sig'))
ADDRESSES = [
    '19d5a0', '19df80', '1654d0', '164520', '3fb250', '3fb910',
    '1fd7e0', '200ce0', '3fa790', '3fa860', '1ffe80', '200440', '20fdc0',
]


def sha(data):
    return hashlib.sha256(data).hexdigest()


def pe_image(data):
    pe = struct.unpack_from('<I', data, 0x3c)[0]
    assert data[pe:pe + 4] == b'PE\0\0'
    section_count = struct.unpack_from('<H', data, pe + 6)[0]
    optional_size = struct.unpack_from('<H', data, pe + 20)[0]
    optional = pe + 24
    assert struct.unpack_from('<H', data, optional)[0] == 0x20b
    base = struct.unpack_from('<Q', data, optional + 24)[0]
    sections = []
    for index in range(section_count):
        row = optional + optional_size + 40 * index
        virtual_size, rva, raw_size, raw_offset = struct.unpack_from('<IIII', data, row + 8)
        sections.append((rva, virtual_size, raw_size, raw_offset))

    def read_va(va, size):
        rva = va - base
        for start, virtual_size, raw_size, raw_offset in sections:
            if start <= rva and rva + size <= start + raw_size:
                offset = raw_offset + rva - start
                return data[offset:offset + size], offset
        raise ValueError(f'Not a file-backed range: {va:#x}+{size:#x}')

    return base, read_va


original = Path(PROVENANCE['originalPath']).read_bytes()
native = Path(PROVENANCE['derivedPath']).read_bytes()
assert sha(original) == PROVENANCE['originalSha256']
assert sha(native) == PROVENANCE['derivedSha256']
header_offset = int(PROVENANCE['transformation']['fileOffset'], 16)
assert original[:header_offset] == native[:header_offset]
assert original[header_offset + 8:] == native[header_offset + 8:]
assert original[header_offset:header_offset + 8].hex() == PROVENANCE['transformation']['original']
assert native[header_offset:header_offset + 8] == bytes(8)
base, original_read = pe_image(original)
native_base, native_read = pe_image(native)
assert base == native_base == 0x140000000
decoder = Cs(CS_ARCH_X86, CS_MODE_64)
rows = []
for suffix in ADDRESSES:
    address_text = '0x140' + suffix
    path = EXPANSION / 'functions' / (address_text + '.json')
    dossier = json.loads(path.read_text(encoding='utf-8-sig'))
    observations = dossier['raw_result']['observations']
    lookup = next(item for item in observations if item['tool'] == 'lookup_funcs')
    fn = lookup['result'][0]['fn']
    address = int(fn['addr'], 16)
    size = int(fn['size'], 16)
    assert address == int(address_text, 16)
    body, offset = original_read(address, size)
    native_body, native_offset = native_read(address, size)
    assert offset == native_offset and body == native_body
    decoded = list(decoder.disasm(body, address))
    assert sum(item.size for item in decoded) == size
    pages = [item['result'] for item in observations if item['tool'] == 'disasm']
    captured = [int(line['addr'], 16) for page in pages for line in page['asm']['lines']]
    assert pages[-1]['cursor'].get('done') is True
    assert captured == [item.address for item in decoded], address_text
    decomp = [item['result'] for item in observations if item['tool'] == 'decompile']
    assert decomp[-1]['cursor'].get('done') is True
    assert sum(page['line_count'] for page in decomp) == decomp[0]['total_lines']
    rows.append({
        'address': address_text, 'size': size, 'fileOffset': offset,
        'sha256': sha(body), 'evidenceId': dossier['evidence_id'],
        'instructionCount': len(decoded), 'originalEqualsAnalysisCopy': True,
        'allCapturedInstructionAddressesMatchIndependentDecode': True,
        'allDisassemblyAndPseudocodePagesPresent': True,
    })

constants = []
for rva in [0x623a80, 0x5b2530, 0x5b15b4]:
    data, offset = original_read(base + rva, 4)
    assert native_read(base + rva, 4)[0] == data
    constants.append({'rva': hex(rva), 'fileOffset': offset, 'hex': data.hex(),
                      'float32': struct.unpack('<f', data)[0]})

result = {
    'status': 'passed', 'originalSha256': sha(original), 'analysisSha256': sha(native),
    'transformationVerified': 'Only COM descriptor directory eight-byte span differs',
    'functionCount': len(rows), 'instructionCount': sum(row['instructionCount'] for row in rows),
    'bodyBytes': sum(row['size'] for row in rows), 'functions': rows, 'constants': constants,
    'execution': 'No original game code executed; no process attachment or memory writes',
    'limitations': [
        'Byte equality and instruction-boundary coverage do not independently prove every semantic interpretation.',
        'Function sizes come from REA lookup; complete native call graph and all alternate callers remain unproven.',
        'No live gameplay, resource-lifetime or feature implementation test was performed.',
    ],
}
(HERE / 'original-verification.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
print(json.dumps({key: result[key] for key in ['status', 'functionCount', 'instructionCount', 'bodyBytes']}))
