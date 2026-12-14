"""Compare all generated facts with the published, compressed reference."""
import hashlib
import json
import os
from pathlib import Path
import zipfile

def main():
    source = Path(__file__).resolve().parent
    work = Path(os.environ["KH2_DROP_WORK"])
    with zipfile.ZipFile(source / "reference.zip") as archive:
        members = archive.namelist()
        assert set(members) == {"katalog.json", "conditional-drops.json", "validation.json", "nonconstant-or-incomplete.json"}
        for name in members:
            reference = json.loads(archive.read(name))
            current = json.loads((work / name).read_text(encoding="utf-8-sig"))
            assert reference == current, f"Original-data result differs from the release reference: {name}"
    evidence = json.loads((work / "prizes-retail.json").read_text(encoding="utf-8-sig"))
    certificate = {"verified": members, "originalResources":evidence["files"], "originalPrizeTableSha256":evidence["rawPrztSha256"],
        "referenceZipSha256":hashlib.sha256((source/"reference.zip").read_bytes()).hexdigest()}
    (work / "comparison.json").write_text(json.dumps(certificate, indent=2)+"\n", encoding="utf-8")
    print(f"Compared all fields in {len(members)} published reference documents against a fresh original-data reconstruction.")
if __name__ == "__main__":
    main()
