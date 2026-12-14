"""Independently verify generated code/row pins against original files; no game execution."""
from pathlib import Path
import hashlib, json, re, struct

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[3]
GAME = Path(r'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-')
exe = (GAME / 'KINGDOM HEARTS II FINAL MIX.exe').read_bytes()
battle = (GAME / 'Modding/openkh/data/kh2/00battle.bin').read_bytes()
sha = lambda b: hashlib.sha256(b).hexdigest()
assert sha(exe) == '9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed'
assert sha(battle) == '1968de0b23e8883a133982c755ac2a6c97fa9514a92f287f537d1eb0d8d3b200'
witness_path = ROOT / 'artifacts/rea-followup-20261102/world/retail-witnesses.json'
witness = json.loads(witness_path.read_text(encoding='utf-8-sig'))
retail = next(x for x in witness['results'] if x['asset'] == '00battle.bin')
assert witness['success'] and retail['fullLooseIdentical'] and retail['decodedSha256'] == sha(battle)
pe = struct.unpack_from('<I', exe, 0x3c)[0]
sections = pe + 24 + struct.unpack_from('<H', exe, pe + 20)[0]
section_rows = [struct.unpack_from('<III', exe, sections + 40*i + 12)
                for i in range(struct.unpack_from('<H', exe, pe + 6)[0])]
def read_rva(rva, size):
    for va, raw_size, offset in section_rows:
        if va <= rva and rva + size <= va + raw_size:
            return exe[offset + rva - va:offset + rva - va + size]
    raise AssertionError(hex(rva))

source = ROOT / 'src/KH2Trainer.Bridge/MechanicsAttackPins.inl'
header = source.read_text()
parsed_code = {int(r, 16): bytes(int(x, 16) for x in re.findall(r'0x([0-9A-F]{2})', b))
               for r, b in re.findall(r'constexpr BYTE Code([0-9A-F]+)\[\]=\{([^}]+)\}', header)}
receipt = json.loads((HERE / 'pins.json').read_text())
assert set(parsed_code) == {0x3EAFB0, 0x3EAFC0, 0x3EB010, 0x3EB230, 0x3E6010}
for pin in receipt['pins']:
    assert parsed_code[pin['rva']] == bytes.fromhex(pin['bytes']) == read_rva(pin['rva'], pin['size'])

entries = [struct.unpack_from('<HH4sII', battle, 16 + 16*i)
           for i in range(struct.unpack_from('<I', battle, 4)[0])]
entry = next(x for x in entries if x[0] == 2 and x[2] == b'atkp')
offset, length = entry[3:]
assert struct.unpack_from('<II', battle, offset) == (6, 2713)
assert 8 + 2713*48 <= length
rows = [battle[offset + 8 + 48*i:offset + 8 + 48*(i+1)] for i in range(2713)]
keys = [struct.unpack_from('<I', row)[0] for row in rows]
assert keys == sorted(keys) and max(keys) <= 0x7fffffff
row_section = header.split('constexpr Row Rows[]={', 1)[1].split('};', 1)[0]
parsed_rows = {int(i): bytes(int(x, 16) for x in re.findall(r'0x([0-9A-F]{2})', b))
               for i, b in re.findall(r'\{(\d+),\{([^}]+)\}\}', row_section)}
expected = {1058, 1059, 960, 961, 962, 958, 959}
assert set(parsed_rows) == expected
for item in receipt['rows']:
    i = item['row']
    assert item['fileOffset'] == offset + 8 + 48*i
    assert parsed_rows[i] == bytes.fromhex(item['rawHex']) == rows[i]
for key in (674, 629, 630, 628):
    selected = {i for i, row in enumerate(rows) if row[1] == 0 and struct.unpack_from('<H', row, 2)[0] == key}
    assert selected == {i for i in expected if struct.unpack_from('<H', rows[i], 2)[0] == key}
assert 1060 not in parsed_rows and struct.unpack_from('<H', rows[1060], 2)[0] == 675
log = (HERE / 'test-logs/native-MechanicsAttackTests.txt').read_text(encoding='utf-8-sig')
test_result = re.search(r'MechanicsAttackTests: (\d+) checks, (\d+) failures', log)
assert test_result and test_result[2] == '0'
files = ['src/KH2Trainer.Bridge/MechanicsAttackTableSupport.inl',
         'src/KH2Trainer.Bridge/MechanicsAttackPins.inl',
         'src/KH2Trainer.Bridge/MechanicsAttackFeatures.inl',
         'tests/KH2Trainer.Bridge.Tests/MechanicsAttackTests.cpp']
result = dict(success=True, originalExeSha256=sha(exe), battleSha256=sha(battle),
              reusedRetailWitness=str(witness_path.relative_to(ROOT)).replace('\\', '/'),
              reusedRetailWitnessSha256=sha(witness_path.read_bytes()),
              nativePinCount=len(parsed_code), nativePinBytes=sum(map(len, parsed_code.values())),
              selectedRows=len(parsed_rows), selectedRowBytes=sum(map(len, parsed_rows.values())),
              tableRows=2713, originalKeyOrderChecked=True, probe675Excluded=True,
              syntheticChecks=int(test_result[1]), syntheticFailures=0,
              nativeGameExecuted=False, productionCompiled='TrainerBridge.cpp' in log,
              files=[dict(path=p, sha256=sha((ROOT/p).read_bytes())) for p in files],
              limits=['Original package decode receipt is reused, not regenerated.',
                      'Native pins use the frozen function inventory extent, not a claim of complete transitive dependency closure.',
                      'Synthetic memory and native adapter fixtures do not constitute a live KH2 test.'])
(HERE / 'verification.json').write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps({k: result[k] for k in ('success', 'nativePinCount', 'nativePinBytes', 'selectedRows', 'syntheticChecks', 'syntheticFailures')}))
