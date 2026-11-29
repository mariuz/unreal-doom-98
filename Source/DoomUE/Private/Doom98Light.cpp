#include "Doom98Light.h"
#include "DoomUE.h"
#include "DoomMap.h"

namespace Doom98LightImpl
{
	constexpr float BaseTexel = 16.f;
	constexpr int32 MaxSide = 1024;
	constexpr int32 Margin = 2;            // texels of border around the map
	constexpr float WallLightStep = 32.f;  // a light every so often along a glowing wall
	constexpr float WallLightOut = 12.f;   // and this far in front of it
	constexpr float RowLightScale = 0.4f;  // lights in a row or a lattice overlap: each gives this much
	constexpr int32 FlatStride = 2;        // glowing flats: a light every second texel
	constexpr int32 SmoothPasses = 4;      // the base light's spread, in texels
	constexpr float ContactShade = 0.62f;  // how much light is left hard into a corner
	constexpr int32 NoSector = -1;

	struct FPictureRule
	{
		const TCHAR* Prefix;
		FLinearColor Color;
		float Radius;
		float Strength = 1.f;
		bool bWholeName = false; // FLAT2 is a light, FLAT20 a floor
	};

	// Longest prefix first where two could match.
	const FPictureRule WallRules[] = {
		{ TEXT("LITEBLU"), FLinearColor(0.25f, 0.45f, 1.0f), 176.f },
		{ TEXT("LITERED"), FLinearColor(1.0f, 0.2f, 0.15f), 176.f },
		{ TEXT("LITE"), FLinearColor(1.0f, 0.92f, 0.75f), 192.f },
		{ TEXT("TEKLITE"), FLinearColor(0.9f, 0.95f, 1.0f), 192.f },
		{ TEXT("AQLITE"), FLinearColor(0.9f, 0.95f, 1.0f), 176.f }, // Freedoom's own
		{ TEXT("COMP"), FLinearColor(0.3f, 0.6f, 0.9f), 128.f, 0.6f },
		{ TEXT("FIREBLU"), FLinearColor(0.9f, 0.2f, 0.35f), 160.f },
		{ TEXT("FIRE"), FLinearColor(1.0f, 0.45f, 0.1f), 176.f },
		{ TEXT("SFALL"), FLinearColor(0.25f, 0.8f, 0.2f), 112.f, 0.5f },
		{ TEXT("BFALL"), FLinearColor(0.7f, 0.1f, 0.08f), 96.f, 0.4f },
	};
	const FPictureRule FlatRules[] = {
		{ TEXT("NUKAGE"), FLinearColor(0.25f, 0.85f, 0.2f), 128.f, 0.45f },
		{ TEXT("LAVA"), FLinearColor(1.0f, 0.35f, 0.08f), 144.f, 0.6f },
		{ TEXT("FWATER"), FLinearColor(0.15f, 0.3f, 0.7f), 96.f, 0.2f },
		{ TEXT("BLOOD"), FLinearColor(0.6f, 0.08f, 0.06f), 96.f, 0.25f },
		{ TEXT("CEIL1_2"), FLinearColor(1.0f, 0.85f, 0.6f), 176.f, 1.f, true },
		{ TEXT("CEIL1_3"), FLinearColor(1.0f, 0.95f, 0.85f), 176.f, 1.f, true },
		{ TEXT("FLAT22"), FLinearColor(0.3f, 0.5f, 1.0f), 160.f, 1.f, true },
		{ TEXT("FLAT17"), FLinearColor(1.0f, 0.95f, 0.85f), 176.f, 1.f, true },
		{ TEXT("FLAT2"), FLinearColor(1.0f, 0.95f, 0.85f), 176.f, 1.f, true },
		{ TEXT("FLOOR1_7"), FLinearColor(1.0f, 0.2f, 0.15f), 160.f, 1.f, true },
		{ TEXT("GRNLITE"), FLinearColor(0.3f, 1.0f, 0.3f), 160.f },
		{ TEXT("TLITE6_5"), FLinearColor(0.4f, 0.55f, 1.0f), 160.f },
		{ TEXT("TLITE6"), FLinearColor(1.0f, 0.9f, 0.7f), 176.f },
	};

	struct FLight
	{
		FVector2f P;
		FLinearColor Color;   // colour times strength
		float Radius;
	};

	struct FSegment
	{
		FVector2f A, B;
	};

	/** Whether the open segments P-Q and S.A-S.B cross. */
	bool Crosses(const FVector2f& P, const FVector2f& Q, const FSegment& S)
	{
		const FVector2f R = Q - P, D = S.B - S.A;
		const float Den = R.X * D.Y - R.Y * D.X;
		if (FMath::Abs(Den) < 1e-6f)
		{
			return false;
		}
		const FVector2f W = S.A - P;
		const float T = (W.X * D.Y - W.Y * D.X) / Den;
		const float U = (W.X * R.Y - W.Y * R.X) / Den;
		return T > 0.f && T < 1.f && U >= 0.f && U <= 1.f;
	}

	struct FSheet
	{
		Doom98::FLightmap& Map;
		TArray<int32> Sector;     // per texel: the sector under its centre, or NoSector
		TArray<uint8> Blocked;    // per texel: 1 the link to x+1 is walled off, 2 the link to y+1

		explicit FSheet(Doom98::FLightmap& In) : Map(In) {}
		int32 Index(int32 X, int32 Y) const { return Y * Map.Width + X; }
		FVector2f Centre(int32 X, int32 Y) const { return Map.Origin + FVector2f(X + 0.5f, Y + 0.5f) * Map.Texel; }
		bool Inside(int32 X, int32 Y) const { return X >= 0 && Y >= 0 && X < Map.Width && Y < Map.Height; }
		/** Whether light passes between a texel and its neighbour (DX, DY one step along one axis). */
		bool Open(int32 X, int32 Y, int32 DX, int32 DY) const
		{
			const int32 NX = X + DX, NY = Y + DY;
			if (!Inside(NX, NY) || Sector[Index(NX, NY)] == NoSector)
			{
				return false;
			}
			if (DX != 0)
			{
				return !(Blocked[Index(FMath::Min(X, NX), Y)] & 1);
			}
			return !(Blocked[Index(X, FMath::Min(Y, NY))] & 2);
		}
	};

	/** The sector under each texel's centre, by scanline: the nearest line to the left decides. */
	void FindSectors(const FDoomMap& Map, FSheet& Sheet)
	{
		struct FCrossing
		{
			float X;
			int32 Sector;
		};
		TArray<FCrossing> Row;
		for (int32 Y = 0; Y < Sheet.Map.Height; ++Y)
		{
			const float PY = Sheet.Centre(0, Y).Y;
			Row.Reset();
			for (const FDoomLine& L : Map.Lines)
			{
				const FVector2f A = Map.V(L.V1), B = Map.V(L.V2);
				if ((A.Y <= PY) == (B.Y <= PY))
				{
					continue; // doesn't cross this row (half-open: a vertex on the row counts once)
				}
				// Doom's front side is on the right of V1 -> V2: east of a line that runs north
				const bool bUp = B.Y > A.Y;
				FCrossing C;
				C.X = A.X + (PY - A.Y) / (B.Y - A.Y) * (B.X - A.X);
				C.Sector = bUp ? L.FrontSector : L.BackSector;
				if (C.Sector == INDEX_NONE)
				{
					C.Sector = NoSector;
				}
				Row.Add(C);
			}
			Row.Sort([](const FCrossing& L, const FCrossing& R) { return L.X < R.X; });
			int32 Next = 0, Current = NoSector;
			for (int32 X = 0; X < Sheet.Map.Width; ++X)
			{
				const float PX = Sheet.Centre(X, Y).X;
				while (Next < Row.Num() && Row[Next].X <= PX)
				{
					Current = Row[Next++].Sector;
				}
				Sheet.Sector[Sheet.Index(X, Y)] = Current;
			}
		}
	}

	/** Marks the links between neighbouring texels that a wall cuts. */
	void FindBlockedLinks(const TArray<FSegment>& Walls, FSheet& Sheet)
	{
		const float T = Sheet.Map.Texel;
		for (const FSegment& W : Walls)
		{
			const int32 X0 = FMath::FloorToInt32((FMath::Min(W.A.X, W.B.X) - Sheet.Map.Origin.X) / T) - 1;
			const int32 X1 = FMath::FloorToInt32((FMath::Max(W.A.X, W.B.X) - Sheet.Map.Origin.X) / T) + 1;
			const int32 Y0 = FMath::FloorToInt32((FMath::Min(W.A.Y, W.B.Y) - Sheet.Map.Origin.Y) / T) - 1;
			const int32 Y1 = FMath::FloorToInt32((FMath::Max(W.A.Y, W.B.Y) - Sheet.Map.Origin.Y) / T) + 1;
			for (int32 Y = FMath::Max(Y0, 0); Y <= FMath::Min(Y1, Sheet.Map.Height - 1); ++Y)
			{
				for (int32 X = FMath::Max(X0, 0); X <= FMath::Min(X1, Sheet.Map.Width - 1); ++X)
				{
					const FVector2f C = Sheet.Centre(X, Y);
					uint8& B = Sheet.Blocked[Sheet.Index(X, Y)];
					if (Crosses(C, C + FVector2f(T, 0), W))
					{
						B |= 1;
					}
					if (Crosses(C, C + FVector2f(0, T), W))
					{
						B |= 2;
					}
				}
			}
		}
	}

	/** One pass of spreading through open links. */
	template <typename T>
	void Spread(const FSheet& Sheet, TArray<T>& Values, float SelfWeight)
	{
		TArray<T> Out = Values;
		static const int32 Steps[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
		for (int32 Y = 0; Y < Sheet.Map.Height; ++Y)
		{
			for (int32 X = 0; X < Sheet.Map.Width; ++X)
			{
				const int32 I = Sheet.Index(X, Y);
				if (Sheet.Sector[I] == NoSector)
				{
					continue;
				}
				T Sum = Values[I] * SelfWeight;
				float Weight = SelfWeight;
				for (const int32* S : Steps)
				{
					if (Sheet.Open(X, Y, S[0], S[1]))
					{
						Sum += Values[Sheet.Index(X + S[0], Y + S[1])];
						Weight += 1.f;
					}
				}
				Out[I] = Sum / Weight;
			}
		}
		Values = MoveTemp(Out);
	}

	/** Adds one light's glow to the texels it can see. */
	void AddLight(const FLight& L, const TArray<FSegment>& Walls, const FSheet& Sheet, TArray<FLinearColor>& Glow, TArray<const FSegment*>& Near)
	{
		const float T = Sheet.Map.Texel;
		const FVector2f Lo = L.P - FVector2f(L.Radius, L.Radius), Hi = L.P + FVector2f(L.Radius, L.Radius);
		Near.Reset();
		for (const FSegment& W : Walls)
		{
			if (FMath::Max(W.A.X, W.B.X) >= Lo.X && FMath::Min(W.A.X, W.B.X) <= Hi.X && FMath::Max(W.A.Y, W.B.Y) >= Lo.Y && FMath::Min(W.A.Y, W.B.Y) <= Hi.Y)
			{
				Near.Add(&W);
			}
		}
		const int32 X0 = FMath::Max(FMath::FloorToInt32((Lo.X - Sheet.Map.Origin.X) / T), 0);
		const int32 X1 = FMath::Min(FMath::FloorToInt32((Hi.X - Sheet.Map.Origin.X) / T), Sheet.Map.Width - 1);
		const int32 Y0 = FMath::Max(FMath::FloorToInt32((Lo.Y - Sheet.Map.Origin.Y) / T), 0);
		const int32 Y1 = FMath::Min(FMath::FloorToInt32((Hi.Y - Sheet.Map.Origin.Y) / T), Sheet.Map.Height - 1);
		for (int32 Y = Y0; Y <= Y1; ++Y)
		{
			for (int32 X = X0; X <= X1; ++X)
			{
				const int32 I = Sheet.Index(X, Y);
				if (Sheet.Sector[I] == NoSector)
				{
					continue;
				}
				const FVector2f C = Sheet.Centre(X, Y);
				const float Dist = FVector2f::Distance(C, L.P);
				if (Dist >= L.Radius)
				{
					continue;
				}
				bool bSeen = true;
				for (const FSegment* W : Near)
				{
					if (Crosses(L.P, C, *W))
					{
						bSeen = false;
						break;
					}
				}
				if (bSeen)
				{
					const float F = FMath::Square(1.f - Dist / L.Radius);
					Glow[I] += L.Color * F;
				}
			}
		}
	}

	bool MatchRule(TConstArrayView<FPictureRule> Rules, FName Name, FLinearColor& OutColor, float& OutRadius)
	{
		if (Name.IsNone())
		{
			return false;
		}
		const FString S = Name.ToString();
		for (const FPictureRule& R : Rules)
		{
			if (R.bWholeName ? S.Equals(R.Prefix, ESearchCase::IgnoreCase) : S.StartsWith(R.Prefix, ESearchCase::IgnoreCase))
			{
				OutColor = R.Color * R.Strength;
				OutRadius = R.Radius;
				return true;
			}
		}
		return false;
	}
}

FLinearColor Doom98::FLightmap::At(const FVector2f& MapPos) const
{
	if (!IsValid())
	{
		return FLinearColor(0, 0, 0, 1);
	}
	const int32 X = FMath::Clamp(FMath::FloorToInt32((MapPos.X - Origin.X) / Texel), 0, Width - 1);
	const int32 Y = FMath::Clamp(FMath::FloorToInt32((MapPos.Y - Origin.Y) / Texel), 0, Height - 1);
	return Pixels[Y * Width + X];
}

void Doom98::LightmapLayout(const FDoomMap& Map, FLightmap& Out)
{
	using namespace Doom98LightImpl;
	const FVector2f Size = Map.Bounds.GetSize();
	Out.Texel = BaseTexel;
	while (FMath::Max(Size.X, Size.Y) / Out.Texel + 2 * Margin > MaxSide)
	{
		Out.Texel *= 2.f;
	}
	// off the map's whole numbers by a fraction, so no texel centre sits on a vertex or along a line
	Out.Origin = Map.Bounds.Min - FVector2f(Margin * Out.Texel + 0.37f, Margin * Out.Texel + 0.37f);
	Out.Width = FMath::Max(FMath::CeilToInt32((Map.Bounds.Max.X - Out.Origin.X) / Out.Texel) + Margin, 4);
	Out.Height = FMath::Max(FMath::CeilToInt32((Map.Bounds.Max.Y - Out.Origin.Y) / Out.Texel) + Margin, 4);
	Out.Pixels.Reset();
}

bool Doom98::ThingLight(int32 EditorNumber, FLinearColor& OutColor, float& OutRadius)
{
	switch (EditorNumber)
	{
	case 2028: OutColor = FLinearColor(1.0f, 0.85f, 0.55f) * 0.9f; OutRadius = 192.f; return true; // floor lamp
	case 85: OutColor = FLinearColor(0.75f, 0.85f, 1.0f) * 0.9f; OutRadius = 224.f; return true;   // tall techno lamp
	case 86: OutColor = FLinearColor(0.75f, 0.85f, 1.0f) * 0.7f; OutRadius = 176.f; return true;   // short techno lamp
	case 34: OutColor = FLinearColor(1.0f, 0.7f, 0.35f) * 0.4f; OutRadius = 80.f; return true;     // candle
	case 35: OutColor = FLinearColor(1.0f, 0.7f, 0.35f) * 0.8f; OutRadius = 176.f; return true;    // candelabra
	case 44: OutColor = FLinearColor(0.25f, 0.4f, 1.0f) * 0.9f; OutRadius = 208.f; return true;    // tall blue torch
	case 45: OutColor = FLinearColor(0.25f, 1.0f, 0.3f) * 0.9f; OutRadius = 208.f; return true;    // tall green torch
	case 46: OutColor = FLinearColor(1.0f, 0.25f, 0.15f) * 0.9f; OutRadius = 208.f; return true;   // tall red torch
	case 55: OutColor = FLinearColor(0.25f, 0.4f, 1.0f) * 0.7f; OutRadius = 160.f; return true;    // short blue torch
	case 56: OutColor = FLinearColor(0.25f, 1.0f, 0.3f) * 0.7f; OutRadius = 160.f; return true;    // short green torch
	case 57: OutColor = FLinearColor(1.0f, 0.25f, 0.15f) * 0.7f; OutRadius = 160.f; return true;   // short red torch
	case 70: OutColor = FLinearColor(1.0f, 0.5f, 0.15f) * 0.8f; OutRadius = 176.f; return true;    // burning barrel
	default: return false;
	}
}

bool Doom98::PictureLight(FName Name, bool bFlat, FLinearColor& OutColor, float& OutRadius)
{
	using namespace Doom98LightImpl;
	return bFlat ? MatchRule(FlatRules, Name, OutColor, OutRadius) : MatchRule(WallRules, Name, OutColor, OutRadius);
}

Doom98::FLightStats Doom98::BakeLight(const FDoomMap& Map, const TArray<FVector2f>& Heights, FLightmap& Out)
{
	using namespace Doom98LightImpl;
	FLightStats Stats;
	if (Out.Width <= 0 || Out.Height <= 0)
	{
		LightmapLayout(Map, Out);
	}
	const int32 Num = Out.Width * Out.Height;
	FSheet Sheet(Out);
	Sheet.Sector.Init(NoSector, Num);
	Sheet.Blocked.Init(0, Num);
	FindSectors(Map, Sheet);

	auto HeightsOf = [&](int32 Sector) { return Heights.IsValidIndex(Sector) ? Heights[Sector] : FVector2f(Map.Sectors[Sector].Floor, Map.Sectors[Sector].Ceiling); };

	// what stops light: one-sided lines, and two-sided ones shut in the WAD (doors)
	TArray<FSegment> Walls;
	for (const FDoomLine& L : Map.Lines)
	{
		bool bWall = L.FrontSector == INDEX_NONE || L.BackSector == INDEX_NONE;
		if (!bWall)
		{
			const FVector2f F = HeightsOf(L.FrontSector), B = HeightsOf(L.BackSector);
			bWall = FMath::Max(F.X, B.X) >= FMath::Min(F.Y, B.Y);
		}
		if (bWall)
		{
			Walls.Add({ Map.V(L.V1), Map.V(L.V2) });
		}
	}
	FindBlockedLinks(Walls, Sheet);

	// ---- the base: sector light, spread across sector borders
	TArray<float> Base;
	Base.Init(0.f, Num);
	for (int32 I = 0; I < Num; ++I)
	{
		if (Sheet.Sector[I] != NoSector)
		{
			Base[I] = FMath::Clamp(Map.Sectors[Sheet.Sector[I]].OriginalLight / 255.f, 0.f, 1.f);
		}
	}
	for (int32 Pass = 0; Pass < SmoothPasses; ++Pass)
	{
		Spread(Sheet, Base, 2.f);
	}

	// ---- the fixtures
	TArray<FLight> Lights;
	for (const FDoomMapThing& T : Map.Things)
	{
		FLight L;
		if (ThingLight(T.Type, L.Color, L.Radius))
		{
			L.P = T.P;
			Lights.Add(L);
			++Stats.ThingLights;
		}
	}
	for (const FDoomLine& L : Map.Lines)
	{
		const FVector2f A = Map.V(L.V1), B = Map.V(L.V2);
		const float Len = FVector2f::Distance(A, B);
		if (Len < 8.f)
		{
			continue;
		}
		const FVector2f Dir = (B - A) / Len;
		const FVector2f Right(Dir.Y, -Dir.X); // towards the front side
		for (int32 SideIdx = 0; SideIdx < 2; ++SideIdx)
		{
			if (L.Side[SideIdx] == INDEX_NONE || !Map.Sides.IsValidIndex(L.Side[SideIdx]))
			{
				continue;
			}
			const FDoomSide& Side = Map.Sides[L.Side[SideIdx]];
			const int32 Mine = SideIdx == 0 ? L.FrontSector : L.BackSector;
			const int32 Other = SideIdx == 0 ? L.BackSector : L.FrontSector;
			if (Mine == INDEX_NONE)
			{
				continue;
			}
			// the textures of this side that show
			FName Shown[3];
			if (Other == INDEX_NONE)
			{
				Shown[0] = Side.Middle;
			}
			else
			{
				const FVector2f M = HeightsOf(Mine), O = HeightsOf(Other);
				if (O.Y < M.Y) Shown[0] = Side.Upper;
				if (O.X > M.X) Shown[1] = Side.Lower;
				Shown[2] = Side.Middle;
			}
			FLight Light;
			bool bGlows = false;
			for (const FName& Name : Shown)
			{
				if (PictureLight(Name, false, Light.Color, Light.Radius))
				{
					bGlows = true;
					break;
				}
			}
			if (!bGlows)
			{
				continue;
			}
			const FVector2f Out2 = (SideIdx == 0 ? Right : -Right) * WallLightOut;
			const int32 Count = FMath::Max(1, FMath::RoundToInt32(Len / WallLightStep));
			Light.Color *= RowLightScale * FMath::Min(Len / Count / WallLightStep, 1.5f);
			for (int32 K = 0; K < Count; ++K)
			{
				Light.P = A + Dir * (Len * (K + 0.5f) / Count) + Out2;
				Lights.Add(Light);
				++Stats.WallLights;
			}
		}
	}
	// glowing floors and ceilings: a lattice of lights over the sector, and at least one for a small one
	{
		TMap<int32, TArray<FVector2f>> Spots;
		TMap<int32, FLight> Kinds;
		for (int32 S = 0; S < Map.Sectors.Num(); ++S)
		{
			const FDoomSector& Sec = Map.Sectors[S];
			FLight L;
			if (PictureLight(Sec.FloorPic, true, L.Color, L.Radius) || PictureLight(Sec.CeilingPic, true, L.Color, L.Radius))
			{
				Kinds.Add(S, L);
				Spots.Add(S);
			}
		}
		if (Kinds.Num() > 0)
		{
			for (int32 Y = 0; Y < Out.Height; Y += FlatStride)
			{
				for (int32 X = 0; X < Out.Width; X += FlatStride)
				{
					if (TArray<FVector2f>* List = Spots.Find(Sheet.Sector[Sheet.Index(X, Y)]))
					{
						List->Add(Sheet.Centre(X, Y));
					}
				}
			}
			const float LatticeScale = RowLightScale * FMath::Square(FlatStride * Out.Texel / 64.f);
			for (TPair<int32, TArray<FVector2f>>& P : Spots)
			{
				if (P.Value.Num() == 0)
				{
					P.Value.Add(Map.Sectors[P.Key].Center);
				}
				FLight L = Kinds[P.Key];
				L.Color *= FMath::Max(LatticeScale, 0.8f / P.Value.Num());
				for (const FVector2f& Spot : P.Value)
				{
					L.P = Spot;
					Lights.Add(L);
					++Stats.FlatLights;
				}
			}
		}
	}

	TArray<FLinearColor> Glow;
	Glow.Init(FLinearColor(0, 0, 0, 0), Num);
	TArray<const FSegment*> Near;
	for (const FLight& L : Lights)
	{
		AddLight(L, Walls, Sheet, Glow, Near);
	}
	Spread(Sheet, Glow, 4.f); // takes the stair steps off the shadows' edges

	// ---- contact shade: light doesn't reach into the foot of a wall or a corner as it does the
	// middle of a floor. How open a texel is: the share of the texels about it that are in the map,
	// taken twice over five by five; then both lights are turned down where that is low. A wall
	// samples just in front of itself, so walls take it too, and most in the corners.
	{
		TArray<float> Open, Wide;
		Open.Init(0.f, Num);
		for (int32 I = 0; I < Num; ++I)
		{
			Open[I] = Sheet.Sector[I] != NoSector ? 1.f : 0.f;
		}
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			Wide.Init(0.f, Num);
			for (int32 Y = 0; Y < Out.Height; ++Y)
			{
				for (int32 X = 0; X < Out.Width; ++X)
				{
					float Sum = 0.f;
					for (int32 DY = -2; DY <= 2; ++DY)
					{
						for (int32 DX = -2; DX <= 2; ++DX)
						{
							Sum += Sheet.Inside(X + DX, Y + DY) ? Open[Sheet.Index(X + DX, Y + DY)] : 0.f;
						}
					}
					Wide[Sheet.Index(X, Y)] = Sum / 25.f;
				}
			}
			Open = Wide;
		}
		for (int32 I = 0; I < Num; ++I)
		{
			const float Shade = FMath::Lerp(ContactShade, 1.f, FMath::SmoothStep(0.35f, 0.95f, Open[I]));
			Base[I] *= Shade;
			Glow[I] *= Shade;
		}
	}

	// ---- together, then out into the walls: a wall samples a little in front of itself, and
	// bilinear filtering reaches one texel further
	Out.Pixels.SetNumUninitialized(Num);
	TArray<uint8> Known;
	Known.SetNumZeroed(Num);
	for (int32 I = 0; I < Num; ++I)
	{
		Out.Pixels[I] = FLinearColor(Glow[I].R, Glow[I].G, Glow[I].B, Base[I]);
		Known[I] = Sheet.Sector[I] != NoSector;
	}
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		TArray<uint8> NextKnown = Known;
		for (int32 Y = 0; Y < Out.Height; ++Y)
		{
			for (int32 X = 0; X < Out.Width; ++X)
			{
				const int32 I = Sheet.Index(X, Y);
				if (Known[I])
				{
					continue;
				}
				FLinearColor Sum(0, 0, 0, 0);
				int32 Count = 0;
				for (int32 DY = -1; DY <= 1; ++DY)
				{
					for (int32 DX = -1; DX <= 1; ++DX)
					{
						if (Sheet.Inside(X + DX, Y + DY) && Known[Sheet.Index(X + DX, Y + DY)])
						{
							Sum += Out.Pixels[Sheet.Index(X + DX, Y + DY)];
							++Count;
						}
					}
				}
				if (Count > 0)
				{
					Out.Pixels[I] = Sum / Count;
					NextKnown[I] = 1;
				}
			}
		}
		Known = MoveTemp(NextKnown);
	}
	return Stats;
}
