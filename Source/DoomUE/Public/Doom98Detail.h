// The '98 renderer's detailing pass (docs/Doom98.md): Doom's flat walls made into built places.
//
// From the map's lines and sectors it generates trim geometry, drawn with the WAD's own textures
// through the classic world material (so Doom's sector light still lights it):
//  * baseboards and cornices along one-sided walls, pilasters breaking up long ones;
//  * frames (two jambs and a lintel) around door openings;
//  * nosings on the edges of steps.
// What a wall gets depends on its texture's role (RoleOf). The pieces never collide and never move:
// they are built from the map as the WAD has it and stay off sectors that move, so the game plays
// exactly as before.
#pragma once

#include "CoreMinimal.h"
#include "DoomLevel.h"

class FDoomMap;
class FDoomGraphics;

/** What a wall texture is made of, as far as the detailing pass cares. */
enum class EDoom98Role : uint8
{
	None,     // leave the wall alone: computers, switches, doors, rock, flesh, anything unknown
	Tech,     // base panels: baseboard, cornice, pilasters
	Metal,    // baseboard
	Masonry,  // brick and stone: a plinth
	Wood,     // baseboard
};

namespace Doom98
{
	struct FDetailStats
	{
		int32 Baseboards = 0, Cornices = 0, Pilasters = 0, DoorFrames = 0, StepNosings = 0;
		/** M9: holographic panels at computer walls, signs over doors, railings along drops. */
		int32 Holos = 0, Signs = 0, Railings = 0;
		int32 Total() const { return Baseboards + Cornices + Pilasters + DoorFrames + StepNosings + Holos + Signs + Railings; }
	};

	/** The role of a wall texture, by its name in the WAD (vanilla's names; Freedoom shares them). */
	DOOMUE_API EDoom98Role RoleOf(FName WallTexture);

	/**
	 * How '98 draws a surface (the classic world material's Role98): 0 with the WAD's own picture
	 * (switches, doors, computers, lights, liquids, sky, anything unknown), 1 to 4 the wall roles as
	 * built panels (EDoom98Role's numbers), 5 a plain floor or ceiling as plates, 6 a door as ribbed
	 * steel, 7 rock, 8 a liquid (and fire), 9 a console of screens, 10 a light panel, 11 a switch (a
	 * lamp green while it waits, red once thrown), 12 a key-coloured door frame, 13 an exit sign,
	 * 14 a teleporter pad. Since M13 only the sky is 0: a name no table knows is a tech wall or a
	 * plated floor.
	 */
	DOOMUE_API int32 SurfaceRoleOf(FName Texture, bool bFlat);
	/** The colour of a liquid (role 8) or of a light panel's light (role 10); white for the rest. */
	DOOMUE_API FLinearColor SurfaceTintOf(FName Texture, bool bFlat);

	/** The detail's own sections, beside the level's "W:<texture>" ones: signs (M_Doom98Sign, one row
	 *  of the sign atlas a quad) and holographic panels (M_Doom98Holo). */
	inline const TCHAR* const SignKey = TEXT("G:SIGN");
	inline const TCHAR* const HoloKey = TEXT("H:HOLO");
	/** Rows in the sign atlas (Tools/Art98/make_art.py's SIGNS). */
	constexpr int32 NumSigns = 8;

	/**
	 * Generates the map's detail into Out, keyed like the level's wall sections ("W:<texture>").
	 * Heights holds each sector's floor (X) and ceiling (Y) as the WAD has them; Movable the sectors
	 * that can move. Game thread only: it asks Gfx for the trim textures.
	 */
	DOOMUE_API FDetailStats GenerateDetail(const FDoomMap& Map, FDoomGraphics& Gfx, const TSet<int32>& Movable, const TArray<FVector2f>& Heights,
		TMap<FName, ADoomLevel::FSectionData>& Out);
}
