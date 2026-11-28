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

## What stays and what changes

Doom's rules stay: the 35 Hz simulation, the maps as Doom data, the monsters, weapons and specials,
saves, multiplayer, and every WAD that DoomUE plays. What changes is how a map looks and how the
game presents itself, as a third renderer next to **Classic** and **Modern**:

| | Classic | Modern | **'98** |
|---|---|---|---|
| Geometry | Doom's walls and flats | the same, baked to Nanite tiles | Doom's walls plus generated detail: trims, frames, pillars, bevels |
| Textures | the WAD's, palette-exact | the WAD's, lit | role textures at 128-256 px, bilinear, a 16-bit colour look |
| Light | sector light, colormaps | Lumen GI from sector light | a baked light sheet: smoothed sector light, coloured fixture lights with shadows, overbright |
| Weapons | psprites | psprites | low-poly 3D view models (pistol and shotgun so far) |
| Monsters | sprites | sprites | sprites first, low-poly meshes later |
| Front end | the WAD's `M_*` graphics | the same | a corporate-grunge menu and HUD |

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
| Door frame | both faces of a door (a movable sector shut in the WAD): two jambs and a lintel at the height the door opens to | 6 wide, 3 deep |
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

* **View models**, the pistol and the shotgun, done in M4 (`Doom98ViewModel.h`). In '98 the weapon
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
* **Monsters** start as Doom's sprites, filtered bilinear to sit in the new light. Low-poly
  monsters with vertex animation are the later step, one at a time, keyed by thing type.

### 5. The front end

* A **corporate-grunge menu**: a CommonUI screen (the menu already runs on `UDoomMenuScreen`) with
  a halftone, overprinted backdrop generated from the WAD's own palette and textures, a typewriter
  font, and the menu entries as text rather than `M_*` patches. Original art only.
* A **HUD** in the same style, with a high-resolution face portrait made for this project (the face
  states stay Doom's: health, damage direction, grin, ouch).
* The classic menu and status bar stay available.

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
6. **M5, the front end**: the grunge menu and the portrait HUD.
7. **M6, low-poly monsters**: the zombieman and imp first.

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
