# DoomUE '98: the 1998 direction

## The idea

What if there had been one more Doom in 1998, built on a mix of id Tech 2 (Quake II) and GoldSrc
(Half-Life) technology? This repository explores that on top of DoomUE, the Unreal Engine 5.9 port
of Doom in [mariuz/unreal-doom](https://github.com/mariuz/unreal-doom).

The idea comes from Arvy's fan concept *DOOM '98*
([the Bluesky thread](https://bsky.app/profile/arvy.bsky.social/post/3mtsrxjytgs25)): Doom's
E1M1 remodelled as a fleshed-out sci-fi nuclear plant, a "corporate grunge" menu inspired by 90s
print design and Doom's FIREBLU texture, and a high-resolution take on the HUD face. The aim is a
blend of the fantastical and the grounded, in the vein of Half-Life and System Shock 2.

**Nothing from that thread is in this repository**: no images, logos, models or paintings. The
concept is credited and linked; every asset here is made for this project or comes from Freedoom
(BSD). Doom and id Software are trademarks of their owners; "DOOM '98" is the concept's title and
this project's working name, not an official product, and the shipped game keeps showing the WAD's
own title.

## The direction since M6

The owner's call while M5 was being made: use more of what Unreal has now (skeletal meshes and
animation), make new, full models like Half-Life's, and don't hold the new work to the classic look.
So from M6 on, a model is a rigged mesh with animation assets, made in Blender by a script in
`Tools/Art98` and imported, not boxes built in C++ or Doom's sprites; and the 1998 limits of M1
(480 rows, 16-bit colour, flat vertex colours) are a starting look, not a rule. Doom's rules still
run the game.

## The modern look (M8)

The owner's next call: make the assets like the concept's screenshots and the maps modern. What
those screenshots show, taken as direction (their art itself is not used): clean grey wall panels,
tan riveted steel, padded panels, hazard-striped lintels, plated floors with painted lines, a
green-and-steel shotgun in a bare hand, and a green HUD laid over the view with the marine's face in
a corner. What M8 did with that:

* **Built surfaces instead of the WAD's textures** (`Surface98HLSL` in `DoomContentMaterials.cpp`,
  `Doom98::SurfaceRoleOf`). A wall or flat whose texture has a role is drawn in '98 as panels the
  material makes from the pixel's place in the map: grey bolted panels for tech walls, tan riveted
  steel for supports and trims, concrete blocks for masonry, padded panels for wood, plates with a
  painted yellow line for floors and lighter ones for ceilings; each with seams, bevels lit from
  above and a little variation from panel to panel. Doom's light and the light sheet shade them as
  before. Switches, doors, computers, lights, liquids, the sky and every name the table doesn't
  know keep the WAD's own picture, so the map still reads as Doom's map and PWAD textures are left
  alone. The role is a number on each material instance (`Role98`), so classic and '98 still switch
  without rebuilding anything.
* **The role table knows Freedoom's own names** (`MC*`, `BASE*`, `AQMETL*`, `AQCONC*`, `AQTRIM*`,
  the `AQF*` flats...) as well as vanilla's: Freedoom's E1M1 uses mostly those, and the detailing
  pass now finds 285 baseboards and 140 cornices there instead of 84 and 52.
* **No 1998 limits by default.** '98 draws the window's own resolution in full colour;
  `bDoom98Retro` or `-retro98` brings back M1's 480 rows and 16-bit dither.
* **The HUD is an overlay** (`Doom98::DrawStatusBar`): no bar; the portrait bottom left in a green
  bracket, HEALTH and ARMOR as green counters beside it (leading zeros faint), AMMO bottom right
  with a gauge of what is left, the arms, ammo counts and keys in small print.
* **The weapons** are green and bright steel now, held in bare hands with a wristband
  (`make_models.py`).

* **Door lintels carry hazard stripes**: the detailing pass marks a lintel's faces (the vertex
  colour's green) and the material paints them yellow and black; lintels are 10 units high now.

And M9 finished that list:

* **Signs over doors**: `Tools/Art98/make_art.py` renders eight words with a warning triangle
  (ACCESS, STORAGE, CONTROL...) into `signs98.png` with Blender; the detailing pass puts one over a
  door wherever the room's wall goes on above the lintel, drawn glowing by `M_Doom98Sign`.
* **Holographic panels**: a panel of blue light floats in front of every computer wall (`COMP*`),
  drawn by `M_Doom98Holo` from nothing but its UV: a frame, cells of typed lines, bar graphs that
  change, rings, scan lines and a flicker.
* **Struts and railings**: the pilasters became struts (12 wide, 4 deep, every 96 units on tech
  walls 144 or longer), and a yellow two-bar railing runs along the top edge of a drop of 32 or
  more beside a plated floor. Like all the detail they don't collide: a railing marks an edge, it
  doesn't hold anyone back.
* **Textures on the models**: `make_models.py` unwraps each model and bakes a 512 x 512 texture
  with Cycles, its colours with the shade of its own creases (ambient occlusion) and a little
  grain; `-models98` imports it beside the mesh and `M_Doom98Skin` uses it.
* **Lit surfaces, the whole look**: `-modern -look98` (or `bDoom98LitLook`) draws the same built
  panels as the base colour of the modern renderer's lit material, so Lumen and the map's lights
  shade them, and since M10 the rest comes with it: the detail (struts, frames, railings, signs,
  holographic panels), the skeletal monsters, the rigged weapons, the overlay HUD and the typed
  menu. `UDoomWorld::IsLook98` is true in '98 and in that mode, and everything of the look asks it.
* **Doors, crates and rock** have built surfaces too (M10): a door is ribbed steel (role 6; the
  key-coloured frames beside doors keep their colours), a crate is padded panels, rock is lumps
  and cracks drawn from its place in the map (role 7).
* **Smooth edges**: '98 at the window's own resolution runs FXAA; classic and `-retro98` keep
  their sharp pixels.
* **What glows or flows is built too** (M11): a liquid is slow ripples in its own colour (role 8;
  nukage, water, blood, lava, slime; it falls down a wall), a computer wall is a console of dark
  casing with typed, blinking screens (role 9), a light texture or flat is a panel of light strips
  in the light's own colour (role 10). `Tint98` on the material instance carries the colour, and
  these three add light of their own on top of Doom's.
* **Hell and the outdoors** (M12): hot and red rock, hell's flesh and grass are rock in their own
  tint (role 7 times `Tint98`); nukage-stained steel, grates and bars are steel (grates keep their
  holes); vines and asphalt are masonry.
* **Everything but the sky** (M13, the owner's call): what tells the player something is built
  too, and keeps saying it in colour. A switch is a steel plate with a light bar, green while it
  waits and red once thrown (role 11: Doom swaps `SW1*` for `SW2*`, and the colour follows the
  name). A key-coloured door frame is a strip of that key's light (role 12). An exit sign is lit
  chevrons (13), a teleporter pad rings of light running outward (14), fire flows like a liquid
  in its own colour, and hell's faces are rock in a flesh tint. A name no table knows is a tech
  wall or a plated floor, so a PWAD's own textures are replaced as well.
* **Every map**: `Tools/Art98/role_coverage.py` reports how much of each map has a role: over
  Freedoom's 68 maps, every wall and flat use except the sky's.
* **A renderer of its own in the menu**: Options > Renderer goes CLASSIC, MODERN, '98, '98 LIT;
  '98 LIT is the modern renderer with the whole look (the same as `-modern -look98`).
* **Played by the script**, after the last of these surfaces went in: `-playtest` (the scripted
  play-through of doors, lifts, weapons, monsters, saves and menus) with `-r98` on E1M1 (28 steps
  passed, 1 skipped), E1M2 (28, 1), E1M3 (27, 2), Freedoom 2's MAP01 (27, 2) and MAP02 (28, 1), and
  with `-modern -look98` on E1M1 (28, 1). None failed; the skips are steps a map has nothing for (no
  teleporter, for one).
* **'98 LIT through the menu**: `DoomUE.Game.Doom98LitMenu` steps Options > Renderer to '98 LIT
  with the menu's own code, checks the modern renderer is running with the detail, every zombieman
  as a model and the '98 front end, and steps on round to CLASSIC. `-autotest -autolit` does the
  same before its picture, which is how the lit mode was looked at as the menu sets it up.
* **Looked at**: E1M1, E1M2, E1M3, E2M1, E3M1 and E3M2 of Freedoom, and Freedoom 2's MAP01, in '98;
  E1M1 in '98 LIT.

On E1M1 the detail is now 285 baseboards, 194 cornices, 42 struts, 29 door frames, 223 step
nosings, 6 holographic panels, 2 signs and 30 railings in 10,690 triangles.

The owner looked at the result on 2026-11-28 and accepted it as the look asked for.

## M14: the sky, the face, the bestiary

* **Unreal Engine's sky.** In '98's look the sky surfaces draw a sky made from the engine's own
  sky content instead of the WAD's picture: a gradient from horizon to zenith with
  `/Engine/EngineSky/T_Sky_Clouds_M` (the cloud texture `BP_Sky_Sphere` pans) laid on a plane
  overhead in two drifting layers, and `T_Sky_Stars` at night (`Sky98` in `BuildSky`). The WAD
  sky's number sets the mood (`Sky98Mood`): the first sky a blue day, the second a dusk, the third
  and later a red night with stars. Doom's sky surfaces still draw it, so the sky still hides what
  Doom's maps count on it hiding. Nothing is the WAD's any more in '98.
* **The face.** `make_art.py` no longer stacks boxes: the marine's head is one sphere pushed into a
  skull, a jaw, brow ridges, eye sockets, a nose and cheeks (`sculpt_head`), smooth-shaded, with
  eyeballs, irises that turn where he looks, lids, brows, lips that part over teeth, a hairline,
  ears, skin that lets a little light through, and wet blood. The same 42 faces, in the same
  order.
* **Every monster a model.** `make_models.py` has three generators and a table (`BESTIARY`): a
  humanoid on the zombieman's skeleton with its own proportions, hide and gear (the shotgun and
  chaingun soldiers and the SS; the imp, baron, hell knight, arch-vile and revenant; the demon,
  mancubus and cyberdemon), a floater that is a body and a jaw (cacodemon, pain elemental, lost
  soul), and a walker that is a body on four two-bone legs (arachnotron, spider mastermind). Each
  has Idle, Walk, Attack, Pain and Death, a baked texture, and its own shape: what a thing is in
  the game decides the kind, not another game's art. A spectre is the demon's model drawn dark.
  Commander Keen and the boss brain stay sprites. `-- --only Imp,Demon` rebuilds just those.

## M15: a live face, blood as an effect, corpses that burn away

* **The corner face is a head, not a picture.** `make_art.py` exports the sculpted head as
  `FaceRig.fbx` (`make_face_rig`): its parts bound to nine bones (root, head, jaw, two eyes, two
  lids, two brows). For the rig the sculpt is more of a face (`sculpt_head(real=True)`): a jaw that
  is square across the front, hollower cheeks, deeper sockets, lips that are part of the skin and
  cut along the mouth so the jaw's drop opens them (`live_head`), and vertex colours painted by
  where a vertex is: shaded sockets, blood in the cheeks, a day's beard, lips.
  `ADoom98FaceRig` (`Doom98FaceRig.h`) holds it as a poseable mesh far under the map, seen only by
  its own orthographic scene capture, and the status bar draws the capture's render target.
  Doom's face lump still decides what the face does (`PoseFor`: the three looks, turning to the
  side the damage came from, ouch, the grin, rampage, god mode, dead), but as a pose the head moves
  to, with breath, a wandering eye and a blink in between. All of it is counted in Doom's tics, so
  a stopped clock gives the same picture every time (the screenshot test still compares the HUD).
  The directions the bones turn about come from where the bones are, not from how the importer
  turned the mesh.
* **Blood is an effect.** Nothing is modelled on the head for it. `M_Doom98Face` draws it over the
  skin (vertex alpha 1; eyes, teeth, hair and armour have 0) in the head's own space before the
  bones move it (`PreSkinnedPosition`): six small gashes, each with the damage at which it arrives,
  a thin line that runs down from each the longer it has bled, and spatter that is thick by a cut
  and a stray speck elsewhere. The rig's `Blood` (0 at full health to 1 at 20 or less) rises
  quickly and falls slowly, so a medikit cleans him up over a few seconds. The same material
  shades the head (no lights where it is kept): a lamp beside the camera, a little light through
  the skin at the shadow's edge, the readout's green on its outline, gold in god mode.
* **MetaHumans** were asked about. They are Epic's licensed characters, downloaded per account
  through Quixel Bridge or Fab, a few gigabytes each, and not something a public repository may
  carry (the same rule as Lyra's content). The rig above is the project's own stand-in; a MetaHuman
  head could replace the mesh in `ADoom98FaceRig` on the owner's machine, kept out of git.
* **Darker monsters.** `make_models.py` bakes the bestiary's textures with `grim=True`: less
  colour, darker, deep creases, a mottled hide, so a monster is mostly a shape in the dark with
  eyes (which glow by their vertex alpha, whatever the texture says). The shapes stay this
  project's own.
* **Corpses burn away.** In '98 a monster's body lies for 2.5 seconds, then embers come up through
  it, it goes dark, sinks into the floor and is gone (`UDoom98MonsterModel`: `CorpseLieSeconds`,
  `CorpseBurnSeconds`). Only the picture goes: the monster is still Doom's corpse, so an arch-vile
  can raise it (the model comes back), a save holds it, and what it dropped stays. Corpses in a
  loaded game are gone already. Monsters drawn as sprites keep their corpses.
* Switches: `-autoface=<lump>[,<health>]` shows that face whatever the game says, `-atlasface`
  draws the atlas of stills instead of the rig, `-autokill=<seconds>` kills every monster that long
  before an `-autotest` picture. `make_art.py -- --rig-only [--preview]` exports the rig alone
  (and renders `Saved/facerig.png`); `-run=DoomContent -models98 -only98=FaceRig` imports it alone.

## M16: things as models

The last of Doom's sprites a player looks at all the time were what lies about the maps. In '98
the common ones are meshes now (`UDoom98ThingModel`, `Doom98ThingModel.h`):

* **What**: the barrel; stimpack, medikit, health and armour bonuses, both armours, soulsphere,
  megasphere, berserk; every kind of ammunition and its box, the backpack; the six keys; the seven
  weapons as pickups; the floor lamp, both tech lamps and the tech column. 36 models, from one
  table (`PROPS` in `make_models.py`) of small builders (`prop_barrel`, `prop_gun(barrels=2)`,
  `prop_card(colour, glow)`...). `-- --props` builds them alone, `-- --props --only Barrel,Clip`
  just those.
* **How**: each is a one-bone model with one still action, so it goes through the same export,
  baked texture and import as a monster, and uses the same material (`M_Doom98Skin`): lit by the
  light sheet where it stands (looked up every twelfth frame), its glowing faces (a vial, a card's
  stripe, a lamp's head) shining regardless. `HeightFor` gives each model its height in map units;
  the mesh is scaled to it, so the models are all built about a metre tall.
* **Pickups turn and bob**, by Doom's tics: a stopped clock holds them, and each starts its turn
  by where it is on the map, so a row of them doesn't turn in step.
* **Doom's thing is untouched.** A taken pickup's actor is destroyed and its model with it; a
  burst barrel gets its sprite back for the explosion. Things without a model (gore, torches,
  trees, the hanging bodies) keep their sprites, as do all of them outside '98 and with `-nomodels`.

## M17: combat feel

Doom tells a player little about a fight: a red screen when hurt, a pain frame on some hits. '98
adds feedback (`Doom98Feel.h`), all of it the picture only, for the local player. Doom's damage,
rates, aim and timing are untouched, and the scripted play-through's `feel` step checks that a hit
still takes exactly what Doom takes.

* **Hit marker**: four strokes off the crosshair's corners when the player's attack hurts a monster,
  larger and red when it kills. `ADoomMonster::TakeDamage` counts it on the shooter
  (`FDoomPlayerView::HitCount`, `KillCount`, replicated to the owner like the rest of the view).
* **A shot's punch**: the field of view opens by a little at the muzzle flash and settles in 0.16
  seconds, by the weapon (`FovPunchFor`: 0.8 degrees for the pistol, 3.5 for the super shotgun, 4
  for the BFG, none for fists and the saw). The eye doesn't move, so aim and hit-scans are the same.
* **Where it came from**: a red arc on the side of the view the damage came from (ahead at the top,
  behind at the bottom; `FDoomPlayerView::DamageRel`), fading over 30 tics; Doom's whole-screen
  red is drawn at half strength under it. Damage with no source (a floor) draws no arc.
* **Nearly dead**: under 25 health the edges of the view beat red, quicker the less is left.
* **Monsters flash** for an eighth of a second when hurt (`UDoom98MonsterModel`).

Off outside '98's look, with `bDoom98Feel` off (`UDoomSettings`) and with `-nofeel`. While nothing
is happening nothing is drawn and the field of view is the setting's own, so the screenshot tests
see no difference.

## M18: every weapon in the hand, and '98 in the modern renderer

* **Seven more view models**: the fist, the chainsaw, the super shotgun, the chaingun, the rocket
  launcher, the plasma gun and the BFG, so all nine weapons are models in '98. The pistol and the
  shotgun stay hand-built; the rest come from `VIEWS` in `make_models.py`: `view_gun` (a receiver,
  barrels, a part that moves, a flame or a ball of light at the muzzle, one or two hands) with a
  Fire as long as the weapon's shot (the chaingun's barrels turn, the double barrel breaks open and
  shuts), and `view_fist` and `view_saw`. `-- --views` builds them alone.
  `UDoom98ViewModel::ModelFor` names each sprite's model; a weapon whose assets are missing is
  Doom's own picture. A held trigger starts a short Fire again when it has played out; the fist and
  the saw, which have no flash, play while Doom's attack frames show.
* **'98 in the modern renderer.** `-modern -look98` (Options > Renderer > '98 LIT) draws the same
  built surfaces, detail pieces, models and front end over the modern pipeline: the map as
  static-mesh tiles (18 on E1M1, 15 on E1M3, 13 on MAP01, from the log), lit by Lumen from the
  sector lights. The scripted play-through passes in it.

  ![Modern as it was, and '98 LIT on E1M1, E1M3 and MAP01](screenshot-98-lit-maps.png)

  On the development machine's GTX 950 (2 GB) the modern renderer is short of video memory, so
  these pictures are darker than they should be: see below.
* **The "Video memory has been exhausted" message** on that machine is not '98's doing. Measured
  with `nvidia-smi` on 28 November 2026: about 1.2 GB of the card's 2 GB is in use by other
  programs before the game starts; classic then takes about 210 MB, '98 about 120 to 180 MB (with
  or without its models), and modern about 720 MB, which doesn't fit. A machine with nothing else
  on its GPU, or a larger card, doesn't show it.

## M19: the last of the things, and surfaces that are not clean

* **Thirty more props** (`PROPS.update` in `make_models.py`): the six torches, the candle and the
  candelabra, the burning barrel, the evil eye and the floating skull; pillars, plain and with a
  heart or a skull; two trees and a stalagmite; a body, a skull and three skulls on poles, a pile of
  skulls; a hanging body, remains and a pool of blood; invulnerability, invisibility, the radiation
  suit, the computer map and the light goggles. `UDoom98ThingModel::ModelFor` now maps 95 things
  to 66 models: several things share one (sixteen hanging bodies, ten kinds of remains, three
  pools), what lies flat is sized by its width, and what hangs is hung with its top at the
  ceiling. Every decoration and pickup in the game's table has a model; on E1M1 the test counts
  180 things showing theirs.
* **The finish.** The comparison below found the surfaces the furthest from the reference: flat
  colour with drawn seams where the reference is painted. `Surface98HLSL` now paints into every
  built panel (roles 1 to 7), from the place in the map so that it stays put: grime in broad
  patches and a fine grain; on walls each panel darker toward its foot, with thin streaks run down
  from the seam above; on floors scuffs and stains; paint chipped back to bright metal along a
  panel's edges. It fades with distance like the rest of the panel's detail. `Finish98` in the
  shader is how much (0 is the clean panels of before). The string is split in two for MSVC, which
  takes no literal over 16 KB.

  ![The start of E1M1 with the finish](screenshot-e1m1-98-finish.png)

## M20: the maps as Unreal levels, and what flies

* **Every map is a level.** Until now only E1M1 had been converted; the rest were read from the
  WAD each time. `-run=DoomContent -importmap=all` then `-rebaketiles=all` made all 36 of
  Freedoom 1's maps into `/Game/Doom/Maps/L_<MAP>.umap`: a level with the map actor, a marker for
  every thing (406 to 1,187 a map in episode 4) and the static geometry baked into static-mesh
  tiles beside it (`<MAP>_Tiles`, Nanite on SM6; 28 to 51 tiles a map in episode 4), 55 MB in all.
  Each opens in the editor like any level (move things, edit sectors and lines, draw new rooms:
  [EditingMaps.md](EditingMaps.md)) and plays with Play or
  `UnrealEditor DoomUE.uproject /Game/Doom/Maps/L_E2M2 -game`. '98's detail, light sheet, models
  and front end apply to a level as to a WAD map (`-r98`), and `-modern -look98` puts it under
  Lumen: the log then says the static chunk is drawn by the level's saved tiles.

  ![Converted levels: L_E1M2, L_E2M2 in '98 and in '98 LIT, L_E4M1](screenshot-98-levels.png)

  Freedoom 2's maps are not converted yet (the same two commands with its IWAD set).
* **Projectiles are models** while they fly (`UDoom98ShotModel`, `Doom98ShotModel.h`): fireballs
  in three colours, two plasmas, the BFG's ball, the rocket and the revenant's missile, eight
  models for nine projectiles, turned to where they are going. The burst is still Doom's sprite.

## M21: light that falls off into corners, bursts, the second IWAD

* **Contact shade.** The comparison's second gap was the light: flat to the wall's foot. The bake
  now works out how open each texel of the sheet is (the share of the texels about it that are in
  the map, taken twice over five by five) and turns both lights down where that is low, to 0.62
  hard into a corner (`ContactShade` in `Doom98Light.cpp`). Floors darken toward walls, corners
  are the darkest, and a wall, which samples just in front of itself, takes it too. It moved the
  '98 picture of E1M1 by 15.8%.
* **Bursts.** A projectile that lands swaps its model for a burst (`BurstFire`, `BurstBlue`,
  `BurstGreen`, `BurstPurple`) that swells in 0.08 seconds and shrinks in 0.26, larger for what
  does splash damage and for the BFG, in place of Doom's burst frames. Since M23 a barrel ends the
  same way (`UDoom98ThingModel`: `BurstFire` three times its height across, 0.4 seconds).
  ![The chainsaw; barrels before, bursting and after](screenshot-98-saw-barrels.png)
* **Freedoom 2's 32 maps are levels too** (`-importmap=all -iwad=<freedoom2.wad>`, then
  `-rebaketiles=all` with the same `-iwad`): 68 levels in `Content/Doom/Maps`, 99 MB. A level only
  names its map, so one of Freedoom 2's is played with that IWAD set
  (`/Game/Doom/Maps/L_MAP02 -game -iwad=...`), like the map itself.

## M22: a face and hands worth looking at

* **The head is a loft now**, not a pushed sphere (`h2_build`, `h2_mesh` in `make_art.py`): the
  skull's half-width, its depth forward and its depth back are curves over its height, each ring
  of points takes a squarer or rounder section from them, and the face is raised and sunk on
  that: a brow ridge, sockets, cheekbones and the hollows under them, a nose with a bridge, a tip
  and wings, lips about a line the mouth opens along, a chin and a jaw with corners. 72 rings of
  96 points. The hair is the same skin lifted and coloured, so the hairline fades as cropped hair
  does, flat on top; brows, lips, a day's beard, the sockets' shade and the blood in the cheeks
  are painted by where a point is. The brows are part of the skin and weighted to the brow bones,
  so they move with it; the mouth is a second row of points on its own ring, weighted to the jaw.
  Eyes have a dark rim to the iris and a light in them, the ears a rim and a hollow, the neck is
  thick and the shoulders slope. After the reference's marine in kind (a square jaw, a heavy brow,
  cropped fair hair), as this project's own head: nothing is traced or copied from the picture.
  ![The live face, M22](screenshot-98-faces-2.png)
* **The owner's decision (29 November 2026): the generated head stays; no MetaHuman.**
  It is not one, and generated geometry will not be: no pores, no real hair, no
  blend shapes. It is the ceiling of what the art script can make. A MetaHuman's head could take
  this one's place in `ADoom98FaceRig` on the owner's machine (its own download from Epic, kept out
  of git), with its bones or curves mapped to the nine this rig drives.
* **Hands have fingers.** `hand()` in `make_models.py` builds a palm, four fingers of three joints
  wrapped round the grip with knuckles and nails, a thumb over the top, a wrist and a forearm that
  thickens to its muscle. `rbox()` is a box with its edges rounded off and smooth shading: the
  pistol's frame, grip and slide, the shotgun's receiver and stock and the generated weapons'
  receivers, grips, stocks and fore-ends use it, and the generated weapons gained sights, a trigger
  with its guard, a block the barrels leave from and a collar at each muzzle.
  `-- --hands` rebuilds all nine.
  ![Weapons in the hand, M22](screenshot-98-weapons-2.png)

## M24: the two guns a player holds most, and steel

Asked which piece to polish next, the owner chose the weapons and hands (29 November 2026), and
decided that **the maps' layouts stay as they are**: the conversion to levels with the generated
detail, light and the Lumen option is the modernisation; no map is to be redesigned by hand.

* **The shotgun** (`shotgun_mesh`): one rounded receiver with a rail of nine small vents along
  its top in place of six slabs, the ejection port with its bolt and handle, pins and a side
  plate, a block the barrel and the tube leave from; a longer barrel with a ventilated rib and a
  bead, the magazine tube with its cap and band; a trigger in a guard that is a loop; a butt pad;
  a pump with eight finger grooves, a steel collar at each end and the bar that works the action.
* **The pistol** (`pistol_mesh`): a railed frame, grip panels with ribs, the magazine's plate, a
  tang over the hand, a trigger in its guard, the slide stop, magazine catch and safety on the
  side the player sees; a slide with seven grooves, the port cut in it with the barrel showing
  through, and sights with their dots.
* **Steel shines.** `M_Doom98Skin` gives what has no colour of its own (steel, not skin or cloth)
  a highlight from the lamp and a glint along its edge; skin and cloth take a trace of the
  first. It is in the material every model uses, so monsters' guns and the props have it too.
* `make_models.py -- --two` rebuilds just these two.
* **The other five guns have what makes each itself** (M25; `extras=` on `view_gun`): the super
  shotgun a rib between its barrels, a band at their end, wood under them, two hammers and the
  lever that breaks it; the chaingun bands round its barrels, the housing they turn in, a
  carrying handle and an ammunition box with a belt into the gun; the rocket launcher a flared
  mouth with a warning band, a vent at the back, a slotted shield and a sight that folds up; the
  plasma gun coils alight round its barrel, fins and a cell under it; the BFG a mouth of widening
  rings, the widest alight, a charge cell on each side, vents and a handle.
  ![Chaingun, rocket launcher, plasma gun, BFG, super shotgun](screenshot-98-weapons-3.png)

| The shotgun | The pistol |
|---|---|
| ![The shotgun](screenshot-98-shotgun-3.png) | ![The pistol](screenshot-98-pistol-3.png) |

## M26: the fist, the saw, and Unreal's hands

* **The fist** (`fist`, `view_fist`): two of them, the right one forward and the left held up as
  a guard on the `mover` bone, each with cloth wound round the palm and the wrist and a steel bar
  with four studs over the knuckles. The guard breathes out of step with the right and tucks in
  as the right goes.
* **The chainsaw** (`view_saw`): a rounded engine with a dark cover, fins, the starter with its
  vents and the cord's handle, a fuel cap, an exhaust and a clutch cover with two nuts; a blade
  with a round nose, a groove and the chain round all of it, teeth round the nose too; a handle
  wrapped over the engine with a guard ahead of it and a loop behind with the trigger. It sits low
  and to the right, so the blade runs out past the engine into view.
* **Unreal's own hands** hold the weapons where the project has them. They are Epic's XR mannequin
  hands from the engine's templates (`SKM_MannyXR_right` and `_left`): properly modelled hands on
  the mannequin's skeleton. `Tools\copy_unreal_hands.bat` copies them from the engine into
  `Content/XRMannequins`, which is git-ignored: **they are Epic's content and are never committed**
  (the rule for Lyra's). Without them, with `-ownhands`, with `bDoom98UnrealHands` off and in the
  automation tests (so that the approved pictures are the same on every machine) the art script's
  hands are drawn as before.
  * `hand()` in `make_models.py` marks what is hand (palm, fingers, thumb, a fist's winding) for
    its own material slot (`Hands98`), which the game hides when Unreal's hand is there, and adds
    four bones per hand, each with a speck: the wrist (`hand_r`), a point up the forearm (`arm_r`),
    the middle of the grip (`grip_r`) and a point along what is held (`axis_r`: up a pistol's
    grip, along a pump, across the saw's handle). The forearm and the wristband stay the model's.
  * `UDoom98ViewModel::BuildHands` puts a poseable mesh on each `hand_*` bone. Nothing about how
    Epic's mesh is turned is assumed: the hand's own directions (out along it, across the
    knuckles, off the palm; the thumb's end says which side the palm is) come from where its
    bones are, as does the point a closed hand holds. The hand is turned to carry on from the
    forearm across what is held, tipped back at the wrist (32 degrees) whichever way leaves the
    wrist nearest the model's, and moved so that what it holds is the grip. Then every finger
    joint is turned about the knuckles' line toward the palm (58, 78 and 46 degrees) and the
    thumb's joints whichever way brings its end nearer the grip. One flat skin colour through
    `M_Doom98Skin`, lit like the weapon.
  * `-handwrist=`, `-handdepth=`, `-handpast=`, `-handcurl=` and `-handsize=` change the fit for
    looking; `LogDoomRender Verbose` prints each hand's directions.
  ![Unreal's hands on the nine weapons](screenshot-98-unreal-hands.png)

## M27: a hand in view on every gun, cloth on Unreal's fists

M26 left two things open, both found by looking at the game.

* **The chaingun and the BFG showed no hand**, of either kind: both hands were under the gun (the
  grip and a fore-end below the barrels), and from the eye a body that wide covers them. A hand on
  the carrying handle on top was tried first and dropped: the handle is near the eye's own height,
  and the forearm reaching it crossed the middle of the view. Each now has an upright, ribbed grip
  out on its left, on an arm off the body (`side_grip=` on `view_gun`), which the left hand holds
  low in the view. The fore-end is not built on a gun with a side grip.
* **Unreal's fists were bare**: the cloth and the knuckle bar are modelled round the art script's
  hand and hidden with it. The cloth is now drawn on Unreal's hand by `M_Doom98Skin` (`WrapOn`,
  `WrapAt`, `WrapAlong`, `WrapTo`): from the wrist to a finger's width short of the knuckles,
  measured in the hand's own space before its bones move it, each turn's edge a little darker.
  `BuildHands(Mesh, bWrapped)` turns it on for the fists only. The steel bar over the knuckles is
  still only on the art script's hand.

![The chaingun's and the BFG's side grips, the wrapped fists](screenshot-98-side-grips.png)

The wrapping is off by default, so every other user of the material (monsters, weapons, things)
draws as before; the '98 screenshot test, which uses the art script's hands, checks that.

## M28: a more realistic head; weapons and monsters dark, wet and lit hard

The owner's ask: "make the head more realistic, improve the weapons and enemies look (close to
doom3 bfg look)". That look is taken as a direction (dark surfaces, wet highlights, hard light,
flesh with masses under it), as Arvy's concept is; no creature or weapon of that game is copied,
and the designs stay this project's own.

**The head** (`h2_build`, `make_face_rig` in `make_art.py`):

* the eyes were a doll's, small and round. The ball is wider and its socket too, so that the
  opening is about a fifth of the face across; the upper lid is a wide shell tipped down at the
  outside with a dark line of lashes under it, the lower lid is nearer the skin's colour, and
  there is an inner corner. The iris is larger and sits a little outward (straight on, it read
  as a squint);
* the brows were a painted bar: they now start thick by the nose, arch over the eye and thin to
  nothing at the temple;
* the lips are fuller, the upper one with its bow, with the fold under the lower one;
* the skin is not one colour: tired under the eyes, the upper lid's fold, mottling at two sizes,
  the folds from nose to mouth shaded, three lines across the forehead;
* `M_Doom98Face` adds a soft highlight to skin (oil) and a hard one to what is not skin (eyes,
  teeth).

![The head](screenshot-98-head-3.png)

**The monsters** (`make_models.py`): while a monster is built (`ORGANIC`), `finish()` rounds
every box and prism of flesh: grown a little about its middle (rounding takes volume, and takes
the ends of a limb first, which opened the joints), a box cut once so that it becomes a cushion
and not a ball, then one or two levels of subdivision. What is made (the colours in `MADE`:
steel, wood, straps), what is on the `gun` bone, horns, claws and teeth (`cone`) and anything
small stay as they were. Hips and a waist join the legs and the chest; a bare hide (no vest) has
a chest, rows on the belly, shoulder blades, the knobs of the spine, a brow and cheekbones, and
the big muscle of each limb. A humanoid is about 7,000 triangles (the first try, rounding the
balls too, was 30,000).

![Six of the monsters](screenshot-98-bestiary-2.png)

**The finish** (`M_Doom98Skin`, parameters off by default so that things and shots draw as before):

| Parameter | What it does | Monsters | Weapons |
|---|---|---|---|
| `Bump`, `BumpScale` | the surface roughened by a pattern in the model's own space, at two sizes, faded out where a lump is under a pixel or two | 0.5, 0.3 | 0.1, 7 |
| `Gloss` | a small hard highlight on a broad soft one, shadows near black, a cold edge of light | 0.6 | 0.55 |
| `Lift` | how much of its own colour shows (the baked hide is dark) | 1.8 | 1 |

The first values (`Bump` 1 and 0.35) sparkled on a monster across a room and made the guns look
like tread plate: roughness wants to be nearly invisible. A weapon's baked texture
(`bake_skin`, names starting `View`) turns its metal dark and a little blue, worn paler in
streaks; what has a colour of its own (skin, wood, paint, lights) is left alone.

![A former human and the shotgun](screenshot-98-m28-game.png)

Not done: the monsters' animation is as it was, the hide's detail is a pattern and not a
sculpt, and only the former human has been looked at in the game (the others in Blender).

## M29: a research lab's colours

The owner's ask: "use the Half Life / Portal look and feel (and colors)". Taken as a palette and a
mood, a clean research facility, not as content: no logo, sign, texture or character of either
game is used.

| What | Was | Now |
|---|---|---|
| The readout (HUD numbers, bracket, weapon row), the face's outline | green | a hazard suit's amber (0.9, 0.4, 0.02) |
| Walls (role 0), their ribbed kind (6) | blue-grey steel | pale concrete and panel grey |
| Floors (5) | dark | grey; ceilings lighter grey |
| Wood (2) | brown | charcoal |
| Crates and padding (4) | brown | off-white padded panels |
| Railings, floor stripes | safety yellow | warning orange |
| Consoles' screens | green and blue | orange and blue |
| The front end's type | cream | pale grey (the menu's blood stays red) |

All of it is in `Surface98HLSL` (`DoomContentMaterials.cpp`) and the two palettes at the top of
the HUD and front-end drawing in `Doom98FrontEnd.cpp`; the colour names there (`Green`, `Red`)
are the roles they had, kept so that the code reads as before.

![The lab palette](screenshot-98-lab.png)

Not done: lighting is as it was (the facility's bright, even light would want the light sheet
retuned), the sky is Doom's, and the monsters keep M28's finish.

## M30: the monsters in natural shapes

The owner asked why the monsters had become rounded (M28), chose blocky, then asked for shapes
closer to normal. The default (`SHAPE` in `make_models.py`) is now `natural`: a limb of flesh is a
cylinder of 12 sides with its ends bevelled round, a block of flesh has its edges bevelled
(about a quarter of its least size, three segments); the masses under a bare hide are not added
and nothing is subdivided. What is made (`MADE` colours, the `gun` bone, `cone`) keeps its edges.
A humanoid is 4,000 to 5,800 triangles.

| Switch | Shapes |
|---|---|
| (none) | natural: round limbs, softened blocks |
| `--blocky` | boxes and prisms, as before M28 |
| `--rounded` | M28's: blocks subdivided into cushions, the masses under a bare hide |

The finish from M28 (`Bump`, `Gloss`, `Lift` in `M_Doom98Skin`) is kept: it is a material, not
a shape.

![The monsters in natural shapes](screenshot-98-bestiary-3.png)

## Against the reference, as a whole

Arvy's four pictures (the post linked at the top; none of the art is copied here) were looked at
again on 28 November 2026 beside this project's own screenshots. Piece by piece:

| In the reference | Here | How close |
|---|---|---|
| Tan padded wall panels with rivets, grey steel panels, dark girder struts | the same kinds, built by a texture's role | the vocabulary matches; since M19 ours carry grime, streaks and chipped edges too, drawn by rule where the reference's are painted by hand |
| Hazard-striped lintels over doors, an amber sign over a doorway ("nuclear plant") | door frames with hazard lintels, eight amber signs | matches; our sign set is small and generic |
| A blue holographic panel in the air | holo panels with frames, typed lines and bars | matches |
| Floors of worn plates with a yellow line, steps with a nosing | plates, a painted line, step nosings | the pieces match; ours have no wear |
| Soft, directional light with dark corners and glow from fixtures | a baked light sheet with coloured fixture light | since M21 the bake shades the foot of every wall and the corners; still no cast shadows from things or soft bounce |
| A green ribbed pump shotgun in a well-modelled bare hand and forearm | a green ribbed shotgun in a blocky hand; all nine weapons modelled | close in kind since M24: a green shotgun with vents, a ribbed steel barrel and a grooved pump in a hand with fingers; the reference's is still the finer model |
| A painted, photo-like portrait of the marine with a cut on his cheek | a live rigged head, blood drawn on by damage | ours moves and bleeds; since M22 it is a lofted head with the same kind of features, still plainly a game model beside a painted portrait |
| Green HUD type with small icons, a bracket round the portrait, an ammo gauge, a "new message" line | the same layout in a monospaced engine font, no icons | close; no icons, no message frame |
| A red corporate-grunge menu with a screaming face | a printed-looking menu made from FIREBLU with a one-ink marine | the same idea, a simpler picture |
| Monsters, pickups, effects | models for monsters and things | the reference shows none to compare |

So the direction is the reference's and every element it shows has its counterpart, but the
finish is not: the largest gaps are the painted detail in the surfaces (wear, grime, shading
inside a panel), the light's depth, and the quality of the hand, the weapons and the face. Those
are the next work, in that order.

## The maps, measured

What '98 does to a map, counted on 28 November 2026 (`-warp=<map> -r98`, the log's `'98 detail`
and `'98 light` lines; `python Tools/Art98/role_coverage.py <wad>` for the surfaces):

| Map | Built detail pieces | Triangles added | Light sheet | Lights baked |
|---|---|---|---|---|
| E1M1 | 285 baseboards, 194 cornices, 42 struts, 29 door frames, 223 step nosings, 6 holo panels, 2 signs, 30 railings | 10,690 | 252 x 217 | 1,764 |
| E1M3 | 523 baseboards, 262 cornices, 39 struts, 39 door frames, 200 nosings, 7 signs, 44 railings | 14,716 | 255 x 218 | 1,169 |
| E2M2 | 115 baseboards, 48 cornices, 2 struts, 14 door frames, 114 nosings, 7 holo panels, 4 signs, 19 railings | 4,778 | 121 x 146 | 884 |
| E3M1 | 20 baseboards, 2 struts, 2 door frames, 117 nosings, 1 holo panel, 134 railings | 15,708 | 313 x 225 | 637 |
| MAP01 | 180 baseboards, 65 cornices, 7 struts, 12 door frames, 157 nosings, 2 signs, 95 railings | 13,416 | 156 x 217 | 838 |
| MAP12 | 1,187 baseboards, 456 cornices, 47 struts, 119 door frames, 639 nosings, 11 holo panels, 3 signs, 254 railings | 51,428 | 485 x 289 | 1,092 |

Surfaces: in both Freedoom WADs every flat and 99% of wall uses are drawn as built panels by
role; the walls left are the sky's own names (`SKY1` 66 uses in Freedoom 1; `SKY1` 109, `SKY2` 3
and `SKY4` 2 in Freedoom 2), and the sky itself is the engine's in '98. Nothing is made by hand
per map: the same pass runs on any WAD's maps, and `-look98` / '98 LIT puts the same surfaces
under Lumen in the modern renderer.

| The same place on E1M1: classic, and '98 |
|---|
| ![Classic and '98](screenshot-e1m1-classic-vs-98.png) |

## What stays and what changes

Doom's rules stay: the 35 Hz simulation, the maps as Doom data, the monsters, weapons and specials,
saves, multiplayer, and every WAD that DoomUE plays. What changes is how a map looks and how the
game presents itself, as a third renderer next to **Classic** and **Modern**:

| | Classic | Modern | **'98** |
|---|---|---|---|
| Geometry | Doom's walls and flats | the same, baked to Nanite tiles | Doom's walls plus generated detail: trims, frames, pillars, bevels |
| Textures | the WAD's, palette-exact | the WAD's, lit | built panels by a texture's role; the WAD's own for the rest, bilinear |
| Light | sector light, colormaps | Lumen GI from sector light | a baked light sheet: smoothed sector light, coloured fixture lights with shadows, overbright |
| Weapons | psprites | psprites | rigged view models with animations for all nine |
| Monsters | sprites | sprites | skeletal models with animations for all seventeen kinds; their corpses burn away |
| Things | sprites | sprites | models for every pickup and decoration (95 things, 66 models) |
| Combat feedback | a red screen | the same | hit and kill markers, a punch per shot, a damage arc, a low-health pulse, a hurt flash |
| Maps | read from the WAD | the same, or an imported level with Nanite tiles | all 36 of the IWAD's maps as Unreal levels with baked tiles, playable in '98 and '98 LIT |
| Front end | the WAD's `M_*` graphics | the same | a corporate-grunge menu, and a status bar with a live, rigged portrait |

## The pieces

### 1. Geometry detailing (the remodel)

The concept's main move is making Doom's flat walls into built places: door frames with struts,
steps with edges, wall bases and tops, pillars at corners, hazard stripes at drops. In DoomUE terms:

The first pass is done in M2 (`Doom98Detail.h`, `Doom98::GenerateDetail`): it reads the map's
lines and sectors and generates trim boxes, drawn with the WAD's own textures through the classic
world material, so Doom's sector light (flickers included) lights them and '98's bilinear sampling
applies.

| Piece | Where | Size (map units) |
|---|---|---|
| Baseboard | one-sided walls at least 32 long and 48 high, by the wall texture's role | 8 high, 2 deep |
| Cornice | the same walls with the Tech role, 96 or higher, under a real ceiling (not sky) | 6 high, 2 deep |
| Pilaster | Tech walls 192 or longer: one every 128 or so, floor to ceiling | 8 wide, 3 deep |
| Door frame | both faces of a door (a movable sector shut in the WAD): two jambs and a hazard-striped lintel at the height the door opens to | jambs 6 wide, lintel 10 high, 3 deep |
| Step nosing | the edge of a step 4 to 24 high between floors that don't move | 2 high, 2 deep |

* **Texture roles** (`Doom98::RoleOf`) decide what a wall gets, from its texture's name: Tech
  (`STARTAN`, `BROWN`, `TEKWALL`, `GRAY`...), Metal, Masonry, Wood, or None (computers, switches,
  doors, rock, flesh and every name the table doesn't know, so a PWAD's own textures are left
  alone). Each role lists trim textures by vanilla name (`METAL`, `SUPPORT2`, `DOORSTOP`,
  `SHAWN2`...); the first one the loaded WADs have is used, and a piece with none is skipped. The
  table is code for now, like M3's table of lights; both belong in the game data asset.
* **One mesh that never collides**: `ADoomLevel::SetDetail98` builds it the first time '98 is shown
  and hides it in classic. The game plays on Doom's walls alone: trims are at most 3 units deep, and
  a player can stand with a shoulder inside one.
* **Nothing on what moves**: the pass uses the floors and ceilings the WAD starts with, skips walls
  of movable sectors and lines with a special (switches stay clear), and frames a door on its
  neighbours' side, so no piece ever needs rebuilding.
* Generated, not hand-placed, and the same every time for a map.

On Freedoom's E1M1 this gives 84 baseboards, 52 cornices, 3 pilasters, 29 door frames and 223 step
nosings in 3,916 triangles; on Freedoom 2's MAP01, 47, 33, 3, 12 and 157 in 2,468.

Still to do here: corner pillars, hazard stripes at drops, signage, kit meshes richer than boxes,
and baking the detail into tiles with the rest of the static chunk.

### 2. Light

Done in M3 (`Doom98Light.h`, `Doom98::BakeLight`), not with GPU Lightmass as first planned: '98 is
a state of the classic pipeline, whose surfaces are unlit materials on dynamic meshes, so the light
is baked by the game itself and sampled by those materials.

* **One light sheet per map.** Doom has no room over room, so the lightmap is a single top-down
  texture over the map, a texel every 16 map units (the spacing of 1998's luxels; coarser for maps
  wider than 1024 texels), sampled bilinear. E1M1's is 252 x 217.
* **The base light** (the sheet's alpha) is Doom's sector light, spread about three texels across
  sector borders but never through a wall or a door shut in the WAD: bright rooms spill light out
  of their doorways, and the hard edges between sectors become gradients.
* **Coloured light from fixtures** (the sheet's RGB), with shadows from the map's walls by line of
  sight: things (floor and techno lamps, candles, torches in their colours, burning barrels), wall
  textures (`LITE*`, `COMP*`, `FIRE*`, the falls) as a row of lights in front of the wall, and
  flats (`NUKAGE`, `LAVA`, `FWATER`, `BLOOD`, the light flats `CEIL1_2`, `TLITE6_*`...) as a lattice
  of lights over the sector. `Doom98::ThingLight` and `Doom98::PictureLight` are the tables, by
  vanilla's numbers and names; a PWAD's own textures give no light.
* **Overbright**: the fixtures' light is added on top of Doom's, so a texture near a lamp goes
  past its own colours, as Quake II's 2x lightmaps did. No Lumen, no exposure.
* **Doom's light still runs.** The materials (`Light98HLSL` in `DoomContentMaterials.cpp`) take the
  sheet's base light, add what the sector's light has changed by since the map began (the sector
  light texture's G channel holds the WAD's value), then apply Doom's fake contrast and light
  diminishing, without their 16 light levels and 32 colormap rows in '98, so the gradients don't
  band. Flickers, strobes, glows and light switches work as before.
* **Things and moving sectors** sample the same sheet at each pixel's map position: a monster
  walking past a lamp or out of the nukage takes its colour. The weapon on the HUD is tinted by
  the sheet under the player's feet, id Tech 2's way.
* A wall samples half a texel in front of itself, so it takes its room's light and not the
  next room's.

The bake takes 15 ms on E1M1 (1,724 lights: 7 lamps, 113 on walls, 1,604 on flats, most of them the
nukage and the water) and happens the first time '98 is shown. `-nolightmap` plays '98 with Doom's
sector light alone, to compare; `-dumplight98` saves the sheet as `Saved/Screenshots/light98_<map>.png`.

What it doesn't do: heights (a lamp in a pit lights the ledge above it, and light crosses any
two-sided line that was open in the WAD, however high the step), light through a door once it
opens, dynamic lights from projectiles and explosions, and the detail's own shadows.

### 3. The 1998 look

Done in M1. `-r98`, or the third choice of Options > Renderer (`UDoomWorld::SetDoom98`,
`UDoomSettings::bDoom98Renderer`):

* **Bilinear textures.** The WAD's textures are created with nearest filtering and a texture's
  filter can't change while it lives, so the classic world, sky and sprite materials blend the four
  texels by hand (`Bilinear98` in `DoomContentMaterials.cpp`, on when the `Bilinear` global is 1), at
  the mip the nearest sampler would pick. The blend is weighted by alpha: masked textures and
  sprites get soft edges without the dark fringe 1998's hardware gave them.
* **Smooth colours**: the palette-exact path is off (`IsPaletteExact`), so light falls off without
  the COLORMAP's bands.
* **640x480**: `ClassicPixelRows` is 480 in '98 (`-pixels=` still overrides), scaled up with sharp
  pixels like Options > Pixels.
* **16-bit colour**: `M_Doom98Post`, a post-process material after the tonemapper, rounds the
  picture to 5-6-5 bits with a 4x4 ordered dither. It runs at the rendering resolution, so the
  dither's grain is the 640x480 picture's.

'98 is a state of the classic pipeline, not a third material set: classic and '98 switch without
rebuilding the map. No bloom, no motion blur, no anti-aliasing, as in classic. The weapon and the HUD
are drawn by the canvas from the WAD's pixels and stay sharp until M4 and M5 replace them.

### 4. Weapons and monsters

* **View models as rigged meshes**, the pistol and the shotgun (M7, `Doom98ViewModel.h`), replacing
  M4's boxes built in code, which stay only as the fallback when the assets are missing.
  * **Made, rigged and animated in Blender** by `Tools/Art98/make_models.py`, like the zombieman:
    `ViewPistol` (368 triangles) and `ViewShotgun` (712), each modelled around the eye (the camera
    is the origin) with the hands that hold it, a `gun` bone, a `slide` or `pump` bone and a
    `flash` bone, and two actions: Idle (a slow drift) and Fire. The pistol's Fire is the kick and
    the slide; the shotgun's is the shot, then the gun rolling over as the left hand pumps it. The
    muzzle flash is part of the mesh: its bone is scaled to nothing except on the shot's frames,
    and its faces carry a vertex alpha of 0, which `M_Doom98Skin` draws full bright.
  * **Doom's weapon code is untouched.** `UDoom98ViewModel` plays Idle, and plays Fire from its
    start each time Doom's muzzle flash comes up (`FDoomPlayerView::FlashFrame`), so the animation
    starts on the tic the shot is fired; the animations are no longer than Doom's firing cycles
    (19 tics for the pistol, 37 for the shotgun), so holding the trigger restarts them in step.
    Raising, lowering and the bob still move the whole model from Doom's numbers.
  * `-autofire=<seconds>` holds the trigger from that long before an `-autotest` picture.
* **The code-built models of M4** (the fallback). In '98 the weapon
  is a mesh in the 3D view, attached to the player's camera, and the HUD leaves its psprite out.
  * **Made in code**: `UDoom98ViewModel` builds each gun from boxes and prisms (the pistol 180
    triangles, the shotgun 232, hands and muzzle flash included) with flat-shaded vertex colours.
    No imported meshes and no skins yet.
  * **Doom's weapon code is untouched.** The model is posed each frame from what the HUD would
    have drawn (`FDoomPlayerView`: the weapon's sprite and frame, its raise height, the bob, the
    flash): each frame letter has a pose (kick, pitch, roll, how far the slide or pump is back),
    and the model eases between them, so the pistol's recoil and the shotgun's pump take the same
    tics as the psprite's. Fire rates are the same (`rate_Pistol`, `rate_Shotgun` pass in '98).
  * **Three parts**: the gun with the hand that holds it, the part that slides (the pistol's slide;
    the shotgun's pump with the left hand on it), and a muzzle flash shown while Doom's flash
    frame is up, full bright.
  * **Lit by the light sheet** under the player's feet, with the gun flash's extra light, through
    `M_Doom98Model` (vertex colour times a light vector; the invulnerability greys).
  * It stays inside the player's radius, so it never reaches into a wall the player touches, and
    it never collides. Only its owner sees it.
  * The other weapons, and the weapon of a player with partial invisibility, stay psprites.
    `-nomodels` plays '98 with the psprites, to compare.
* **Monsters as skeletal models**, the zombieman first, done in M6 (`Doom98MonsterModel.h`).
  * **Made, rigged and animated in Blender**, by script: `Tools/Art98/make_models.py` builds the
    former human (636 triangles, vertex colours), a skeleton of 13 bones (root, pelvis, spine,
    head, two-bone arms and legs, the rifle) and five actions keyed in code: Idle, Walk, Attack,
    Pain and Death. It writes `Art/Doom98/Models/Zombieman.fbx`; `-- --preview <folder>` renders a
    few poses to look at. `-run=DoomContent -models98` imports every FBX there through Interchange
    into `/Game/Doom/Models/<Name>`: a skeletal mesh, its skeleton, a physics asset and an
    animation sequence per action. It empties the model's folder first: importing over existing
    assets re-imports the mesh alone and leaves animations that no longer fit.

    ```
    "C:\Program Files\Blender Foundation\Blender 5.1\blender.exe" --background --python Tools/Art98/make_models.py
    UnrealEditor-Cmd DoomUE.uproject -run=DoomContent -models98
    ```
  * **Doom's monster code is untouched.** `UDoom98MonsterModel`, a skeletal mesh component, is
    attached to each monster whose kind has a model. Each frame it reads the monster's state and
    plays the matching sequence: Idle; Walk while chasing; Attack for a melee or missile attack;
    Pain; Death while dying, held on its last pose for a corpse; Death backwards for an
    arch-vile's resurrection. The monster's sprite is hidden while the model shows.
  * It stands on the capsule's bottom, scaled to Doom's height for the thing, and turns with the
    actor (Doom's angle). `M_Doom98Skin` shades the vertex colours by the surface's facing, so the
    shading moves with the limbs, and by the light sheet where the monster stands.
  * Sprites stay for every other monster, outside '98, with `-nomodels`, on network clients (a
    client isn't told a monster's state), and when the model assets are missing.
  * Not there yet: blending between animations (they switch), an animation blueprint, the walk's
    speed matched to the ground covered (feet slide), hit reactions by direction, ragdolls from the
    physics asset, gibs, and the other monsters.

### 5. The front end

Done in M5 (`Doom98FrontEnd.h`). In '98 the menu and the status bar change with the renderer.

* **The art is made with Blender**, by script: `Tools/Art98/make_art.py` models a low-poly marine's
  head from primitives, renders it once for each of the 42 faces Doom's status bar shows (five
  health brackets of looking ahead, right and left, turned right and left, ouch, grin, rampage; god
  mode; dead) and packs them into `Art/Doom98/faces98.png`, 144 x 174 a face, six times Doom's. It
  also renders him three-quarters on and turns that into a one-ink halftone, `hero98.png`.
  `-run=DoomContent -art98` imports both as textures. Nothing is imported from anywhere else.

  ```
  "C:\Program Files\Blender Foundation\Blender 5.1\blender.exe" --background --python Tools/Art98/make_art.py
  UnrealEditor-Cmd DoomUE.uproject -run=DoomContent -art98
  ```
* **The menu** (`FDoomScreenPainter::DrawMenu98`): a printed-looking backdrop made at run time from
  the loaded WAD's own `FIREBLU1` texture and palette (a red ink through a 45-degree dot screen, a
  cream ink out of register on a coarser one, rules, a barcode, a register mark, scratches), the
  marine's halftone on the first page, and every entry typed in the engine's monospaced font
  (`DroidSansMono`) instead of the WAD's `M_*` graphics. The chosen row is a cream label with a red
  tab. `FDoomMenu` is still the menu: the same pages and rows in the same places, so the keys, the
  mouse and the CommonUI screen work as before. The help pages stay the WAD's pictures.
* **The status bar** (`Doom98::DrawStatusBar`): a dark strip in the classic bar's place with typed
  ammo, health and armour, the keys as coloured blocks, the arms, every ammo count, and the
  portrait in a frame that stands a little above the strip (the player's colour in a network
  game). The face shown is the one Doom's rules pick (`ADoomHUD::FaceName`); `Doom98::FaceCell`
  finds its picture.
* **Doom's own menu and status bar stay**: in classic and modern always, in '98 with `-classicui`
  or `bDoom98FrontEnd` off in the settings, and whenever the art assets are missing.

Still Doom's in '98: the title picture, the intermission, the finale, the automap, the messages
and the Read This! pages.

### 6. Grounded places

Half-Life and System Shock 2's grounding comes from places that read as real: signs naming areas
("reactor control", "waste processing"), consistent industrial detail, light that comes from
fixtures. Signage can be generated from the map's sector names where a WAD has them (UDMF comments,
UMAPINFO) or set per map in a data asset; the rest follows from texture roles.

## Milestones

1. **M0, the repository**: DoomUE forked as `unreal-doom-98`, this document, the roadmap.
2. **M1, the '98 renderer switch** (done): a third renderer in Options and `-r98`, bilinear WAD
   textures, smooth colours, 640x480, the 16-bit dither. `DoomUE.Render.E1M1Doom98` compares E1M1.
3. **M2, texture roles and the detailing pass** (done): baseboards, cornices, pilasters, door
   frames and step nosings from the map's lines and sectors, on Freedoom's E1M1 and MAP01. Not yet
   looked at on a commercial IWAD.
4. **M3, baked light** (done): a light sheet per map with smoothed sector light, coloured lights
   from lamps, light textures and liquids with shadows, overbright, the same sheet for things.
5. **M4, view models** (done for the pistol and the shotgun): meshes made in code, posed by
   Doom's weapon frames.
6. **M5, the front end** (done): the grunge menu and the portrait HUD, the portrait rendered with
   Blender.
7. **M6, monsters as skeletal models** (done for the zombieman): rigged and animated in Blender,
   driven by the monster's state.
8. **M7, the weapons as rigged models** (done for the pistol and the shotgun): view models with
   Idle and Fire animations from Blender, started by Doom's own shots.
9. **M8, the modern look** (done): built panel surfaces by texture role, no retro limits by
   default, the overlay HUD, green weapons in bare hands.
10. **M9, the rest of the modern look** (done): signs, holographic panels, struts, railings, baked
    textures on the models, the panels lit under the modern renderer, the role table checked
    against every map.
11. **M10** (done): '98's whole look in the lit mode, door, crate and rock surfaces, FXAA, the
    scripted play-through in '98.
12. **M11** (done): liquids, consoles and light panels as built surfaces; '98 LIT in the menu.
13. **M12** (done): hell's and the outdoors' surfaces, the '98 LIT menu test, the play-through on
    five maps and in the lit mode.
14. **M13** (done): switches, key frames, exit signs, teleporter pads, fire and faces built; only
    the sky is the WAD's.
15. **M14** (done, the owner's three asks): Unreal Engine's sky instead of the WAD's; a face
    sculpted as one smooth head; models for the rest of the monsters.
16. **M15** (done, the owner's asks): the corner face as a live, rigged head with blood drawn on as
    an effect; darker monsters; corpses that burn away.
17. **M16** (done): models for the things: pickups, the barrel, lamps (36 of them).
18. **M17** (done, the owner's ask: combat feel): hit markers, a shot's punch, the damage arc,
    the low-health pulse, monsters that flash when hurt.
19. **M18** (done): the other seven weapons in the hand; the '98 look in the modern renderer shown
    on three maps; the video-memory warning traced.
20. **M19** (done): the rest of the things as models (95 things, 66 models), and a worn finish
    painted into the built surfaces.
21. **M20** (done): every map of the IWAD converted to an Unreal level with baked tiles;
    projectiles as models.
22. **M21** (done): contact shade in the light bake, bursts as models, Freedoom 2's maps as levels
    (68 levels in all).
23. **M22** (done, the owner's ask): the face rebuilt as a lofted head after the reference's
    marine; hands with fingers and machined bodies for the weapons.
24. **M23** (done): the barrel's explosion as a burst (no sprite is left in '98 but the gibs of a
    crushed corpse and Commander Keen); the chainsaw moved out of the view's middle.
25. **M24** (done, the owner's choice of what to polish next): the shotgun and the pistol rebuilt
    part by part; steel that shines. The owner also decided the maps' layouts stay as Doom's.
26. **M26** (done, the owner's asks): the fist and the chainsaw rebuilt; Unreal's own hands on
    every weapon.
27. **M27** (done): side grips that bring a hand into view on the chaingun and the BFG; cloth
    drawn on Unreal's fists.
28. **M28** (done, the owner's ask): a more realistic head; monsters rounded into flesh; a dark,
    wet, hard-lit finish for monsters and weapons.
29. **M29** (done, the owner's ask): a research lab's colours: an amber readout, pale concrete,
    charcoal, white panels, warning orange.
30. **M30** (done, the owner's choice): the monsters in natural shapes (`--blocky`, `--rounded` keep the others).
31. **Next, in the new direction**: the other monsters and weapons; animation blueprints and
   blending; lit materials and real lights where the classic pipeline's unlit ones hold the models
   back.

## Keeping up with DoomUE

This repository shares DoomUE's history. Fixes to the port itself go to
[mariuz/unreal-doom](https://github.com/mariuz/unreal-doom) and come here by merge:

```
git remote add upstream https://github.com/mariuz/unreal-doom.git
git fetch upstream
git merge upstream/main
```

Keep the '98 work in its own files (a `Doom98` prefix, its own render mode) so those merges stay
clean.
