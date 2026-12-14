from pathlib import Path
import json, hashlib, subprocess, sys
base=Path(__file__).resolve().parent
r=subprocess.run([sys.executable,str(base/"verify_original.py")],capture_output=True,text=True)
if r.returncode:
    print(r.stdout,r.stderr)
    raise SystemExit(r.returncode)
byte=json.loads((base/"original-byte-verification.json").read_text(encoding="utf-8"))
assert byte["uniqueResolvedDossiers"]==65
assert byte["instructionCount"]==4008
assert byte["completeContiguousDecodedExtents"]==63
assert len(byte["verifiedInlineSwitchTails"])==2
assert byte["originalUnchanged"] and byte["sectionBytesIdentical"]
report=(base/"ERGEBNISSE.txt").read_text(encoding="utf-8")
assert "65 unterschiedliche Prozeduren" in report
assert "COMBOCOUNTER-Zählerstand" in report
assert "Die Spin-Einrichtung" in report
assert "keinen gegnerischen Angriffstyp" in report
jsons=list(base.rglob("*.json"))
for path in jsons:
    if path.name=="manifest.json":
        continue
    json.loads(path.read_text(encoding="utf-8-sig"))
# Previously delivered immutable package remains unchanged.
exe=base.parent/"packages/KH2_Trainer_v0.12.25/KH2_Trainer.exe"
digest=hashlib.sha256(exe.read_bytes()).hexdigest()
assert digest=="b99e9900e9658c486691235e3da3ab15e2129039054eacb7f93aec9049dfbdab"
manifest={"date":"2026-11-01","scope":"REA follow-up research; no product changes or live game test",
"originalSha256":byte["originalSha256"],"derivedSha256":byte["derivedSha256"],
"uniqueReviewedProcedures":byte["uniqueResolvedDossiers"],
"originalDecodedInstructionHeads":byte["instructionCount"],
"reaEvidenceRecords":92,"reaSessionClosedWithSnapshot":True,
"existingRelease":{"version":"0.12.25","sha256":digest,"unchanged":True},
"review":{"combat":"addressed; contact-object subtype qualification added",
"world":"addressed; combo wording, spin causality and final counts corrected"},
"files":[]}
for path in sorted(base.rglob("*")):
    if not path.is_file() or path.name=="manifest.json" or "__pycache__" in path.parts:
        continue
    data=path.read_bytes()
    manifest["files"].append({"path":path.relative_to(base).as_posix(),"bytes":len(data),"sha256":hashlib.sha256(data).hexdigest()})
(base/"manifest.json").write_text(json.dumps(manifest,ensure_ascii=False,indent=2)+"\n",encoding="utf-8")
print(json.dumps({"jsonFilesValidated":len(jsons),"manifestFiles":len(manifest["files"]),
"uniqueProcedures":byte["uniqueResolvedDossiers"],"originalInstructionHeads":byte["instructionCount"],
"extentSummary":byte["extentSummary"],"existingReleaseUnchanged":True,
"manifestSha256":hashlib.sha256((base/"manifest.json").read_bytes()).hexdigest()},indent=2))

