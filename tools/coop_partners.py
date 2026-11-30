#!/usr/bin/env python3
"""Lets the other players ride along with the story partners.

Wherever a mission puts a partner into a car the player drives (Char.CreateAsPassenger,
Char.WarpIntoCarAsPassenger, Task.EnterCarAsPassenger), the other players are put into a seat of
that car too, when the host is near it: a seat none of the partners will want (a partner whose
seat is taken pulls the player out). A car the partners fill is left alone. Only cars the script
itself puts or checks the player in count (never enemies' cars).

    python3 tools/coop_partners.py scm/scripts/SWEET3.txt [...]

Running it twice on the same file changes nothing. Rebuild with linux/build-scm.sh after.
"""
import re
import sys

CAR_VAR = "980@"
SEAT_VAR = "981@"
PASSENGER = [
    re.compile(r"^\s*\S+\s*=\s*Char\.CreateAsPassenger\([^,]+,\s*[^,]+,\s*([^,()\s]+),\s*(-?\d+)\)"),
    re.compile(r"^\s*Char\.WarpIntoCarAsPassenger\(([^,]+),\s*([^,()\s]+),\s*(-?\d+)\)"),
    re.compile(r"^\s*Task\.EnterCarAsPassenger\(([^,]+),\s*([^,()\s]+),\s*(-?\d+),"),  # (char, car, seat, time)
]


def process(path):
    raw = open(path, newline="").read()
    crlf = "\r\n" in raw
    lines = raw.replace("\r\n", "\n").split("\n")
    name = next((m.group(1) for l in lines for m in [re.match(r":([A-Z0-9_]+)$", l)] if m), None)
    if not name:
        return "no mission label"
    helper = f"{name}_COOP_RIDE"
    if any(l == f":{helper}" for l in lines):
        return "already done"
    if "Coop.CollectNetworkPlayersForTheMission" not in raw:
        return "not a co-op mission"
    if re.search(r"\b98[01]@", raw):
        return f"{CAR_VAR}/{SEAT_VAR} are in use"

    driven = set(re.findall(r"Char\.(?:IsInCar|WarpIntoCar|IsSittingInCar)\(\$scplayer,\s*([^,()\s]+)\)", raw))

    # which partners each car takes, and which seats they name (-1/-2 = any free one)
    partners, seats = {}, {}
    for line in lines:
        for i, pat in enumerate(PASSENGER):
            m = pat.match(line)
            if not m:
                continue
            if i == 0:
                who, car, seat = line.split("=")[0].strip(), m.group(1), int(m.group(2))
            else:
                who, car, seat = m.group(1).strip(), m.group(2), int(m.group(3))
            if who in ("-1", "$scplayer") or "NETWORK_PLAYER" in who or car not in driven:
                break
            partners.setdefault(car, set()).add(who)
            if seat >= 0:
                seats.setdefault(car, set()).add(seat)
            break
    free_seat = {}
    for car, who in partners.items():
        named = seats.get(car, set())
        unnamed = len(who) - len(named)  # partners taking whichever seat is free
        free = [s for s in (2, 1, 0) if s not in named]
        # unnamed partners take free seats too, the player gets what's left after them
        if free and len(free) > max(unnamed, 0):
            free_seat[car] = free[0]

    out, added = [], 0
    for line in lines:
        out.append(line)
        for i, pat in enumerate(PASSENGER):
            m = pat.match(line)
            if not m:
                continue
            if i == 0:
                car = m.group(1)
            else:
                who, car = m.group(1).strip(), m.group(2)
                if who in ("-1", "$scplayer") or "NETWORK_PLAYER" in who:
                    break
            if car in driven and car in free_seat:
                indent = re.match(r"\s*", line).group(0)
                kw = "set_lvar_int_to_var_int" if car.startswith("$") else "set_lvar_int_to_lvar_int"
                out.append(f"{indent}{kw} {CAR_VAR} = {car}")
                out.append(f"{indent}{SEAT_VAR} = {free_seat[car]}")
                out.append(f"{indent}gosub @{helper}")
                added += 1
            break
    if not added:
        return "no seat left for the others in the player's cars"

    while out and out[-1] == "":
        out.pop()
    out += ["", f":{helper}",
            "// the other players ride along with the partners: a seat none of them wants",
            f"// ({SEAT_VAR}) in the host's car ({CAR_VAR}), when the host is near it",
            "if",
            f"    not Car.IsDead({CAR_VAR})",
            "then",
            "    if",
            f"        Char.LocateAnyMeansCar2D($scplayer, {CAR_VAR}, 40.0, 40.0, False)",
            "    then",
            "        for $temp_int = 0 to 2",
            "            if",
            "                Coop.IsNetworkPlayerActorValid($NETWORK_PLAYER[$temp_int])",
            "            then",
            f"                Coop.WarpNetworkPlayerIntoCar($NETWORK_PLAYER[$temp_int], {CAR_VAR}, {SEAT_VAR})",
            "            end",
            "        end",
            "    end",
            "end",
            "return", ""]
    text = "\n".join(out)
    open(path, "w", newline="").write(text.replace("\n", "\r\n") if crlf else text)
    return f"{added} places"


if __name__ == "__main__":
    for p in sys.argv[1:]:
        print(p, "-", process(p))
