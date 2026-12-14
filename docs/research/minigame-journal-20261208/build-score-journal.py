"""Build the trainer's localized score challenges from the retail Ques/Mini tables."""
import argparse
import json
from pathlib import Path
import re

SLOTS = [*range(200, 208), *range(234, 240), 258, *range(266, 272), *range(298, 304), *range(335, 344), *range(348, 352)]
WORLDS = [2, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 18]
FORMATS = {19252: "points", 19253: "time", 19599: "swings"}


def label(text):
    text = re.sub(r"\{:width [0-9]+\}", "", text).replace("{XIII}", "XIII")
    if not text or re.search(r"[{}\x00-\x1f]", text):
        raise ValueError(f"Unknown control in {text!r}")
    return text


def build(originals, trainer):
    data = json.loads(originals.read_text(encoding="utf-8-sig"))
    assert [s["sha256"] for s in data["sections"]][:2] == [
        "1a475f48eb6582696a8e78c68899bbb5cde5d6225a21105aaeff3f6a708a2bb7",
        "94d2d5c876a020071cd04ae0747d45d7cfd7dfe52dbfab75de7cf08ec7e1743b"]
    quests = [row for row in data["questRows"] if row["score"] > 0]
    games = {row["gameId"]: row for row in data["minigames"]}
    assert len(quests) == len(games) == len(SLOTS) == len(set(SLOTS)) == 40
    assert {q["gameId"] for q in quests} == set(range(40))
    rules, names = [], []
    for q in quests:
        game = q["gameId"]
        mini = games[game]
        assert q["world"] == mini["world"] and q["clearCondition"] == 0
        assert q["status"] in {0x141, 0x145, 0x241, 0x245, 0x246}
        unit = FORMATS[mini["highscore"]]
        assert (unit in ("time", "swings")) == bool(q["status"] & 0x100)
        rules.append("    {%d,%d,0x%03x,0x%04x,%d,%d}," % (
            game, q["world"], q["status"], q["storyFlag"], q["score"], int(unit == "time")))
        # The English quest calls Junk Sweep "points", although its Mini entry
        # says "Swings", its German objective says "Schlägen" and Ques caps it at 5.
        english_goal = "Finish in 5 swings or fewer" if unit == "swings" else label(q["titleEn"])
        if unit == "swings":
            assert game == 16 and q["score"] == 5
        names.append(dict(Id=game, Slot=SLOTS[game], World=WORLDS[q["world"]], Unit=unit,
                          NameEn=label(q["categoryEn"]), NameDe=label(q["categoryDe"]),
                          TargetEn=english_goal, TargetDe=label(q["titleDe"])))
    native = ("// Generated from the 40 score-bearing retail Ques rows in their original journal order.\n"
              + "constexpr unsigned RecordSlots[]={" + ",".join(map(str,SLOTS)) + "};\n"
              + "constexpr Quest Quests[]={\n" + "\n".join(rules) + "\n};\n")
    (trainer / "src/KH2Trainer.Bridge/MinigameJournalRows.inl").write_text(native, encoding="utf-8")
    (trainer / "src/KH2Trainer.Core/Data/MinigameJournal.json").write_text(
        json.dumps(names, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("originals", type=Path)
    parser.add_argument("trainer", type=Path)
    opt = parser.parse_args()
    build(opt.originals, opt.trainer)

