# Notes for agents

A handover for the next agent (AI or human) working on this repository. Read [README.md](README.md)
for what the port does; this file covers how to work on it, and the traps already found.

## The project

**This is DoomUE '98** (https://github.com/mariuz/unreal-doom-98): DoomUE taken towards an
imagined 1998 Doom (id Tech 2 / GoldSrc look, Half-Life and System Shock 2 grounding). The plan and
milestones are in [docs/Doom98.md](docs/Doom98.md). It shares DoomUE's history: fixes to the port
itself belong in `mariuz/unreal-doom` (remote `upstream`) and arrive here by merge, so keep '98 work
in its own files (`Doom98` prefix, its own render mode). The concept is Arvy's fan art: link it,
never copy its images, logos or models in, and keep every asset original or Freedoom's.

The notes below are DoomUE's and apply here unchanged.

**DoomUE** is a C++ Unreal Engine 5.9 port of DOOM 1 and 2 that plays any WAD (Freedoom's are in
`Content/WADs`). The repository is public: https://github.com/mariuz/unreal-doom. The owner's earlier
Pascal port, mariuz/castle-doom, is the reference for map geometry (E1M1: 682 subsectors, area
6,712,686).

* `Source/DoomUE`: the game module. `UDoomWorld` (a world subsystem, split over `DoomWorld*.cpp`) is the Doom simulation;
  `ADoomGameMode`, `ADoomGameState` and `ADoomPlayerState` follow Unreal's gameplay framework;
  `ADoomLevel` builds the geometry. See [docs/Architecture.md](docs/Architecture.md).
* `Plugins/DoomWadTools`: Doom's data without the game (WAD reader, maps and the node builder, the
  map generator, the PWAD writer). Core and CoreUObject only: keep game code out of it.
* `Source/DoomUEEditor`: the editor module. `-run=DoomContent` generates materials, effects and the
  game-table asset, and imports maps; the automation tests live in `Private/Tests`.
* `docs/`: Architecture, Testing, Multiplayer, EditingMaps, Lyra, AI, EngineUpgrade. Keep them current with changes.
* **Engine upgrades** follow [docs/EngineUpgrade.md](docs/EngineUpgrade.md): `Tools/upgrade_check.bat`
  with `UE_ENGINE` set builds, regenerates (never resave generated assets), rebakes, validates and
  tests on another engine. Try a new engine in a git worktree (`git worktree add ../DoomUE-5.9`) so
  this checkout's binaries and assets stay on the current one. For Unreal Engine 6 (gameplay
  moving to Verse and Scene Graph), keep content generated, `DoomWadTools` on Core and CoreUObject
  only, and Doom's rules in data tables rather than actor overrides.
* `Tools/`: `run_tests.bat`, test-WAD generators, the Lyra export scripts and plugin.
* **The web build** (UE 5.9's Wasm platform): `Tools/package_web.bat`, published by
  `.github/workflows/web-release.yml` from a self-hosted runner on each release
  ([docs/WebRelease.md](docs/WebRelease.md)). It needs emscripten 6.0.10 exactly
  (`WASM_EMSDK_ROOT`, on this machine `F:\Tools\emsdk`). The engine's own guide is
  `Engine/Platforms/Wasm/Skills/web-deploy/SKILL.md`. Its browser harness (`webrun.py`) looks for
  Chrome; this machine has Edge only: `set PROBE_CHROME=C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe`.
* The roadmap is the "Not done yet" list at the end of the README.

## Building, running, testing

```bash
"C:/Program Files/Epic Games/UE_5.9/Engine/Build/BatchFiles/Build.bat" DoomUEEditor Win64 Development -Project="E:\Work\SessionFolderUnrealClaude\DoomUE.uproject" -WaitMutex -NoHotReload
```

```bash
"C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe" "E:/Work/SessionFolderUnrealClaude/DoomUE.uproject" -game -warp=E1M1 -autotest=5 -nomusic -windowed -resx=960 -resy=540
```

```bash
Tools/run_tests.bat DoomUE
```

* **Tests:** 54 automation tests (see [docs/Testing.md](docs/Testing.md)): 20 for maps, patches, collision,
  the game, the editor and the screenshots, 30 `DoomUE.PlayTest.<step>` and 4 `DoomUE.Input` key-press
  tests, all passing at the time of writing.
  * Run them before merging.
  * Run them with rendering (no `-NullRHI`): headless, the key-press tests, `PlayTest.automap`,
    `PlayTest.commonui` and `Render.ModernQuality` fail on 5.8 and 5.9 alike, and the screenshots skip.
  * The `-savetest`, `-exittest`, `-patchtest` and similar switches still work in `-game` runs.
  * `-playtest` (with `-warp`) is the scripted play-through of the interactive features: run it on
    E1M1 (and Freedoom 2's MAP01) after gameplay changes; every step should PASS or SKIP. Its steps
    are in `DoomPlayTest.cpp`, listed in [docs/Testing.md](docs/Testing.md).
    * Each step is also `DoomUE.PlayTest.<step>` in PIE, run on its own: a new step must set up
      everything it needs (weapons, ammo, position), not rely on the steps before it, and its name
      goes into `ADoomGameMode::PlayTestStepNames` (a `checkf` says so).
    * A step must not assume E1M1's layout: pick what fits the map (a lift a corpse fits on, a level
      floor, an open direction) or SKIP saying why. Check changes on the commercial maps with
      `-playstep=<steps>` (`-iwad=` an absolute path); a step that moves the player directly sets
      `LastDoomPos` too, or the next tic's crossing check walks the jump.
    * It can't press keys through Enhanced Input (unfocused window): drive the game through
      `UDoomWorld` / the HUD there, and test real keys in `DoomInputTests.cpp` (Slate key events in
      PIE, `FPressKey`: wait for the screen to settle, press, wait for the effect).
    * Movement input is used up each frame, so a step that holds a direction adds it every frame
      (`FWorldDelegates::OnWorldPreActorTick`, as `bHoldForward` does), not from the step timer: the
      5 ms timer fires only every other frame above 200 fps, and `walk` measured half the speed.
    * `-savetest` doesn't quit by itself; kill only your own test process, never the owner's editor.
  * The engine may live elsewhere: `UE_ENGINE=F:\EpicGames\UE_5.9\Engine` for `run_tests.bat` (5.8, for comparing, in `F:\EpicGames\UE_5.8`).
  * `E1M1Modern` compares Lumen lighting. Its reference was approved again on 2026-11-28 from this
    machine (a GTX 950, UE 5.9) at the owner's word: until then it had failed here by 13.7% (brighter,
    the same picture, with or without any changes) against the image approved on 5.8.1. On another
    GPU it may now fail the other way; look at the picture before approving again.
  * Make steps wait for conditions, not fixed times: background work such as distance-field builds
    can slow the editor a lot.
* **Screenshots** land in `Saved/Screenshots/WindowsEditor/`.
  * `-autotest[=s]` saves `autotest_<map>.png` and quits.
  * Check rendering by looking at these images, never by capturing the desktop.
* **Build times:**
  * A change to a widely included header (`DoomInfo.h`, `DoomWorld.h`) rebuilds most of the game
    module, 5–10 minutes.
  * MSVC occasionally hits an internal compiler error (C1001) on these big rebuilds. Running the
    build again has fixed it every time.
* **Logs:** `Saved/Logs/DoomUE.log`. The game logs by system (`LogDoom`, `LogDoomGame`, `LogDoomMap`,
  `LogDoomRender`, `LogDoomAudio`, `LogDoomNet`, `LogDoomAI`, `LogDoomEditor`, declared in `DoomUE.h`);
  grep for `LogDoom` to see all of them. The test switches' `PASS` / `FAIL` lines are `LogDoomTest`.
  New messages go to their system's category, not `LogDoom`.

## Working conventions the owner uses

* For each roadmap item:
  * work on a feature branch;
  * update the README (status and roadmap) and the docs;
  * merge into `main` with `git merge --no-ff`, then delete the branch.
* **Push only when the owner says "push".**
* End commit messages with the `Co-Authored-By:` line for the model that made the change.
* **The owner often has the DoomUE editor open.** Its Live Coding blocks command-line builds
  ("Unable to build while Live Coding is active").
  * Never kill the editor.
  * Prepare the changes and ask the owner to close it.
* **Privacy:** don't take screenshots of the desktop (it shows the owner's browser and other apps).
  Use in-engine screenshots only.
* Decided by the owner (29 November 2026): the maps' layouts stay Doom's; don't redesign a map by
  hand unless asked for a named map.
* Decided by the owner: '98's corner face stays the generated head (`h2_build` in `make_art.py`),
  not a MetaHuman (29 November 2026). Improve it in the script; don't propose MetaHumans again.
* Decisions waiting on the owner:
  * Roadmap item 3, DeHackEd frame and code-pointer edits, needs Doom's GPL state table. Bringing
    it in is the owner's licensing call.
  * Ask before adding third-party content.

## Tooling traps (Windows, Git Bash)

* **Git Bash mangles `/Game/...` arguments** into Windows paths. Prefix the command with
  `MSYS_NO_PATHCONV=1`.
* Inline Python heredocs break on some quoting and on `\r\n`. For non-trivial edits, write the
  script to a file first.
* Line endings are mixed: the repo stores LF, and git warns about CRLF. Don't introduce stray `\r`
  characters with `sed`.
* A commandlet has no undo buffer (`GEditor->Trans` is null); `DoomContent::DrawTest` creates one
  with `GEditor->CreateTrans()` to test undo.
* `UnrealEditor-Cmd -run=...` commandlets can't spawn actors into a level. Editor-world work needs
  the real editor with `-ExecutePythonScript=`.

## Code traps already found (don't reintroduce them)

* **The project's collision channels default to Block** (`DoomMonster`, `DoomMissile` in
  `DefaultEngine.ini`), and engine profiles such as `OverlapAllDynamic` don't list them: set both
  responses explicitly on anything that must not stop monsters or missiles.
* **Moving floors' collision lags the floor by a few tics** (async cooking): don't treat an actor
  resting on a moving sector as settled (corpses wait for the sector to stop and a second's rest).
* **Input**: change controls in `DoomInput::Build`, then `-run=DoomContent -input -force` to rewrite
  the assets (the game prefers them over its code-built set). New rebindable controls need a name in
  `DoomInput::Mappables`. `FEnhancedActionKeyMapping`'s mappable settings are protected and set
  through reflection (`MakeMappable`). The play-test can't press keys, but `Rebind` / `ResetBindings`
  plus `QueryKeysMappedToAction` check the same path the menu uses; the `DoomUE.Input` tests press
  real keys. `ADoomPlayerController::InputKey` keeps every key it gets, or Slate takes Tab and the
  arrows for focus moves and the lost focus flushes them before Enhanced Input reads them.
* **Line edits apply before `SpecialLines` is used**: `ADoomMapActor::ApplyEdits` rebuilds it after
  line edits; a line edit that changes textures copies a side the WAD shares between lines first.
* **`Shot showui` in Play In Editor captures the whole editor window**: don't use it (privacy);
  use the game's own screenshots (`-editortest`, `-playtest`) in `-game` runs.
* **Editor screenshots**: `-ExecutePythonScript` quits the editor after its script; use
  `-ExecCmds="py script.py"` and `HighResShot` from a Slate post-tick callback timed by elapsed time.
* **Corpses and one-frame things sleep** (`ADoomMonster::WakeCorpse`,
  `UDoomSpriteComponent::bSleepWhenDone` / `bSleepWhenStatic`): anything new that moves a corpse
  must wake it first; `PlaySequence` wakes a sprite. Keep the HUD deterministic (no `FMath::Rand`):
  the classic screenshot is compared pixel for pixel.

* **Unity builds merge source files:** a new file regroups them, and names in anonymous namespaces
  or file-level statics then clash with another file's (`Walls`, `Fire`, `IsManualDoor` so far).
  Give them file-specific names. A unity build or the shared PCH also hides missing includes.
  `Tools/check_includes.bat` checks both (`names` for the quick name check alone); run it after
  adding files or helpers. `Tools/analyze.bat` is the static analysis (no warnings allowed).
  Format new code with the repository's `.clang-format`, but don't reformat whole files. It wants the editor closed and takes about 10 minutes the first time.
* **The classic renderer turns anti-aliasing off** (`UDoomWorld::ApplyAntiAliasing`, a global cvar
  with a shared count for PIE's worlds) and puts the project's TSR back for modern and at the end;
  anything else that changes `r.AntiAliasingMethod` must go through it. Options > Pixels, Quality
  and Upscale (`UDoomWorld::UpdateViewSettings`, each frame from the local player controller) own
  `r.ScreenPercentage`, `r.Upscale.Quality` (nearest for Pixels only) and the `sg.*` scalability
  groups the same way. The screenshot tests pin Pixels, HIGH and OFF, whatever the saved config holds.
* **SM6 and Nanite**: Windows targets SM5 and SM6; the 1660 Ti runs SM6, so screenshots compare
  against `Test/Screenshots/.../D3D12_SM6` (approve new SM6 images there, `-sm5` for the old path).
  The baked tiles are Nanite (`ADoomLevel::FillTileMesh`). After changing tile build settings, rebake
  both kinds: `-rebaketiles=all` (imported levels, tracked in git) and `-baketiles=all` (WAD tile
  sets, git-ignored and local; the game prefers them for maps played from the WAD). A stale local
  set is how the Nanite check first found 0 Nanite tiles.
* **'98 is a state of the classic pipeline** (`UDoomWorld::IsDoom98`, never together with
  `IsModern`): `SetModern` always leaves it, `SetDoom98` enters it. A texture's filter is fixed when
  its resource is made (`FStreamableTextureResource` caches it), so '98's bilinear look is the
  `Bilinear98` Custom node in the classic materials, switched by the `Bilinear` global; don't try
  to flip `UTexture::Filter` at runtime. A new classic material that samples `Tex` goes through it.
* **'98's detail never collides and never moves** (`Doom98Detail.h`, `ADoomLevel::SetDetail98`): it
  is generated from the heights the WAD starts with (`Detail98Heights`), not the live map, because
  it is built lazily, maybe mid-game. Keep pieces off movable sectors and lines with specials. It
  needs the game thread (`FDoomGraphics::Texture` for trim textures the map didn't use). Changing
  what it generates changes the `E1M1Doom98` reference image: look at the new one, then approve it.
* **'98's light is a sheet the game bakes** (`Doom98Light.h`, `ADoomLevel::BakeLight98`): a
  top-down texture, alpha the smoothed sector light, RGB the fixtures' colour. It is baked from the
  WAD's values (`OriginalLight`, `Detail98Heights`), never the live map, because the bake is lazy;
  the sector light texture's G channel carries `OriginalLight` so the materials can add the
  change. `Light98HLSL` must come before `DoomLevelHLSL` in a Custom node (it declares `Smooth`
  and `lm`; nodes without the sheet declare `Smooth = 0`). The `Light98*` globals are set each
  frame in `UpdateMaterialGlobals`. A flat or texture name in the light tables that is a prefix of
  ordinary ones needs `bWholeName` (`FLAT2` lit every `FLAT20` floor). Look at the sheet with
  `-dumplight98`; changing the bake changes the `E1M1Doom98` reference image.
* **'98's view models read the player's view, nothing else** (`Doom98ViewModel.h`): the weapon
  code doesn't know about them. A new weapon model needs `HasModel`, a `View<Name>` model in
  `make_models.py` (built around the eye; actions Idle and Fire, Fire no longer than Doom's firing
  cycle; a `flash` bone scaled to 0.001 outside the shot) and its name in `Build`; the HUD skips the
  psprite by itself. The code-built `Build*` / `PoseOf` models are only the fallback now. Its colours are written as they should look
  (`Seen`, converted to linear); the meshes stay within 48 units of the camera (the player's
  radius) or they poke into walls; set both `Light` MIDs through `Update` only. The parts are
  created at runtime (`NewPart`), attached to the component on the camera.
* **'98's front end draws `FDoomMenu` and Doom's face rules, it doesn't replace them**
  (`Doom98FrontEnd.h`): `DrawMenu98` must keep every row where `FDoomScreenPainter::MenuRowBox`
  says it is (the mouse and the key tests use those boxes). A painter that draws the menu
  implements `Type` / `TypeWidth` (canvas and Slate differ: a Slate font size is in points). The
  portraits' order is `Tools/Art98/make_art.py`'s `FACES` and `Doom98::FaceCell`: change both
  together. The art is generated: edit the Blender script, run it, then `-run=DoomContent -art98`;
  don't edit the PNGs or the texture assets. Blender is at
  `C:\Program Files\Blender Foundation\Blender 5.1\blender.exe` on this machine.
* **Models are made in Blender by script and imported, and the game code only watches state**
  (the owner's direction since M6: skeletal meshes and animation, full models, the classic look not
  required). `Tools/Art98/make_models.py` writes the FBX, `-run=DoomContent -models98` imports it
  (Interchange works in the commandlet); never edit the imported assets by hand. A new monster
  model needs its name in `UDoom98MonsterModel::HasModel` and actions named Idle, Walk, Attack,
  Pain, Death (the importer names the sequences `<Name>Armature_<Action>`). Blender's front (-Y)
  arrives as the mesh's +Y, so components turn -90 degrees (`YawOffset`; log a mesh's bounds
  rather than judge the facing from a moving monster); the import is in centimetres; `-models98`
  empties a model's folder first, because importing over assets leaves stale animations; the FBX keeps vertex colours as display values
  (`M_Doom98Skin` takes them to linear). The model hides the sprite with `SetHiddenInGame`, not
  `SetVisibility`, which is the sprite code's own. Animations freeze while `bClockStopped`, or the
  screenshot tests stop being exact.
* **'98 draws surfaces by role, not by texture** (`Surface98HLSL`, `Doom98::SurfaceRoleOf`, the MIDs'
  `Role98`): since M13 only the sky is role 0 (the owner's call), so what the player must
  recognise has to say it in the built surface: a switch's bar is green for `SW1*` and red for
  `SW2*`, a key frame glows in its key's colour (`SurfaceTintOf`). Don't give those a plain role. The tables hold vanilla's names and Freedoom's own (`AQ*`, `MC*`,
  `BASE*`): check a map's names before judging the look (E1M1's were nearly all Freedoom's).
  `Surface98HLSL` comes after `Light98HLSL` and before `DoomLevelHLSL`, and replaces `c`. The
  vertex colour's red is Doom's light kind; its green marks hazard-striped faces (`FTrim::bHazard`). '98 is no
  longer low-resolution or dithered unless `IsDoom98Retro` (`-retro98`).
* **The detail has its own sections** beside the level's `W:<texture>` ones: `G:SIGN`
  (`M_Doom98Sign`, the sign atlas) and `H:HOLO` (`M_Doom98Holo`), made in `ADoomLevel::MaterialForKey`;
  the atlas' rows are `make_art.py`'s `SIGNS` and `Doom98::NumSigns`. `Tools/Art98/role_coverage.py`
  mirrors `Doom98::SurfaceRoleOf`'s prefix lists: change both, and run it over the WADs after
  touching the roles. A model's texture is baked by `make_models.py` (Cycles) and imported by
  `-models98` as `T_<Name>` beside the mesh. `Look98` (the modern lit material's panels) is set
  only by `UDoomWorld::IsLook98Lit`; with it off the modern renderer must look as before
  (`E1M1Modern`). Code that is part of the look asks `IsLook98()` ('98, or modern with the lit
  look), not `IsDoom98()`, which is only the classic pipeline's state (the light sheet, FXAA, the
  post-process). Roles: 1-4 the wall roles, 5 plates, 6 doors, 7 rock, 8 liquids, 9 consoles, 10 light
  panels (the last three add `glow98`; `Tint98` is their colour). Options > Renderer has four
  states now (CLASSIC, MODERN, '98, '98 LIT); '98 LIT is `bDoom98LitLook` with the modern renderer.
* **A new monster model is a row in `BESTIARY`** (`Tools/Art98/make_models.py`: `humanoid`, `floater`
  or `walker` with its proportions and colours) and its thing's name in
  `UDoom98MonsterModel::ModelFor`; then Blender (`-- --only <Name>`), then `-run=DoomContent
  -models98`. Keep the shapes this project's own. Every bone needs at least one vertex (a humanoid
  without a gun gets a speck on its gun bone), or the importer drops the bone and the animations
  no longer fit. The sky in '98 is the engine's (`Sky98` in `BuildSky`, textures from
  `/Engine/EngineSky`), drawn on Doom's sky surfaces: don't make those surfaces see-through, maps
  hide things behind them.
* **Unreal's hands on the weapons are Epic's content**: `Content/XRMannequins` is git-ignored and
  filled by `Tools\copy_unreal_hands.bat`. Never commit it. The game must work without it (the
  model's own hands), and the automation tests never use it (`GIsAutomationTesting` in
  `UDoom98ViewModel::BuildHands`), so the approved pictures don't depend on it. A new hand-held
  model calls `hand(..., axis=<the way what is held runs>)`; the rest follows. Look at a new
  weapon in the game with both kinds of hand (`-autoweapon=`, `-ownhands`): a wide body hides a
  hand under it (the chaingun and the BFG have `side_grip=` for that), and a hand near the eye's
  height puts a forearm across the view. What is modelled round the art script's hand (the fists'
  cloth) doesn't fit Unreal's: draw it in `M_Doom98Skin` instead (`WrapOn`).
* **The monsters' shapes are the owner's choice** (M30): natural (round limbs, softened blocks),
  not M28's bulging muscle and not boxes. Don't change it unasked; `--blocky` and `--rounded`
  (`SHAPE` in `make_models.py`) keep the other two for a look. A part that must keep its edges
  uses a colour in `MADE`, the `gun` bone or `cone`. `M_Doom98Skin`'s `Bump` wants to be
  small: at 1 it sparkled on monsters across a room. The '98 screenshot test shows the pistol and
  the face, so a change to either means approving new pictures for SM5 and SM6 (one `-sm5` run
  writes both `Incoming.png`).
* **`-run=DoomContent -models98` can hang after its work is done** (`-materials` too; seen several times, ten minutes in
  shutdown; run them under `timeout`): its log's last lines are plugins unloading. Kill that commandlet, your own, and go on.
* **A new weapon in the hand is a row in `VIEWS`** (`make_models.py`: bones `root`, `gun`, `mover`,
  `flash`, each with at least one vertex; actions `Idle` and `Fire`) and its sprite in
  `UDoom98ViewModel::ModelFor`; build with `-- --views --only <Name>`.
* **The "Video memory has been exhausted" message on this machine** (a 2 GB GTX 950 with about
  1.2 GB in use by other programs) is not a bug in the game: classic and '98 fit, modern doesn't.
* **MSVC takes no string literal over 16 KB** (C2026): `Surface98HLSL` is two raw strings side by
  side; split again before adding much to either. After changing it, `-run=DoomContent -force
  -materials`, then give the first game run a minute ("Preparing Shaders") before judging a picture.
* **Test on SM5 and test little** (the owner's wish, 29 November 2026): `Toolsun_tests.bat <group> -sm5`
  (the switch is passed on to the editor; the SM5 images are in `Test/Screenshots/.../D3D12_SM5`,
  E1M1Doom98's among them). Run the group a change touches (`DoomUE.Render`, `DoomUE.Input`, one
  test by its full name) or `-playtest -playstep=<steps>`, and the whole suite once before a merge.
  Rerun a failed test alone rather than the suite. Nothing else at the keyboard or the console while
  `DoomUE.Input` runs: the key-press tests lose focus and fail.
* **Another session may be running the other project's play-tests** (`F:/work/unreal-doom`): its
  Live Coding refuses this project's builds while one of its runs is alive. Don't stop it: retry
  the build until it lands between two runs. Timing-sensitive steps (`rate_Plasma`, key presses)
  can fail while both use the GPU.
* **'98's combat feedback (`Doom98Feel.h`) is the picture only**: it reads `FDoomPlayerView` and
  draws; it must never move the eye, change damage or timing (the `feel` play-test step checks a
  hit still takes what Doom takes), and it draws nothing at rest (the screenshot tests).
* **A new thing model is a row in `PROPS`** (`make_models.py`, built about a metre tall) and its
  thing's name, model and size in map units in `UDoom98ThingModel::ModelFor` (several things may
  share a model; flat things are sized by width); then Blender
  (`-- --props --only <Name>`) and `-run=DoomContent -models98 -only98=<Name>`. Turn pickups by
  Doom's tics only (the '98 screenshot shows several).
* **'98's corner face is `ADoom98FaceRig`** (a poseable mesh under the map, a scene capture, a render
  target the status bar draws). Keep it counted in Doom's tics (`UDoomWorld::GetTic`), never in
  seconds or random numbers: the '98 screenshot is compared. Its mesh is seen by the capture alone
  (`bVisibleInSceneCaptureOnly`). Blood belongs in `M_Doom98Face` (`BuildDoom98Face`), not on the
  model. A corpse's model burns away in `UDoom98MonsterModel::TickComponent`; the monster itself
  stays Doom's corpse, so don't destroy the actor there. In an exported class write one
  `static constexpr` per statement (MSVC's C2487 otherwise).
* **New Options rows** go into `EOptionsRow` and `FDoomMenu::Rows` in the same order; the page
  scrolls (10 visible rows), so key tests reach a row with `PressToRow`, not a fixed count.
* **The menu is a CommonUI screen** (`DoomMenuWidgets.h`): `FDoomMenu` is still its logic, and the
  play-test drives `FDoomMenu` or the screen's handlers (they ignore locked input, so unlock around
  them). Esc is handled by the screen itself (it closes the whole menu; CommonUI would take it as
  its back key), and the other menu keys too (`UDoomMenuScreen::MenuKey`, from the menu context's
  mappings): UE 5.9's CommonUI stopped routing the menu's action bindings to it. Hovering a row
  chooses it only after the mouse has moved.
* **The web is compiled by clang with warnings as errors** (emscripten): MSVC accepts things it
  doesn't (`&&` inside `||` without parentheses). Build `Tools/package_web.bat` after larger changes.
  The web has the mobile renderer only: the modern renderer is refused there
  (`UDoomWorld::CanUseModern`, `PLATFORM_WASM`).
* **The AIAssistant editor plugin stays off** (`DoomUE.uproject`): from UE 5.9 it is on by default
  and takes F1, Doom's Read This! key, in Play In Editor. Draw menu graphics through `FDoomScreenPainter` (shared with the HUD), not the HUD.
* **The Options and Multiplayer pages' rows are named** (`EOptionsRow`, `EMultiplayerRow` in
  `DoomMenu.h`): a new row goes into the enum in the order `FDoomMenu::Rows` adds it, or the page's
  `checkf` fires. The Options page scrolls past 10 rows.
* **Assertions guard the rules above:** a `checkf` in `FDoomGraphics::Texture` / `Flat` / `Patch`
  means a picture was missed off the game thread (see map loading), and an ensure in `RunTic` /
  `ADoomPlayer::DoomTic` means a client ran game logic. Assert only the code's own invariants; WAD
  and network data get runtime checks.
* **Text the player or editor user reads is `LOCTEXT`** (each file defines its `LOCTEXT_NAMESPACE`
  after the includes and undefines it at the end). Map indices in sentences use `DoomText::Number`
  (no thousands separators). Never build `FText` in a file-scope static: it runs before the engine
  starts (the control names live in a function-local static for that reason). Logs, test reports and
  Doom's own strings (WAD, DEHACKED) stay `FString`.
* **Game tables are `USTRUCT`s with `FString` fields** (`DoomInfo.h`).
  * Test for empty fields with `.IsEmpty()`. `*Def->Field` compiles but is always true.
  * Compare names with `.Equals()`.
  * Pass `*Field` to `%s`.
  * The base tables come from `Content/Doom/Data/DA_DoomGameData`; DeHackEd patches apply on top.
  * A new field gets its check in `UDoomGameData::CheckTables` (Tools > Validate Data); `-validatetest`
    requires the built-in tables to have no errors or warnings, so the rules follow what the game accepts.
* **Collision is cooked once per chunk** (`ADoomLevel::Commit`): the chunks are dynamic meshes with
  deferred collision; set the mesh, then one `UpdateCollision`. Keep the collision double-sided
  (`UDoomLevelMeshComponent::CreateBodySetupHelper`): with Dynamic Mesh's one-sided default, monsters
  saw through walls and fell out of maps. `DoomUE.Game.LevelCollision` traces walls from both sides.
* **Winding:** DoomUE's walls are wound against their normals. Its two-sided materials hide that,
  but one-sided materials and one-sided collision don't. The Lyra exporter and LyraDoom both
  rewind triangles to face their normals.
* **Map loading is staged** (`UDoomWorld::BeginLoad` / `StepLoad`).
  * Pictures decode and chunks generate on worker threads, so the picture caches must be filled
    (`FDoomGraphics::CachePrefetch`) before `GenerateChunks` runs.
  * `LoadMapAsync` is used for new games and level transitions; `LoadMap` is synchronous.
* **`InitWads` replaces the graphics**, so it unloads any loaded map first. That fixed a crash the
  tests found.
* **Tile sets:** packaged builds can't build meshes at runtime.
  * `ADoomLevel::FindSavedTiles` first tries an imported level's own tiles, then the WAD's tile set
    (`UDoomMapTiles` under `/Game/Doom/Tiles/<wadset>/<MAP>`).
  * Both are used only when the static chunk's signature matches.
  * `Tools/package.bat` bakes all of them before packaging. They're git-ignored.
  * Anything that changes generated geometry changes the signatures, so re-bake after it.
* **Automation:**
  * In the editor, `AutomationOpenMap` also starts PIE; don't add another `FStartPIECommand`.
  * The info tables are global, so tests reset them afterwards.
  * Screenshot tests stop Doom's clock with `ADoomGameMode::bClockStopped` and run exact tics.
    Never pause the game: that freezes the camera. Material globals must keep updating while the
    clock is stopped.

## Related projects on this machine

* **Lyra Starter Game** at `E:/Work/LyraStarterGame`.
  * E1M1 was converted into `/Game/Maps/L_DoomE1M1` there, an Elimination map; see
    [docs/Lyra.md](docs/Lyra.md).
  * Rebuild it with `-run=DoomContent -exportlyra=E1M1` here, then `Tools/Lyra/build_doom_level.py`
    in the Lyra editor.
  * The `DoomLyraTools` plugin is copied into Lyra's `Plugins` folder.
  * Lyra's editor sometimes crashes inside the Niagara editor at startup; run it again.
* **LyraDoom** at `E:/Work/LyraDoom`.
  * A separate project: DoomUE's game module plus role-based Lyra materials, an open sky and room
    lights.
  * It has its own local git repository with no remote.
  * Its Lyra assets (35 packages, about 235 MB) are git-ignored. `Tools/copy_lyra_assets.py`
    copies them back.
  * **Never commit Epic's Lyra content to a public repository.**
  * It copies DoomUE's game module; since `feature/wad-plugin` it needs `Plugins/DoomWadTools` too.
  * Its code changes (role materials, open sky, winding fix) aren't in this repository yet.
    Upstreaming them without the assets is a candidate task.

## Where things stand

* **Done, newest first:**
  * '98 M30, the monsters in natural shapes (`SHAPE` in `make_models.py`; `--blocky`, `--rounded`);
  * '98 M29, a research lab's colours (amber readout, pale concrete, charcoal, warning orange; `Surface98HLSL`, `Doom98FrontEnd.cpp`);
  * '98 M28, a more realistic head, monsters rounded into flesh, the dark wet finish (`Bump`, `Gloss`, `Lift` in `M_Doom98Skin`);
  * '98 M27, side grips for the chaingun and the BFG (`side_grip=`), cloth drawn on Unreal's fists (`WrapOn` in `M_Doom98Skin`);
  * '98 M26, the fist and the chainsaw rebuilt; Unreal's hands on the weapons (`BuildHands`, `Tools/copy_unreal_hands.bat`);
  * '98 M25, the other five guns' own parts (`extras=` on `view_gun`: `chaingun_extras`, `bfg_extras`...);
  * '98 M24, the shotgun and the pistol rebuilt (`shotgun_mesh`, `pistol_mesh`, `-- --two`), steel's highlight in `M_Doom98Skin`;
  * '98 M23, the barrel's burst (`UDoom98ThingModel::BurstTime`), the chainsaw's place in the view;
  * '98 M22, the face as a lofted head (`h2_build`), hands with fingers (`hand`, `rbox`);
  * '98 M21, contact shade in the light bake (`ContactShade`), bursts (`UDoom98ShotModel`), Freedoom 2's maps as levels (68);
  * '98 M20, all 36 Freedoom 1 maps as levels with baked tiles (`-importmap=all`, `-rebaketiles=all`); projectiles as models (`UDoom98ShotModel`);
  * '98 M19, the rest of the things as models (`ModelFor`, 95 things) and the surfaces' worn finish (`Finish98`);
  * '98 M18, view models for all nine weapons (`VIEWS`, `ModelFor`);
  * '98 M17, combat feel (`Doom98Feel.h`, the `feel` step): hit markers, a shot's punch, the damage arc, the low-health pulse;
  * '98 M16, models for the things (`UDoom98ThingModel`, `PROPS`): pickups, the barrel, lamps;
  * '98 M15, the live corner face (`ADoom98FaceRig`, `M_Doom98Face`), blood as an effect, grim monster textures, corpses that burn away;
  * '98 M14, the engine's sky, the sculpted face, models for all seventeen monsters (`BESTIARY`, `ModelFor`);
  * '98 M13, switches, key frames, exit signs, teleporter pads, fire and faces built (only the sky is the WAD's); `E1M1Modern` re-approved on this GPU;
  * '98 M12, hell's and outdoor surfaces (rock tints), `DoomUE.Game.Doom98LitMenu`, `-playtest` in '98 on five maps and in '98 LIT;
  * '98 M11, liquids, consoles and light panels as built surfaces (`Tint98`, `glow98`), '98 LIT in Options > Renderer;
  * '98 M10, the whole look in the lit mode (`IsLook98`), door, crate and rock surfaces, FXAA, `-playtest -r98`;
  * '98 M9, signs, holographic panels, struts, railings, baked model textures, lit panels (`-modern -look98`), `role_coverage.py`;
  * '98 M8, the modern look (`Surface98HLSL` panels by role, Freedoom's names, `-retro98`, the overlay HUD, green weapons);
  * '98 M7, the pistol and shotgun as rigged view models (`ViewPistol`, `ViewShotgun`, Idle and Fire sequences, `-autofire`);
  * '98 M6, the zombieman as a skeletal model (`UDoom98MonsterModel`, `make_models.py`, `-models98`, `M_Doom98Skin`);
  * '98 M5, the front end (`DrawMenu98`, `Doom98::DrawStatusBar`, Blender art in `Tools/Art98`, `-art98`, `-classicui`, `-automenu`);
  * '98 M4, view models for the pistol and shotgun (`UDoom98ViewModel`, `M_Doom98Model`, `-nomodels`, `-autoweapon`);
  * '98 M3, the baked light sheet (`Doom98::BakeLight`, `Light98HLSL`, `-nolightmap`, `-dumplight98`);
  * '98 M2, the detailing pass (`Doom98::GenerateDetail`, texture roles, `-autopos`);
  * '98 M1, the renderer switch (`-r98`, `Bilinear98`, `M_Doom98Post`, `DoomUE.Render.E1M1Doom98`);
  * the modern sky: `M_DoomSky` halves its colour in modern to cancel the view's +1 exposure bias
    (E1M3's pale sky burned out to white);
  * the 5.9 follow-ups: `-perftest` on 5.9 against 5.8 (the same, measured in turns on a GTX 950)
    and a packaged build that plays ([docs/EngineUpgrade.md](docs/EngineUpgrade.md), "The 5.9.0 run");
  * Unreal Engine 5.9 (`engine/5.9`): `EngineAssociation`, the tools' default engine, assets
    regenerated with 5.9; its fixes in `fix/ue59-compat` (menu keys, AI Assistant off, Nanite usage);
  * `UDoomWorld::MovePlane` returns `EPlaneMove` (`Moving`, `Arrived`, `Blocked`);
  * the menu through CommonUI (`UDoomUILayout`, `UDoomMenuScreen`, `FDoomScreenPainter`, `commonui` step);
  * asset naming: imported levels are `L_<MAP>` (`DoomContent::MapPackage`, `-renamelevels`);
  * data validation (`UDoomGameData::IsDataValid` / `Check`, `UDoomAssetValidator`, `-validate`,
    `-validatetest`);
  * drawing sectors in the level viewport (`UDoomDrawMode`, `ADoomSectorDraw`, `-drawtest`);
  * the `DoomWadTools` plugin (WADs, maps, nodes, generator, PWADs; `FDoomGraphics::PictureCheck`);
  * translatable text: `LOCTEXT` for the port's own words (menus, HUD, editor, map checker);
  * encapsulation of things, monsters, missiles and the menu (accessors; `FDoomHostSettings`);
  * static analysis (`Tools/analyze.bat`, zero warnings) and `.clang-format`;
  * assertions: threads, load stages, network roles, inventory packing, named menu rows;
  * encapsulation: `ADoomPlayer::GetView()` (its replicated `FDoomPlayerView` is the state itself),
    `UDoomWorld`'s `FDoomGameOptions`, `FFinaleState`, `FDoomWorldStats` and accessors;
  * log categories per system (`DoomUE.h`; test results in `LogDoomTest`);
  * smaller files: `DoomWorld*.cpp` (world: setup and tic, Sectors, Specials, Flow, Presentation),
    `DoomContent*.cpp`, `DoomEditor*.cpp`, `DoomMonster*.cpp`, `DoomPlayer*.cpp`, `DoomMap{Actors,Markers,Edits}.cpp`;
    shared helpers in private headers (`DoomWorldSpecialTable.h`, `DoomContentPrivate.h`,
    `DoomMonsterPrivate.h`, `DoomPlayerPrivate.h`, `DoomMapActorsPrivate.h`) in named namespaces;
  * include discipline: every file compiles alone (no unity, no PCH), `Tools/check_includes.bat`,
    `Tools/check_unity_names.py`;
  * multiplayer polish: player colours (sprite translation), finale on clients, `-altdeath`,
    `-nomonsters`, `-fast`, the MULTIPLAYER page (`-hosttest`, `-jointest`);
  * gamepad rebinding (`Pad*` mappables, `FMappable::bGamepad`);
  * performance: idle monsters sleep, no CLASSIC AI controllers, REJECT, an effect pool, cheaper
    automap marking (`-perftest`, `-perfbaseline`); pooled effects are hidden `ADoomThing`s with
    `IsPooled()` (not in the thing list);
  * the Doom Builder round trip (Edit in Doom Builder, `DoomEditorData::ReloadIfChanged`);
  * the map editor (`DoomEditor.h`, `DoomMapEdit.h`, `-editortest`, Doom > Play in the Map Editor);
  * SMART monsters (`DoomAI.h`, [docs/AI.md](docs/AI.md)): AI controller, perception, Behavior Tree and EQS
    assets in `/Game/Doom/AI` (`-run=DoomContent -ai`), `FDoomNav` paths, the `smartai` play-test step;
  * PWAD export (`DoomWadWriter`, Export WAD, `-exportmap`, `-wadtest`);
  * the random map generator (`DoomMapGen`, `RND<seed>` maps, RANDOM MAP, `-gentest`);
  * the node builder (`FDoomMap::Rebuild`, `-nodetest`, `-buildnodes`);
  * Enhanced Input assets (`/Game/Doom/Input`, from `DoomInput::Build`) and the Controls rebind page;
  * the map checker (`DoomMapCheck`, Check Map, `-checkmap=`);
  * line edits (`ADoomLineEdit`) and the connections overlay in the editor viewport;
  * sleeping corpses and one-frame things (no movement, actor or sprite ticks at rest; one batched
    facing pass), and pickups no longer block monsters and missiles;
  * the audit's remaining vanilla differences: specials' timing and sounds, autoaim and the BFG,
    floatok, pain elemental and lost soul deaths, automap controls, INTERPIC for episode 4, Esc;
  * play-test fixes from an audit against vanilla 1.9, with `-playtest` (doors, lifts, teleports,
    splash damage, refire, monster walking, movement feel, automap, prompts, par times);
  * tile sets for maps played straight from the WAD;
  * automation tests;
  * game tables as an editable data asset;
  * asynchronous map loading with a loading screen;
  * the Lyra map fixes;
  * Lyra export;
  * packaged builds with saved tiles;
  * co-op and deathmatch;
  * the gameplay framework split;
  * editable maps in the editor;
  * Niagara effects and static-mesh tiles;
  * palette-exact rendering.
* **Not done:** see the README's roadmap. The interactive features pass the scripted play-test but
  have still never been played by a human, so expect tuning issues in feel and HUD offsets.
