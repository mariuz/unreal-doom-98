#include "Doom98Detail.h"
#include "Doom98Light.h"
#include "DoomUE.h"
#include "DoomMap.h"
#include "DoomGraphics.h"

namespace Doom98DetailImpl
{
	// sizes in map units
	constexpr float BaseHeight = 8.f, BaseDepth = 2.f;
	constexpr float CorniceHeight = 6.f, CorniceDepth = 2.f;
	constexpr float PilasterWidth = 12.f, PilasterDepth = 4.f, PilasterSpacing = 96.f; // struts, since M9
	constexpr float RailHeight = 30.f, RailThick = 2.f, RailPostSpacing = 48.f, RailMinDrop = 32.f;
	constexpr float HoloWidth = 44.f, HoloHeight = 38.f, HoloOut = 9.f, HoloBottom = 34.f;
	constexpr float SignWidth = 72.f, SignHeight = 12.f;
	constexpr float JambWidth = 6.f, FrameDepth = 3.f, LintelHeight = 10.f;
	constexpr float NosingHeight = 2.f, NosingDepth = 2.f;

	/** The trim textures of a role: the first of each list that the loaded WADs have is used. */
	struct FRoleStyle
	{
		TArray<const TCHAR*> Base, Post, Top;
	};

	const FRoleStyle& StyleOf(EDoom98Role Role)
	{
		static const FRoleStyle None;
		static const FRoleStyle Tech{ { TEXT("METAL"), TEXT("SUPPORT2") }, { TEXT("SUPPORT2"), TEXT("METAL") }, { TEXT("SUPPORT2"), TEXT("METAL") } };
		static const FRoleStyle Metal{ { TEXT("SUPPORT3"), TEXT("SUPPORT2"), TEXT("METAL") }, {}, {} };
		static const FRoleStyle Masonry{ { TEXT("STONE2"), TEXT("STONE"), TEXT("METAL") }, {}, {} };
		static const FRoleStyle Wood{ { TEXT("WOODMET1"), TEXT("WOOD5"), TEXT("WOOD1") }, {}, {} };
		switch (Role)
		{
		case EDoom98Role::Tech: return Tech;
		case EDoom98Role::Metal: return Metal;
		case EDoom98Role::Masonry: return Masonry;
		case EDoom98Role::Wood: return Wood;
		default: return None;
		}
	}

	const TArray<const TCHAR*>& FrameTextures()
	{
		static const TArray<const TCHAR*> T{ TEXT("DOORSTOP"), TEXT("SUPPORT2"), TEXT("METAL") };
		return T;
	}

	const TArray<const TCHAR*>& NosingTextures()
	{
		static const TArray<const TCHAR*> T{ TEXT("SHAWN2"), TEXT("SUPPORT2"), TEXT("METAL") };
		return T;
	}

	/** One trim texture's section and size, or null when the WADs have none of the candidates. */
	struct FTrim
	{
		/** The sections it draws into and its key there; the section is made with the first quad
		 *  (not kept by pointer: the map's values move as it grows). */
		TMap<FName, ADoomLevel::FSectionData>* Out = nullptr;
		FName Key;
		float W = 64.f, H = 64.f;
		/** Paint in '98, in the vertex colour's green: 1 hazard stripes (a door's lintel), 0.5 safety
		 *  yellow (a railing). */
		bool bHazard = false;
		bool bYellow = false;
		explicit operator bool() const { return Out != nullptr; }
	};

	FTrim FindTrim(const TArray<const TCHAR*>& Candidates, FDoomGraphics& Gfx, TMap<FName, ADoomLevel::FSectionData>& Out)
	{
		for (const TCHAR* Name : Candidates)
		{
			if (const FDoomPicture* Pic = Gfx.Texture(FName(Name)))
			{
				if (Pic->Width > 0 && Pic->Height > 0)
				{
					// the level's key for a wall texture (ADoomLevel::SectionKey)
					FTrim T;
					T.Out = &Out;
					T.Key = FName(*(FString(TEXT("W:")) + Name));
					T.W = Pic->Width;
					T.H = Pic->Height;
					return T;
				}
			}
		}
		return FTrim();
	}

	/** A quad from four corners in Doom coordinates (XY the map's, Z the height), UVs in texels. */
	void Quad(const FTrim& T, const FVector3f P[4], const FVector2f UV[4], const FVector3f& DoomNormal, int32 Sector, float FakeContrast)
	{
		ADoomLevel::FSectionData& S = T.Out->FindOrAdd(T.Key);
		const int32 Base = S.V.Num();
		const FVector Normal = FVector(DoomNormal.X, -DoomNormal.Y, DoomNormal.Z).GetSafeNormal();
		for (int32 k = 0; k < 4; ++k)
		{
			S.V.Add(Doom::ToUE(P[k].X, P[k].Y, P[k].Z));
			S.UV0.Add(FVector2D(UV[k].X / T.W, UV[k].Y / T.H));
			S.N.Add(Normal);
			S.UV1.Add(FVector2D(Sector, FakeContrast));
			S.C.Add(FLinearColor(0, T.bHazard ? 1.f : T.bYellow ? 0.5f : 0.f, 0, 1)); // red 0: a wall, to Doom's light (ADoomLevel's KindWall)
		}
		S.I.Append({ Base, Base + 1, Base + 2, Base, Base + 2, Base + 3 });
	}

	/** Doom's fake contrast for a wall along D. */
	float ContrastOf(const FVector2f& D)
	{
		return FMath::IsNearlyZero(D.Y) ? -16.f : FMath::IsNearlyZero(D.X) ? 16.f : 0.f;
	}

	/** An upright face from A to B, Bottom to Top, facing N. */
	void Face(const FTrim& T, const FVector2f& A, const FVector2f& B, float Bottom, float Top, const FVector2f& N, int32 Sector)
	{
		const float Len = FVector2f::Distance(A, B);
		const FVector3f P[4] = { FVector3f(A.X, A.Y, Bottom), FVector3f(A.X, A.Y, Top), FVector3f(B.X, B.Y, Top), FVector3f(B.X, B.Y, Bottom) };
		const FVector2f UV[4] = { FVector2f(0, Top - Bottom), FVector2f(0, 0), FVector2f(Len, 0), FVector2f(Len, Top - Bottom) };
		Quad(T, P, UV, FVector3f(N.X, N.Y, 0), Sector, ContrastOf(B - A));
	}

	/** A level face over the strip from A-B out to Depth along N, at height Z, facing up or down. */
	void Cap(const FTrim& T, const FVector2f& A, const FVector2f& B, const FVector2f& N, float Depth, float Z, bool bUp, int32 Sector)
	{
		const float Len = FVector2f::Distance(A, B);
		const FVector2f A2 = A + N * Depth, B2 = B + N * Depth;
		const FVector3f P[4] = { FVector3f(A.X, A.Y, Z), FVector3f(B.X, B.Y, Z), FVector3f(B2.X, B2.Y, Z), FVector3f(A2.X, A2.Y, Z) };
		const FVector2f UV[4] = { FVector2f(0, 0), FVector2f(Len, 0), FVector2f(Len, Depth), FVector2f(0, Depth) };
		Quad(T, P, UV, FVector3f(0, 0, bUp ? 1.f : -1.f), Sector, 0.f);
	}

	/**
	 * A box standing against the wall A-B and coming Depth out of it along N (a unit vector into the
	 * room): the front, the two ends and, as asked, the top and bottom. The back is the wall.
	 */
	void Box(const FTrim& T, const FVector2f& A, const FVector2f& B, const FVector2f& N, float Depth, float Bottom, float Top, bool bTop, bool bBottom, int32 Sector)
	{
		if (!T || Top - Bottom < 0.5f || FVector2f::DistSquared(A, B) < 0.25f)
		{
			return;
		}
		const FVector2f D = (B - A).GetSafeNormal();
		const FVector2f A2 = A + N * Depth, B2 = B + N * Depth;
		Face(T, A2, B2, Bottom, Top, N, Sector);
		Face(T, A, A2, Bottom, Top, -D, Sector);
		Face(T, B2, B, Bottom, Top, D, Sector);
		if (bTop)
		{
			Cap(T, A, B, N, Depth, Top, true, Sector);
		}
		if (bBottom)
		{
			Cap(T, A, B, N, Depth, Bottom, false, Sector);
		}
	}

	/**
	 * A flat panel in one of the detail's own sections (a sign, a holographic panel): upright, Width
	 * along the wall centred on C, standing Out from it along N (into the room), reading left to right
	 * for someone in the room. V0..V1 is its strip of the texture; Extra goes to the material in UV1.y.
	 */
	void Panel(TMap<FName, ADoomLevel::FSectionData>& Out, const TCHAR* Key, const FVector2f& C, const FVector2f& N, float OutBy, float Width, float Bottom, float Top,
		float V0, float V1, int32 Sector, float Extra)
	{
		ADoomLevel::FSectionData& S = Out.FindOrAdd(FName(Key));
		const FVector2f Along(-N.Y, N.X); // the reader's right
		const FVector2f L = C + N * OutBy - Along * (Width / 2), R = C + N * OutBy + Along * (Width / 2);
		const int32 Base = S.V.Num();
		const FVector3f P[4] = { FVector3f(L.X, L.Y, Bottom), FVector3f(L.X, L.Y, Top), FVector3f(R.X, R.Y, Top), FVector3f(R.X, R.Y, Bottom) };
		const FVector2D UV[4] = { FVector2D(0, V1), FVector2D(0, V0), FVector2D(1, V0), FVector2D(1, V1) };
		for (int32 k = 0; k < 4; ++k)
		{
			S.V.Add(Doom::ToUE(P[k].X, P[k].Y, P[k].Z));
			S.UV0.Add(UV[k]);
			S.N.Add(FVector(N.X, -N.Y, 0));
			S.UV1.Add(FVector2D(Sector, Extra));
			S.C.Add(FLinearColor(1, 0, 0, 1)); // full bright
		}
		S.I.Append({ Base, Base + 1, Base + 2, Base, Base + 2, Base + 3 });
	}

	/** A free-standing bar from A to B: both faces, its ends, top and bottom. */
	void Bar(const FTrim& T, const FVector2f& A, const FVector2f& B, const FVector2f& N, float Thick, float Bottom, float Top, int32 Sector)
	{
		Box(T, A, B, N, Thick / 2, Bottom, Top, true, true, Sector);
		Box(T, B, A, -N, Thick / 2, Bottom, Top, true, true, Sector);
	}

	bool StartsWithAny(const FString& Name, std::initializer_list<const TCHAR*> Prefixes)
	{
		for (const TCHAR* P : Prefixes)
		{
			if (Name.StartsWith(P, ESearchCase::CaseSensitive))
			{
				return true;
			}
		}
		return false;
	}
}

EDoom98Role Doom98::RoleOf(FName WallTexture)
{
	using namespace Doom98DetailImpl;
	const FString N = WallTexture.ToString().ToUpper();
	// first the names a broader prefix below would catch: switches, lights, faces, steps
	if (N.IsEmpty() || StartsWithAny(N, { TEXT("SW1"), TEXT("SW2"), TEXT("STEP"), TEXT("MARBFAC"), TEXT("WOODGARG"), TEXT("WOODSKUL"), TEXT("BRICKLIT"), TEXT("STONGARG") }))
	{
		return EDoom98Role::None;
	}
	if (StartsWithAny(N, { TEXT("STARTAN"), TEXT("STARG"), TEXT("STARBR"), TEXT("BROWN"), TEXT("TEKWALL"), TEXT("TEKGREN"), TEXT("TEKBRON"), TEXT("GRAY"),
		TEXT("ICKWALL"), TEXT("SLADWALL"), TEXT("BRONZE"), TEXT("SPACEW"), TEXT("SILVER"), TEXT("PIPEWAL"),
		TEXT("MC"), TEXT("BASE"), TEXT("AQSECT"), TEXT("AQTILE"), TEXT("AQPANL"), TEXT("AQMETL") })) // the last row: Freedoom's own names
	{
		return EDoom98Role::Tech;
	}
	if (StartsWithAny(N, { TEXT("METAL"), TEXT("SUPPORT"), TEXT("SHAWN"), TEXT("PIPE"), TEXT("AQTRIM"), TEXT("AQSUPP"), TEXT("AQRUST") }))
	{
		return EDoom98Role::Metal;
	}
	if (StartsWithAny(N, { TEXT("BRICK"), TEXT("BIGBRIK"), TEXT("STONE"), TEXT("BSTONE"), TEXT("CEMENT"), TEXT("GSTONE"), TEXT("MARBLE"), TEXT("MARBGRAY"),
		TEXT("AQCONC"), TEXT("A-CONC"), TEXT("ASHWALL"), TEXT("ZIMMER") }))
	{
		return EDoom98Role::Masonry;
	}
	if (StartsWithAny(N, { TEXT("WOOD"), TEXT("PANEL"), TEXT("PANBORD"), TEXT("PANCASE"), TEXT("PANBOOK") }))
	{
		return EDoom98Role::Wood;
	}
	return EDoom98Role::None;
}

FLinearColor Doom98::SurfaceTintOf(FName Texture, bool bFlat)
{
	using namespace Doom98DetailImpl;
	const FString N = Texture.ToString().ToUpper();
	if (StartsWithAny(N, { TEXT("NUKAGE"), TEXT("SFALL") })) return FLinearColor(0.1f, 0.5f, 0.07f);
	if (StartsWithAny(N, { TEXT("FWATER"), TEXT("SWATER"), TEXT("WFALL") })) return FLinearColor(0.06f, 0.2f, 0.5f);
	if (StartsWithAny(N, { TEXT("BLOOD"), TEXT("BFALL") })) return FLinearColor(0.4f, 0.02f, 0.015f);
	if (StartsWithAny(N, { TEXT("LAVA") })) return FLinearColor(0.85f, 0.25f, 0.03f);
	if (StartsWithAny(N, { TEXT("SLIME") })) return FLinearColor(0.16f, 0.15f, 0.05f);
	if (StartsWithAny(N, { TEXT("FIRE") })) return FLinearColor(1.0f, 0.3f, 0.04f);
	// what tells the player something keeps its colour: a switch waiting or thrown, the key a door
	// wants, the way out, a teleporter
	if (StartsWithAny(N, { TEXT("SW1") })) return FLinearColor(0.12f, 0.9f, 0.18f);
	if (StartsWithAny(N, { TEXT("SW2") })) return FLinearColor(0.95f, 0.1f, 0.06f);
	if (StartsWithAny(N, { TEXT("DOORBLU") })) return FLinearColor(0.1f, 0.3f, 1.0f);
	if (StartsWithAny(N, { TEXT("DOORRED") })) return FLinearColor(1.0f, 0.08f, 0.05f);
	if (StartsWithAny(N, { TEXT("DOORYEL") })) return FLinearColor(1.0f, 0.75f, 0.05f);
	if (StartsWithAny(N, { TEXT("EXITSIGN"), TEXT("EXITSTON") })) return FLinearColor(1.0f, 0.12f, 0.06f);
	if (StartsWithAny(N, { TEXT("GATE") })) return FLinearColor(1.0f, 0.1f, 0.05f);
	if (StartsWithAny(N, { TEXT("MARBFAC"), TEXT("SP_FACE"), TEXT("SKINFACE"), TEXT("DBRAIN"), TEXT("A-MUD") })) return FLinearColor(1.9f, 1.2f, 1.1f);
	// rock's kinds (role 7), as a tint of its brown: hot and red rock, flesh, grass
	if (StartsWithAny(N, { TEXT("SP_HOT"), TEXT("CRACKLE"), TEXT("REDWALL"), TEXT("ROCKRED") })) return FLinearColor(2.6f, 0.55f, 0.3f);
	if (StartsWithAny(N, { TEXT("SKIN"), TEXT("SKSNAKE"), TEXT("SKSPINE"), TEXT("SKULWALL"), TEXT("SLOPPY") })) return FLinearColor(2.3f, 0.95f, 0.85f);
	if (StartsWithAny(N, { TEXT("GRASS") })) return FLinearColor(0.45f, 1.3f, 0.35f);
	FLinearColor Glow = FLinearColor::White;
	float Radius = 0;
	if (PictureLight(Texture, bFlat, Glow, Radius))
	{
		const float Peak = FMath::Max3(Glow.R, Glow.G, Glow.B);
		return Peak > 0.f ? Glow / Peak : FLinearColor::White; // the light's hue, at full strength
	}
	return FLinearColor::White;
}

int32 Doom98::SurfaceRoleOf(FName Texture, bool bFlat)
{
	using namespace Doom98DetailImpl;
	const FString N = Texture.ToString().ToUpper();
	if (N.IsEmpty() || N == TEXT("-") || N.StartsWith(TEXT("F_SKY")) || (!bFlat && N.StartsWith(TEXT("SKY"))))
	{
		return 0; // the sky is the WAD's
	}
	// M13: what tells the player something is built too, in its own colour (SurfaceTintOf)
	if (!bFlat && StartsWithAny(N, { TEXT("SW1"), TEXT("SW2") }))
	{
		return 11;
	}
	if (!bFlat && StartsWithAny(N, { TEXT("DOORBLU"), TEXT("DOORRED"), TEXT("DOORYEL") }))
	{
		return 12;
	}
	if (!bFlat && StartsWithAny(N, { TEXT("EXITSIGN"), TEXT("EXITSTON") }))
	{
		return 13;
	}
	if (bFlat && N.StartsWith(TEXT("GATE")))
	{
		return 14;
	}
	if (StartsWithAny(N, { TEXT("FIRE") }))
	{
		return 8; // fire flows like a liquid, in its own colour
	}
	if (!bFlat && StartsWithAny(N, { TEXT("MARBFAC"), TEXT("SP_FACE"), TEXT("SKINFACE"), TEXT("DBRAIN"), TEXT("A-MUD") }))
	{
		return 7;
	}
	if (!bFlat && N.StartsWith(TEXT("PLANET")))
	{
		return 9;
	}
	// what glows or flows has a surface of its own: liquids, consoles, light panels
	// (of the SLIME flats only 01 to 08 are slime; the rest are metal and rock floors)
	if (StartsWithAny(N, { TEXT("NUKAGE"), TEXT("FWATER"), TEXT("SWATER"), TEXT("BLOOD"), TEXT("LAVA"), TEXT("SLIME0"), TEXT("SFALL"), TEXT("BFALL"), TEXT("WFALL") })
		&& !StartsWithAny(N, { TEXT("SLIME09") }))
	{
		return 8;
	}
	if (N.StartsWith(TEXT("COMP")))
	{
		return 9;
	}
	if (bFlat ? (StartsWithAny(N, { TEXT("TLITE"), TEXT("GRNLITE") }) || N == TEXT("CEIL1_2") || N == TEXT("CEIL1_3") || N == TEXT("FLAT2") || N == TEXT("FLAT17")
			|| N == TEXT("FLAT22") || N == TEXT("FLOOR1_7"))
		: StartsWithAny(N, { TEXT("LITE"), TEXT("TEKLITE"), TEXT("AQLITE") }))
	{
		return 10;
	}

	if (bFlat)
	{
		if (StartsWithAny(N, { TEXT("RROCK"), TEXT("GRNROCK"), TEXT("ROCK"), TEXT("GRASS") }))
		{
			return 7;
		}
		if (StartsWithAny(N, { TEXT("FCGRATE") }))
		{
			return 5;
		}
		if (StartsWithAny(N, { TEXT("CRATOP") }))
		{
			return (int32)EDoom98Role::Wood; // a crate's lid: padded, like its sides
		}
		return StartsWithAny(N, { TEXT("FLOOR"), TEXT("FLAT"), TEXT("CEIL"), TEXT("MFLR"), TEXT("CONS"), TEXT("DEM1"), TEXT("STEP"), TEXT("AQF"), TEXT("SFLR"), TEXT("SLIME") }) ? 5 : 5; // any other flat: plates
	}
	// steel the detailing pass leaves alone: door edges, step risers, lift sides, girders
	if (StartsWithAny(N, { TEXT("DOORSTOP"), TEXT("DOORTRAK"), TEXT("STEP"), TEXT("PLAT"), TEXT("EGSUPRT") }))
	{
		return (int32)EDoom98Role::Metal;
	}
	if (StartsWithAny(N, { TEXT("A-DBRI"), TEXT("A-PBRK"), TEXT("A-BRIC") }))
	{
		return (int32)EDoom98Role::Masonry;
	}
	// doors, but not the key-coloured frames beside them, which say which key a door wants
	if (StartsWithAny(N, { TEXT("BIGDOOR"), TEXT("AQDOOR"), TEXT("SPCDOOR"), TEXT("EXITDOOR") })
		|| (N.StartsWith(TEXT("DOOR")) && !StartsWithAny(N, { TEXT("DOORBLU"), TEXT("DOORRED"), TEXT("DOORYEL") })))
	{
		return 6;
	}
	if (StartsWithAny(N, { TEXT("CRAT") }))
	{
		return (int32)EDoom98Role::Wood;
	}
	// rock, and what M12 draws as rock in its own tint: hot and red rock, hell's flesh (the faces
	// and the skull switches stay the WAD's)
	if (StartsWithAny(N, { TEXT("ROCK"), TEXT("SP_ROCK"), TEXT("TANROCK"), TEXT("A-DROCK"), TEXT("STONE"), TEXT("AQDIRT"),
		TEXT("SP_HOT"), TEXT("CRACKLE"), TEXT("REDWALL"), TEXT("SKIN"), TEXT("SKSNAKE"), TEXT("SKSPINE"), TEXT("SKULWALL"), TEXT("SLOPPY") }))
	{
		return 7;
	}
	if (StartsWithAny(N, { TEXT("NUKE"), TEXT("MIDGRATE"), TEXT("MIDBARS"), TEXT("MIDSPACE"), TEXT("MIDBRN") }))
	{
		return (int32)EDoom98Role::Metal; // nukage-stained steel; grates and bars keep their holes
	}
	if (StartsWithAny(N, { TEXT("BROVINE"), TEXT("GSTVINE"), TEXT("ASPHALT") }))
	{
		return (int32)EDoom98Role::Masonry;
	}
	if (StartsWithAny(N, { TEXT("A-CAMO"), TEXT("AMOD") }))
	{
		return (int32)EDoom98Role::Tech;
	}
	if (StartsWithAny(N, { TEXT("AQPIPE"), TEXT("BRNSMAL"), TEXT("A-RAIL") }))
	{
		return (int32)EDoom98Role::Metal;
	}
	if (StartsWithAny(N, { TEXT("A-BRBK"), TEXT("A-BRBRK") }))
	{
		return (int32)EDoom98Role::Masonry;
	}
	if (const EDoom98Role Known = RoleOf(Texture); Known != EDoom98Role::None)
	{
		return (int32)Known;
	}
	return (int32)EDoom98Role::Tech; // any other wall: tech panels (the detailing pass still leaves it alone)
	return (int32)RoleOf(Texture);
}

Doom98::FDetailStats Doom98::GenerateDetail(const FDoomMap& Map, FDoomGraphics& Gfx, const TSet<int32>& Movable, const TArray<FVector2f>& Heights,
	TMap<FName, ADoomLevel::FSectionData>& Out)
{
	using namespace Doom98DetailImpl;
	check(IsInGameThread()); // FDoomGraphics::Texture decodes a trim texture the map itself didn't use
	FDetailStats Stats;
	if (Heights.Num() != Map.Sectors.Num())
	{
		return Stats;
	}
	const FTrim Frame = FindTrim(FrameTextures(), Gfx, Out);
	const FTrim Nosing = FindTrim(NosingTextures(), Gfx, Out);
	auto IsDoor = [&](int32 Sector)
	{
		return Movable.Contains(Sector) && Heights[Sector].Y <= Heights[Sector].X; // shut in the WAD
	};

	for (const FDoomLine& L : Map.Lines)
	{
		if (L.Side[0] == INDEX_NONE || L.FrontSector == INDEX_NONE)
		{
			continue;
		}
		const FVector2f A = Map.V(L.V1), B = Map.V(L.V2);
		const float Len = FVector2f::Distance(A, B);
		if (Len < 16.f)
		{
			continue;
		}
		const FVector2f D = (B - A) / Len;
		const FVector2f Right(D.Y, -D.X); // a line's front side is on its right

		if (L.Side[1] == INDEX_NONE || L.BackSector == INDEX_NONE)
		{
			// a one-sided wall of a room that stays put, with nothing to press on it
			const int32 Sec = L.FrontSector;
			const float Floor = Heights[Sec].X, Ceiling = Heights[Sec].Y;
			if (L.Special != 0 || Movable.Contains(Sec) || Len < 32.f || Ceiling - Floor < 48.f)
			{
				continue;
			}
			// a computer wall: a holographic panel floating in front of it
			if (Map.Sides[L.Side[0]].Middle.ToString().StartsWith(TEXT("COMP"), ESearchCase::IgnoreCase) && Len >= 48.f && Ceiling - Floor >= 80.f)
			{
				const float Bottom = Floor + FMath::Min(HoloBottom, Ceiling - Floor - HoloHeight - 8.f);
				Panel(Out, HoloKey, (A + B) / 2, Right, HoloOut, FMath::Min(HoloWidth, Len - 8.f), Bottom, Bottom + HoloHeight, 0.f, 1.f, Sec, (float)(Stats.Holos % 7));
				++Stats.Holos;
			}
			const EDoom98Role Role = RoleOf(Map.Sides[L.Side[0]].Middle);
			if (Role == EDoom98Role::None)
			{
				continue;
			}
			const FRoleStyle& Style = StyleOf(Role);
			const bool bSky = FDoomGraphics::IsSkyFlat(Map.Sectors[Sec].CeilingPic);
			// trims run a depth past both ends, so two of them close an outside corner (at an inside
			// corner the extra length is behind the next wall)
			if (const FTrim Base = FindTrim(Style.Base, Gfx, Out))
			{
				Box(Base, A - D * BaseDepth, B + D * BaseDepth, Right, BaseDepth, Floor, Floor + BaseHeight, true, false, Sec);
				++Stats.Baseboards;
			}
			const bool bCornice = !bSky && Ceiling - Floor >= 96.f;
			if (bCornice)
			{
				if (const FTrim Top = FindTrim(Style.Top, Gfx, Out))
				{
					Box(Top, A - D * CorniceDepth, B + D * CorniceDepth, Right, CorniceDepth, Ceiling - CorniceHeight, Ceiling, false, true, Sec);
					++Stats.Cornices;
				}
			}
			if (Len >= 1.5f * PilasterSpacing && Ceiling - Floor >= 64.f)
			{
				if (const FTrim Post = FindTrim(Style.Post, Gfx, Out))
				{
					const int32 Bays = FMath::FloorToInt32(Len / PilasterSpacing);
					for (int32 k = 1; k < Bays; ++k)
					{
						const FVector2f C = A + D * (Len * k / Bays);
						Box(Post, C - D * (PilasterWidth / 2), C + D * (PilasterWidth / 2), Right, PilasterDepth, Floor, Ceiling, bSky, false, Sec);
						UE_LOG(LogDoomRender, Verbose, TEXT("'98 pilaster at (%.0f, %.0f), room side (%.0f, %.0f)"), C.X, C.Y, Right.X, Right.Y);
						++Stats.Pilasters;
					}
				}
			}
			continue;
		}

		const int32 F = L.FrontSector, Bk = L.BackSector;
		if (F == Bk)
		{
			continue;
		}
		const bool bFrontDoor = IsDoor(F), bBackDoor = IsDoor(Bk);
		if (bFrontDoor != bBackDoor)
		{
			// a door's face: a frame on the side of the room it opens to
			const int32 Door = bFrontDoor ? F : Bk, Room = bFrontDoor ? Bk : F;
			if (Movable.Contains(Room) || Len < 32.f)
			{
				continue;
			}
			// a door opens to 4 under the lowest ceiling around it
			float OpenTop = TNumericLimits<float>::Max();
			for (int32 Li : Map.Sectors[Door].Lines)
			{
				const FDoomLine& N = Map.Lines[Li];
				const int32 Other = N.FrontSector == Door ? N.BackSector : N.FrontSector;
				if (Other != INDEX_NONE && Other != Door)
				{
					OpenTop = FMath::Min(OpenTop, Heights[Other].Y - 4.f);
				}
			}
			const float Bottom = FMath::Max(Heights[Room].X, Heights[Door].X);
			const float Top = FMath::Min(OpenTop, Heights[Room].Y);
			if (!Frame || Top - Bottom < 32.f)
			{
				continue;
			}
			const FVector2f N = bFrontDoor ? -Right : Right; // into the room
			Box(Frame, A, A + D * JambWidth, N, FrameDepth, Bottom, Top, false, false, Room);
			Box(Frame, B - D * JambWidth, B, N, FrameDepth, Bottom, Top, false, false, Room);
			FTrim Lintel = Frame;
			Lintel.bHazard = true;
			Box(Lintel, A + D * JambWidth, B - D * JambWidth, N, FrameDepth, Top - LintelHeight, Top, false, true, Room);
			UE_LOG(LogDoomRender, Verbose, TEXT("'98 door frame at (%.0f, %.0f), room side (%.0f, %.0f), %.0f wide, %.0f to %.0f"),
				(A.X + B.X) / 2, (A.Y + B.Y) / 2, N.X, N.Y, Len, Bottom, Top);
			++Stats.DoorFrames;
			// a sign over the door, where the room's wall goes on above it
			if (Heights[Room].Y - Top >= SignHeight + 8.f && Len >= 48.f)
			{
				const int32 Row = Stats.Signs % NumSigns;
				Panel(Out, SignKey, (A + B) / 2, N, 0.8f, FMath::Min(SignWidth, Len - 8.f), Top + 4.f, Top + 4.f + SignHeight,
					(float)Row / NumSigns, (float)(Row + 1) / NumSigns, Room, 0.f);
				UE_LOG(LogDoomRender, Verbose, TEXT("'98 sign at (%.0f, %.0f), room side (%.0f, %.0f)"), (A.X + B.X) / 2, (A.Y + B.Y) / 2, N.X, N.Y);
				++Stats.Signs;
			}
			continue;
		}

		// a drop between two floors that stay put: a railing along its top edge
		const float Rise = FMath::Abs(Heights[F].X - Heights[Bk].X);
		if (Nosing && L.Special == 0 && !Movable.Contains(F) && !Movable.Contains(Bk) && Rise >= RailMinDrop && Len >= 48.f)
		{
			const bool bFrontUpper = Heights[F].X > Heights[Bk].X;
			const int32 Upper = bFrontUpper ? F : Bk;
			const FVector2f In = bFrontUpper ? Right : -Right; // onto the upper floor
			const float Edge = Heights[Upper].X;
			// only where a floor meant to be walked on meets the drop: a plated one, with headroom
			if (SurfaceRoleOf(Map.Sectors[Upper].FloorPic, true) == 5 && FMath::Min(Heights[F].Y, Heights[Bk].Y) - Edge >= RailHeight + 16.f)
			{
				FTrim Rail = Nosing;
				Rail.bYellow = true;
				const FVector2f A2 = A + In * 3.f, B2 = B + In * 3.f;
				Bar(Rail, A2, B2, In, RailThick, Edge + RailHeight - RailThick, Edge + RailHeight, Upper);
				Bar(Rail, A2, B2, In, RailThick, Edge + RailHeight * 0.5f - 1.f, Edge + RailHeight * 0.5f, Upper);
				const int32 Posts = FMath::Max(2, FMath::RoundToInt32(Len / RailPostSpacing) + 1);
				for (int32 k = 0; k < Posts; ++k)
				{
					const FVector2f C = A2 + D * (RailThick / 2 + (Len - RailThick) * k / (Posts - 1));
					Bar(Rail, C - D * (RailThick / 2), C + D * (RailThick / 2), In, RailThick, Edge, Edge + RailHeight - RailThick, Upper);
				}
				++Stats.Railings;
			}
		}

		// a step between two floors that stay put: a nosing on its edge
		if (Nosing && L.Special == 0 && !Movable.Contains(F) && !Movable.Contains(Bk) && Rise >= 4.f && Rise <= 24.f)
		{
			const bool bFrontLower = Heights[F].X < Heights[Bk].X;
			const int32 Lower = bFrontLower ? F : Bk;
			const float Edge = FMath::Max(Heights[F].X, Heights[Bk].X);
			if (Heights[Lower].Y - Edge >= 8.f) // not under a ceiling that comes down to the step
			{
				Box(Nosing, A, B, bFrontLower ? Right : -Right, NosingDepth, Edge - NosingHeight, Edge, true, true, Lower);
				++Stats.StepNosings;
			}
		}
	}
	return Stats;
}
