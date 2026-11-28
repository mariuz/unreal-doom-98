// The '98 front end (docs/Doom98.md): in the '98 renderer the menu and the status bar change too.
//
//  * The menu is "corporate grunge": a printed-looking backdrop made at run time from the WAD's own
//    FIREBLU texture and palette (halftone dots, a second ink printed out of register, rules, a
//    barcode), the marine as a one-ink halftone, and the entries typed in a monospaced font instead
//    of the WAD's M_* graphics. FDoomMenu is still the menu: same pages, rows and places, so the
//    mouse and the keys work as before (FDoomScreenPainter::DrawMenu98).
//  * The status bar is a dark strip with typed numbers and a portrait of the marine, rendered with
//    Blender from a low-poly head made for this project (Tools/Art98/make_art.py), one picture per
//    face Doom's status bar shows.
// Classic and modern keep Doom's own menu and status bar; so does '98 with -classicui or with
// UDoomSettings::bDoom98FrontEnd off, and when the art assets are missing.
#pragma once

#include "CoreMinimal.h"

class UDoomWorld;
class ADoomHUD;
class ADoomPlayer;
class UTexture2D;

namespace Doom98
{
	/** Whether the '98 menu and status bar are drawn now. */
	DOOMUE_API bool FrontEndOn(const UDoomWorld* World);

	/** The atlas cell (Tools/Art98/make_art.py's order) for one of the status bar's face lumps:
	 *  STFST<bracket><look>, STFTR/STFTL<bracket>0, STFOUCH/STFEVL/STFKILL<bracket>, STFGOD0, STFDEAD0. */
	DOOMUE_API int32 FaceCell(const FString& FaceLump);
	constexpr int32 FaceColumns = 7, FaceRows = 6, NumFaces = 42;

	/** The menu's backdrop for a world's WADs, made on first use (UDoomWorld keeps it). */
	DOOMUE_API UTexture2D* Backdrop(UDoomWorld& World);

	/** Where Doom's 320x200 frame sits on the canvas. */
	struct FHudFrame
	{
		float OX = 0, OY = 0, SX = 1, SY = 1;
		/** The canvas' width: the strip runs across all of it. */
		float ClipX = 0;
	};
	/** The '98 status bar, in the classic bar's place (rows 168 to 200; the portrait stands a little above). */
	DOOMUE_API void DrawStatusBar(ADoomHUD& HUD, const FHudFrame& Frame, ADoomPlayer& Player, UDoomWorld& World, const FString& FaceLump);
}
