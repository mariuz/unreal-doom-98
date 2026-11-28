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
| Light | sector light, colormaps | Lumen GI from sector light | baked lightmaps, coloured lights, overbright 2x |
| Weapons | psprites | psprites | low-poly 3D view models |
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
  table is code for now; it moves to the game data asset when M3 adds lights to the roles.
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

* **Baked lightmaps** for the static chunk (GPU Lightmass on the baked tiles), at low resolution
  with point or bilinear sampling, for the chunky 1998 shading.
* **Coloured light** from texture roles (computer screens blue, lava and hell red, lamps warm) and
  from sector light for the base level; flickering sectors keep working through the light texture.
* **Overbright** (Quake II's 2x lightmap scale) and a fixed exposure, no Lumen and no eye
  adaptation.
* Moving sectors and things lit by a light grid sample, like id Tech 2's light lookup under the
  player's feet.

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

* **View models**: low-poly meshes (a few hundred triangles, 256 px skins) for the pistol, shotgun,
  chaingun and the rest, animated by the weapon states Doom already runs (`ADoomPlayer` psprite
  frames drive the animation), with the gun flash light kept.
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
4. **M3, baked light**: lightmaps on the baked tiles, coloured role lights, overbright, light grid
   for things.
5. **M4, view models**: the pistol and shotgun first.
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
