"""Independent, read-only checks of fresh REA dossiers against original PE bytes."""
from pathlib import Path
import json, struct, hashlib
from collections import Counter
import capstone

BASE = Path(__file__).resolve().parent
provenance = json.loads((BASE / "input/provenance.json").read_text(encoding="utf-8-sig"))
original = Path(provenance["originalPath"]).read_bytes()
derived = Path(provenance["derivedPath"]).read_bytes()
sha = lambda b: hashlib.sha256(b).hexdigest()
assert sha(original) == provenance["originalSha256"]
assert sha(derived) == provenance["derivedSha256"]
change = provenance["transformation"]
offset = int(change["fileOffset"], 16)
assert original[:offset] == derived[:offset] and original[offset+8:] == derived[offset+8:]
assert original[offset:offset+8].hex() == change["original"]
assert derived[offset:offset+8].hex() == change["derived"]

peoff = struct.unpack_from("<I", original, 0x3c)[0]
assert original[peoff:peoff+4] == b"PE\0\0"
nsections = struct.unpack_from("<H", original, peoff+6)[0]
optional_size = struct.unpack_from("<H", original, peoff+20)[0]
optional = peoff+24
assert struct.unpack_from("<H", original, optional)[0] == 0x20b
imagebase = struct.unpack_from("<Q", original, optional+24)[0]
sections = []
for i in range(nsections):
    pos = optional+optional_size+40*i
    name = original[pos:pos+8].split(b"\0")[0].decode()
    virtual_size, rva, raw_size, raw_offset = struct.unpack_from("<IIII", original, pos+8)
    sections.append((name,rva,virtual_size,raw_size,raw_offset))
def read_va(address, size):
    rva = address-imagebase
    for name, begin, vsize, rawsize, raw in sections:
        if begin <= rva and rva+size <= begin+rawsize:
            return original[raw+rva-begin:raw+rva-begin+size]
    raise ValueError(f"No original raw bytes for {address:x}+{size}")

decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
decoder.detail = True
records, invalid, seen = [], [], set()
debug_direct = []
for path in sorted((BASE/"functions").glob("*.json")):
    e = json.loads(path.read_text(encoding="utf-8-sig"))
    norm = e.get("normalized_result", {})
    proc = norm.get("procedure", {})
    if not proc.get("address"):
        invalid.append({"file":str(path.relative_to(BASE)), "error":e.get("error",{}).get("message")})
        continue
    start = int(proc["address"],16)
    if start in seen:
        continue
    seen.add(start)
    observations = e["raw_result"]["observations"]
    lookup = next(x for x in observations if x["tool"]=="lookup_funcs")
    size = int(lookup["result"][0]["fn"]["size"],16)
    raw = read_va(start,size)
    pages = [x["result"] for x in observations if x["tool"]=="disasm"]
    lines = [line for page in pages for line in page.get("asm",{}).get("lines",[])]
    all_heads = [(int(x["addr"],16),x["instruction"]) for x in lines]
    heads = [address for address, _ in all_heads]
    duplicate_heads = len(heads)-len(set(heads))
    decoded, skipped_data, issues = [], [], []
    cursor = start
    for address, rendered in all_heads:
        if address != cursor:
            issues.append({"address":hex(address), "expected":hex(cursor), "kind":"noncontiguous"})
        if not start <= address < start+size:
            issues.append({"address":hex(address), "kind":"outside_lookup_extent"})
            continue
        if rendered.split(" ")[0].lower() in {"align","db","dw","dd","dq","dt","byte","word","dword","qword"}:
            skipped_data.append({"address":hex(address), "rendered":rendered})
            cursor = address
            continue
        instruction = next(decoder.disasm(read_va(address,min(15,start+size-address)),address,count=1),None)
        if instruction is None:
            issues.append({"address":hex(address), "kind":"capstone_decode_failed"})
            continue
        cursor = instruction.address+instruction.size
        decoded.append({"address":hex(address),"bytes":instruction.bytes.hex(),
                        "mnemonic":instruction.mnemonic,"operands":instruction.op_str})
        for op in instruction.operands:
            if op.type == capstone.x86.X86_OP_MEM and op.mem.base == capstone.x86.X86_REG_RIP:
                target = instruction.address+instruction.size+op.mem.disp
                if 0x140749800 <= target < 0x140749840:
                    debug_direct.append({"function":hex(start), "address":hex(address),
                                         "target":hex(target), "instruction":instruction.mnemonic+" "+instruction.op_str})
    complete = bool(pages) and pages[-1].get("cursor",{}).get("done") is True
    if cursor != start+size:
        issues.append({"kind":"end_extent_mismatch", "decodedEnd":hex(cursor), "lookupEnd":hex(start+size)})
    records.append({"address":hex(start),"size":size,"evidenceId":e.get("evidence_id"),
                    "source":str(path.relative_to(BASE)), "originalBytesSha256":sha(raw),
                    "disassemblyCursorDone":complete,"duplicateHeads":duplicate_heads,
                    "originalDecodedInstructions":len(decoded),"dataDirectives":skipped_data,
                    "extentIssues":issues,"instructions":decoded})
# Original string table, independently bounded by its observed builder.
labels=[]
for i in range(28):
    ptr = struct.unpack("<Q",read_va(0x140749a90+8*i,8))[0]
    label = read_va(ptr,80).split(b"\0",1)[0].decode("ascii")
    labels.append({"bit":i,"mask":hex(1<<i),"address":hex(ptr),"label":label})
result={
 "scope":"Read-only original-byte verification. Capstone decoding is not a proof of semantic correctness or full binary coverage.",
 "originalSha256":sha(original), "derivedSha256":sha(derived),
 "originalUnchanged":True, "onlyDifference":"8-byte PE COM descriptor directory at file offset 0x260",
 "sectionBytesIdentical":True,"capstoneVersion":capstone.__version__,
 "uniqueResolvedDossiers":len(records),"unresolvedRequests":invalid,
 "completeContiguousDecodedExtents":sum(r["disassemblyCursorDone"] and not r["extentIssues"] and not r["dataDirectives"] for r in records),
 "instructionCount":sum(r["originalDecodedInstructions"] for r in records),
 "debugLabels":labels,"debugDirectOperandsInReviewedFunctions":debug_direct,
 "functions":records
}
(BASE/"original-byte-verification.json").write_text(json.dumps(result,indent=2)+"\n",encoding="utf-8")
print(json.dumps({key:result[key] for key in ("originalUnchanged","sectionBytesIdentical","uniqueResolvedDossiers","completeContiguousDecodedExtents","instructionCount","unresolvedRequests")},indent=2))
print("Extent exceptions:",json.dumps([{"address":r["address"],"issues":r["extentIssues"],"data":r["dataDirectives"]} for r in records if r["extentIssues"] or r["dataDirectives"]],indent=2))
print("Debug labels:",json.dumps(labels,ensure_ascii=False))

# Resolve the two disassembly tails using the machine-code table operands.
switch_tables=[]
for start, load_address, expected_count in ((0x1403be2b0,0x1403be2dd,7),(0x1403df930,0x1403dfa29,25)):
    rec=next(r for r in records if int(r["address"],16)==start)
    insn=next(decoder.disasm(read_va(load_address,15),load_address,count=1))
    mems=[op.mem for op in insn.operands if op.type==capstone.x86.X86_OP_MEM]
    assert len(mems)==1 and mems[0].scale==4
    table=imagebase+mems[0].disp
    target_rvas=struct.unpack("<"+"I"*expected_count,read_va(table,4*expected_count))
    targets=[imagebase+value for value in target_rvas]
    decoded_heads={int(row["address"],16) for row in rec["instructions"]}
    assert all(target in decoded_heads for target in targets)
    last=rec["instructions"][-1]
    code_end=int(last["address"],16)+len(bytes.fromhex(last["bytes"]))
    padding=read_va(code_end,table-code_end)
    pad_insns=list(decoder.disasm(padding,code_end))
    assert sum(i.size for i in pad_insns)==len(padding)
    assert all(i.mnemonic in ("nop","int3") for i in pad_insns)
    assert table+4*expected_count==start+rec["size"]
    switch_tables.append({"function":hex(start),"selectorInstruction":hex(load_address),
                          "table":hex(table),"entries":expected_count,
                          "paddingBytes":padding.hex(),"targets":[hex(t) for t in targets],
                          "allTargetsAreDecodedInstructionHeads":True,
                          "exactlyAccountsForRemainingExtent":True})
result["verifiedInlineSwitchTails"]=switch_tables
result["extentSummary"]=f'{result["completeContiguousDecodedExtents"]} contiguous instruction-only lookup extents; {len(switch_tables)} additional extents fully accounted for by instruction heads, padding and independently resolved switch tables.'
(BASE/"original-byte-verification.json").write_text(json.dumps(result,indent=2)+"\n",encoding="utf-8")
print("Switch tables:",json.dumps(switch_tables,indent=2))


