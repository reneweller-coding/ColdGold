<h1 align="center"><img src="docs/art/logo.png" width="520" alt="COLD GOLD - Winter Sports" /></h1>

<p align="center">
<a href="https://youtu.be/fb-ImtFye_8"><b>Trailer</b></a> ·
<a href="https://youtu.be/WbyQjmCoPKI">Gameplay video</a> ·
<a href="https://reneweller-coding.itch.io/cold-gold"><b>itch.io</b></a> ·
<a href="https://github.com/reneweller-coding/ColdGold/releases/latest"><b>Download</b></a> ·
<a href="LICENSE">MIT licence (code)</a>
</p>

Twenty-three winter sports in one game, about rhythm and timing instead of button-mashing. A ring closes round the button;
press or let go at the right moment and it works. Every sport has controls of its own that you learn in a minute and can
spend a long time mastering.

**Windows, Linux and the Steam Deck.** Written in C++20 on [raylib](https://www.raylib.com), in English, German, French,
Italian and Norwegian.

![Ski jumping at night](docs/shots/jump-night-flight.jpg)

## Download

The packages are on the [releases page](https://github.com/reneweller-coding/ColdGold/releases/latest) and on
[itch.io](https://reneweller-coding.itch.io/cold-gold).

- **Windows 10 and 11:** unpack the zip anywhere and start `ColdGold.exe`, nothing to install. The program is not code-signed:
  Windows' SmartScreen may warn once ("More info", "Run anyway").
- **Linux and the Steam Deck:** unpack the tar.gz and start `./ColdGold` (x86-64, glibc 2.35 or newer, SteamOS included). On the
  Steam Deck add it to Steam as a non-Steam game.

Requirements: a graphics card with OpenGL 3.3; a gamepad or the keyboard. The game never goes online.

## Videos

| | |
|:---:|:---:|
| [![Trailer](https://img.youtube.com/vi/fb-ImtFye_8/maxresdefault.jpg)](https://youtu.be/fb-ImtFye_8) | [![Gameplay video](https://img.youtube.com/vi/WbyQjmCoPKI/maxresdefault.jpg)](https://youtu.be/WbyQjmCoPKI) |
| The trailer (a minute and a half) | Gameplay (ten sports in eleven minutes, played by the computer) |

## Pictures

| | |
|:---:|:---:|
| ![Giant slalom](docs/shots/giant-slalom-sunset.jpg) | ![Biathlon](docs/shots/biathlon-night-stadium.jpg) |
| Giant slalom in the evening sun | Biathlon under floodlights |
| ![Bobsleigh](docs/shots/bobsleigh-start.jpg) | ![Snowboard cross](docs/shots/snowboard-cross.jpg) |
| The start of a bobsleigh run | Snowboard cross: four at once, also on one screen |
| ![Curling](docs/shots/curling.jpg) | ![Slalom](docs/shots/slalom-night.jpg) |
| Curling | Night slalom |
| ![Luge](docs/shots/luge-night-start.jpg) | ![Speed skating](docs/shots/speed-skating-hall.jpg) |
| Luge | Speed skating in the ice hall |
| ![The opening ceremony](docs/shots/opening-ceremony.jpg) | ![The medal ceremony](docs/shots/team-podium.jpg) |
| The opening of the Winter Games | A team on the podium |

## The game

- **23 sports:** ski jumping and ski flying (with the Nordic combined), downhill, giant slalom, slalom, parallel slalom,
  ski cross, moguls, aerials, biathlon, cross-country sprint, ski mountaineering, snowboard halfpipe, big air, slopestyle,
  snowboard cross, bobsleigh, skeleton, luge, speed skating, short track, figure skating, curling and Eisstock.
- **12 to 16 venues for every sport** in 38 invented resorts: by day, at night, in falling snow, in fog and at sunrise.
- **Ways to play:** single events, a tour over four hills, Winter Games with a medal table, a World Cup season, a career over
  ten seasons, a daily challenge in every sport, and the Winter Evening, a party mode for up to four players.
- **Team events:** team ski jumping, ski cross and snowboard cross teams, team pursuit, the biathlon mixed relay, the
  cross-country team sprint, monobob and doubles luge.
- **Athletes that behave like people:** they tumble, lose a ski, get up again, cheer or hang their heads.
- **Like on television:** flyovers, split times, slow-motion replays with a drone and a cable cam, photo finishes, medal
  ceremonies, and commentary in English and German.
- **Comfort:** assists, colours that suit red-green colour blindness, subtitles, the size of the display, keys and gamepad to
  set as you like, frame-rate limits from 30 to 90.

## Controls

| | Keyboard | Gamepad / Steam Deck |
|---|---|---|
| Steer, balance, aim | Left/Right or A/D | left stick |
| Brake, posture | Up/Down or W/S | left stick, LT |
| Action: start, take-off, shot | Space or Enter | A or RT |
| Second button: hold your breath | Shift | X or LT |
| View | C | Y |
| Pause | Esc or P | Start |

"First steps" on every sport's page explains it while you play.

## Building

Windows (Visual Studio 2026): `.\build.ps1 -Test -Run`. Linux: `bash Deploy/build_linux.sh`. raylib 5.5 lies in
`third_party/raylib`, so a build needs no network. The game ends up in `bin/msvc` or `bin/linux` and reads its models, music and
voices from `assets/` beside the program, or from the source tree.

How the game works inside, sport by sport, with the checks, the tools and the measurements, is in the handbook,
[docs/HANDBUCH.md](docs/HANDBUCH.md) (German). What changed in each version: [CHANGELOG.md](CHANGELOG.md) (German) and
[docs/RELEASE_NOTES.md](docs/RELEASE_NOTES.md) (English).

## Credits

By Rene Weller. The athletes are MetaHumans (Epic Games); the fallback bodies, the skeleton and most of the motion are
Quaternius' (CC0), with motion capture from 100STYLE (CC BY 4.0) and the CMU Graphics Lab database. The mountain panoramas, the
textures, the music, the voices and some of the motion were generated with AI (FLUX.2 [dev], ACE-Step, Qwen3-TTS, Kimodo). All
the parts and their licences: [docs/CREDITS.txt](docs/CREDITS.txt).

All athletes, sponsors, resorts and venues are invented; the game is not connected with any federation, event or company.

## Licence

The source code is under the [MIT licence](LICENSE). The models, motion, pictures, music, voices and the typeface are not: they
have terms of their own, listed in [LICENSE-ASSETS.md](LICENSE-ASSETS.md). In particular the two MetaHuman athletes in
`assets/models/athletes` must not be used to train artificial intelligence.
