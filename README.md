# KurnulCoop

Play the GTA San Andreas story with your friends.

KurnulCoop is a fork of [CoopAndreas](https://github.com/Tornamic/CoopAndreas) by Tornamic. All the co-op
syncing comes from there. What this fork adds:

- It runs on Linux (through Wine) and the whole thing builds on Linux.
- Hosting gives you a link to send to your friends. No port forwarding, no Discord serial keys.
- A launcher where you type your name, paste the link and pick who you want to play as,
  with a 3D preview of the character.
- Story characters (Sweet, Smoke, Ryder, Cesar, Catalina, the girlfriends and so on) keep their
  own voice lines and pain sounds, and Big Smoke walks like Big Smoke.

It's still early. Expect bugs, and expect some missions not to work in co-op yet (see below).

## What you need

- GTA San Andreas **v1.0 US**.
- Windows, or Linux with Wine (tested with Wine 9).

## How it works

One person hosts. Their PC runs the server and plays the story; their save decides where everyone is
in the story. Everyone else joins their game.

When the host starts the server with the tunnel on, it uses a free Cloudflare quick tunnel and prints
something like this:

```
   Link:      https://some-random-words.trycloudflare.com
   Password:  grove-42
```

Friends paste both into the launcher and press Play, then Start Game in the menu, and they're in.
The link is new every time the server starts. The password is too, unless you set your own in
`server-config.ini`.

Under the hood the game still talks UDP. Cloudflare only carries web traffic, so the launcher side
wraps the game's packets in a WebSocket and the server unwraps them again. You don't have to set
anything up for that, it just adds a little delay compared to a direct connection.

Everyone gets a personal **player code** the first time they open the launcher. It's saved on your
PC and sent to the server, so the host can tell who's who and ban someone by code instead of by
nickname. You never have to type it.

## Installing

Grab a release (or build it yourself, see below) and copy these into your GTA San Andreas folder:

| File | What it is |
| --- | --- |
| `KurnulCoop.exe` | the launcher |
| `KurnulCoopSA.dll` | the mod itself |
| `eax.dll` | loads the mod. Rename the game's own `eax.dll` to `eax_orig.dll` first |
| `KurnulCoop/main.scm`, `KurnulCoop/script.img` | the co-op version of the story scripts |
| `kurnulcoop-server` / `kurnulcoop-server.exe` | the server, only the host needs it |
| `play.sh`, `host.sh`, `host.bat` | helper scripts |

On Linux the install script does the copying and the `eax.dll` rename for you:

```bash
./linux/install.sh "/path/to/GTA San Andreas"
```

## Joining a game

Windows: open `KurnulCoop.exe`.

Linux: run `play.sh` from the game folder. It makes its own Wine prefix the first time, so it won't
touch your other Wine stuff.

In the launcher:

1. Type a nickname.
2. Paste the link (or IP) and the password your host gave you.
3. Pick a character.
4. Press Play. In the game, press Start Game. That's it.

## Hosting a game

1. Download `cloudflared` from [Cloudflare's releases](https://github.com/cloudflare/cloudflared/releases)
   (`cloudflared-linux-amd64` or `cloudflared-windows-amd64.exe`), rename it to `cloudflared`
   (or `cloudflared.exe`) and put it in the game folder.
2. Start the server: `host.sh` on Linux, `host.bat` on Windows. Leave that window open.
3. Send the link and password it prints to your friends.
4. Open the launcher, tick **I'm hosting** and press Play. You pick New Game or Load Game as usual.
   The host doesn't need the password.

You can type commands into the server window:

```
list                       who's online, with their codes
kick <name|id|code>        kick someone
ban <name|id|code>         ban their code (saved in bans.txt)
unban <code>
password                   show the password, or "password <new>" / "password none"
link                       show the link again
quit
```

Playing on the same network or with an open port? Skip the tunnel: run the server without
`--tunnel` and have friends put your IP in the Server box (default port 6767).

## Progress

Ticked means it's in and works. Unticked means nobody has done it yet, so if you want to help,
pick one.

### KurnulCoop

- [x] Linux port (runs through Wine, everything builds on Linux)
- [x] Hosting through a Cloudflare tunnel link, on Linux and Windows
- [x] Player code instead of the Discord serial key
- [x] Room password, kick and ban from the server window
- [x] Launcher with nickname, server link and quick join
- [x] Character picker with a 3D preview
- [x] Story characters keep their own voice lines and pain sounds
- [x] Walks: Big Smoke walks fat, T-Bone muscular (players can only use the three player walks;
      a regular ped walk crashes the game, so everyone else keeps CJ's)
- [x] Cutscenes together: a "getting ready" screen shows who has it loaded, then a 5 second
      countdown and it starts on every screen at once, kept in step the whole way through
- [x] Watching: in a mod shop or Pay'n'Spray the others watch through the host's camera from the
      passenger seat and can send quick suggestions (1-4)
- [x] Beat games (lowrider contests, dancing in Life's a Beach): the others watch through the host's
      camera with the same music, scores, ratings and arrows
- [x] Races (High Stakes Low-Rider, Wu Zi Mu, Farewell My Love, the race tournament): everyone
      races, each with their own checkpoints, a blue marker over your crew, a line when someone
      passes a checkpoint, and if one of you wins before the NPCs it's a pass for all
- [x] Mission markers wait for everyone nearby (the host alone counts after 6 seconds)
- [x] Mission objectives for everyone: kills, hits "by the player" and mission pickups count
      whoever does them ([what each mission asks and what the others can do](docs/MISSIONS.md))
- [x] Your progress (position, health, armour, money, weapons, skills) is saved on the host's
      server under your player code and comes back when you rejoin
- [x] Riding along: Ctrl+Z puts you in the host's car (and keeps you there if you're knocked
      off), F gets you out; you can aim and shoot from the seat
- [x] Story partners: in 25 missions the others ride along with the partners in a seat none of
      them wants (Running Dog: back seat; Wrong Side of the Tracks: a bike of their own). When the
      partners fill the host's car (Drive-Thru, Drive-By, OG Loc...), a player near it on foot takes
      one partner's place: the partner stays in the seat hidden (so the mission goes on), the player
      rides up through the roof and can aim all round; F, the mission ending, the partner getting
      out or a cutscene puts everything back

### Syncing

- [x] Players, cars, peds, weapons, damage
- [x] Map, radar, interiors, weather and time, chat
- [x] Stats
  - [x] Breath bar above other players
  - [x] Real max health on the health bar
- [x] Cheat codes that change the world (weather, game speed, riots, traffic and so on)
- [x] Unique stunt jumps
- [x] Fire
- [x] Pickups (weapons, health, armour, horseshoes, oysters)
- [x] Wanted level, shared by the whole crew
- [x] Idle animations, skydiving and the parachute (the others see your chute open)
- [x] Hydraulics
- [x] Radio: passengers hear the station the driver picked
- [x] Gang wars: they run on the host's game, everyone fights the same attackers, sees the same
      territory map and gets a line on screen at the start, every wave and the end
- [x] Radar arrows for other players are the same size and shape as yours
- [x] Gamepad quick chat: hold Back/Select, D-pad up/down to pick a phrase, right to say it

### Missions (93 of 93)

The story missions in order. A mission that isn't ticked still plays, but only the host gets
the objectives, and the others mostly tag along.

"(basic)" means the mission is synced for everyone, the others are brought to the host when the
opening cutscene ends and they see the host's objective texts, but they don't get their own
checkpoints and blips yet. `tools/coopify.py` does that part for a mission script.
Of the basic ones, Just Business, Home Invasion, Are You Going To San Fierro? and Fender Ketchup
have been started with two players so far. The rest build fine but nobody has played them in co-op
yet, so tell us when one breaks.

- [x] Big Smoke
- [x] Ryder
- [x] Tagging Up Turf
- [x] Cleaning The Hood
- [x] Drive-Thru
- [x] Nines And AK's
- [x] Drive-By
- [x] Sweet's Girl
- [x] Cesar Vialpando (the bounce contest is the host's)
- [x] OG Loc
- [x] Running Dog
- [x] Wrong Side Of The Tracks (basic)
- [x] Just Business (basic)
- [x] Home Invasion (basic)
- [x] Catalyst (basic)
- [x] Robbing Uncle Sam (basic)
- [x] Life's A Beach (basic)
- [x] Madd Dogg's Rhymes (basic)
- [x] Management Issues (basic)
- [x] House Party (basic)
- [x] High Stakes, Low Rider (basic)
- [x] Burning Desire (basic)
- [x] Gray Imports (basic)
- [x] Doberman (basic)
- [x] Los Sepulcros (basic)
- [x] Reuniting The Families (basic)
- [x] The Green Sabre (basic)
- [x] Badlands (basic)
- [x] Tanker Commander (basic)
- [x] Body Harvest (basic)
- [x] Local Liquor Store (basic)
- [x] Against All Odds (basic)
- [x] Small Town Bank (basic)
- [x] Wu Zi Mu (basic)
- [x] Farewell, My Love... (basic)
- [x] Are You Going To San Fierro? (basic)
- [x] Wear Flowers In Your Hair (basic)
- [x] 555 WE TIP (basic)
- [x] Deconstruction (basic)
- [x] Air Raid (basic)
- [x] Supply Lines... (basic)
- [x] New Model Army (basic)
- [x] Photo Opportunity (basic)
- [x] Jizzy (basic)
- [x] T-Bone Mendez (basic)
- [x] Mike Toreno (basic)
- [x] Outrider (basic)
- [x] Snail Trail (basic)
- [x] Ice Cold Killa (basic)
- [x] Pier 69 (basic)
- [x] Toreno's Last Flight (basic)
- [x] Mountain Cloud Boys (basic)
- [x] Ran Fa Li (basic)
- [x] Lure (basic)
- [x] Amphibious Assault (basic)
- [x] The Da Nang Thang (basic)
- [x] Yay Ka-Boom-Boom (basic)
- [x] Zeroing In (basic)
- [x] Test Drive (basic)
- [x] Customs Fast Track (basic)
- [x] Puncture Wounds (basic)
- [x] Monster (basic)
- [x] Highjack (basic)
- [x] Interdiction (basic)
- [x] Verdant Meadows (basic)
- [x] N.O.E. (basic)
- [x] Stowaway (basic)
- [x] Black Project (basic)
- [x] Green Goo (basic)
- [x] Fender Ketchup (basic)
- [x] Explosive Situation (basic)
- [x] You've Had Your Chips (basic)
- [x] Don Peyote (basic)
- [x] Architectural Espionage (basic)
- [x] Key To Her Heart (basic)
- [x] Dam And Blast (basic)
- [x] Cop Wheels (basic)
- [x] Up, Up And Away! (basic)
- [x] Intensive Care (basic)
- [x] The Meat Business (basic)
- [x] Fish In A Barrel (basic)
- [x] Misappropriation (basic)
- [x] Madd Dogg (basic)
- [x] Freefall (basic)
- [x] High Noon (basic)
- [x] Saint Mark's Bistro (basic)
- [x] A Home In The Hills (basic)
- [x] Vertical Bird (basic)
- [x] Home Coming (basic)
- [x] Beat Down On B Dup (basic)
- [x] Grove 4 Life (basic)
- [x] Cut Throat Business (basic)
- [x] Riot (basic)

### Known issues

About characters:

- Women and most characters still use CJ's walk. The game crashes if a player uses a normal
  pedestrian walk. Big Smoke (fat walk) and T-Bone (muscular walk) are the exceptions for now.
- Story characters are loaded into the game's spare "special character" slots. If a mission needs
  all of those slots, a character can show up as someone else until the mission ends.

On Linux:

- The game crashes if its folder path is too long (over roughly 100 characters). `play.sh` works
  around this already.
- If the game crashes on the intro videos, you're missing 32-bit GStreamer codecs. KurnulCoop skips
  those videos anyway, so this only matters for the plain game.

On any system: plain GTA SA sometimes freezes on a full loading bar on multi-core CPUs. KurnulCoop
fixes the cause, and also keeps the game on a single CPU core to be safe. If you'd rather not, set
`KURNULCOOP_ALL_CORES=1`.

## Building

Everything builds on Linux, including the Windows files. You need CMake, a normal C++ compiler and
[llvm-mingw](https://github.com/mstorsjo/llvm-mingw/releases) for the Windows parts:

```bash
LLVM_MINGW=/path/to/llvm-mingw ./linux/build.sh
```

Everything ends up in `dist/`. Without `LLVM_MINGW` it only builds the Linux server.

On Windows the original xmake setup from CoopAndreas still works (`xmake --build client` and so on),
or use CMake with Visual Studio.

The mission scripts live in `scm/scripts` as text. To turn them back into `main.scm` and
`script.img` you need [Sanny Builder 4](https://sannybuilder.com) (4.2.0 works). On Linux:

```bash
SANNY_DIR=/path/to/sannybuilder ./linux/build-scm.sh
```

On Windows, open `scm/main.txt` in Sanny Builder with the `sa_sbl_coopandreas` mode from
`sdk/Sanny Builder 4/data` and compile.

There are a couple of test tools too:

- `tools/tunnel-test`: joins a server through an address or a tunnel link and tells you if it got
  in, or why not.
- `tools/model-test`: checks that every character in the launcher loads from your game files.

## Credits

- [CoopAndreas](https://github.com/Tornamic/CoopAndreas) by Tornamic and its contributors. This fork
  is built on their work, go give them a star.
- [plugin-sdk](https://github.com/DK22Pac/plugin-sdk), [ENet](http://enet.bespin.org/),
  [gta-reversed](https://github.com/gta-reversed/gta-reversed) for function names and addresses.

Not affiliated with Rockstar Games or Take-Two. You need your own copy of the game. No game files
are included here.

## License

GPLv3, same as CoopAndreas. See [LICENSE](LICENSE).
