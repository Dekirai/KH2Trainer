"""Produce the small release data set from the independently extracted original tables."""
import argparse
import json
import re
from pathlib import Path


def display_name(original):
    # Native width commands scale the following glyphs on the console layout.
    # The trainer lets WPF measure and wrap the unchanged localized name.
    text = re.sub(r"\{:width [0-9]+\}", "", original)
    if "{:" in text:
        raise ValueError(f"Unrecognized name command in {original}")
    return text


def build(raw):
    mats = raw["materials"]
    assert len(mats) == len({m["id"] for m in mats}) == 60
    names = {m["id"]: m for m in mats}
    for r in raw["recipes"]:
        for field in ("recipe", "result", "upgrade"):
            if r[field]: names[r[field]["id"]] = r[field]
    return {
        "Materials": [m["id"] for m in mats],
        "Items": [{"Id": i, "En": display_name(row["en"]), "De": display_name(row["de"])} for i, row in sorted(names.items())],
        "Recipes": [{"Id": r["id"], "Rank": r["rank"], "Method": r["methodCode"],
                     "Product": r["result"]["id"], "Upgrade": r["upgrade"]["id"] if r["upgrade"] else 0,
                     "Ingredients": [{"Id": j["item"]["id"], "Count": j["amount"]} for j in r["ingredients"]]}
                    for r in raw["recipes"]],
    }


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("originals", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    data = build(json.loads(args.originals.read_text(encoding="utf-8-sig")))
    args.output.write_text(json.dumps(data, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
