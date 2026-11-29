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

- GTA San Andreas **v1.0 US**. Steam and Rockstar Launcher versions need a downgrader first.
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

## What works and what doesn't

Synced: players, cars, peds, weapons, damage, the map and radar, interiors, weather and time, chat,
and the character everyone picked.

Missions that work in co-op right now: Big Smoke, Ryder, Tagging Up Turf, Cleaning The Hood,
Drive-Thru, Nines And AK's, Drive-By, Sweet's Girl, OG Loc and Running Dog. The rest of the story
is next.

Not synced yet: wanted level, pickups, fire, stats like max health and breath, cheat codes, stunt
jumps, gang wars and radio.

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

## Building

Everything builds on Linux, including the Windows files. You need CMake, a normal C++ compiler and
[llvm-mingw](https://github.com/mstorsjo/llvm-mingw/releases) for the Windows parts:

```bash
LLVM_MINGW=/path/to/llvm-mingw ./linux/build.sh
```

Everything ends up in `dist/`. Without `LLVM_MINGW` it only builds the Linux server.

On Windows the original xmake setup from CoopAndreas still works (`xmake --build client` and so on),
or use CMake with Visual Studio.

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
