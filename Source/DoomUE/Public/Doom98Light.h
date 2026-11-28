// The '98 renderer's baked light (docs/Doom98.md): one light sheet per map.
//
// Doom's maps have no room over room, so the lightmap is a single top-down sheet over the map, a
// texel every 16 map units, the way 1998's engines spaced their luxels. Each texel holds
//  * A: the base light, Doom's sector light smoothed across sector borders but not through walls,
//       so light spills out of bright rooms through their doorways;
//  * RGB: the coloured light of the map's fixtures (lamps, torches, light panels, computer screens,
//       nukage, lava), with shadows from the map's walls. It is added on top, up to overbright.
// The classic materials sample the sheet at a pixel's map position when '98 is on; things sample it
// where they stand (id Tech 2's light under the feet). A sector's light specials still work: the
// materials add what the sector's light has changed by since the map began.
#pragma once

#include "CoreMinimal.h"

class FDoomMap;

namespace Doom98
{
	struct FLightmap
	{
		int32 Width = 0, Height = 0;
		/** The map position of texel (0, 0)'s corner, and a texel's size in map units. */
		FVector2f Origin = FVector2f::ZeroVector;
		float Texel = 16.f;
		/** RGB: the fixtures' light (1 = as bright as full sector light). A: the base light, 0..1. */
		TArray<FLinearColor> Pixels;

		bool IsValid() const { return Width > 0 && Height > 0 && Pixels.Num() == Width * Height; }
		/** The texel at a map position (the nearest one; the edge's outside the sheet). */
		DOOMUE_API FLinearColor At(const FVector2f& MapPos) const;
	};

	struct FLightStats
	{
		int32 ThingLights = 0, WallLights = 0, FlatLights = 0;
		int32 Total() const { return ThingLights + WallLights + FlatLights; }
	};

	/** The sheet's size for a map: 16 units a texel, coarser for maps wider than 1024 texels. */
	DOOMUE_API void LightmapLayout(const FDoomMap& Map, FLightmap& Out);

	/** The light a thing gives off, by its editor number (lamps, candles, torches, burning barrels). */
	DOOMUE_API bool ThingLight(int32 EditorNumber, FLinearColor& OutColor, float& OutRadius);

	/** The light a wall texture or flat gives off, by its name in the WAD (vanilla's names). */
	DOOMUE_API bool PictureLight(FName Name, bool bFlat, FLinearColor& OutColor, float& OutRadius);

	/**
	 * Bakes the map's light into Out (laid out by LightmapLayout). Heights holds each sector's floor
	 * (X) and ceiling (Y) as the WAD has them: a door shut there stops the light. Sector light is the
	 * WAD's (OriginalLight), so a bake in mid-game gives the same sheet. Any thread.
	 */
	DOOMUE_API FLightStats BakeLight(const FDoomMap& Map, const TArray<FVector2f>& Heights, FLightmap& Out);
}
