"""Read-only comparison of 445's catalog with the actual local game logs.
Verifies slot data and observed equipment. Does not infer firing from equipment.
"""
from pathlib import Path

root = Path.cwd().resolve()
catalog = {}
for line in (root / "catalog.tsv").read_text(encoding="utf8").splitlines():
    r = line.split("\t")
    if r[0] == "A":
        key = (r[1], r[2])
        assert key not in catalog
        catalog[key] = (r[4], r[6], r[7], r[8])
seen, equipped, discrepancies = set(), set(), set()
for source in [*sorted(root.glob("match-*/wing.tsv")), root / "wing.tsv"]:
    if not source.is_file():
        continue
    classes = {}
    with source.open(encoding="utf8", errors="replace") as trace:
        for line in trace:
            r = line.rstrip("\r\n").split("\t")
            if len(r) < 4:
                continue
            if r[1] == "LOADOUT_OPTION" and len(r) == 10:
                key = (r[2], r[3])
                if (r[4], r[5], r[6], r[8]) != catalog.get(key) or r[9] != "unique":
                    discrepancies.add((source.parent.name, key, "table"))
                else:
                    seen.add(key)
            if r[1] == "EQUIPPED_CLASS" and len(r) == 7:
                classes[r[2]] = (r[3], r[4], r[5], r[6])
            if r[1] == "LOADOUT_LIVE" and len(r) == 14 and r[13] == "verified":
                key = (r[4], r[5])
                actor = classes.get(r[3])
                if not actor:
                    continue
                if (actor[:3] != (*key, r[9]) or not actor[3].startswith("plwp_")
                        or catalog.get(key) != (r[9], r[10], r[11], r[12])):
                    discrepancies.add((source.parent.name, key, "equipment"))
                elif r[7] == r[8] == r[10]:
                    equipped.add(r[9])
weapons = {row[0] for row in catalog.values()}
print(f"Game table {len(seen)}/{len(catalog)}, equipped {len(equipped)}/{len(weapons)}")
print("Missing slots", sorted(set(catalog) - seen))
print("Missing equipment", sorted(weapons - equipped))
print("Discrepancies", len(discrepancies), sorted(discrepancies)[:12])
if discrepancies or len(seen) != 141 or len(equipped) != 32:
    raise SystemExit(1)
