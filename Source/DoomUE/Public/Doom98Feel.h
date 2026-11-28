// '98's combat feedback (docs/Doom98.md): what tells a player that a shot landed or where a hit came
// from. All of it is the picture only, drawn for the local player: Doom's damage, rates, aim and
// timing are not touched, so the scripted play-through measures the same game.
//
//  * a hit marker round the crosshair when the player's attack hurts a monster, a larger red one
//    when it kills (FDoomPlayerView::HitCount / KillCount, counted where the monster is hurt);
//  * a punch of the field of view on each shot, by the weapon;
//  * a red arc on the side the damage came from (FDoomPlayerView::DamageRel), with Doom's
//    whole-screen red turned down;
//  * a red pulse at the screen's edges under 25 health;
//  * monsters' models flash when hurt (UDoom98MonsterModel).
// Off outside '98's look, with UDoomSettings::bDoom98Feel off and with -nofeel. Nothing is drawn
// and the field of view is the setting's own while nothing is happening, so the screenshot tests
// see no difference.
#pragma once

#include "CoreMinimal.h"

class UDoomWorld;
class ADoomHUD;
class ADoomPlayer;

namespace Doom98
{
	/** Whether '98's combat feedback is on now. */
	DOOMUE_API bool FeelOn(const UDoomWorld* World);

	/** How many degrees a shot from a weapon widens the view by (EDoomWeapon as an index). */
	DOOMUE_API float FovPunchFor(int32 Weapon);

	/** Each frame, from the HUD, for the local player: notes what has happened since the last frame,
	 *  sets the view's punch and draws the marker, the arc and the pulse. */
	DOOMUE_API void DrawFeel(ADoomHUD& HUD, ADoomPlayer& Player, UDoomWorld& World, float ClipX, float ClipY);

	/** What the feedback is showing, for tests. */
	struct FFeelShown
	{
		bool bHitMarker = false, bKillMarker = false, bDamageArc = false, bLowHealth = false;
		float FovPunch = 0.f;
	};
	DOOMUE_API FFeelShown FeelShown(const ADoomPlayer& Player);

	constexpr int32 HitMarkerTics = 6, KillMarkerTics = 12, DamageArcTics = 30, LowHealth = 25;
}
