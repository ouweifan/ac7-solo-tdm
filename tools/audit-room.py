"""Check consecutive local 445 matches against actual game and lobby logs."""
import argparse
from pathlib import Path

root = Path.cwd().resolve()


def rows(name):
    with (root / name).open(encoding="utf8", errors="replace") as f:
        for line in f:
            if line.endswith("\n"):
                yield line.rstrip("\r\n").split("\t")


def read():
    records, pid, opened = {}, None, 0
    rearmed, interactive = set(), set()
    for r in rows("session.tsv"):
        if r[0] == "SUBMITTED" and r[1] == "1":
            opened += 1
        if r[0] == "REARM" and r[2] == "7" and r[-1] == "1":
            rearmed.add(int(r[1]))
    assert opened == 1, ("room submissions", opened)

    for r in rows("wing-meta.tsv"):
        if r[0] == "ROUND_BEGIN":
            i = int(r[1])
            assert i == len(records)+1 and (pid is None or pid == r[2]), ("process or round changed", r)
            pid = r[2]
            assert all(int(v) == 0 for v in r[3:]), ("leaked state", r)
            current = records[i] = dict(seats={}, costs={}, equipment={}, live={}, fits={}, planned={},
                                        price={}, pairs=0, differences=0, modifiers=0, reviews=0)
            kits = {}
        elif r[0] == "FLIGHT_INTERVAL_BEGIN" and r[2] == "1":
            assert int(r[1]) == i
            current["clock_out"] = True
        elif r[0] == "ROOM_ACTIVITY":
            assert int(r[1]) == i
            current.setdefault("clock_start", int(r[6]))
            current["clock_seconds"] = float(r[4])
        elif r[0] == "FITTED":
            assert len(r[3:]) == int(r[2])
            kits[int(r[1])] = tuple(map(int, r[3:]))
        elif r[0] == "LIFE_READY" and r[3] == "0" and r[-1] == "1":
            current["seats"][int(r[2])] = int(r[8])
            current["fits"][int(r[2])] = kits.get(int(r[4]), ())
        elif r[0] in ("NATIVE_CLOCK_ACCEPT", "NATIVE_START_ACCEPT") and r[1] == "1":
            current[r[0]] = True
        elif r[0] == "BOT_REPORTS" and r[2:] == ["102", "8", "1"]:
            current["reported"] = True
        elif r[0] == "RETIRED_LOCAL":
            assert i == int(r[1]) and pid == r[2]
            current["retired"] = True

    idx, actual, lobby = 0, None, None
    for r in rows("wing-menu.tsv"):
        if len(r) < 3:
            continue
        tag = r[1]
        if tag == "ROUND":
            idx = int(r[2])
            actual = lobby = None
        elif tag == "ROOM_REUSED":
            assert int(r[2]) == idx
            lobby = idx
        elif tag == "LOBBY_INPUT" and lobby and r[2] == "true":
            interactive.add(lobby)
        elif tag == "NATIVE_PRESET":
            actual = records.get(idx)
        elif tag == "BOT_COST" and actual and "sum" not in actual:
            seat = int(r[2])
            actual["costs"][seat] = int(r[7])
            if seat:
                actual["planned"][seat] = tuple(int(v) for v in r[9].split(",") if v)
            actual["equipment"][seat] = (int(r[3]), r[4], int(r[5]))
            assert int(r[5])+int(r[6]) == int(r[7]), ("cost math", r)
        elif tag == "TEAM_COST" and actual and "sum" not in actual:
            actual["sum"] = tuple(map(int, r[2:5]))

    flight = 0
    for r in rows("wing.tsv"):
        if r[1:4] == ["ENGINE", "1", "menu"]:
            flight += 1
        if r[1:2] == ["LOADOUT_LIVE"] and flight in records and r[-1] == "verified":
            records[flight]["live"].setdefault(int(r[3]), (int(r[4]), r[9], int(r[11])+int(r[12])))

        if flight in records and len(r) > 2:
            entry = records[flight]
            if r[1] == "PRICE_SEAT":
                entry["price"][int(r[2])] = int(r[3])
            if r[1] == "PAIR_COST":
                entry["modifiers"] += 1
                entry["reviews"] += int(r[-1] != "matched")
            if r[1] == "BASE_SOURCE":
                entry["pairs"] += 1
                if int(r[3]) > 0 and r[3] != r[5]:
                    entry["differences"] += 1

    for r in rows("room.tsv"):
        if r[0] == "FLIGHT_INTERVAL_END":
            records[int(r[1])]["clock_in"] = int(r[2])
        if r[0] == "REPORTS_AT_RETURN":
            records[int(r[1])]["finished"] = r[2] == "8" and r[4] == "1"
        if r[0] == "REPORTS_NEXT":
            records[int(r[1])-1]["cleared"] = r[2:] == ["0", "0", "1"]
        if r[0] == "POST_HISTORY":
            assert pid == r[4]
            records[int(r[1])]["counter"] = (int(r[2]), int(r[3]))
        if r[0] == "REARM_RESULT" and r[2] == "0":
            assert pid == r[3]
            records[int(r[1])-1]["returned"] = True

    print("PID", pid, "rooms", opened)
    prev, done = None, 0
    for i, t in records.items():
        if not (t.get("returned") and i+1 in rearmed):
            print(i, "pending native lobby", t.get("counter"))
            break
        assert t.get("retired") and t.get("reported"), ("incomplete reports", i)
        assert t.get("NATIVE_CLOCK_ACCEPT") and t.get("NATIVE_START_ACCEPT"), ("no native start", i)
        assert t.get("finished") and t.get("cleared"), ("missing report turnover", i)
        a, b = t["counter"]
        assert b == a+1 and (prev is None or prev == a), ("history", i, a, b, prev)
        prev = b
        cap, x, y = t["sum"]
        costs = t["costs"]
        assert set(costs) == set(range(8)) and max(costs.values()) <= cap, ("cost limit", i, cap, costs)
        assert x == sum(costs[j] for j in range(0, 8, 2)) and x+y == sum(costs.values())
        assert {k:v for k,v in costs.items() if k} == t["seats"], ("equipment cost", i, t)
        assert t["live"] == t["equipment"], ("loadouts", i, t["live"], t["equipment"])
        assert t["fits"] == t["planned"], ("Bot parts do not match", i, t["fits"], t["planned"])
        if "clock_out" in t or "clock_in" in t:
            assert t.get("clock_out") and t.get("clock_in"), ("room timer not paired", i)
        if "clock_start" in t:
            paused = (t["clock_in"] - t["clock_start"])/1000
            assert paused >= t["clock_seconds"]-1, ("flight charged as lobby wait", i, paused)
            print("  flight and result time excluded %.1fs" % paused)
        if t["price"]:
            assert t["price"] == costs, ("scoring price mismatch", i)
        print("  room clock", "paired" if t.get("clock_in") else "no trace",
              "Bot kits 7/7", "score prices", len(t["price"]), "native base differences",
              t["differences"], "of", t["pairs"], "modifier differences", t["reviews"], "of", t["modifiers"])
        print(i, a, "->", b, "reports 8/8", "loadouts 8/8", "COST", x, y,
              "difference %.2f%%" % (100*abs(x-y)/min(x,y)))
        if i+1 not in interactive:
            print("Result read back. Lobby controls not confirmed after round", i)
            break
        done += 1
    return done


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Assertions required. Run without -O.")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("minimum", nargs="?", type=int, default=0)
    parser.add_argument("--archive", help="A match-... folder within this installation")
    args = parser.parse_args()
    if args.archive:
        folder = (root / args.archive).resolve()
        if folder.parent != root or not folder.name.startswith("match-") or not folder.is_dir():
            parser.error("Expected one local match-... archive")
        root = folder
    complete = read()
    print("Ready for another sortie after", complete, "consecutive matches")
    if complete < args.minimum:
        raise SystemExit("Requested number of consecutive rounds not yet verified")
