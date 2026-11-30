#!/usr/bin/env python3
"""Gives a story mission script the basic co-op treatment:

  * syncing on (Coop.EnableSyncingThisScript) and the other players collected at the start
  * the other players brought next to the host when the opening cutscene ends
  * every on-screen text the host gets is shown to the other players too
  * the old "unsupported mission" chat warnings removed

It doesn't make a mission fully co-op (blips and checkpoints for the others, extra enemies,
fail conditions for everyone...), that's per-mission work. Run it on a file in scm/scripts:

    python3 tools/coopify.py scm/scripts/DRUGS1.txt [...]

then rebuild with linux/build-scm.sh. Running it twice on the same file changes nothing.
"""
import re
import sys

PRINT = re.compile(r"\s*Text\.Print(Now)?\('([A-Z0-9_]+)'")


def coopify(path):
    with open(path, newline="") as f:
        raw = f.read()
    crlf = "\r\n" in raw
    lines = raw.replace("\r\n", "\n").split("\n")

    name = None
    for line in lines:
        m = re.match(r":([A-Z0-9_]+)$", line)
        if m:
            name = m.group(1)
            break
    if not name:
        return "no mission label, skipped"
    helper = f"{name}_COOP_PRINT"
    if any(line == f":{helper}" for line in lines):
        return "already done"

    used = [int(x) for x in re.findall(r"\b(\d+)@", raw)]
    key_var = max(used + [0]) + 2
    key_var += key_var % 2
    if key_var + 1 >= 1024:
        return "no free local variable, skipped"
    key = f"{key_var}@s"

    has_enable = "Coop.EnableSyncingThisScript" in raw
    has_collect = "CollectNetworkPlayersForTheMission" in raw
    has_teleport = re.search(r"^\s*Coop\.TeleportPlayersToHostSafely", raw, re.M) is not None

    out = []
    first_clear = None
    teleport_done = has_teleport
    mirrored = 0
    for i, line in enumerate(lines):
        if "[CoopAndreas Warning]" in line and line.startswith("Coop.AddChatMessage"):
            continue
        # the opening cutscene is over: bring everyone to the host right before the screen fades
        # back in (or when the host gets control back), whichever comes first
        is_fade_in = re.match(r"\s*Camera\.DoFade\(1,", line) is not None
        if (not teleport_done and first_clear is not None and i - first_clear < 400 and is_fade_in):
            out.append(line[: len(line) - len(line.lstrip())] +
                       "Coop.TeleportPlayersToHostSafely($NETWORK_PLAYER[0], $NETWORK_PLAYER[1], $NETWORK_PLAYER[2])")
            teleport_done = True
        out.append(line)

        if not has_enable and line.strip().startswith("script_name "):
            out.append("Coop.EnableSyncingThisScript()")
            has_enable = True
        if not has_collect and line.strip() == "Stat.RegisterMissionGiven":
            out.append("$NETWORK_PLAYER[0], $NETWORK_PLAYER[1], $NETWORK_PLAYER[2] = Coop.CollectNetworkPlayersForTheMission()")
            has_collect = True

        if first_clear is None and line.strip() == "Cutscene.Clear":
            first_clear = i
        if (not teleport_done and first_clear is not None and i - first_clear < 400 and
                line.strip() in ("Player.SetControl($player1, True)", "Camera.RestoreJumpcut")):
            out.append("Coop.TeleportPlayersToHostSafely($NETWORK_PLAYER[0], $NETWORK_PLAYER[1], $NETWORK_PLAYER[2])")
            teleport_done = True

        m = PRINT.match(line)
        if m and not m.group(2).startswith(("M_FAIL", "M_PASS")):
            indent = line[: len(line) - len(line.lstrip())]
            out.append(f"{indent}{key} = '{m.group(2)}'")
            out.append(f"{indent}gosub @{helper}")
            mirrored += 1

    while out and out[-1] == "":
        out.pop()
    out += [
        "",
        f":{helper}",
        f"// the network players see the same text as the host (key in {key})",
        "for $temp_int = 0 to 2",
        "    if",
        "        Coop.IsNetworkPlayerActorValid($NETWORK_PLAYER[$temp_int])",
        "    then",
        f"        Coop.PrintNowForNetworkPlayer({key}, 7000, 1, $NETWORK_PLAYER[$temp_int])",
        "    end",
        "end",
        "return",
        "",
    ]
    with open(path, "w", newline="") as f:
        f.write(("\r\n" if crlf else "\n").join(out))
    return f"{mirrored} texts mirrored, teleport {'yes' if teleport_done else 'no (no opening cutscene)'}"


if __name__ == "__main__":
    for p in sys.argv[1:]:
        print(f"{p}: {coopify(p)}")
