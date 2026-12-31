# The licences of everything that is not source code

The source code of Cold Gold (`src/`, `tools/`, `Deploy/`, `cmake/`, `lang/`, the build files and the documentation) is under
the MIT licence, see [LICENSE](LICENSE). The files below are **not** under the MIT licence. The full credits are in
[docs/CREDITS.txt](docs/CREDITS.txt).

| Files | What it is | Terms |
|---|---|---|
| `assets/models/athletes/` | the woman and the man: MetaHumans, made with MetaHuman Creator in Unreal Engine by Epic Games and adapted to this game | Epic's terms, see below |
| `assets/models/quaternius/` without `anim_library3.glb` | fallback bodies, hair, skeleton and motion by Quaternius | CC0 1.0 (`LICENSE.txt` in that folder) |
| `assets/models/quaternius/anim_library3.glb` | motion transferred to the game's skeleton from 100STYLE, the CMU Graphics Lab Motion Capture Database, and Kimodo (NVIDIA) | 100STYLE: CC BY 4.0, name I. Mason, S. Starke, T. Komura (2022). CMU: free to use, thanks to mocap.cs.cmu.edu (NSF EIA-0196217). Kimodo: output of a model under the NVIDIA Open Model License. The source and licence of every clip stand in the file and in `tools/anim_library3.json` |
| `assets/fonts/` | Barlow by Jeremy Tribby | SIL Open Font License 1.1 (`Barlow-OFL.txt`) |
| `assets/music/`, `assets/textures/`, `assets/voice/`, `docs/art/`, `docs/shots/`, `docs/social-preview.jpg` | pictures, music and voices made for this game, most of them generated with AI | to be used and passed on as part of Cold Gold and of versions of it |
| `third_party/raylib/` | raylib 5.5 by Ramon Santamaria and contributors, with GLFW, miniaudio, cgltf and the stb libraries | zlib/libpng (`third_party/raylib/LICENSE`) and the licences in the files; `src/raudio.c` is changed, the places are marked "Cold Gold" |

## The MetaHumans

The two athletes were made under the [Unreal Engine End User License Agreement](https://www.unrealengine.com/eula/unreal); see also
[the licensing page of MetaHuman](https://www.metahuman.com/license). They are here so that the game can be built and played.
**They must not be used to build or enhance a database, or to train or test artificial intelligence, machine learning, neural
networks or similar technologies.** Anybody who uses them for something other than this game should read Epic's terms first.

MetaHuman and Unreal Engine are trademarks of Epic Games, Inc. This game is not made or endorsed by Epic Games.

The game also builds and runs without `assets/models/athletes/`: it then shows the fallback bodies.
