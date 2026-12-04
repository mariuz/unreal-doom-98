# DoomUE '98

**What if there had been one more Doom in 1998?** This repository takes DoomUE, the Unreal Engine
5.9 port of Doom ([mariuz/unreal-doom](https://github.com/mariuz/unreal-doom)), towards a 1998
look built on a mix of id Tech 2 and GoldSrc technology: Doom's maps remodelled into fleshed-out
sci-fi places, baked coloured light, low-poly weapons and a corporate-grunge front end, blending the
fantastical and the grounded in the vein of Half-Life and System Shock 2. Doom's rules and every WAD
keep working.

The idea comes from Arvy's fan concept *DOOM '98*
([Bluesky](https://bsky.app/profile/arvy.bsky.social/post/3mtsrxjytgs25)). None of its art is
in this repository; see [docs/Doom98.md](docs/Doom98.md) for the direction, the plan and the
milestones. Not affiliated with id Software or Bethesda.

Status: **M3**. `-r98` or Options > Renderer draws the classic renderer's surfaces with bilinear
textures and smooth light at 640x480 in 16-bit dithered colour (M1), a detailing pass adds
baseboards, cornices, pilasters, door frames and step nosings generated from the map (M2), and a
baked light sheet gives each map smoothed sector light and coloured light from its lamps, light
panels and liquids (M3), the pistol and the shotgun are low-poly models in the view (M4), and the
menu and the status bar are '98's own: a printed-looking typed menu and a portrait of the marine
rendered with Blender (M5). The zombieman is a skeletal model, rigged and animated in Blender (M6),
and so are the pistol and the shotgun now (M7): a new direction, full models and Unreal's animation
instead of sprites and boxes, without holding to the classic look. With M8 the maps themselves
change: walls and floors are drawn as built panels by what their texture is, at full resolution,
under a green overlay HUD.

| E1M1's start in '98 | Built panels, steel and plated floors |
|---|---|
| ![E1M1 in the '98 renderer](docs/screenshot-e1m1-98.png) | ![Panelled surfaces](docs/screenshot-e1m1-98-panels.png) |
| **A door: steel jambs, a hazard-striped lintel** | **A sign over a door** |
| ![A door frame](docs/screenshot-e1m1-98-door.png) | ![A sign over a door](docs/screenshot-e1m1-98-sign.png) |
| **Freedoom 2's MAP01** | **E1M3** |
| ![MAP01 in '98](docs/screenshot-map01-98.png) | ![E1M3 in '98](docs/screenshot-e1m3-98.png) |
| **E1M2: concrete, railings, a holographic panel** | **E3M1: red rock, railings** |
| ![E1M2 in '98](docs/screenshot-e1m2-98.png) | ![E3M1 in '98](docs/screenshot-e3m1-98.png) |
| **E3M2** | **E2M1** |
| ![E3M2 in '98](docs/screenshot-e3m2-98.png) | ![E2M1 in '98](docs/screenshot-e2m1-98.png) |
| **'98 LIT, chosen through Options > Renderer** | |
| ![98 LIT from the menu](docs/screenshot-e1m1-98-lit-menu.png) | |
| **A holographic panel at a computer wall** | **The same panels lit by Lumen (`-modern -look98`)** |
| ![A holographic panel](docs/screenshot-e1m1-98-holo.png) | ![Lit panels](docs/screenshot-e1m1-98-lit.png) |
| **A lamp and light panels warm a room** | **Nukage lights the yard green** |
| ![Baked lamp light](docs/screenshot-e1m1-98-light.png) | ![Nukage glow](docs/screenshot-e1m1-98-nukage.png) |
| **The shotgun, mid-pump** | **The '98 menu** |
| ![The shotgun's view model](docs/screenshot-e1m1-98-shotgun.png) | ![The '98 menu](docs/screenshot-98-menu.png) |
| **The zombieman as a skeletal model** | **The pistol firing** |
| ![The zombieman's model](docs/screenshot-e1m1-98-zombieman.png) | ![The pistol firing](docs/screenshot-e1m1-98-pistol-fire.png) |

Everything below describes the DoomUE base it starts from.

## The DoomUE base

DOOM 1 and DOOM 2 levels rendered and played in **Unreal Engine 5.9**, written in C++.
It reads the original WAD format directly. The project is modelled on
[Castle DOOM](https://github.com/mariuz/castle-doom), the Object Pascal port on
Castle Game Engine: Doom's data stays in Doom's own structures and runs Doom's 35 Hz game
logic, and each subsystem is presented through an Unreal Engine feature.

Freedoom Phase 1 and Phase 2 (BSD licensed, see `Content/WADs/COPYING.txt`) are bundled
and work out of the box. Your own vanilla-format `DOOM.WAD` / `DOOM2.WAD` and PWADs load
with `-iwad=` / `-file=`.

| Classic renderer, E1M1 | Doom 2 (Freedoom Phase 2) MAP01 |
|---|---|
| ![E1M1](docs/screenshot-e1m1-classic.png) | ![MAP01](docs/screenshot-map01.png) |

![Title](docs/screenshot-title.png)

## Doom → Unreal Engine

| Doom | Unreal Engine 5.9 |
|---|---|
| WAD lumps, `PLAYPAL`, `COLORMAP` | `FDoomWad` (plain C++), stacked IWAD + PWADs, last lump wins |
| Patches, `TEXTURE1/2` + `PNAMES`, flats, sprites | `FDoomGraphics` decodes to transient `UTexture2D`s (nearest filtering, box-filtered mip chain uploaded with `UpdateTextureRegions`) |
| `VERTEXES`, `LINEDEFS`, `SIDEDEFS`, `SECTORS`, BSP `NODES/SEGS/SSECTORS` | `FDoomMap`: Doom units and records; subsector polygons built by clipping the map bounds through the BSP. Vanilla nodes, ZDoom extended nodes (`XNOD`/`ZNOD`, `XGLN`/`ZGLN`, `XGL2`/`ZGL2`, `XGL3`/`ZGL3`; the `Z` variants inflated with the engine's zlib) and glBSP GL nodes (`GL_<map>` lumps, versions 1 to 5) all load into the same structures. UDMF maps (`TEXTMAP` with `ZNODES`) load through the same path: vertices, sectors, sidedefs, linedefs (flags, Doom specials with the tag in `arg0`) and things (skill, ambush, single-player flags) |
| Walls, floors, ceilings | `ADoomLevel`: `UDynamicMeshComponent` chunks (one static, one per movable sector, one per switch line; double-sided collision), one material ID per texture, Doom's pegging rules, masked mid-textures in non-colliding components. With the modern renderer the static chunk is also baked at load into runtime **`UStaticMesh`** tiles (1024 map units square, built from `FMeshDescription`s) that get mesh **distance fields** and Lumen surface cards; the dynamic mesh chunk then only collides. Content-hash GUIDs make each map's distance fields come from the DDC after their first build. Imported levels carry these tiles as saved assets (`/Game/Doom/Maps/<MAP>_Tiles`, baked at import or with **Bake Static Meshes**). They are used whenever a geometry signature matches, and they are how packaged builds get distance fields |
| Palette-exact colours | Every texture also has a palette-index twin (mips pick the palette entry nearest each 2x2 average); the classic shader computes Doom's colormap row and looks the colour up in the WAD's `COLORMAP` through `PLAYPAL` (Options > Colors: exact / smooth). The weapon uses the psprite's own row. Damage, pickup and radiation-suit palettes switch the whole `PLAYPAL` set (world, sky, sprites, weapon, status bar) exactly as Doom does; the smooth and modern modes use screen tints |
| Sector light, fake contrast, light diminishing | One texel per sector in a light texture updated each tic (`UpdateTextureRegions`), so flickering lights never rebuild meshes. A **Custom HLSL** node runs Doom's `scalelight` / `zlight` colormap selection per pixel from `PixelDepth` |
| Gun flash light, invulnerability, light amp | `UMaterialParameterCollection` (`MPC_Doom`) globals: `ExtraLight`, `FixedColormap`, `Tic` |
| Sky | Unlit material that projects the sky texture from the camera vector (1024 columns per turn, rows at slope `(100-R)/160`). Applied to sky ceilings and to the sky gaps Doom leaves undrawn |
| Animated flats/walls, scrolling walls (48), switches | `UMaterialInstanceDynamic` texture swaps (every 8 tics, or each group's own speed from a Boom `ANIMATED` lump); a `ScrollU` parameter; `SW1`/`SW2` pairs or a Boom `SWITCHES` lump (pairs up to the game's episode level) |
| `DEHACKED` lumps and `-deh` patches | `DoomDehacked`: Thing fields (health, speed, size, pain chance, missile speed and damage), Misc (starting health and bullets, caps, armor classes, BFG cells), Ammo (max and pickup sizes), BEX `[PARS]` and `[STRINGS]`. The WAD's strings name the levels (Freedoom's "E1M1: Outer Prison") and replace pickup messages. `Text` blocks rename sprites (4 letters) and sounds (up to 6), or replace whichever loaded string currently reads the old text; BEX `[SPRITES]` / `[SOUNDS]` rename too. Frame and code pointer edits are skipped: they index Doom's original state table, which the port does not ship (it is GPL source data) |
| `UMAPINFO` | `FDoomMapInfoSet`: level names and labels, music, sky, next / secret next map, par times, end of game, no intermission, story texts on a tiled backdrop, and boss actions (replacing the vanilla boss specials for that map) |
| Player | `ACharacter` + `UCharacterMovementComponent`: 16×56 capsule, eye at 41, 24-unit steps, Doom's heavy gravity. **Enhanced Input** actions and mapping contexts built in code, with gamepad support |
| Monsters | `ACharacter` possessed by an `AAIController`. Character movement does walking, stepping, ledge avoidance and flying. Decisions follow `p_enemy.c`: look, chase in 8 directions, new-chase-dir, melee/missile range checks, pain chance, infighting, door opening. Also the lost soul charge, arch-vile fire and resurrection, pain elemental spawning, revenant homing, mancubus spreads and boss-death specials |
| Line attacks, autoaim | `LineTraceSingleByChannel` / sphere sweeps, with Doom's `P_AimLineAttack` vertical window |
| Missiles | `UProjectileMovementComponent` (swept, built-in homing for revenant tracers) on a custom `DoomMissile` collision channel that ignores impassable lines, like Doom |
| Particles (modern renderer) | **Niagara** lightweight (stateless) emitters: bullet sparks, blood, and fire / plasma / BFG bursts coloured like the missile's light, on top of Doom's own sprite effects. The content commandlet copies the engine's *Directional Burst (Lightweight)* template and sets its modules through reflection. `-noparticles` turns them off |
| Damage, splash | Unreal's damage framework: `ApplyPointDamage`, `ApplyRadialDamageWithFalloff` with a visibility check, `TakeDamage` overrides (armor absorption, pain, gibs, splash-immune bosses) |
| Impassable / monster-blocking lines | Invisible collision meshes. Monster capsules use a custom `DoomMonster` object channel that only the monster-block mesh responds to |
| Pickups | Overlap events on capsules |
| Sound effects (`DS*` DMX) | Converted to 16-bit PCM, played as `USoundWaveProcedural` with `USoundAttenuation` (full volume within 200 units, silent at 1200) and `USoundConcurrency` voice limiting |
| Music (`D_*` MUS or MIDI lumps + `GENMIDI`) | `FDoomSong` parses MUS (140 Hz ticks) and standard MIDI (tempo map) into timed events; `FDoomMusicPlayer` is an OPL-style FM synthesizer written for this port: 18 two-operator voices programmed from the WAD's GENMIDI bank (multipliers, ADSR envelopes in dB, 8 waveforms, feedback, FM / additive connection, key scaling, tremolo and vibrato, double-voice instruments, the percussion bank), with stereo panning. It renders on the audio render thread through a `USoundWaveProcedural` subclass on a 2D music `UAudioComponent`: level tracks, Doom 2's MAPxx table, intermission and title music |
| Save games (`p_saveg.c`) | Unreal's **SaveGame** system: `UDoomSaveGame` header (IWAD, map, skill, description, date) plus a versioned `FArchive` blob with sectors, lines, switch textures, movers, light effects, buttons, the player, monsters (AI state, animation, corpses, targets), things and missiles in flight (type, position, velocity, age, shooter and homing target). Loading rebuilds the map without its things, applies the state and rebuilds only the affected geometry. F6 / F9 quick save and load, six menu slots, `-loadgame=N` |
| Status bar, face, weapon sprites, messages, automap, intermission | `AHUD` drawing the WAD's own patches with `UCanvas` in Doom's 320×200 frame at 4:3 |
| Menu (`m_menu.c`) | `FDoomMenu` with the WAD's `M_*` graphics at Doom's positions and the blinking skull: main menu, episodes (and UMAPINFO episodes), skills with a Nightmare prompt, options (end game, messages, mouse sensitivity thermometer, sound volume, plus renderer / field of view / warp rows in the STCFN font), SFX and music thermometers that apply live, six load / save slots in the `M_LS*` boxes (saves are named by typing, with Doom's `_` cursor; an empty name saves with an automatic description), Read This! pages and a quit prompt. F1 to F4 open help, save, load and sound; Y / N answer prompts; changes persist through `UDoomSettings::SaveConfig` |
| Endings (`f_finale.c`) | Episode and chapter texts (`E1TEXT`.., `C1TEXT`.. from the WAD's strings) typed out on their backdrop flats, end pictures (`CREDIT`, `VICTORY2`, `ENDPIC`), the bunny scroller (`PFUB2` to `PFUB1`, then `END0`..`END6`), and the Doom 2 cast call on `BOSSBACK`: each monster walks, attacks and dies when you fire, named by the WAD's `CC_*` strings. UMAPINFO `endpic` / `endbunny` / `endcast` choose the ending |
| MAP30's Icon of Sin | The spawn shooters (type 89) wake when they see you and spit cubes at the spawn targets (87) in turn; each cube hatches a monster with Doom's weighted pick; the brain's death sets off explosions before the level ends |
| Game loop (`G_Ticker`, `G_ExitLevel`) | **Gameplay framework** split: `ADoomGameMode` runs the fixed 35 Hz clock and the level flow (exits, intermission, next map); `ADoomGameState` holds the replicated flow record (phase, map, level tic, kill / item / secret totals); `ADoomPlayerState` holds the inventory and each player's own kills, items, secrets and frags, and carries them through travel. See [docs/Architecture.md](docs/Architecture.md) |
| Network games (`d_net.c`, co-op, deathmatch) | Unreal **replication**, server-authoritative instead of Doom's lockstep. The listen or dedicated server simulates; clients build the map named by the replicated flow record. Changed sectors and switch textures arrive through fast arrays, and monsters, things and missiles are replicated actors with replicated sprite state. Input reaches the server through RPCs, the inventory uses a bit-packed net serializer, and sounds and effects are multicast. Up to 4 players get co-op starts, or deathmatch starts with weapons-stay, frags and respawn. See [docs/Multiplayer.md](docs/Multiplayer.md) |
| Simulation (`P_Ticker`) | `UTickableWorldSubsystem` (`UDoomWorld`) running one tic when the game mode's clock asks: movers, lights, specials, monsters, things, missiles |
| Info tables (`info.c`: mobjinfo, weapons, `d_items.c`) | `USTRUCT`s for things, projectiles, weapons and game rules, kept in a **`UPrimaryDataAsset`** (`/Game/Doom/Data/DA_DoomGameData`, `UDoomGameData`) that the editor shows and edits. The game copies it at start, and DeHackEd patches change that copy. Without the asset the built-in tables are used |
| Settings | `UDeveloperSettings` (Project Settings → Game → Doom) |
| Authored assets | **None checked in.** The editor module (`DoomUEEditor`) generates the materials, the parameter collection, a default texture and the Niagara effects in code (`UMaterialEditingLibrary`, reflection on Niagara's lightweight emitters) on first editor launch, or `-run=DoomContent` |

### Three renderers

* **Classic** (default): unlit, with Doom's palette-space lighting: sector light, fake contrast,
  distance diminishing, full-bright frames, gun flash, and the invulnerability / light-amp colormaps.
  Manual exposure and `ToneCurveAmount = 0` keep the palette colours 1:1, and anti-aliasing is
  off so they stay sharp in motion. **Options > Pixels** (`-pixels=`) draws the 3D view at
  320x200 or 640x400 and scales it up with nearest-neighbour filtering, for Doom's chunky pixels. Spectres use a
  translucent material that copies the scene one 320x200 row above or below and darkens it,
  like Doom's fuzz.
* **Modern** (`-modern`, or toggle in the menu): lit materials. Sector light becomes emissive
  ambient that **Lumen** GI and reflections spread, with mesh distance fields from the baked
  static-mesh tiles for software Lumen. Niagara sparks, blood and explosion bursts.
  There are dynamic shadow-casting point lights on projectiles, explosions, the muzzle flash and
  light-emitting decorations, plus volumetric `ExponentialHeightFog`, a sun, a real-time-captured
  `SkyLight` and bloom.

* **'98** (`-r98`, or the third choice of Options > Renderer): the start of the 1998 look
  ([docs/Doom98.md](docs/Doom98.md)). It draws the classic renderer's surfaces with bilinear
  textures (blended by hand in the materials, weighted by alpha so masked textures get no dark
  fringe), smooth colours instead of the palette's bands, 640x480 scaled up, and a post-process
  material that holds the picture in 16-bit colour (5-6-5) with a 4x4 ordered dither. A detailing
  pass (`Doom98Detail.h`) generates baseboards, cornices, pilasters, door frames and step nosings
  from the map's lines and sectors, by what each wall's texture is, in a mesh that never collides.
  A light sheet baked per map (`Doom98Light.h`) smooths the sector light across sector borders and
  adds coloured light, with shadows, from lamps, torches, light textures, nukage and lava.
  The pistol and the shotgun are low-poly models in the 3D view (`Doom98ViewModel.h`), made in
  code and posed by Doom's weapon frames.
  The menu is typed over a backdrop printed from the WAD's `FIREBLU1`, and the status bar shows a
  portrait rendered with Blender (`Doom98FrontEnd.h`, `Tools/Art98/make_art.py`). The other weapons
  are still the WAD's pixels.

## Build and run

Requirements: Unreal Engine 5.9, Visual Studio 2022/2026 with the C++ game workload. Windows is
the platform this was built and tested on.

```bash
"C:/Program Files/Epic Games/UE_5.9/Engine/Build/BatchFiles/Build.bat" DoomUEEditor Win64 Development -Project="E:/Work/SessionFolderUnrealClaude/DoomUE.uproject" -WaitMutex
```

Open `DoomUE.uproject` in the editor once: it generates `Content/Doom/Materials/*` and
`Content/Doom/Effects/*`. You can also generate them headless (`-effects` or `-materials` limits
it to one kind; new materials mean a long shader compile on the next run):

```bash
"C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "E:/Work/SessionFolderUnrealClaude/DoomUE.uproject" -run=DoomContent -force
```

Then press Play, or run standalone:

```bash
"C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe" "E:/Work/SessionFolderUnrealClaude/DoomUE.uproject" -game -windowed -ResX=1280 -ResY=800
```

The first time each material permutation is used, Unreal compiles shaders on demand. It shows
"Preparing Shaders" and draws untextured surfaces for a few seconds to a few minutes (longer for
modern mode). A packaged build precompiles them. When packaging, `Content/WADs` is staged as
loose files.

### Playing in the browser

Each release has a web build on GitHub Pages, **https://mariuz.github.io/unreal-doom/**: UE 5.9's
Wasm platform (WebAssembly with WebGPU) in Chrome, Edge or Safari, on the classic renderer (the web
has no Lumen). `Tools/package_web.bat` builds it, and the `Web release` workflow runs it on a
self-hosted runner when a release is published; see [docs/WebRelease.md](docs/WebRelease.md).

### Packaging

The project packages as a standalone Win64 game:

```bash
Tools/package.bat E:/Work/DoomUE_Package
```

It first bakes a static-mesh **tile set** for every map of the IWAD
(`-run=DoomContent -baketiles=all`, into `Content/Doom/Tiles/<wads>/<MAP>`, git-ignored), then runs
`RunUAT BuildCookRun -platform=Win64 -clientconfig=Development -build -cook -stage -pak -archive`.
Add `-iwad=freedoom2.wad` (or `-file=` for PWADs) after the folder to bake another WAD's maps.

* `Content/WADs` is staged as loose files (`DirectoriesToAlwaysStageAsNonUFS`), so WADs can be
  swapped after packaging.
* The generated materials and effects cook from `/Game/Doom` (`DirectoriesToAlwaysCook`).
* Every imported level is added to `MapsToCook` in `DefaultGame.ini` by the importer.

Run `DoomUE.exe` from the archive folder. It takes the same switches; for example
`DoomUE.exe /Game/Doom/Maps/L_E1M1 -modern` plays an imported level, and `DoomUE.exe -warp=E1M2 -modern`
a map straight from the WAD. Packaged games cannot build meshes at runtime, so the modern renderer's
distance fields come from baked tiles:
* an imported level uses its own tiles, which include its sector edits;
* any other map uses its WAD's tile set.

Both are used only when their signature still matches the map's geometry; otherwise the
procedural geometry is drawn and the log says which bake is out of date. In the editor, maps
without saved tiles are baked when they load.

### Command line

| Option | |
|---|---|
| `-iwad=freedoom2.wad` | IWAD in `Content/WADs` or an absolute path |
| `-file=a.wad,b.wad` | PWADs on top |
| `-deh=patch.deh[,...]` | DeHackEd / BEX patches after the WADs' own `DEHACKED` lumps |
| `-warp=E1M1` / `-warp=MAP07` / `-warp=7` | start on a map (otherwise the title screen) |
| `-skill=1..5` | |
| `-modern` / `-classic` / `-r98` | renderer |
| `-nomodels` | '98 with Doom's sprites instead of the view models and the monster models |
| `-nofeel` | '98 without its combat feedback (hit markers, the shot's punch, the damage arc, the low-health pulse) |
| `-ownhands` | '98's weapons held by the art script's hands, not Unreal's (which need `Tools\copy_unreal_hands.bat` first) |
| `-atlasface` | '98's corner face from the atlas of still pictures instead of the live head |
| `-autoface=<lump>[,<health>]` | that face in '98's status bar whatever the game says (`STFOUCH2,50`), for pictures of each |
| `-autokill=<seconds>` | with `-autotest`: every monster dies that long before the picture |
| `-classicui` | '98 with Doom's own menu and status bar |
| `-retro98` | '98 with M1's 1998 limits: 480 rows and a 16-bit dithered picture |
| `-modern -look98` | '98 LIT (also Options > Renderer): '98's whole look in the modern renderer, the built panels as lit materials under Lumen, with the detail, models and HUD |
| `-nolightmap` / `-dumplight98` | '98 without its baked light sheet (to compare) / save the sheet as `Saved/Screenshots/light98_<map>.png` |
| `-autotest[=seconds] [-autoyaw=deg] [-autopitch=deg] [-autopos=x,y] [-autoangle=deg] [-autoweapon=n] [-autofire=s] [-automenu] [-autolit]` | ignore input, screenshot to `Saved/Screenshots/.../autotest_<map>.png`, quit; `-autopos` stands the player at a map position first (Doom units), looking along Doom's angle `-autoangle` (0 east, 90 north); `-autoweapon` gives every weapon and takes number n in hand (0 fist, 1 pistol, 2 shotgun...); `-autofire` holds the trigger from s seconds before the picture; `-automenu` opens the main menu for it; `-autolit` steps Options > Renderer to '98 LIT first, as a player would |
| `-nomips` | debug: no texture mip chain |
| `-nomusic` | silence the music |
| `-loadgame=N` | start from save slot N (0 = quicksave) |
| `-maptest=a.wad,b.wad[:MAP]` | load a map from each PWAD (over the IWAD) and log its node format and subsector area |
| `-patchtest` | log the values DeHackEd, UMAPINFO and Boom lumps changed |
| `-endtest [-endpress=N]` | with `-warp`: exit the map straight into its ending and press Enter N times (texts, pictures, bunny, cast) |
| `-brainawake` | wake MAP30's monster spawner at once |
| `-menupage=N [-menuitem=N]` | open a menu page (0 main, 2 skill, 4 options, 5 sound, 6 load, 7 save, 8 help, 9 quit) for screenshots |
| `-respawn` | Nightmare-style monster respawning on any skill |
| `-smooth` | the smooth light approximation instead of the exact COLORMAP |
| `-pixels=200` / `-pixels=400` | classic renderer: draw 200 (320x200) or 400 (640x400) rows and scale them up with sharp pixels (Options > Pixels) |
| `-quality=low` / `medium` / `high` | modern renderer: the engine's scalability levels for shadows, GI, reflections, effects and post process (Options > Quality) |
| `-upscale=50` | modern renderer: render the 3D view at this screen percentage and let TSR upscale it (Options > Upscale) |
| `-forcepalette=N` | hold `PLAYPAL` palette N (1-8 pain, 9-12 pickup, 13 radiation suit) for screenshots |
| `-fxtest` | with `-modern`: every particle burst in a row in front of the player, four times a second |
| `-noparticles` | no Niagara bursts in the modern renderer |
| `-spawnfront=DoomEdNum` | a monster in front of the player at start |
| `-savename=TEXT [-savecommit]` | with `-warp`: type TEXT as save slot 1's name, optionally press Enter |
| `-killtype=DoomEdNum` | 2 s in, kill every monster of a type (boss-action checks) |
| `"/Engine/Maps/Entry?listen"` / `127.0.0.1` | host a network game (listen server) / join one; see [docs/Multiplayer.md](docs/Multiplayer.md) |
| `-deathmatch` | deathmatch rules for a network game (deathmatch starts, weapons stay, no keys, frags) |
| `-nettest` | on a listen server and a client: the scripted two-process network test (logs `NetFingerprint`, screenshots) |
| `-exittest` | with `-warp`: kill two monsters as the player, exit, wait in the intermission, continue; checks the level totals, the player state's credit and the inventory carried into the next map, which loads in the background (PASS/FAIL, then quits) |
| `-savetest` | with `-warp`: kill and wake some monsters, open a door, save, scramble the world, load, and log PASS/FAIL comparing the state |
| `-playtest` | with `-warp`: the scripted play-through of doors, lifts, teleporters, splash damage, walking, fire rates, monsters, the automap, prompts, the renderer switch and the intermission, PASS/FAIL per step (see [docs/Testing.md](docs/Testing.md)) |
| `-dumpmusic=D_E1M1[,seconds]` | render a song to `Saved/music_<lump>.wav` and log notes / RMS / peak |

### Controls

WASD / arrows move, mouse looks, LMB / Ctrl fires, E / Space / RMB uses, 1-7 / mouse wheel
switches weapons, F6 / F9 quick save / load, Tab opens the automap, Shift toggles run (always-run is on by default), and
Esc opens Doom's menu (F1 help, F2 save, F3 load, F4 sound volume; Y / N answer prompts; Esc closes it, Backspace goes back a page). Options also switch the renderer, field of view and warp to any map. Gamepad works too.

**Rebinding:** Options > Controls lists every keyboard and mouse control with its keys. Select one and
press the new key (Esc keeps the old one); it replaces the first key, a second key stays. *Reset to
defaults* at the bottom. The changes are Enhanced Input user settings, saved per player. The input
actions and mapping contexts are assets in `/Game/Doom/Input` (`-run=DoomContent -input [-force]`
regenerates them from `DoomInput::Build`; without them the game builds the same set in code).

On the automap: = and - zoom, F toggles follow mode (with it off the arrows pan), 0 shows the whole
map, M marks a spot, C clears the marks, G toggles the grid.

Console (`~`): `DoomMap E1M3`, `DoomGod`, `DoomGiveAll`.

## Documentation

* [docs/Architecture.md](docs/Architecture.md): how the port uses Unreal's gameplay framework
  (game mode, game state, player state, world subsystem), the 35 Hz clock, credit, saves, and
  map loading on worker threads.
* [docs/Doom98.md](docs/Doom98.md): the '98 direction: the concept, the third renderer
  (detailing pass, baked light, the 1998 look, view models, the grunge front end) and its milestones.
* [AGENTS.md](AGENTS.md): handover notes for the next agent (AI or human): conventions, build and
  test commands, tooling and code traps already found, related projects, where things stand.
* [docs/Testing.md](docs/Testing.md): the automation tests (maps and node formats, DeHackEd /
  Boom / UMAPINFO patches, save and load, level exits, map editing, screenshot comparisons, each
  play-test step, real key presses in PIE), run from the Session Frontend or with
  `Tools/run_tests.bat` in CI.
* [docs/AI.md](docs/AI.md): SMART monsters (Options > Monster AI): an AI controller with
  perception, a Behavior Tree and EQS queries choose where monsters go, over paths through the
  map's subsectors; Doom's code still decides the attacks.
* [docs/Multiplayer.md](docs/Multiplayer.md): co-op and deathmatch for up to 4 players: how to
  host and join, the rules, what replicates, and the two-process `-nettest`.
* [docs/EditingMaps.md](docs/EditingMaps.md): the editor workflow for importing and editing maps.
* [docs/EngineUpgrade.md](docs/EngineUpgrade.md): the checklist for a new engine version
  (`Tools/upgrade_check.bat`), what changed from 5.8 to 5.9, and what is known about Unreal Engine 6.
* [docs/WebRelease.md](docs/WebRelease.md): the web build (UE 5.9's Wasm platform) and the
  release workflow that publishes it to GitHub Pages: the self-hosted runner, emscripten, the
  page's settings, testing it locally.
* [docs/Lyra.md](docs/Lyra.md): Doom maps as **Lyra Starter Game** arenas (E1M1 as an Elimination
  map with Lyra's heroes, weapon pads, launch pads, bots and materials), and how to build more.

## Editing maps in the Unreal editor

Every WAD map can become a normal Unreal level that you edit with the usual tools and play
with **Play**:

1. **Doom > Open / Import Map** in the level editor's menu bar lists the WAD's maps. Picking
   one saves it as `/Game/Doom/Maps/L_<MAP>.umap` the first time (later it just opens). Headless:
   `-run=DoomContent -importmap=E1M1,E1M2` (or `all`; `-force` replaces existing levels).
2. The level holds a **DoomMap** actor that draws the WAD geometry in the viewport (Doom's
   palette lighting, or the lit materials with *Preview Modern*), and one **Doom Thing** marker
   per thing, drawn with its own sprite and an arrow for its facing. The Outliner sorts them
   into `Doom/Monsters`, `Doom/Items`, `Doom/Decorations` and `Doom/Starts`.
3. Move, rotate, duplicate (Alt-drag) or delete markers. Pick a marker's **Thing Type** from
   the list (or type a **DoomEdNum**) and set its **Skill** flags, **Ambush** or
   **Multiplayer Only**. Markers snap their feet to the floor of the sector they stand in.
4. To change a room, use **Add Sector Edit** on the DoomMap actor (it lands in the sector under
   the viewport camera), or place a **Doom Sector Edit** actor yourself and move it into the room.
   Tick the values to override: floor and ceiling height, light, floor and ceiling flats (from
   the WAD's list), special, tag. **Read From Sector** fills in the WAD's values. The
   preview rebuilds as you edit.
5. **Play** starts that map. The game loads the WAD map, applies the sector edits and spawns
   things from the markers (untick *Use Thing Markers* to use the WAD's THINGS lump again).
   **Import Things** on the DoomMap actor resets the markers to the WAD's.

The geometry itself (vertices, lines, textures) still comes from the WAD, so edit it in a
Doom map editor; heights, lights, flats and everything placed in the map are editable here.

### Editing the game tables

Open **`Content/Doom/Data/DA_DoomGameData`** to change the game's monsters, pickups, decorations,
missiles, weapons and rules. Each thing lists its frames, size, health, speed, pain chance, flags
(as checkboxes), attack kind, missile, drop, pickup, sounds and light. Projectiles list their
speed, damage, splash and light. Weapons list their sprites, ammo, firing frames, sound and slot.
The rules cover starting health and bullets, armor classes, soulsphere / megasphere health and
ammo limits.

The game reads the asset at start (Project Settings > Game > Doom > Game Data picks another one),
then applies the WAD's and `-deh` DeHackEd patches on top. The asset itself never changes.
`-run=DoomContent -gamedata -force` rewrites it from the built-in tables, discarding edits.

**Tools > Validate Data** (or right-click > Asset Actions > Validate) checks the tables before a
game runs: unique thing numbers and projectile names, missiles and drops that exist, four-character
sprites, frame letters A to `]`, sizes, tics and rules in range. The game logs the same problems
(`LogDoomGame`) when it loads the asset. The input mapping contexts and the AI's blackboard, behavior
tree and EQS queries are checked too.

## Source layout

```
Source/DoomUE/            runtime module
  DoomWad          WAD directory, palettes, colormap, map list
  DoomMap          map lumps, BSP, subsector polygons, neighbour queries, 2D line traces
  DoomGraphics     patches, composite textures, flats, sprites, animations, switches -> UTexture2D
  DoomInfo         thing / projectile / weapon tables (sizes, frame letters, behaviour) as USTRUCTs
  DoomGameData     UPrimaryDataAsset holding the editable copy of those tables
  DoomLevel        geometry chunks, materials, sector light texture, blocking collision
  DoomSpriteComponent  8-rotation billboard sprites with animation
  DoomThing        decorations, pickups, barrels, effects
  DoomMonster      monster AI
  DoomProjectile   missiles, BFG spray
  DoomPlayer       movement, inventory, weapons state machine, damage, pickups
  DoomWorld        UTickableWorldSubsystem: one tic of movers, specials, lights, monsters
  DoomGameState    level flow record: phase, map, level tic, kill / item / secret totals
  DoomPlayerState  inventory, the player's own kills / items / secrets / frags
  DoomSound        DMX -> procedural sound waves
  DoomHUD          status bar, weapon, automap, menu, intermission, title
  DoomMapActors    editor-editable levels: DoomMap preview actor, thing markers, sector edits
  DoomGameMode     boot, the 35 Hz clock, exits, intermission, next map
  DoomPlayerController / DoomSettings / DoomAssets
Source/DoomUEEditor/      editor module: material, MPC and Niagara generation, map import,
                          the Doom menu, -run=DoomContent
```

## Status

Verified on this machine (UE 5.8.1, Windows 11): both targets compile cleanly, the materials
generate and compile, and the automated captures above render E1M1 (Freedoom 1), MAP01
(Freedoom 2) and the title screen in classic mode, and E1M1 in modern mode once shaders finish.
E1M1's BSP gives 682 subsector polygons with a total area of 6,712,686 square units, matching
the Pascal port's reference (6,712,683) to rounding. Music: Freedoom's D_E1M1 (12,440 events) and D_RUNNIN render
without clipping at about 16x real time, and start on the title screen and on map load
(listen to `Saved/music_*.wav` from `-dumpmusic`; the FM model approximates an OPL3, it is
not a cycle-accurate emulation). Save games: `-savetest` on E1M1 saves with a door in
motion, 2 corpses and 3 hunting monsters, scrambles the world and loads it back to an
identical state fingerprint (PASS). It also fires a rocket and a revenant tracer before saving;
both come back with the same positions and velocities.

WAD formats, with the castle-doom test data (`Tests/wads`, regenerated by its
`tools/make_znodes.py` and this repository's `Tools/make_gl_wads.py`): E1M1 rebuilt with
XNOD, ZNOD, XGLN, ZGL2, XGL3, ZGL3 and glBSP v2, v3, v5 nodes all give the vanilla
682 subsectors and area 6,712,686 (glBSP v1 stores 16-bit vertices: 6,709,159);
`test.deh`, `boom.wad` and `umapinfo.wad` apply as expected (`-patchtest`), and killing
E1M1's imps fires the UMAPINFO boss action. `Tools/make_udmf_wad.py` converts E1M1 to UDMF
(`Tests/wads/e1m1_udmf.wad`): it loads with the vanilla 682 subsectors and area and plays the
same; `Tests/wads/text.deh` renames imps to the baron sprite, the pistol sound to the shotgun's,
health bonuses to armor bonuses and replaces Freedoom's clip message by matching its text.

Endings (`-endtest`): E1M8 shows Freedoom's episode text, then `CREDIT`; E3M8 goes to the
bunny; Freedoom 2's MAP30 starts the cast call. With `-brainawake`, MAP30's spawner hatched
hell knights, arachnotrons, a cacodemon and barons at the spawn spots.

Palette-exact lighting, the spectre fuzz material and Nightmare respawning (on skill 5, 4 of 5
killed zombiemen rose again within 75 s) were checked with `-autotest` captures. Level
collision is now cooked synchronously at load: before, the player could spawn before the
floor's collision existed and fall out of the map (seven consecutive runs now start at the
exact player start).

Movement fixes found playing E1M1: floor and ceiling triangles were wound backwards for
Unreal's collision, which made every step up next to a lift or door report a downward
surface and refuse the step (the E1M1 lift could not be boarded); moving sectors no longer
emit zero-height wall quads and rebuild their collision instead of rewriting a cooked mesh
in place (a crash while a lift moved); textures are filled completely before their GPU
resource is created (an intermittent startup assertion). `-steptest=x,y,angle,seconds[,sector]`
walks the player from a point and logs height and a sector's floor.

Screen palettes: `-forcepalette=4` (pain) and `-forcepalette=13` (radiation suit) captures show
the world, sky, sprites, weapon and status bar all shifted through the WAD's own palettes. The
first run after regenerating materials compiles shaders for several minutes; later runs are cached.

Network games (`-nettest`, a listen server and a client on one machine, E1M1):
* **Co-op:** the players start at co-op starts 1 and 2 and see each other's marine sprite. The
  client builds the map from the replicated flow and receives 208 things (the multiplayer-only
  ones included) and 29 monsters. Two monster kills by the host reach the client as corpses and
  as the host's credit. The opened door's ceiling follows on the client (−128 → −4), the
  client's shot through the server RPC costs it a bullet, and the intermission shows a row per
  player.
* **Deathmatch:** the players use deathmatch starts and keys are left out. The host fragging the
  client counts one frag, the client's Use respawns it at a start, and the intermission and
  status bar show frags.
* **Not yet verified:** the second process on this 4-core machine was still compiling shaders
  during its short run, so the client's 3D view itself has not been captured.

Gameplay framework: `-exittest` on E1M1 kills 2 monsters as the player. The game state counts
2 kills and the player state credits 2. The exit goes to the intermission (52 tics in 1.5 s),
then E1M2 starts with both counters at zero and the shells set before the exit (17) carried
over (PASS). `-savetest`, `-endtest` and the imported E1M1 level behave as before.

Packaged build: `BuildCookRun` produces a 970 MB Win64 build in about 2 to 6 minutes (cook
included).
* `DoomUE.exe /Game/Doom/Maps/L_E1M1 -modern` draws E1M1 with its 18 saved tiles and cooked
  distance fields, with no "Preparing" messages.
* `DoomUE.exe -warp=E1M1 -savetest` passes.

The tile signature is quantized and upper-cases its texture keys. A packaged game creates its
names in a different order than the editor, and an `FName` keeps the casing of its first use, so
the raw names hashed differently.

Editable levels: `-run=DoomContent -importmap=E1M1` saves E1M1 with 292 thing markers;
playing it spawns the same 180 things and 29 monsters, at the same positions, as the WAD's own
lump. `-run=DoomContent -edittest=E1M1` opens the level as the editor does and builds the
preview. It then raises the start sector's floor by 48 with a sector edit, turns an imp into a
baron, and saves `/Game/Doom/Tests/L_E1M1_Edit` (PASS). Playing that level starts on the raised,
fully lit floor, with the baron's extra health in the monster total.

Modern renderer: E1M1's static chunk bakes into 18 static-mesh tiles in about 0.2 s at load. Their
distance fields (126 voxels across, 40-65% occupied) build in the background, 5-30 s per tile on
the first load of a map (the engine shows "Preparing Mesh Distance Fields"); later loads read them
from the derived data cache. `-fxtest` captures show the five Niagara bursts. The `-autotest`
log line reports the tile and burst counts.

Map loading: E1M1's level build went from 1.35 s to about 0.2 s (classic) and 0.3 s (modern, with
the tile bake). Most of the old time was the procedural mesh recooking collision once per section;
it now cooks once per chunk. The map's 170 pictures decode and the 23 chunks generate on worker
threads. `-exittest` now also checks that E1M2 loads in the background behind the "Entering" screen
(about 0.5 s while the screen keeps drawing), and saves `exittest_loading.png`. `-savetest`,
`-edittest`, the Lyra export and the classic and modern captures give the same results as before.
A `-steptest` from E1M1's start walks the floors, steps down into the next room and stops at a wall.

Game tables: `DA_DoomGameData` holds 115 things, 9 projectiles and 9 weapons. With `test.deh`,
`-patchtest` logs the same patched values as before (imp health 1, initial health 50 and bullets
20, imp fireball speed 20 and damage 1), now applied on top of the asset. Setting the imp's health
to 777 and the starting bullets to 77 in the asset (an editor Python script) showed up in the
game unchanged. `-savetest`, `-exittest`, `-edittest` and MAP30's `-endtest` pass with the asset.

WAD tile sets: `-baketiles` bakes E1M1 and E1M2 with the same signatures the game computes
(`74c3d863`, `17b4800a`), and a modern `-warp=E1M2` run draws the 18 baked tiles of
`/Game/Doom/Tiles/freedoom1/E1M2`. `DoomUE.Editor.WadTiles` checks the same in PIE.

Automation tests ([docs/Testing.md](docs/Testing.md)): `Tools/run_tests.bat` ran 12 tests in
about a minute at first (47 now, with the play-test steps and the key presses): maps and node formats, the four patch kinds, save and load, the level exit, the map
editing, and the classic and modern screenshots. All pass. With `-NullRHI` the screenshot tests skip.
The classic screenshot matches its approved image exactly, and the modern one differs by about
0.07%. A failing test makes the run exit non-zero (checked with a deliberately wrong expectation).
Writing them found a crash: reloading the WADs while a map was loaded left the level pointing at
freed graphics. `InitWads` now unloads the map first.

Play-testing (`-playtest`, [docs/Testing.md](docs/Testing.md)): nobody has played the
interactive features by hand yet, so the gameplay code was audited against vanilla 1.9 and each
fix checked with a scripted play-through. On the code before it, 8 of the first 11 steps failed on
E1M1: doors never closed and lifts never came back up (a closing door or rising lift took itself for
blocked on every tic), rocket splash did a flat 128 damage, the plasma gun fired 4 times in 2 s
instead of 24, a cacodemon fell to the floor for good after a hit, and 6 of E1M1's 29 monsters froze
(the walk test was taller than the monster). Also fixed: teleporters ran line crossings from the old
spot and never telefragged; knockback came from the shooter instead of the missile and was capped;
hitscan damage was credited to the controller (no retaliation or infighting); impassable lines
blocked monster sight; same-species missiles hurt; the arch-vile rule was inverted; walking used
Unreal's braking (a 23-unit stop instead of Doom's 160-unit slide), turning with keys depended on
the frame rate; there was no view bob; the automap only learned lines while open; a stray click
confirmed the quit prompt; the renderer switch reloaded the level from scratch; the IWADs had no par
times. Now all 17 steps pass or skip on Freedoom's E1M1, E1M2 and E1M4 and Freedoom 2's MAP01 and
MAP05, and the 13 automation tests pass except `E1M1Modern` on a GTX 950 machine, which fails the
same way without these changes (Lumen lighting differs by GPU; the approved image is from the owner's machine).

A second pass (`feature/vanilla-differences`) fixed most of what the audit had left:
* specials: raise-and-change floors and plats take the new texture as they start; a sector-10 door
  closes after 30 s like a normal door, silently at load; doors and switches can't be used from their
  back side; monsters' bullets open GR door 46; shooting switches no longer depends on rounding;
  vanilla stop sounds for doors, crushers and ceilings;
* player: missiles take the autoaim angle and fly from 32 units up; autoaim takes barrels and other
  players; BFG tracers aim like vanilla from the ball's flight, and the BFG flash shows; P_GiveAmmo's
  weapon switches; gibs below -100; the fist spreads, the saw turns you 4.5 degrees a hit; strafing
  at 0.8 of forward speed; a second computer map is left; IDDQD heals;
* monsters: flyers rise or sink into openings they fit (floatok); knockback can't push monsters off
  ledges; the pain elemental's death souls follow its attack's rules (20-soul limit, clear spot);
  lost souls play their death frames;
* UI: automap zoom, pan, follow, big map, marks, grid, other players' arrows, the 1.2 stretch, and
  vanilla's computer-map lines; INTERPIC for episode 4; the bunny scroll the right way round; Esc
  closes the whole menu (Backspace / B go back one page).

Corpses sleep (`perf/sleeping-corpses`): a corpse that has rested a second on a floor nothing is
moving stops its Character Movement and actor ticks, and once its death frames are over its sprite
stops ticking too; `UDoomWorld` turns the sleeping sprites to the camera in one loop, only the ones
on screen. A floor lowering under a corpse, a resurrection or a loaded save wakes it. With every
monster killed, E1M4's 126 corpses run no movement, actor or sprite ticks (378 tick functions
before). Found on the way: pickups blocked monsters and missiles (the project's collision channels
default to Block and engine profiles don't list them), so monsters couldn't cross items, corpses
landed on their own dropped clip and rockets burst on ammo on the floor; the play-test's chase step
now reaches 118 of 118 monsters on E1M4. A raised monster also stayed a corpse on network clients.
One-frame things (most decorations and items) sleep the same way from the start, while torches and
glowing items keep ticking: 77 to 144 fewer sprite ticks per map (E1M1: 121 of its 194 things), with
the classic screenshot still pixel-exact (the idle face now takes its random numbers from the tic,
so it repeats run to run as vanilla's M_Random does).

Level design in the editor (`feature/line-edits`): a *Doom Line Edit* actor overrides a line's
special, tag, flags and both sides' textures (a shared side is copied first), and the viewport draws
what the specials do: a line from each trigger to the sectors it tags and sector outlines coloured by
kind (doors, lifts, teleporters, crushers, floors, lights, secrets, damaging floors), with a red cross
on tags that point at nothing. `-edittest` now also turns E1M1's first door line into an impassable
wall with a new texture and checks the overlay (222 lines on E1M1); playing the saved level applies
the line edit.

The map checker (`feature/map-checker`): **Check Map** on the DoomMap actor or in the Doom menu lists
the map's problems with the edits applied on the Message Log's *Doom Map Check* page (errors: tags
with no sector, teleporters with no destination, unknown textures, open sectors, locks with no key on
some skill, no start...; warnings: tag 0, missing textures, monsters too tall for their room, no
exit...), each selecting its actor or moving the camera there; `-run=DoomContent -checkmap=all`
for the log. Freedoom's 68 maps have no errors. `-edittest` breaks a tag on purpose and checks the
checker names that line.

Smaller files (`feature/split-files`): no source file is over 1,200 lines now. The six big ones were
split by job, with no change in behaviour:

* **`DoomWorld.cpp`:** split into map setup and the tic, sectors (movers, lights, damage), specials
  (line activation, teleports), flow (level flow, players, network) and presentation (sound, music,
  palette).
* **`DoomContentBuilder.cpp`:** split into materials, effects, the Lyra export, and maps (import,
  tiles, the edit test).
* **The map editor:** split into the view, the panels and the editing.
* **Others:** the monster's combat and SMART steering, the marine's weapons, and the editor's thing
  markers and sector and line edits each have a file of their own.

What the pieces share lives in small private headers, in named namespaces.

Log categories (`feature/log-categories`): the game logs by system instead of everything under
`LogDoom`, so the Output Log's filters or `-LogCmds="LogDoomAI Verbose"` pick out one area:

* `LogDoom`: boot and the game tables.
* `LogDoomGame`: the simulation (world, level flow, saves, menu, actors).
* `LogDoomMap`: WADs and maps (loading, nodes, the generator, the checker, PWADs).
* `LogDoomRender`: level geometry, pictures, textures, materials and tiles.
* `LogDoomAudio`: sound effects and music.
* `LogDoomNet`: hosting, joining and what clients receive.
* `LogDoomAI`: SMART monsters and their paths.
* `LogDoomEditor`: the map editor and the editor's map actors.
* `LogDoomTest`: the test switches' `PASS` / `FAIL` lines (`-playtest`, `-nettest` and the rest).

The editor module keeps `LogDoomContent`.

Encapsulation (`feature/encapsulation`): `ADoomPlayer` and `UDoomWorld` no longer expose mutable
state.

* **The player:** the weapon, powerup, tint and face state is `FDoomPlayerView` itself, the struct
  that replicates to the owner. It is read through `GetView()`, and nothing copies it field by
  field any more. God mode and the pending weapon have setters. The camera and the body sprite have
  getters.
* **The world:**
  * `-deathmatch`, `-altdeath`, `-nomonsters` and `-fast` are `FDoomGameOptions`
    (`GetOptions` / `SetOptions`).
  * The finale screen is `FFinaleState` (`GetFinale`), sent to clients by
    `MakeFinaleNet` / `ApplyFinaleNet`.
  * The perf-test counters are `FDoomWorldStats` (`GetStats`).
  * The input lock, the automap, the computer map and the HUD message have accessors.

Assertions (`feature/assertions`): the rules the code relies on are checked in development builds
(`check` and `ensureMsgf` compile out of shipping ones). Bad WAD data is still handled at run time,
never asserted.

* **Threads:** pictures and textures are only made on the game thread. A picture the geometry
  workers miss means `CachePrefetch` didn't run before `GenerateChunks`.
* **Map loading:** chunks commit only after the workers finish, and `InitWads` leaves no map behind.
* **Network roles:** clients run no game tics, and only the server runs the marine's.
* **Network packing:** the inventory's weapons and keys fit its bit masks (`static_assert`).
* **The effect pool:** pooled effects stay out of the thing list.
* **The menu:** the Options and Multiplayer pages' rows are named (`EOptionsRow`,
  `EMultiplayerRow`), and each page checks it builds exactly that many.

Static analysis (`feature/static-analysis`): `Tools/analyze.bat` builds both modules with MSVC's
code analysis (`-StaticAnalyzer=VisualCpp`) and fails on any warning. It found five, now fixed:
* two null-pointer warnings, where a pointer was tested only through another value;
* three 32-bit shifts widened to `double` in the OPL music synthesizer.

`.clang-format` holds Epic's layout (tabs, braces on their own lines, `Type* Name`) for new and
edited code. The existing files weren't reformatted: they differ in about 4% of lines, mostly
several statements on one line.

Drawing in the viewport (`feature/viewport-draw`): **Doom > Draw Sectors** turns the level
viewport into a drawing tool (`UDoomDrawMode`, an editor mode). Click the corners on the floor;
clicking the first corner again or pressing Enter closes the sector. Each sector is saved in the
level as an `ADoomSectorDraw` actor:
* its corners are relative to the actor, so moving the actor moves the room;
* it has optional heights, flats, light, special, tag and wall texture;
* it is applied when the map loads, before the sector and line edits, so those can work on a drawn
  sector too.

It uses the map editor's rules (`DoomMapEdit::DrawSector`): a room in the void, a room inside a
sector, or a wall that becomes an opening. Undo and redo work, and the preview now also follows
deleted edit actors. `-drawtest=E1M1` (and `DoomUE.Editor.DrawSector`) runs the mode's steps.

Data validation (`feature/data-validation`): Tools > Validate Data checks the Doom assets.
* `UDoomGameData::IsDataValid` reports what `UDoomGameData::Check` finds in the tables the game
  would start from (built-in tables fill the asset's empty arrays): duplicate thing numbers,
  unknown missiles and drops, bad sprites and frame letters, sizes, tics, slots and rules out of
  range. The game logs the same list when it loads the asset, so packaged builds show it too.
* `UDoomAssetValidator` (the editor module) checks the engine-typed assets: every mapping in
  `/Game/Doom/Input` has an action and a key, and every Controls row is mapped; the blackboard has
  the keys the AI reads, with their types; the behavior tree has that blackboard and a root; each
  EQS query has a generator.
* `-run=DoomContent -validate` runs it on the game data, input and AI folders (exit code 1 on an
  error, for CI); `-validatetest` (and `DoomUE.Editor.DataValidation`) also breaks copies of each
  and expects every mistake to be reported.

The menu through CommonUI (`feature/commonui`): Epic's CommonUI plugin runs the menu.
* `ADoomPlayerController` puts a `UDoomUILayout` on the player's screen: an activatable widget that
  asks for game input, with an activatable widget stack over it. While the game is in the menu, the
  stack holds a `UDoomMenuScreen`, which asks for menu input (a cursor, nothing reaches the game).
* The screen paints the menu in Doom's look with the code the HUD used (`FDoomScreenPainter`, now
  shared by both), and puts an invisible CommonUI button over each selectable row.
* The mouse hovers and clicks rows (a click on a slider's thermometer moves it towards the click; the
  wheel moves the selection). The arrow keys, d-pad and stick move between rows, and W/A/S/D, Y, N,
  Space, Esc and Backspace keep their meaning through CommonUI action bindings on the menu's own
  input actions. Each move goes through `FDoomMenu`, so disabled rows are skipped and the sounds
  are Doom's.
* CommonUI's back action is `IA_MenuBack` and its click action `IA_MenuSelect` (`UDoomUIInputData`,
  set in `DefaultGame.ini`); the game viewport is `CommonGameViewportClient`.
* Typing a save name, capturing a key and the yes/no prompts take raw keys, as before. The HUD still
  draws the menu when the screen is down (the in-game map editor, which keeps its own UI input).
* The `commonui` play-test step drives the screen through the same calls.

`MovePlane` result (`feature/moveplane-result`): one tic of a moving floor or ceiling returns an
`EPlaneMove` (`Moving`, `Arrived` or `Blocked`) instead of a bool and an out parameter.

Asset naming (`feature/asset-naming`): imported levels are `L_<MAP>` now (`/Game/Doom/Maps/L_E1M1`),
so all the content follows Epic's prefixes (L_, DA_, IA_, IMC_, BT_, BB_, EQ_, NS_, M_, MPC_, SM_).
The Doom map's name stays `E1M1` on the map actor. A level imported under the old name is renamed
when Doom > Maps opens it or an import finds it; `-run=DoomContent -renamelevels` renames them all.

Encapsulation, the rest (`feature/encapsulation-things`): `ADoomThing`, `ADoomMonster`,
`ADoomProjectile` and `FDoomMenu` keep their fields private too.
* Readers use accessors: `GetDef`, `GetHealth`, `IsDead`, `GetTarget`, `GetSource`, `GetSprite` and
  so on.
* The few outside writers use setters: `SetPooled` (the effect pool) and `FDoomMenu::SetItem`.
* The menu's host and join choices are an `FDoomHostSettings` (`GetHost` / `SetHost`).
* Replicated properties and their `OnRep` functions are private as well.

Translatable text (`feature/loctext`): the port's own words are `LOCTEXT` (about 250 of them), so the
Localization Dashboard can gather and translate them:
* the menu rows the port added, and the fallback text for Doom's rows when a WAD lacks the graphic;
* the prompts and the HUD's messages;
* the map editor's panels and status line;
* the map checker's issues;
* the control names and the editor's menus.

Doom's own strings (pickups, obituaries, level names) still come from the WAD and DEHACKED / BEX,
Doom's own way of replacing them. Numbers in sentences go through `DoomText::Number`, which leaves
out thousands separators: "sector 1234", not "sector 1,234".

A project plugin (`feature/wad-plugin`): `Plugins/DoomWadTools` holds Doom's data without the game,
so other projects can use it (LyraDoom copies the game module today):
* the WAD reader (`DoomWad.h`);
* maps in every format the port reads (`DoomMap.h`), with the node builder;
* the random map generator (`DoomMapGen.h`);
* the PWAD writer (`DoomWadWriter.h`).

It depends only on Core and CoreUObject, so a game include in it doesn't compile. The generator asks a
function whether a texture exists (the game passes `FDoomGraphics::PictureCheck`). `LogDoomMap`
moved with it. One tie to the game is left: a sector's sound target (`FDoomSector::SoundTarget`, an
actor) is runtime state kept in the map data.

Include discipline (`feature/nonunity`): every file now compiles on its own. A build with no unity
files and no precompiled headers found 22 missing includes (`Engine/World.h` in ten files, among
others), and `Tools/check_unity_names.py` found ten file-private names that could collide in a unity
build (`DoomInfo.cpp`'s table helpers now live in a named namespace, and the rest have file-specific
names). `Tools/check_includes.bat` runs both checks.

Multiplayer polish (`feature/mp-polish`):

* **Player colours:** players 2-4 wear grey, brown and red (Doom's translation tables).
* **Finale screens** reach clients.
* **Switches:** `-altdeath` (deathmatch 2.0: items respawn after 30 s), `-nomonsters`, and `-fast`,
  which also gives demons Nightmare's halved frames.
* **MULTIPLAYER page** in the menu, to host (rules, map, monsters, fast) or join an address.

See [docs/Multiplayer.md](docs/Multiplayer.md).

Gamepad rebinding (`feature/gamepad-rebind`): the Controls page lists the gamepad's buttons too
(PAD FIRE, USE, RUN, NEXT / PREVIOUS WEAPON, AUTOMAP). A PAD row takes only a gamepad button, a
keyboard row only a key or mouse button, and gamepad buttons show short names (PAD RT, PAD A).

Performance (`feature/perf`), measured with `-perftest` against `-perfbaseline`:

* Monsters waiting for the player sleep: no actor or movement tick until they wake or their floor
  moves.
* CLASSIC monsters have no AI controller.
* Sight checks use Doom's REJECT table first.

* Finished effects (puffs, blood, fog) go to a pool of up to 64 and are reused: with the chaingun
  firing, about 94% of effects come from it.
* Automap marking no longer traces walls it already knows, and does at most 400 traces a pass.

The game thread's median frame with MAP29's 97 monsters waiting went from 4.1-5.5 ms to 2.2-2.3 ms,
and with them all awake from 6.5-7.0 ms to 6.0 ms. On E1M1, 93% of sight checks are answered without
a trace.

The Doom Builder round trip (`feature/builder-roundtrip`): **Edit in Doom Builder** opens the
level's map in Ultimate Doom Builder (an IWAD map is exported with the level's edits as a PWAD
first). Every save there reloads the WADs and rebuilds the level's preview, and the markers and
edits stay. See [docs/EditingMaps.md](docs/EditingMaps.md#the-round-trip-with-a-doom-editor).

The map editor (`feature/map-editor`): **MAP EDITOR** in the main menu, `DoomEdit`, or **Doom > Play
in the Map Editor** in the Unreal editor opens a Doom map editor over the game: a top-down view with
UMG panels to select and edit things, sectors, lines and vertices, draw new sectors (in the void,
inside others, or against walls that become openings), undo, check the map, fly a 3D camera,
generate random maps and save PWADs. Every edit rebuilds the nodes and reloads the level. See
[docs/EditingMaps.md](docs/EditingMaps.md#the-map-editor-in-the-game-and-in-play-in-editor).

SMART monsters (`feature/smart-ai`): **Options > Monster AI** (or `-smartai`) hands monsters to
Unreal's AI framework: `ADoomAIController` with AI Perception (sight, hearing), a Behavior Tree
(`/Game/Doom/AI/BT_DoomMonster`: take cover when hurt, charge, find a firing position with EQS, hunt,
investigate), and paths over the map's subsectors that keep Doom's step, ledge and door rules. Doom
still decides when monsters attack and what the attacks do; they hold fire when another monster is in
the way. In the play-test, SMART monsters reach the player more often than CLASSIC ones: 15 of 15
against 11 of 16 on RND00005, and 12 of 12 against 3 of 11 on RND00001. See [docs/AI.md](docs/AI.md).

PWAD export (`feature/pwad-export`): **Export WAD** on the DoomMap actor (or `-run=DoomContent
-exportmap=`) writes a map with the level's edits, or a generated map, in Doom's binary format with
fresh nodes, so it plays in any port; `-wadtest=all` checks the round trip.

The random map generator (`feature/map-generator`): **RANDOM MAP** in New Game, or
`-warp=RND0002A` for a seed. It makes rooms and corridors with stairs, doors, up to three keyed doors
(each key reachable first), pillars, platforms, nukage, sky rooms, an exit switch, and monsters and
weapons that build up towards the exit. Every map is checked walkable from the start to the exit
before it is used. See [docs/EditingMaps.md](docs/EditingMaps.md#generated-maps).

The node builder (`feature/node-builder`): `FDoomMap::Rebuild()` builds a map's segs, subsectors and
nodes from its lines and sectors alone; `-run=DoomContent -nodetest=all` checks it against each map's
walls (the right sector at sampled points, each closed sector's floor area) and passes where it does
no worse than the map's own nodes: all 68 Freedoom maps and all 264 maps of the commercial IWADs
(DOS and re-release). `-buildnodes` plays on the rebuilt nodes. The commercial maps found two
builder bugs, now fixed: partitions rounded badly in exported maps, and a line with the same sector
on both sides could give its sector to a subsector inside another one (see
[docs/EditingMaps.md](docs/EditingMaps.md#the-node-builder)).

The play-test on the commercial maps (`fix/playtest-steps`): `-playtest` on all 132 maps of the
re-release Doom, Doom II, TNT and Plutonia. Before the branch every Doom map failed a step; after
it 125 of the 132 pass every step (the rest: see the roadmap). It found game bugs: a teleport
triggered from outside the player's own walk crossed the lines between the two spots (E2M4,
E4M8); monsters froze in rooms exactly their height (E1M4, MAP07); SMART monsters didn't see the
player past another monster (E3M4); SMART paths went through gaps narrower than the monster
(E4M1, MAP02) and over blocking rails; hanging corpses never slept (MAP32). The steps that
assumed E1M1's layout now pick what fits the map, `-playstep=` runs chosen steps, and a step the
level ends under fails instead of hanging the run (Plutonia MAP30). See
[docs/Testing.md](docs/Testing.md#the-scripted-play-test).

The overlay also shows where doors open to and lifts lower to: a dimmer outline at that height with
corner posts, drawn over the walls (E1M1: 136 such lines); `-edittest` checks they're drawn.

Input (`feature/input-rebinding`): the input actions and mapping contexts are built once
(`DoomInput::Build`) and saved as assets in `/Game/Doom/Input`; the game loads them, or builds the
same set in code when they're missing. The 28 keyboard and mouse controls are player-mappable, and
Options > Controls rebinds them through Enhanced Input's user settings (saved per player) with a
reset to the defaults; the play-test's `rebind` step moves Fire to F, checks that Enhanced Input
now maps F (and not Mouse1) and the menu row, then resets.

The play-test gained `ammoswitch` and `lostsoul` steps and an automap screenshot; all steps pass or
skip on the same five maps, with no new stuck-monster warnings. Still not played by a human: expect
tuning issues in feel (mouse, gamepad) and HUD offsets (roadmap item 1).

Play-tests that press keys (`feature/pie-playtest`): every play-test step is also an automation
test, `DoomUE.PlayTest.<step>`, run on its own in PIE (28 pass, `teleport` skips on E1M1), and four
`DoomUE.Input` tests press real keys through Slate, CommonUI and Enhanced Input in the PIE viewport:
the menu keys (Esc, arrows, Enter, Backspace, F1), the quit and end game prompts, the automap keys
(Tab = - G M C F 0 and the arrows) and moving, firing and the weapon keys. They found three bugs:
Tab never opened the automap (Slate took it, and the arrows, for focus moves and the key was
flushed), Esc went back one page instead of closing the menu (CommonUI's back key), and opening the
menu selected the row under the resting mouse pointer. See [docs/Testing.md](docs/Testing.md#key-presses).

Classic pixels (`feature/classic-pixels`): the classic renderer turns anti-aliasing off
(`r.AntiAliasingMethod 0`); the project's TSR blended the palette pixels across frames, smearing
moving sprites and the spectres' fuzz. Modern and the end of the game bring the project's method
back (the setting is global, so classic worlds in PIE share one count). The screenshot tests check
the setting in each renderer; the still E1M1 capture is unchanged.

Dynamic Mesh (`feature/dynamic-mesh`): the level chunks are `UDynamicMeshComponent`s (Epic's
maintained runtime mesh, in the engine's GeometryFramework module) instead of the legacy
`UProceduralMeshComponent` plugin. Each chunk is one `FDynamicMesh3` with a material ID per texture,
UV0, UV1 (sector, contrast), normals and the surface kind in the vertex colour, as before; collision
is deferred and cooked once per change (`UpdateCollision`), which replaces the old workaround.
Dynamic Mesh cooks one-sided collision, and the walls are wound against their normals, so
`UDoomLevelMeshComponent` makes it double-sided as the procedural mesh did: with one-sided
collision a sleeping E1M1 monster saw the player through a wall and a MAP29 monster fell out of the
map. `DoomUE.Game.LevelCollision` now traces every one-sided wall and closed door from both sides
and every subsector's floor on E1M1 and MAP29 (it found 528 holes before the fix, none after). The
classic screenshots match pixel for pixel; `-perftest` against the procedural mesh on a GTX 1660 Ti:
game thread 2.84 / 3.20 ms (E1M1 / MAP29, was 2.81 / 3.16), moving chunks 0.03 / 0.08 ms a frame
(was 0.05 / 0.12), every monster asleep in the asleep phase.

Sprite quads (`feature/sprite-quads`): every sprite draws one shared unit quad
(`DoomAssets::SpriteQuad`, a `UStaticMesh` built once at runtime from a mesh description, so packaged
builds need no asset) through a `UStaticMeshComponent`, instead of a procedural mesh each. The
`ProceduralMeshComponent` plugin is no longer used. The classic screenshots match pixel for pixel;
`-perftest` on a GTX 1660 Ti: render thread 4.93 / 4.46 ms asleep and 5.79 / 3.55 ms awake (E1M1 / MAP29,
was 5.45 / 4.93 and 6.40 / 4.00), about 0.5 ms less, since static mesh draws are cached between
frames; game thread and GPU unchanged. Each sprite still has its own material instance (the frame
is a texture), so they don't batch yet (roadmap item 5).

Nanite tiles and SM6 (`feature/nanite-tiles`): the baked tiles are built with Nanite (no triangles
dropped, positions on a whole-unit grid, a fallback mesh with every triangle), and the project
targets SM6 as well as SM5 on Windows, so GPUs with Shader Model 6.6 atomics draw the tiles through
Nanite (and get virtual shadow maps); older ones keep SM5 and the fallback meshes.
`-run=DoomContent -rebaketiles=E1M1|all` bakes an imported level's tiles again with the current
settings (keeping its edits); WAD tile sets rebake with `-baketiles=all`. The screenshots have SM6
references (`D3D12_SM6`): classic matches SM5, modern differs by about 1% (shadows), and
`DoomUE.Render.E1M1Modern` checks that every tile has Nanite data. Measured on a GTX 1660 Ti, this
is slower for now, and was merged knowingly: modern frame 12.3 ms on E1M1 and 17.6 ms on MAP29
with Nanite, 10.3 / 14.8 ms on SM6 with `r.Nanite 0`, and 7.7 / 13.4 ms on SM5 (GPU 10.1 / 3.8 ms
on E1M1). Virtual shadow maps cost the most here, because the doors, lifts and sprites aren't
Nanite (the log warns about it); Nanite adds about 2 ms of render thread for Doom's low-poly tiles.
`-sm5` runs the old path. Also found: the screenshot and key tests now hold off the real mouse
(it turned the camera mid-capture), and focus settling on a rebuilt menu button no longer moves the
selection (it made `DoomUE.Input.MenuKeys` fail now and then).

Quality presets (`feature/quality-presets`): **Options > Quality** (LOW, MEDIUM, HIGH;
`-quality=low`) sets the engine's scalability groups for shadows, global illumination, reflections,
effects and post process to 1 or 2; HIGH leaves the engine's own levels (today's look). Lumen stays
on at LOW too (UE 5.8's level 1 is its irradiance volume), because the modern renderer's sector
light reaches the walls through it. **Options > Upscale** (OFF, 75%, 50%; `-upscale=50`) renders the
modern 3D view at that screen percentage and TSR upscales it; the HUD stays at the window's
resolution. Like Pixels, these are global cvars with a shared count for PIE's worlds, and classic
or the end of the game puts the engine's values back; `DoomUE.Render.ModernQuality` checks both.
FSR and DLSS are not included: they are separate vendor plugins. `-perftest` on a GTX 1660 Ti at
960x540, SM6 with Nanite, monsters asleep:

| Modern | E1M1 GPU | E1M1 frame | MAP29 GPU | MAP29 frame |
|---|---|---|---|---|
| HIGH | 10.0 ms | 12.1 ms | 9.1 ms | 16.6 ms |
| MEDIUM | 6.2 ms | 11.8 ms | 7.5 ms | 17.6 ms |
| LOW | 5.0 ms | 10.3 ms | 6.4 ms | 16.2 ms |
| HIGH, 50% | 3.9 ms | 11.9 ms | 5.8 ms | 24.8 ms (a hitch in the run) |
| LOW, 50% | 3.7 ms | 10.3 ms | 5.6 ms | 16.4 ms |

The presets cut the GPU time by half or more, but the frame barely moves: on SM6 the render
thread (10-17 ms) is the limit now, not the GPU (see "Make SM6 pay off" below).

The web build (`engine/5.9`): `Tools/package_web.bat` packages DoomUE for UE 5.9's Wasm platform
(a Shipping stage of 273 MB, the game a 135 MB `.wasm`, 25 MB with Brotli), and
`.github/workflows/web-release.yml` publishes it to GitHub Pages and attaches the zip whenever a
release is published, from a self-hosted runner ([docs/WebRelease.md](docs/WebRelease.md)). In Edge
the title screen is up 15 s after the page opens, after 104 MB of downloads, and E1M1 plays with no
WebGPU errors. The web stays on the classic renderer (`UDoomWorld::CanUseModern`). The port
needed one clang fix (emscripten treats `&&` within `||` without parentheses as an error) and the
runtime sprite quad's UV density (an ensure in cooked games).

Unreal Engine 5.9 (`engine/5.9`): the project's engine is 5.9 now (`EngineAssociation`, the
default engine folder in `Tools/*.bat`). The upgrade check passed on the launcher's 5.9.0 with three
fixes, merged first: the menu reads its keys from the input mappings (5.9's CommonUI stopped routing
the menu's action bindings), the AI Assistant editor plugin is off (5.9 turns it on, and it takes
F1), and the tile materials have Nanite usage. The 71 generated assets were regenerated with 5.9.
`E1M1Modern` still fails on this machine, as on 5.8.

Engine upgrades (`feature/engine-upgrade`): [docs/EngineUpgrade.md](docs/EngineUpgrade.md) is the
checklist for a new engine version, and `Tools/upgrade_check.bat` runs it against the engine in
`UE_ENGINE`. It builds, regenerates the generated assets, rebakes the tiles, then runs validation, the
WAD checks and the tests. It passed end to end on 5.8.4. (Regenerating rewrites all 71 generated assets,
even on the same engine.) A review of the 5.9 branch's source against 5.8.4 found nothing that
breaks the project. One behaviour change: material regeneration now waits for the shaders and
reports HLSL errors. The doc lists 5.9 features worth using. The 5.9 run itself waits for a
source build of the engine (about 8-10 hours on this 4-core i5; `SKIP_GAME_BUILD=1` skips the
game target's hours more). The doc also covers Unreal Engine 6. Epic moves gameplay to Verse and
Scene Graph, with Early Access at the end of 2027, and reports from November 2026 say Actors,
Blueprints and C++ gameplay are removed. The doc measures how much of DoomUE that touches (most of
the 28,000 runtime lines). It lists what to do now (stay on the latest UE 5, keep content generated,
keep `DoomWadTools` engine-neutral, keep Doom's rules in data) and what to wait for.

Low-resolution classic mode (`feature/classic-lowres`): **Options > Pixels** (FULL, 640X400,
320X200; `-pixels=200`) draws the classic 3D view at that many rows (`r.ScreenPercentage` from the
window's height, updated each frame so a resize keeps it) and scales it up with nearest-neighbour
filtering (`r.Upscale.Quality 0`). The status bar, weapon and menus draw afterwards at the window's
resolution, but their graphics are Doom's own 320x200 art, so at 320X200 their pixels are already
the 3D view's size (checked on the approved 1080p image; on 16:9 their grid sits a fraction of a
pixel sideways from the view's, which doesn't show). The modern renderer and the end of the game bring the project's values back.
`DoomUE.Render.E1M1Classic200` compares the 320x200 view with its approved image, and
`DoomUE.Input.MenuKeys` steps the Pixels row with the keys. The key tests now also hold off the real
mouse while they run: the pointer moving over the editor window hovered menu rows and chose them.

The modern sky (`fix/modern-sky`): the sky is unlit, and the modern view's exposure bias of +1
doubled it, so Freedoom's pale SKY1 burned out to white (E1M3). `M_DoomSky` now halves its colour
in modern, and the clouds and hills show as in classic.

The '98 renderer switch (`feature/r98-renderer`, M1): `UDoomWorld::IsDoom98` is a state of the
classic pipeline, not a third material set, so switching between classic and '98 needs no map
rebuild (from modern it rebuilds once, as modern to classic does). The classic world, sky and sprite
materials gained a `Bilinear98` Custom node driven by the `Bilinear` global: a texture's filter
can't change while it lives, so the node blends the four texels by hand at the mip the nearest
sampler would use. `M_Doom98Post` is the 16-bit dither, weighted into the level's post-process
volume. `DoomUE.Render.E1M1Doom98` compares the picture with its approved image.

The detailing pass (`feature/r98-detail`, M2): `Doom98::GenerateDetail` makes trim boxes from the
map (baseboards, cornices and pilasters by a wall texture's role, frames on both faces of every
door, nosings on steps), textured with the WAD's own metal and stone and lit by Doom's sector light.
`ADoomLevel::SetDetail98` builds them into one mesh without collision the first time '98 is shown.
E1M1 gets 391 pieces in 3,916 triangles. `DoomUE.Render.E1M1Doom98` checks that every kind is there;
`-autopos=x,y -autoangle=deg` places the `-autotest` camera, and `-LogCmds="LogDoomRender Verbose"`
lists where the door frames and pilasters are.

Baked light (`feature/r98-light`, M3): `Doom98::BakeLight` makes one top-down light sheet per map,
16 units a texel: the base light is the sector light spread across sector borders but not through
walls, and the colour comes from lights at lamps and torches, along light and computer textures and
over nukage, lava and water, each with line-of-sight shadows. The classic world and sprite materials
sample it at a pixel's map position when the `Light98` global is on, add what a sector's light has
changed by since the map began (so Doom's light specials still work), and skip Doom's light steps
so the gradients stay smooth. E1M1 bakes 1,724 lights in 15 ms the first time '98 is shown.
`DoomUE.Render.E1M1Doom98` checks that the sheet is baked and has base and coloured light.

View models (`feature/r98-viewmodel`, M4): `UDoom98ViewModel`, a component on the player's camera,
builds the pistol (180 triangles) and the shotgun (232) from boxes and prisms with flat-shaded
vertex colours, in three parts: the gun and its hand, the slide or pump, the muzzle flash. Each
frame it reads the player's view state (weapon sprite and frame, raise height, bob, flash frame),
eases the model towards that frame's pose and lights it from the light sheet; `ADoomHUD::DrawWeapon`
skips the psprite while a model is shown. `DoomUE.Render.E1M1Doom98` checks the pistol's model.

The front end (`feature/r98-frontend`, M5): `Tools/Art98/make_art.py` builds a low-poly marine's
head in Blender and renders the status bar's 42 faces and a halftone for the menu;
`-run=DoomContent -art98` imports them. `FDoomScreenPainter::DrawMenu98` draws `FDoomMenu`'s pages
typed in a monospaced font over `Doom98::Backdrop`, a texture printed at run time from the WAD's
`FIREBLU1` and palette; `Doom98::DrawStatusBar` is the strip with typed numbers and the portrait.
Both painters (the HUD's canvas and the CommonUI screen's Slate) learned to type.

Monster models (`feature/r98-monsters`, M6): `Tools/Art98/make_models.py` models, rigs and animates
the zombieman in Blender (636 triangles, 13 bones; Idle, Walk, Attack, Pain, Death) and exports an
FBX; `-run=DoomContent -models98` imports it as a skeletal mesh with five animation sequences.
`UDoom98MonsterModel`, a skeletal mesh component on the monster, plays the sequence for the
monster's state and hides the sprite; `M_Doom98Skin` shades and lights it. Doom's monster code
doesn't know about it.

Rigged weapons (`feature/r98-weapon-rigs`, M7): `make_models.py` also builds `ViewPistol` and
`ViewShotgun` around the eye, each with gun, slide or pump and flash bones and Idle and Fire
actions. `UDoom98ViewModel` shows them as one skeletal mesh component on the camera and starts Fire
whenever Doom's muzzle flash comes up; M4's code-built boxes remain as the fallback without the
assets. `-models98` now empties a model's folder before importing it.

The modern look (`feature/r98-modern-look`, M8): the classic world material gained `Surface98HLSL`,
which draws a surface as built panels when its material instance has a role (`Role98`, from
`Doom98::SurfaceRoleOf`: tech, steel, masonry, padded, floor or ceiling; 0 keeps the WAD's picture).
The role table learned Freedoom's own texture names. '98 dropped its 480 rows and dither by default
(`-retro98`), the status bar became a green overlay, and the weapon models were recoloured, with
bare hands.

The rest of the modern look (`feature/r98-modern-2`, M9): the detailing pass adds signs over doors
(an atlas rendered with Blender, `M_Doom98Sign`), holographic panels at computer walls
(`M_Doom98Holo`, drawn in the material), struts and railings; `make_models.py` bakes a texture for
each model with Cycles; the modern lit material draws the same panels when `Look98` is on
(`-modern -look98`); and `Tools/Art98/role_coverage.py` measures the role table against every map
(72% of wall uses and 78% of flat uses over Freedoom's 68 maps).

M10 (`feature/r98-modern-3`): `UDoomWorld::IsLook98` (true in '98 and in the modern renderer with
`-look98`) now switches the detail, the models, the HUD and the menu, so the lit mode has the whole
look; doors (ribbed steel), crates and rock gained built surfaces, raising the roles' cover to 80%
of wall uses and 87% of flat uses; '98 runs FXAA at full resolution; and the scripted play-through
passes in '98 on E1M1 and MAP01.

M11 (`feature/r98-modern-4`): liquids (ripples in their colour), computer walls (consoles with
blinking screens) and light textures (panels of light strips) are built surfaces too, roles 8 to 10
with a `Tint98` colour on the material instance: 88% of wall uses and 98% of flat uses over
Freedoom's maps. Options > Renderer has a fourth choice, '98 LIT, the modern renderer with the
whole look.

M12 (`feature/r98-modern-5`): hot rock, flesh, grass, grates, stained steel and vines have built
surfaces (94% of wall uses and 99% of flat uses over Freedoom's maps), `DoomUE.Game.Doom98LitMenu`
takes Options > Renderer to '98 LIT and back, and the scripted play-through passes with `-r98` on
E1M1, E1M2, E1M3, MAP01 and MAP02 and with `-modern -look98` on E1M1.

M13 (`feature/r98-modern-6`): the last of the WAD's pictures are built surfaces too. A switch is a
steel plate with a light bar, green waiting and red thrown; a key-coloured door frame a strip of
that key's light; an exit sign lit chevrons; a teleporter pad running rings of light; fire flows;
faces are flesh-tinted rock. Only the sky is still the WAD's, and an unknown texture name is a tech
wall or a plated floor.

| A switch, waiting | A door that wants the blue key |
|---|---|
| ![A built switch](docs/screenshot-e1m1-98-switch.png) | ![A blue key frame](docs/screenshot-e1m1-98-keydoor.png) |

M14 (`feature/r98-models-2`): the sky in '98 is made from Unreal Engine's sky content (its cloud
and star textures over a gradient, in the WAD sky's mood: day, dusk or a red night); the marine's
face is one sculpted, smooth head with eyes, lids and lips; and every monster has a rigged model
with five animations and a baked texture, from three generators in `make_models.py` (humanoids,
floaters, walkers).

| The bestiary, in Blender | Imps, a shotgun guy and a zombieman on E1M1 |
|---|---|
| ![The monsters' models](docs/screenshot-98-bestiary.png) | ![Monsters on E1M1](docs/screenshot-e1m1-98-monsters.png) |

M15 (`feature/r98-m15`): the corner face is a live head now, a rigged mesh posed every tic from
Doom's face state (it looks about, turns to where it was hit, winces, grins, blinks, dies) and
drawn through a scene capture; blood is an effect drawn on its skin, cuts, thin trickles and
spatter that gather as health falls; the monsters' textures are darker and grittier; and a corpse
lies for a moment, burns to embers, sinks into the floor and is gone.

| The live face: healthy, hurt, ouch, rampage, nearly dead, god mode | A corpse burning away |
|---|---|
| ![The live face](docs/screenshot-98-faces.png) | ![A corpse burning away](docs/screenshot-98-burn.png) |

M16 (`feature/r98-m16`): the things lying about the maps are models in '98 too: the barrel, the
health and armour pickups, ammunition, keys, the weapons as pickups and the lamps, 36 of them from
one table in `make_models.py`. Pickups turn and bob by Doom's clock; a burst barrel still explodes
as Doom's sprite.

| The props, in Blender | Barrels and a dropped shotgun on E1M1 |
|---|---|
| ![The props](docs/screenshot-98-props.png) | ![Props on E1M1](docs/screenshot-e1m1-98-props.png) |

M17 (`feature/r98-feel`): combat feel. In '98 a shot that lands shows a hit marker (a red one for
a kill), each shot punches the view a little by its weapon, a red arc shows which side damage
came from, the view's edges beat red under 25 health, and monsters flash when hurt. All of it is
the picture only: Doom's damage, rates and aim are the same, and a play-test step checks it.

![Shot from behind at 16 health: the arc, the pulse and the face](docs/screenshot-e1m1-98-feel.png)

M18 (`feature/r98-m18`): the other seven weapons are models in the hand too (fist, chainsaw, super
shotgun, chaingun, rocket launcher, plasma gun, BFG), from one generator in `make_models.py`.

![The seven new weapons in the hand](docs/screenshot-98-weapons.png)

M19 (also `feature/r98-m18`): thirty more props, so every pickup and decoration is a model (95
things, 66 models: torches, pillars, trees, bodies on poles and on chains, remains, the last
power-ups), and a worn finish painted into the built surfaces: grime, streaks down the walls,
scuffed floors, chipped edges.

| The second set of props | E1M1's start with the finish |
|---|---|
| ![More props](docs/screenshot-98-props-2.png) | ![The finish](docs/screenshot-e1m1-98-finish.png) |

M20 (`feature/r98-levels`): all 36 of Freedoom 1's maps are Unreal levels now
(`Content/Doom/Maps/L_<MAP>.umap`, each with its static geometry baked into static-mesh tiles):
open one in the editor to edit it, or play it directly. Projectiles are models while they fly.

![Converted levels in '98 and '98 LIT](docs/screenshot-98-levels.png)

M21 and M22 (`feature/r98-m21`): the light bake shades the foot of walls and the corners; a
projectile's burst is a model; Freedoom 2's 32 maps are levels too (68 in all). The corner face is
rebuilt as a lofted head with a real profile, a heavy brow, a square jaw and cropped fair hair,
and the hands holding the weapons have fingers round rounded, machined gun bodies.

| The live face | Weapons in the hand |
|---|---|
| ![The face](docs/screenshot-98-faces-2.png) | ![Weapons](docs/screenshot-98-weapons-2.png) |

M24 (`feature/r98-m24`): the shotgun and the pistol rebuilt part by part (vents, a ribbed barrel,
bolt and port, a grooved pump; a railed, serrated pistol with dotted sights), and steel that
takes a highlight. The maps' layouts stay Doom's, by the owner's decision.

| The shotgun | The pistol |
|---|---|
| ![The shotgun](docs/screenshot-98-shotgun-3.png) | ![The pistol](docs/screenshot-98-pistol-3.png) |

M26 (`feature/r98-m26`): the fist (two of them, wound with cloth, a studded bar over the
knuckles) and the chainsaw (engine, starter, a round-nosed blade with its chain) rebuilt, and
Unreal's own hands on every weapon: Epic's XR mannequin hands, copied from the engine by
`Tools\copy_unreal_hands.bat` into a git-ignored folder (Epic's content is never committed here),
fitted to each grip from the hand's own skeleton and closed round it. Without them the art
script's hands are drawn.

![Unreal's hands on the nine weapons](docs/screenshot-98-unreal-hands.png)

M27 (`feature/r98-m27`): a hand in view on the two guns that hid theirs. The chaingun and the BFG
are wide enough to cover a hand under them, so each has an upright grip out on its left for the
left hand. Unreal's hands on the fists are wound with cloth from the wrist to the knuckles, drawn
by the skin material (the modelled wraps fit only the art script's hands).

![The chaingun's and the BFG's side grips, the wrapped fists](docs/screenshot-98-side-grips.png)

M28 (`feature/r98-m28`, the owner's ask: a more realistic head, weapons and enemies nearer the
look of a 2004 horror shooter). The look is taken as a direction, dark, wet and lit hard; the
designs stay this project's own.

* **The head**: eyes a fifth of the face across under lids that leave an almond, with lashes and
  an inner corner; brows that arch and thin out; fuller lips; skin that is not one colour (tired
  under the eyes, lines on the forehead, folds shaded); oil on the skin and wet eyes in the material.
* **The monsters**: every box and prism of flesh is rounded as it is built, and the bare ones have
  the masses under the hide (chest, belly, shoulder blades, spine, the muscles of each limb). About
  7,000 triangles each, from about 1,500.
* **The finish** (`M_Doom98Skin`): a roughened surface the light picks out (`Bump`), a hard
  highlight on a soft one, shadows near black and a cold edge of light (`Gloss`). The monsters'
  hide is lumpy and wet, the weapons' metal dark gunmetal, oiled, worn paler in streaks.

| In the game | The monsters, as modelled |
|---|---|
| ![A former human and the shotgun](docs/screenshot-98-m28-game.png) | ![Six of the monsters](docs/screenshot-98-bestiary-2.png) |

M29 (`feature/r98-m29`, the owner's ask: the colours and feel of a research-lab shooter). The
palette is taken as a direction, no logo, sign or texture of any game is used: the readout and the
face's outline are a hazard suit's amber instead of green; walls are pale concrete and panels,
floors grey, the brown wood charcoal, crates' brown off-white padded panels; railings and floor
stripes warning orange; consoles orange and blue.

![The lab palette](docs/screenshot-98-lab.png)

M30 (`feature/r98-m30`, the owner's choice): the monsters in plain, natural shapes, neither
M28's rounded muscle nor the old boxes: limbs are smooth tapered cylinders with rounded ends,
blocks have softened edges, nothing bulges. `--blocky` and `--rounded` in the art script keep the
other two; the dark, wet finish stays.

![The monsters in natural shapes](docs/screenshot-98-bestiary-3.png)

Not done yet for '98 (the milestones in [docs/Doom98.md](docs/Doom98.md)):

1. **The modern look, the rest**: signs for doors under low ceilings; '98 LIT measured on more
   than a 2 GB card.
2. **The detailing pass, the rest**: corner pillars, hazard stripes at drops, signage, kit meshes
   richer than boxes, the role table in the game data asset, a look at the commercial IWADs, and
   the detail baked into tiles (it is a dynamic mesh built at load now).
3. **Light, the rest**: heights in the bake (light now ignores steps and ledges), light through
   doors once they open, dynamic lights for projectiles and explosions, shadows from the detail,
   the table of lights in the game data asset, and the lamps' and liquids' strengths tuned by eye
   in play.
4. **View models, the rest**: the fist, chainsaw, chaingun, rocket launcher, plasma rifle, BFG
   and super shotgun (psprites for now), raise and lower as animations, textures instead of flat
   colours, and the timing judged in play (it has been seen in still pictures only).
5. **The front end, the rest**: the title, intermission, finale, automap and messages in '98's
   style; an Options row for the front end (it is `-classicui` and a setting now); the typed font
   in a packaged build (an engine font loaded by path: check that it cooks).
6. **Models, the rest**: ragdolls and blended animation; a better head for the corner face (hair, ears and brows are still simple
   shapes; a MetaHuman would need the owner's own download and can't be committed here); blending and animation blueprints; walk speed matched to the ground;
   ragdolls; attack animations fitted to each monster's own attack; the monsters' projectiles and
   the pickups (sprites still); lit materials for the models.
7. **A hand play in '98**: the pieces don't collide, so look for trims that read as solid where the
   player walks through them, and for walls where the role table guesses wrong.
8. **'98 on the web**: the `Bilinear98` node (`GetDimensions`, `SampleLevel`) and the light sheet (a half-float texture,
   `ddx` of the world position) haven't been compiled for the Wasm platform yet; run `Tools/package_web.bat` before a web release.

Not done yet in the DoomUE base (roughly in priority order):

1. **A hand play-through**: the keys are tested now (`DoomUE.Input`), but feel (mouse, gamepad, HUD
   offsets) needs a person. Then the vanilla differences still left from the audit:
   the arch-vile's fire sprite that follows its victim, and its
   attack timing; items can be picked up from up to about 40 units below (vanilla 8); the animated
   Doom 1 intermission backgrounds, the "you are here" splats and the WILV / WIF patches; the
   rampage face after holding fire 2 s with any weapon.
2. **Easier level design** in the Unreal editor (today: drawing new sectors in the viewport, things, sector and line overrides, the connections overlay and the map checker):
   * **Reshaping the WAD's own geometry in the viewport**: dragging corners, splitting and deleting lines and sectors. Drawn sectors can be moved and edited, but changing the WAD's walls still needs a Doom map editor (the round trip in [docs/EditingMaps.md](docs/EditingMaps.md)).
3. DeHackEd frame / code pointer edits: they need Doom's original state table (GPL data from id Software's source); bringing a generated copy in is a licensing decision for the project.
4. Unreal practices worth adopting next:
   * **Per-platform mappings**: one mapping set serves every platform (the gamepad's buttons are rebindable now; its sticks are fixed).
   * **A pinned test environment**: record the engine version and scalability levels with the approved screenshots, so `E1M1Modern` means the same on every machine (see [docs/Testing.md](docs/Testing.md)).
   * **World Partition / level instances** for big PWAD maps.
5. Performance (measure first: `stat unit` and Unreal Insights on a slaughter map such as MAP29):
   * **One material instance per sprite**: each sprite creates its own dynamic material instance (`UDoomSpriteComponent`), which stops batching. The sprites share one static quad mesh now; sharing materials too needs the frames in a texture array (or atlas) indexed by Custom Primitive Data, with the sector, brightness and mirror there as well. Measured with `-perftest` (render thread and GPU times) on a GTX 1660 Ti at 960x540: the frame is GPU-bound at about 8.3 ms on E1M1 and MAP29 alike, with vsync and the frame cap off, so sharing materials (sector, fullbright and fuzz as Custom Primitive Data) would mostly save CPU submission work this frame doesn't wait on. Worth redoing on a faster GPU or a map with many more sprites.
   * **Moving sectors**: a moving door or lift regenerates its own small chunk every tic. Measured with `-perftest`'s movers phase, which starts every door and lift at once: 0.11 ms a frame on E1M1 (27 movers), 0.51 ms on MAP29 (11), about 1.3 ms more game thread in all. Moving them by transform would save little, so it waits until a map shows otherwise.
6. **Epic Games standards** (Epic's [coding standard](https://dev.epicgames.com/documentation/en-us/unreal-engine/epic-cplusplus-coding-standard-for-unreal-engine), [asset naming](https://dev.epicgames.com/documentation/en-us/unreal-engine/recommended-asset-naming-conventions-in-unreal-engine-projects) and project practices), from an audit of the code:
   * **Translations that show**: the port's text is `LOCTEXT` now, but the game's menus and HUD draw it in Doom's STCFN font, which has capitals, digits and some punctuation only; a translation with other letters needs a fallback font there. In network games the server sends messages as its own text, so clients see the server's language.
   * **CI**: a BuildGraph script (or a GitHub Actions runner with the engine) that builds both modules, runs `Tools/run_tests.bat` (with a GPU: 7 tests fail without one, see [docs/Testing.md](docs/Testing.md)) and the `-nodetest` / `-wadtest` / `-gentest` checks on every push.
   * **UI framework, the rest**: the game's menu runs on CommonUI now; the in-game map editor's panels are still plain UMG built in code (CommonUI buttons would give them gamepad navigation).
7. **Rendering**:
   * **MegaLights for the modern renderer**: projectiles, explosions, the muzzle flash and lamps are all shadow-casting point lights, and a slaughter map has dozens at once; MegaLights is made for many shadowed lights at a steady cost. Measure on MAP29 first.
   * **Make SM6 pay off**: the tiles are Nanite now, but SM6 is slower than SM5 on a GTX 1660 Ti (E1M1 modern frame 12.3 ms against 7.7). Virtual shadow maps suffer from the non-Nanite parts: give the moving chunks and sprites cheaper shadows (or none), try `r.Shadow.Virtual.Cache`, and measure Nanite against `r.Nanite 0` again; if SM6 stays slower, default the modern renderer to SM5 and keep SM6 opt-in. On a GTX 950 (2 GB) SM6 is about 3.5 times slower than SM5 on E1M1 (47-52 ms against 13.5), and SM6 runs out of video memory there. The quality presets showed the limit is the render thread (10-17 ms on SM6, against a 4-10 ms GPU): profile it with Unreal Insights first.
   * **Shader warm-up for packaged builds**: measured on 5.9 in a packaged Development build with `r.PSOPrecache.Validation 2` (the engine's PSO precaching is on by default). The play-test missed 10 pipeline states in classic and 41 in modern while the first frame of the level drew (behind the load), 36 (classic to modern) and 4 (modern to classic) in the `renderer` step's switch, and at most 2 in the rest of the run: none in the weapon steps (`rate_Pistol` to `rate_Rocket`, rockets and their explosions included), `target` (plasma) and `splash`, nor in `-perftest`'s chaingun, puffs and blood. A bundled PSO cache (recorded with `-logPSO` and expanded with `ShaderPipelineCacheTools`) would cover the load and the switch only, and would need recording again after content changes, so it waits for a hitch someone can feel.
   * **The play-test's last 7 commercial maps**: TNT MAP10, two mancubus corpses end up thousands of units under the map after the renderer switch (the `renderer` step there also sees the player moved 8 units); monsters with free directions that neither walk nor attack in `chase` (Plutonia MAP03 and MAP07, Doom II MAP13); Doom II MAP16's 20 imps behind monster-only teleporters never come through; SMART flyers (pain elementals, cacodemons) drift off their paths on TNT MAP28; TNT MAP11's lift corpse stops 32 units above the lowered floor.
8. **Future engine versions**:
   * **Fewer custom HLSL nodes**: the generated materials use 22 `UMaterialExpressionCustom` nodes, the part most likely to break across engine versions and with Substrate; standard nodes or material functions where possible, and the generator checked with Substrate on.
   * **Deprecations caught early**: CI (item 6) with deprecation warnings as errors, and later a run against the next engine preview.
   * **After the move to UE 5.9**: a hand play (5.9 measured as fast as 5.8 and the packaged build plays: [docs/EngineUpgrade.md](docs/EngineUpgrade.md), "The 5.9.0 run"); a 5.9 `E1M1Modern` image approved on the machine that approved the current one (Lumen is 13.7% brighter here, as on 5.8); then 5.9's custom-node `Preamble` and material error reporting in the generator.
   * **Unreal Engine 6 readiness**: Verse and Scene Graph replace the C++ gameplay layer; until UE 6 Early Access (end of 2027) shows what a project's C++ may still do, keep content generated, `DoomWadTools` engine-neutral and Doom's rules in data, and don't start a rewrite ([docs/EngineUpgrade.md](docs/EngineUpgrade.md)).
   * **One place for the Niagara builder's engine calls**: the effect builder uses Niagara's editor API, which changes between versions.
