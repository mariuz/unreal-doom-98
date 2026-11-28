#include "Doom98Feel.h"
#include "DoomWorld.h"
#include "DoomHUD.h"
#include "DoomPlayer.h"
#include "DoomInfo.h"
#include "DoomSettings.h"
#include "DoomUE.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"

namespace Doom98FeelImpl
{
	/** What one player's feedback has seen and is showing. */
	struct FFeelState
	{
		bool bStarted = false;
		uint8 SeenHits = 0, SeenKills = 0;
		uint16 SeenFlash = 0;
		int32 SeenDamage = 0;
		int32 HitTic = -1000, KillTic = -1000, DamageTic = -1000, LastTic = 0;
		float DamageRel = 0.f;
		bool bDamageFrom = false;
		double PunchAt = -1000.0;
		float PunchSize = 0.f;
		Doom98::FFeelShown Shown;
	};

	TMap<TWeakObjectPtr<const ADoomPlayer>, FFeelState>& FeelStates()
	{
		static TMap<TWeakObjectPtr<const ADoomPlayer>, FFeelState> Map;
		return Map;
	}

	/** Seconds a shot's punch takes to settle. */
	constexpr double PunchSeconds = 0.16;
}

bool Doom98::FeelOn(const UDoomWorld* World)
{
	static const bool bNoFeel = FParse::Param(FCommandLine::Get(), TEXT("nofeel"));
	return World && World->IsLook98() && !bNoFeel && GetDefault<UDoomSettings>()->bDoom98Feel;
}

float Doom98::FovPunchFor(int32 Weapon)
{
	switch ((EDoomWeapon)Weapon)
	{
	case EDoomWeapon::Pistol: return 0.8f;
	case EDoomWeapon::Shotgun: return 2.2f;
	case EDoomWeapon::SuperShotgun: return 3.5f;
	case EDoomWeapon::Chaingun: return 0.6f;
	case EDoomWeapon::Rocket: return 2.5f;
	case EDoomWeapon::Plasma: return 0.5f;
	case EDoomWeapon::BFG: return 4.f;
	default: return 0.f; // fists and the saw don't kick
	}
}

Doom98::FFeelShown Doom98::FeelShown(const ADoomPlayer& Player)
{
	const Doom98FeelImpl::FFeelState* State = Doom98FeelImpl::FeelStates().Find(&Player);
	return State ? State->Shown : FFeelShown();
}

void Doom98::DrawFeel(ADoomHUD& HUD, ADoomPlayer& Player, UDoomWorld& World, float ClipX, float ClipY)
{
	using namespace Doom98FeelImpl;
	if (!FeelOn(&World))
	{
		if (FFeelState* Old = FeelStates().Find(&Player))
		{
			Player.SetFovPunch98(0.f); // switched off mid-shot: the view goes back
			FeelStates().Remove(&Player);
		}
		return;
	}
	if (FeelStates().Num() > 8)
	{
		for (auto It = FeelStates().CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid())
			{
				It.RemoveCurrent();
			}
		}
	}
	FFeelState& State = FeelStates().FindOrAdd(&Player);
	const FDoomPlayerView& View = Player.GetView();
	const int32 Tic = World.GetTic();
	const double Now = World.GetWorld() ? World.GetWorld()->GetTimeSeconds() : 0.0;
	if (!State.bStarted || Tic < State.LastTic)
	{
		// the first frame, or a new level: nothing has happened yet
		State = FFeelState();
		State.bStarted = true;
		State.SeenHits = View.HitCount;
		State.SeenKills = View.KillCount;
		State.SeenFlash = View.FlashFrame;
		State.SeenDamage = View.DamageCount;
	}
	State.LastTic = Tic;
	if (View.KillCount != State.SeenKills)
	{
		State.KillTic = Tic;
	}
	else if (View.HitCount != State.SeenHits)
	{
		State.HitTic = Tic;
	}
	State.SeenHits = View.HitCount;
	State.SeenKills = View.KillCount;
	if (View.FlashFrame != 0 && State.SeenFlash == 0)
	{
		State.PunchAt = Now;
		State.PunchSize = FovPunchFor((int32)Player.Inv().Ready);
	}
	State.SeenFlash = View.FlashFrame;
	if (View.DamageCount > State.SeenDamage)
	{
		State.DamageTic = Tic;
		State.DamageRel = View.DamageRel;
		State.bDamageFrom = View.bDamageFrom;
	}
	State.SeenDamage = View.DamageCount;

	// the shot's punch: the view opens at once and settles
	const double Since = Now - State.PunchAt;
	const float Punch = Since >= 0.0 && Since < PunchSeconds ? State.PunchSize * FMath::Square(1.f - (float)(Since / PunchSeconds)) : 0.f;
	Player.SetFovPunch98(Punch);
	State.Shown = FFeelShown();
	State.Shown.FovPunch = Punch;

	const float CX = ClipX * 0.5f, CY = ClipY * 0.5f, Unit = ClipY / 200.f;
	// the marker: four strokes off the crosshair's corners, opening as they fade
	const int32 SinceKill = Tic - State.KillTic, SinceHit = Tic - State.HitTic;
	const bool bKill = SinceKill >= 0 && SinceKill < KillMarkerTics;
	if (bKill || (SinceHit >= 0 && SinceHit < HitMarkerTics))
	{
		const float Age = bKill ? SinceKill / (float)KillMarkerTics : SinceHit / (float)HitMarkerTics;
		const float Inner = (bKill ? 4.f : 3.f) * Unit * (1.f + 0.8f * Age), Outer = Inner + (bKill ? 5.f : 3.f) * Unit;
		const FLinearColor Colour = bKill ? FLinearColor(1.f, 0.12f, 0.05f, 1.f - Age * Age) : FLinearColor(1.f, 1.f, 0.9f, 0.9f * (1.f - Age));
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			const float DX = (Corner & 1) ? 0.7071f : -0.7071f, DY = (Corner & 2) ? 0.7071f : -0.7071f;
			HUD.DrawLine(CX + DX * Inner, CY + DY * Inner, CX + DX * Outer, CY + DY * Outer, Colour, FMath::Max((bKill ? 1.1f : 0.8f) * Unit, 1.f));
		}
		State.Shown.bKillMarker = bKill;
		State.Shown.bHitMarker = !bKill;
	}
	// where it came from: an arc of red on that side of the view (ahead is the top, behind the bottom)
	const int32 SinceDamage = Tic - State.DamageTic;
	if (SinceDamage >= 0 && SinceDamage < DamageArcTics && State.bDamageFrom && !Player.IsDead())
	{
		const float Fade = 1.f - SinceDamage / (float)DamageArcTics;
		const float Radius = 62.f * Unit, Half = 20.f;
		const int32 Steps = 10;
		FVector2f Last = FVector2f::ZeroVector;
		for (int32 i = 0; i <= Steps; ++i)
		{
			const float Angle = FMath::DegreesToRadians(State.DamageRel - Half + 2.f * Half * i / Steps);
			const FVector2f Point(CX + FMath::Sin(Angle) * Radius, CY - FMath::Cos(Angle) * Radius);
			if (i > 0)
			{
				// thickest in its middle
				const float Mid = 1.f - FMath::Abs((i - 0.5f) / Steps * 2.f - 1.f);
				HUD.DrawLine(Last.X, Last.Y, Point.X, Point.Y, FLinearColor(0.95f, 0.05f, 0.03f, 0.85f * Fade), FMath::Max((1.f + 3.5f * Mid) * Unit, 1.f));
			}
			Last = Point;
		}
		State.Shown.bDamageArc = true;
	}
	// nearly dead: the edges of the view beat red, quicker the less is left
	const int32 Health = Player.Inv().Health;
	if (Health > 0 && Health < LowHealth)
	{
		const float Beat = 0.5f + 0.5f * FMath::Sin(Tic * (0.2f + 0.2f * (1.f - Health / (float)LowHealth)));
		const float Depth = 26.f * Unit;
		const int32 Layers = 8;
		for (int32 i = 0; i < Layers; ++i)
		{
			const float Inset = Depth * (i + 1) / Layers;
			const FLinearColor Edge(0.7f, 0.f, 0.f, (0.035f + 0.03f * Beat) * (1.f - i / (float)Layers));
			HUD.DrawRect(Edge, 0, 0, ClipX, Inset);
			HUD.DrawRect(Edge, 0, ClipY - Inset, ClipX, Inset);
			HUD.DrawRect(Edge, 0, Inset, Inset, ClipY - 2.f * Inset);
			HUD.DrawRect(Edge, ClipX - Inset, Inset, Inset, ClipY - 2.f * Inset);
		}
		State.Shown.bLowHealth = true;
	}
}
