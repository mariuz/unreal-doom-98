#include "Doom98ViewModel.h"
#include "DoomPlayer.h"
#include "DoomWorld.h"
#include "DoomLevel.h"
#include "DoomMap.h"
#include "DoomAssets.h"
#include "DoomUE.h"
#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Animation/AnimSequence.h"
#include "DoomGameMode.h"
#include "DoomSettings.h"
#include "ReferenceSkeleton.h"
#include "Components/PoseableMeshComponent.h"
#include "Misc/CommandLine.h"

namespace Doom98ViewModelImpl
{
	using namespace UE::Geometry;

	// The model's space: centimetres from the camera, X forward, Y right, Z up. Everything stays
	// within the player's radius (48), so the gun never reaches into a wall the player touches.
	/** A colour as it should look on screen (the material works in linear light). */
	FLinearColor Seen(float R, float G, float B)
	{
		return FLinearColor(FMath::Pow(R, 2.2f), FMath::Pow(G, 2.2f), FMath::Pow(B, 2.2f));
	}
	const FLinearColor Steel = Seen(0.34f, 0.35f, 0.39f);
	const FLinearColor DarkSteel = Seen(0.19f, 0.19f, 0.22f);
	const FLinearColor GripBlack = Seen(0.13f, 0.11f, 0.10f);
	const FLinearColor Wood = Seen(0.46f, 0.28f, 0.15f);
	const FLinearColor Glove = Seen(0.50f, 0.35f, 0.22f);
	const FLinearColor Sleeve = Seen(0.27f, 0.33f, 0.24f);

	/** Collects flat-shaded, vertex-coloured faces into a dynamic mesh. */
	struct FBuilder
	{
		FDynamicMesh3 Mesh;
		FDynamicMeshNormalOverlay* Normals = nullptr;
		FDynamicMeshColorOverlay* Colors = nullptr;
		int32 Triangles = 0;
		bool bShade = true;

		FBuilder()
		{
			Mesh.EnableAttributes();
			Mesh.Attributes()->EnablePrimaryColors();
			Normals = Mesh.Attributes()->PrimaryNormals();
			Colors = Mesh.Attributes()->PrimaryColors();
		}

		/** A fixed light from above, behind and a little left, as the player sees the gun. */
		static float ShadeOf(const FVector3f& N)
		{
			static const FVector3f ToLight = FVector3f(-0.35f, -0.3f, 0.89f).GetSafeNormal();
			return 0.22f + 0.78f * FMath::Square(FMath::Clamp(FVector3f::DotProduct(N, ToLight) * 0.5f + 0.5f, 0.f, 1.f));
		}

		/** A convex polygon, its corners in order, each with its colour. */
		void Polygon(TConstArrayView<FVector3f> P, TConstArrayView<FLinearColor> C)
		{
			if (P.Num() < 3)
			{
				return;
			}
			FVector3f N = FVector3f::CrossProduct(P[2] - P[0], P[1] - P[0]).GetSafeNormal();
			if (N.IsNearlyZero())
			{
				N = FVector3f(0, 0, 1);
			}
			const float Shade = bShade ? ShadeOf(N) : 1.f;
			TArray<int32, TInlineAllocator<8>> V, NE, CE;
			for (int32 i = 0; i < P.Num(); ++i)
			{
				const FLinearColor Col = C[FMath::Min(i, C.Num() - 1)] * Shade;
				V.Add(Mesh.AppendVertex(FVector3d(P[i])));
				NE.Add(Normals->AppendElement(N));
				CE.Add(Colors->AppendElement(FVector4f(Col.R, Col.G, Col.B, 1.f)));
			}
			for (int32 i = 1; i + 1 < P.Num(); ++i)
			{
				const int32 Tri = Mesh.AppendTriangle(V[0], V[i], V[i + 1]);
				if (Tri >= 0)
				{
					Normals->SetTriangle(Tri, FIndex3i(NE[0], NE[i], NE[i + 1]));
					Colors->SetTriangle(Tri, FIndex3i(CE[0], CE[i], CE[i + 1]));
					++Triangles;
				}
			}
		}

		void Quad(const FVector3f& A, const FVector3f& B, const FVector3f& C, const FVector3f& D, const FLinearColor& Col)
		{
			const FVector3f P[4] = { A, B, C, D };
			Polygon(P, MakeArrayView(&Col, 1));
		}

		/**
		 * A six-sided solid between two rectangles: Back (4 corners: bottom left, bottom right, top
		 * right, top left, seen from behind) and Front, in the same order.
		 */
		void Hexahedron(const FVector3f Back[4], const FVector3f Front[4], const FLinearColor& Col)
		{
			Quad(Back[0], Back[3], Back[2], Back[1], Col);      // back, facing the player
			Quad(Front[0], Front[1], Front[2], Front[3], Col);  // front
			Quad(Back[3], Front[3], Front[2], Back[2], Col);    // top
			Quad(Back[0], Back[1], Front[1], Front[0], Col);    // bottom
			Quad(Back[0], Front[0], Front[3], Back[3], Col);    // left
			Quad(Back[1], Back[2], Front[2], Front[1], Col);    // right
		}

		void Box(const FVector3f& Min, const FVector3f& Max, const FLinearColor& Col)
		{
			const FVector3f Back[4] = { FVector3f(Min.X, Min.Y, Min.Z), FVector3f(Min.X, Max.Y, Min.Z), FVector3f(Min.X, Max.Y, Max.Z), FVector3f(Min.X, Min.Y, Max.Z) };
			const FVector3f Front[4] = { FVector3f(Max.X, Min.Y, Min.Z), FVector3f(Max.X, Max.Y, Min.Z), FVector3f(Max.X, Max.Y, Max.Z), FVector3f(Max.X, Min.Y, Max.Z) };
			Hexahedron(Back, Front, Col);
		}

		/** A box from A to B (its axis), Width across and Height up at each end. */
		void Beam(const FVector3f& A, const FVector3f& B, float Width, float Height, const FLinearColor& Col)
		{
			const FVector3f Axis = (B - A).GetSafeNormal();
			FVector3f Side = FVector3f::CrossProduct(FVector3f(0, 0, 1), Axis).GetSafeNormal();
			if (Side.IsNearlyZero())
			{
				Side = FVector3f(0, 1, 0);
			}
			const FVector3f Up = FVector3f::CrossProduct(Axis, Side);
			const FVector3f S = Side * Width * 0.5f, U = Up * Height * 0.5f;
			const FVector3f Back[4] = { A - S - U, A + S - U, A + S + U, A - S + U };
			const FVector3f Front[4] = { B - S - U, B + S - U, B + S + U, B - S + U };
			Hexahedron(Back, Front, Col);
		}

		/** A prism along X from X0 to X1, Sides around, centred at (Y, Z). */
		void Tube(float X0, float X1, float Y, float Z, float Radius, int32 Sides, const FLinearColor& Col, const FLinearColor& EndCol)
		{
			TArray<FVector3f, TInlineAllocator<12>> Back, Front;
			for (int32 i = 0; i < Sides; ++i)
			{
				const float A = 2.f * PI * (i + 0.5f) / Sides;
				const float PY = Y + FMath::Sin(A) * Radius, PZ = Z + FMath::Cos(A) * Radius;
				Back.Add(FVector3f(X0, PY, PZ));
				Front.Add(FVector3f(X1, PY, PZ));
			}
			for (int32 i = 0; i < Sides; ++i)
			{
				const int32 J = (i + 1) % Sides;
				Quad(Back[i], Back[J], Front[J], Front[i], Col);
			}
			TArray<FVector3f, TInlineAllocator<12>> BackCap;
			for (int32 i = Sides - 1; i >= 0; --i)
			{
				BackCap.Add(Back[i]);
			}
			Polygon(BackCap, MakeArrayView(&EndCol, 1));
			Polygon(Front, MakeArrayView(&EndCol, 1));
		}
	};

	struct FModel
	{
		FBuilder Body, Mover, Flash;
		FVector Offset = FVector::ZeroVector;   // where the gun sits from the camera
		FRotator Aim = FRotator::ZeroRotator;   // and how it points
		float SlideTravel = 0;                  // how far the mover slides back
	};

	/** A star of flame facing the player, at the muzzle. */
	void MuzzleFlash(FBuilder& B, const FVector3f& At, float Radius)
	{
		B.bShade = false;
		const FLinearColor Core(1.0f, 0.95f, 0.7f), Mid(1.0f, 0.7f, 0.2f), Tip(0.9f, 0.3f, 0.05f);
		const int32 Points = 6;
		for (int32 i = 0; i < Points; ++i)
		{
			const float A0 = 2.f * PI * i / Points, A1 = 2.f * PI * (i + 0.5f) / Points, A2 = 2.f * PI * (i + 1.f) / Points;
			auto Rim = [&](float A, float R) { return At + FVector3f(0, FMath::Sin(A) * R, FMath::Cos(A) * R); };
			const float Long = Radius * ((i & 1) ? 0.75f : 1.f);
			// a kite: centre, inner rim, the point, inner rim
			const FVector3f P[4] = { At, Rim(A0, Radius * 0.4f), Rim(A1, Long), Rim(A2, Radius * 0.4f) };
			const FLinearColor C[4] = { Core, Mid, Tip, Mid };
			B.Polygon(P, C);
		}
		// and a short cone forward, seen when the gun turns
		const FVector3f Nose = At + FVector3f(Radius * 0.9f, 0, 0);
		for (int32 i = 0; i < 4; ++i)
		{
			const float A0 = 2.f * PI * i / 4, A1 = 2.f * PI * (i + 1) / 4;
			const FVector3f P[3] = { Nose, At + FVector3f(0, FMath::Sin(A0), FMath::Cos(A0)) * Radius * 0.35f, At + FVector3f(0, FMath::Sin(A1), FMath::Cos(A1)) * Radius * 0.35f };
			const FLinearColor C[3] = { Tip, Core, Core };
			B.Polygon(P, C);
		}
	}

	/** A hand: a block for the fist and a forearm running off the bottom of the view. */
	void Hand(FBuilder& B, const FVector3f& FistMin, const FVector3f& FistMax, const FVector3f& Elbow)
	{
		B.Box(FistMin, FistMax, Glove);
		const FVector3f Wrist((FistMin.X + FistMax.X) * 0.5f, (FistMin.Y + FistMax.Y) * 0.5f, FistMin.Z + 0.6f);
		B.Beam(Wrist, Wrist + (Elbow - Wrist) * 0.22f, 3.6f, 3.4f, Glove); // the cuff
		B.Beam(Wrist + (Elbow - Wrist) * 0.2f, Elbow, 4.6f, 4.2f, Sleeve);
	}

	void BuildPistol(FModel& M)
	{
		M.Offset = FVector(29, 5, -6.8);
		M.Aim = FRotator(4, -4, 0);
		M.SlideTravel = 2.2f;
		FBuilder& B = M.Body;
		B.Box(FVector3f(-3.6f, -1.15f, 0), FVector3f(8.4f, 1.15f, 1.3f), DarkSteel);                 // frame
		B.Tube(8.4f, 9.3f, 0, 2.5f, 0.75f, 6, Steel, FLinearColor(0.02f, 0.02f, 0.02f));            // barrel's end
		{
			// the grip, raked back
			const FVector3f Back[4] = { FVector3f(-6.0f, -1.1f, -6.2f), FVector3f(-6.0f, 1.1f, -6.2f), FVector3f(-3.9f, 1.1f, 0), FVector3f(-3.9f, -1.1f, 0) };
			const FVector3f Front[4] = { FVector3f(-2.6f, -1.1f, -6.2f), FVector3f(-2.6f, 1.1f, -6.2f), FVector3f(-0.4f, 1.1f, 0), FVector3f(-0.4f, -1.1f, 0) };
			B.Hexahedron(Back, Front, GripBlack);
		}
		B.Box(FVector3f(-0.4f, -0.35f, -2.6f), FVector3f(3.2f, 0.35f, -2.2f), DarkSteel);            // trigger guard
		B.Box(FVector3f(2.8f, -0.35f, -2.6f), FVector3f(3.2f, 0.35f, 0), DarkSteel);
		// the hand around the grip, thumb on the left
		Hand(B, FVector3f(-6.6f, -1.9f, -6.0f), FVector3f(-1.6f, 1.9f, -1.4f), FVector3f(-13, 7, -26));
		B.Box(FVector3f(-4.2f, -2.2f, -1.6f), FVector3f(0.6f, -1.1f, -0.2f), Glove);

		FBuilder& S = M.Mover;                                                                       // the slide
		S.Box(FVector3f(-4.2f, -1.3f, 1.3f), FVector3f(8.6f, 1.3f, 3.7f), Steel);
		S.Box(FVector3f(-3.9f, -0.55f, 3.7f), FVector3f(-3.2f, 0.55f, 4.15f), DarkSteel);            // rear sight
		S.Box(FVector3f(7.6f, -0.2f, 3.7f), FVector3f(8.2f, 0.2f, 4.1f), DarkSteel);                 // front sight
		S.Box(FVector3f(-3.9f, -1.36f, 1.6f), FVector3f(-1.6f, 1.36f, 3.4f), DarkSteel);             // the slide's grooves

		MuzzleFlash(M.Flash, FVector3f(10.5f, 0, 2.5f), 3.4f);
	}

	void BuildShotgun(FModel& M)
	{
		M.Offset = FVector(15, 5.5, -9);
		M.Aim = FRotator(3.5, -5, 0);
		M.SlideTravel = 5.5f;
		FBuilder& B = M.Body;
		B.Box(FVector3f(-6, -1.6f, -1.8f), FVector3f(8, 1.6f, 2.3f), Steel);                         // receiver
		B.Box(FVector3f(-2, 1.6f, -0.2f), FVector3f(4, 1.75f, 1.2f), DarkSteel);                     // ejection port
		B.Tube(8, 29, 0, 1.2f, 1.0f, 8, Steel, FLinearColor(0.02f, 0.02f, 0.02f));                  // barrel
		B.Tube(8, 26, 0, -0.95f, 0.9f, 8, DarkSteel, DarkSteel);                                     // magazine tube
		B.Box(FVector3f(27.6f, -0.2f, 2.2f), FVector3f(28.4f, 0.2f, 2.7f), DarkSteel);               // bead
		{
			// the stock, dropping back out of view
			const FVector3f Back[4] = { FVector3f(-22, -1.4f, -8.5f), FVector3f(-22, 1.4f, -8.5f), FVector3f(-22, 1.4f, -2.5f), FVector3f(-22, -1.4f, -2.5f) };
			const FVector3f Front[4] = { FVector3f(-6, -1.5f, -1.8f), FVector3f(-6, 1.5f, -1.8f), FVector3f(-6, 1.5f, 2.0f), FVector3f(-6, -1.5f, 2.0f) };
			B.Hexahedron(Back, Front, Wood);
		}
		B.Box(FVector3f(-3, -0.3f, -3.4f), FVector3f(1.5f, 0.3f, -3.0f), DarkSteel);                 // trigger guard
		// the right hand on the stock's wrist
		Hand(B, FVector3f(-9.5f, -2.1f, -5.6f), FVector3f(-4.6f, 2.1f, -0.6f), FVector3f(-14, 9, -27));

		FBuilder& P = M.Mover;                                                                       // the pump, and the hand on it
		P.Tube(13, 22, 0, -1.0f, 1.75f, 8, Wood, Wood);
		Hand(P, FVector3f(14.5f, -2.5f, -3.6f), FVector3f(20.5f, 2.5f, -0.4f), FVector3f(4, -16, -24));

		MuzzleFlash(M.Flash, FVector3f(30.5f, 0, 1.2f), 5.2f);
	}

	/** The pose a weapon frame asks for. */
	struct FPose
	{
		float Kick = 0;    // back towards the player, cm
		float Pitch = 0;   // muzzle up, degrees
		float Roll = 0;
		float Slide = 0;   // the mover, 0..1
	};

	FPose PoseOf(const FString& Sprite, TCHAR Frame)
	{
		if (Sprite == TEXT("PISG"))
		{
			switch (Frame)
			{
			case 'B': return { 1.6f, 7.f, 0.f, 0.35f };
			case 'C': return { 2.6f, 13.f, 0.f, 1.f };
			default: return {};
			}
		}
		if (Sprite == TEXT("SHTG"))
		{
			switch (Frame)
			{
			case 'B': return { 3.2f, 10.f, -4.f, 0.f };
			case 'C': return { 1.5f, 15.f, -10.f, 0.55f };
			case 'D': return { 1.0f, 17.f, -12.f, 1.f };
			default: return {};
			}
		}
		return {};
	}

	/** The light on the weapon: the sector's, or in '98 the light sheet under the player's feet. */
	FLinearColor WeaponLight(const ADoomPlayer& P, const UDoomWorld& W)
	{
		const FDoomPlayerView& View = P.GetView();
		if (View.LightAmp > 0 || View.Invulnerability > 0)
		{
			return FLinearColor::White;
		}
		const int32 Sec = W.SectorAt(P.GetActorLocation());
		const FDoomMap* Map = W.GetMap();
		const bool bSector = Map && Map->Sectors.IsValidIndex(Sec);
		float Base = bSector ? Map->Sectors[Sec].Light / 255.f : 1.f;
		FLinearColor Glow(0, 0, 0, 0);
		if (const ADoomLevel* Level = W.GetLevel())
		{
			if (Level->HasLight98())
			{
				const FVector Here = P.GetActorLocation();
				const FLinearColor Sheet = Level->GetLight98().At(FVector2f(Here.X / Doom::Scale, -Here.Y / Doom::Scale));
				Base = Sheet.A + (bSector ? (Map->Sectors[Sec].Light - Map->Sectors[Sec].OriginalLight) / 255.f : 0.f);
				Glow = Sheet;
			}
		}
		Base = FMath::Clamp(Base + View.ExtraLight * 0.12f + 0.1f, 0.1f, 1.f);
		// the tint is a display value, as the HUD's is; the material multiplies linear colours
		const float Lin = FMath::Pow(Base, 2.2f);
		return FLinearColor(Lin + Glow.R, Lin + Glow.G, Lin + Glow.B, 1.f);
	}
}

UDoom98ViewModel::UDoom98ViewModel()
{
	PrimaryComponentTick.bCanEverTick = false;
}

FString UDoom98ViewModel::ModelFor(const FString& WeaponSprite)
{
	// Tools/Art98/make_models.py: the pistol and the shotgun by hand, the rest from VIEWS
	static const TMap<FString, FString> Names = { { TEXT("PISG"), TEXT("ViewPistol") }, { TEXT("SHTG"), TEXT("ViewShotgun") },
		{ TEXT("SHT2"), TEXT("ViewSuperShotgun") }, { TEXT("CHGG"), TEXT("ViewChaingun") }, { TEXT("MISG"), TEXT("ViewRocketLauncher") },
		{ TEXT("PLSG"), TEXT("ViewPlasma") }, { TEXT("BFGG"), TEXT("ViewBFG") }, { TEXT("SAWG"), TEXT("ViewChainsaw") }, { TEXT("PUNG"), TEXT("ViewFist") } };
	const FString* Found = Names.Find(WeaponSprite);
	return Found ? *Found : FString();
}

bool UDoom98ViewModel::HasModel(const FString& WeaponSprite)
{
	if (WeaponSprite == TEXT("PISG") || WeaponSprite == TEXT("SHTG"))
	{
		return true; // these two are built in code when their assets are missing
	}
	// the rest only as imported models: looked for once each
	static TMap<FString, bool> There;
	if (const bool* Known = There.Find(WeaponSprite))
	{
		return *Known;
	}
	const FString Name = ModelFor(WeaponSprite);
	const bool bThere = !Name.IsEmpty()
		&& LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/Doom/Models/%s/%s.%s"), *Name, *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet) != nullptr;
	There.Add(WeaponSprite, bThere);
	return bThere;
}

bool UDoom98ViewModel::IsFlashShown() const
{
	return bShown && (bRigged ? Playing == TEXT("Fire") && LastFlash != 0 : Flash && Flash->IsVisible());
}

UDynamicMeshComponent* UDoom98ViewModel::NewPart(const TCHAR* Name, UMaterialInstanceDynamic* Material)
{
	UDynamicMeshComponent* C = NewObject<UDynamicMeshComponent>(GetOwner(), MakeUniqueObjectName(GetOwner(), UDynamicMeshComponent::StaticClass(), FName(Name)), RF_Transient);
	C->SetupAttachment(this);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCollisionResponseToAllChannels(ECR_Ignore); // the project's own channels default to Block
	C->SetGenerateOverlapEvents(false);
	C->SetCastShadow(false);
	C->bAffectDistanceFieldLighting = false;
	C->SetOnlyOwnerSee(true);
	C->SetTangentsType(EDynamicMeshComponentTangentsMode::NoTangents);
	C->RegisterComponent();
	C->SetMaterial(0, Material);
	return C;
}

namespace Doom98HandsImpl
{
	const TCHAR* const RightHandPath = TEXT("/Game/XRMannequins/Meshes/SKM_MannyXR_right.SKM_MannyXR_right");
	const TCHAR* const LeftHandPath = TEXT("/Game/XRMannequins/Meshes/SKM_MannyXR_left.SKM_MannyXR_left");

	/** How Epic's hand closes on what it holds (the tuning switches in BuildHands change these, for looking). */
	struct FHandFit
	{
		/** The angle at the wrist between the back of the hand and the line to the grip's middle (degrees). */
		float Wrist = 32.f;
		/** How far off the palm the middle of the grip is, and how far past the knuckles' roots (cm). */
		float Depth = 3.2f;
		float Past = 0.5f;
		/** How far the fingers close (1: a fist), and the hand's size. */
		float Curl = 1.f;
		float Size = 1.f;
	};

	/** The joints of a finger, and how far each bends in a closed hand (degrees). */
	const TCHAR* const Fingers[] = { TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") };
	const float FingerBend[3] = { 58.f, 78.f, 46.f };
	const float ThumbBend[3] = { 22.f, 20.f, 34.f };
}

void UDoom98ViewModel::BuildHands(USkeletalMesh* WeaponMesh, bool bWrapped)
{
	using namespace Doom98HandsImpl;
	for (UPoseableMeshComponent* Old : Hands)
	{
		if (Old)
		{
			Old->DestroyComponent();
		}
	}
	Hands.Reset();
	if (!Rigged || !WeaponMesh)
	{
		return;
	}
	Rigged->ShowMaterialSection(1, 1, true, 0);
	static const bool bOwnHands = FParse::Param(FCommandLine::Get(), TEXT("ownhands"));
	// (the automation tests draw the model's own hands: Epic's are in no checkout but a machine that
	// copied them in, and the approved pictures must be the same everywhere)
	if (bOwnHands || GIsAutomationTesting || !GetDefault<UDoomSettings>()->bDoom98UnrealHands)
	{
		return;
	}
	USkeletalMesh* RightMesh = LoadObject<USkeletalMesh>(nullptr, RightHandPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	USkeletalMesh* LeftMesh = LoadObject<USkeletalMesh>(nullptr, LeftHandPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	UMaterialInterface* Material = DoomAssets::Doom98SkinMaterial();
	if (!RightMesh || !LeftMesh || !Material)
	{
		return; // the project hasn't Epic's hands (Tools/copy_unreal_hands.bat): the model's own
	}
	// where a skeleton's bones are at rest
	const auto AtRestOf = [](const FReferenceSkeleton& Skeleton)
	{
		TArray<FTransform> AtRest;
		AtRest.SetNum(Skeleton.GetNum());
		for (int32 i = 0; i < Skeleton.GetNum(); ++i)
		{
			const int32 Parent = Skeleton.GetParentIndex(i);
			AtRest[i] = Parent >= 0 ? Skeleton.GetRefBonePose()[i] * AtRest[Parent] : Skeleton.GetRefBonePose()[i];
		}
		return AtRest;
	};
	const FReferenceSkeleton& Weapon = WeaponMesh->GetRefSkeleton();
	const TArray<FTransform> WeaponAtRest = AtRestOf(Weapon);
	if (!HandSkin)
	{
		// one flat skin colour: the material shades it by the hand's own shape
		HandColour = UTexture2D::CreateTransient(2, 2, PF_B8G8R8A8);
		if (HandColour && HandColour->GetPlatformData() && HandColour->GetPlatformData()->Mips.Num() > 0)
		{
			FColor* Texels = (FColor*)HandColour->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
			for (int32 i = 0; i < 4; ++i)
			{
				Texels[i] = FColor(150, 100, 76, 255);
			}
			HandColour->GetPlatformData()->Mips[0].BulkData.Unlock();
			HandColour->SRGB = true;
			HandColour->UpdateResource();
		}
		HandSkin = UMaterialInstanceDynamic::Create(Material, this);
		HandSkin->SetTextureParameterValue(TEXT("Skin"), HandColour);
		HandSkin->SetScalarParameterValue(TEXT("UseSkin"), 1.f);
	}
	HandSkin->SetScalarParameterValue(TEXT("WrapOn"), 0.f);
	// -handwrist=deg -handdepth=cm -handpast=cm -handcurl=0..1.5 -handsize=: tuning, for looking
	FHandFit Fit;
	FParse::Value(FCommandLine::Get(), TEXT("-handwrist="), Fit.Wrist);
	FParse::Value(FCommandLine::Get(), TEXT("-handdepth="), Fit.Depth);
	FParse::Value(FCommandLine::Get(), TEXT("-handpast="), Fit.Past);
	FParse::Value(FCommandLine::Get(), TEXT("-handcurl="), Fit.Curl);
	FParse::Value(FCommandLine::Get(), TEXT("-handsize="), Fit.Size);
	for (const bool bLeft : { false, true })
	{
		const TCHAR* const Side = bLeft ? TEXT("l") : TEXT("r");
		const auto Named = [Side](const TCHAR* Bone) { return FName(*FString::Printf(TEXT("%s_%s"), Bone, Side)); };
		const int32 Wrist = Weapon.FindBoneIndex(Named(TEXT("hand")));
		const int32 Forearm = Weapon.FindBoneIndex(Named(TEXT("arm")));
		const int32 Grip = Weapon.FindBoneIndex(Named(TEXT("grip")));
		const int32 Axis = Weapon.FindBoneIndex(Named(TEXT("axis")));
		if (Wrist == INDEX_NONE || Forearm == INDEX_NONE || Grip == INDEX_NONE || Axis == INDEX_NONE)
		{
			continue;
		}
		USkeletalMesh* HandMesh = bLeft ? LeftMesh : RightMesh;
		const FReferenceSkeleton& HandSkeleton = HandMesh->GetRefSkeleton();
		const TArray<FTransform> HandAtRest = AtRestOf(HandSkeleton);
		const auto HandAt = [&](const TCHAR* Bone, FVector& Out)
		{
			const int32 Index = HandSkeleton.FindBoneIndex(Named(Bone));
			if (Index != INDEX_NONE)
			{
				Out = HandAtRest[Index].GetLocation();
			}
			return Index != INDEX_NONE;
		};
		// the hand's own directions, from where its bones are: out along the hand, across the knuckles, off the palm
		FVector HandWrist, Index1, Middle1, Middle3, Pinky1, Thumb3;
		if (!HandAt(TEXT("hand"), HandWrist) || !HandAt(TEXT("index_01"), Index1) || !HandAt(TEXT("middle_01"), Middle1)
			|| !HandAt(TEXT("middle_03"), Middle3) || !HandAt(TEXT("pinky_01"), Pinky1) || !HandAt(TEXT("thumb_03"), Thumb3))
		{
			continue;
		}
		const FVector Out = (Middle1 - HandWrist).GetSafeNormal();
		FVector Palm = FVector::CrossProduct(Out, (Index1 - Pinky1).GetSafeNormal()).GetSafeNormal();
		// the thumb's end is on the palm's side of the hand
		if (FVector::DotProduct(Thumb3 - Middle1, Palm) < 0)
		{
			Palm = -Palm;
		}
		const FVector Across = FVector::CrossProduct(Palm, Out);
		const FVector Knuckles = (Index1 + Middle1 + Pinky1) / 3.f;
		// the middle of what a closed hand holds: off the palm, a little past the knuckles' roots
		const FVector Holds = Knuckles + Palm * Fit.Depth + Out * Fit.Past;
		if (bWrapped)
		{
			// the cloth: from the wrist (and what there is of the arm) to a finger's width short of the
			// knuckles. One material for both hands: the left is the right mirrored across X, which the
			// wrapping's direction hardly has.
			HandSkin->SetVectorParameterValue(TEXT("WrapAt"), FLinearColor(0.f, HandWrist.Y, HandWrist.Z, 0.f));
			HandSkin->SetVectorParameterValue(TEXT("WrapAlong"), FLinearColor(0.f, Out.Y, Out.Z, 0.f));
			HandSkin->SetScalarParameterValue(TEXT("WrapTo"), FVector::DotProduct(Knuckles - HandWrist, Out) - 1.6f);
			HandSkin->SetScalarParameterValue(TEXT("WrapOn"), 1.f);
		}

		// on the weapon: the hand carries on from the forearm, across what is held
		const FVector GripAt = WeaponAtRest[Grip].GetLocation();
		const FVector Held = (WeaponAtRest[Axis].GetLocation() - GripAt).GetSafeNormal();
		const FVector FromArm = (GripAt - WeaponAtRest[Forearm].GetLocation()).GetSafeNormal();
		const FVector InPlane = (FromArm - Held * FVector::DotProduct(FromArm, Held)).GetSafeNormal();
		if (InPlane.IsNearlyZero() || Held.IsNearlyZero())
		{
			continue;
		}
		const FVector Other = FVector::CrossProduct(Held, InPlane);
		// tipped back at the wrist one way or the other: the way that leaves the wrist nearest where the model has it
		const float C = FMath::Cos(FMath::DegreesToRadians(Fit.Wrist)), Sn = FMath::Sin(FMath::DegreesToRadians(Fit.Wrist));
		FVector WantOut = InPlane, WantPalm = Other;
		float Best = BIG_NUMBER;
		for (const float Way : { 1.f, -1.f })
		{
			const FVector TryOut = InPlane * C - Other * Sn * Way, TryPalm = InPlane * Sn + Other * C * Way;
			// where that would put the wrist: back from the grip by what the hand holds
			const FVector ToHeld = Holds - HandWrist;
			const FVector TryWrist = GripAt - (TryOut * FVector::DotProduct(ToHeld, Out) + TryPalm * FVector::DotProduct(ToHeld, Palm)) * Fit.Size;
			const float Far = FVector::DistSquared(TryWrist, WeaponAtRest[Wrist].GetLocation());
			if (Far < Best)
			{
				Best = Far;
				WantOut = TryOut;
				WantPalm = TryPalm;
			}
		}
		const FVector WantAcross = FVector::CrossProduct(WantPalm, WantOut);
		UE_LOG(LogDoomRender, Verbose, TEXT("'98 hand %s: out %s across %s palm %s holds %s | held %s arm %s wantOut %s wantPalm %s wristOff %.1f"), Side,
			*Out.ToCompactString(), *Across.ToCompactString(), *Palm.ToCompactString(), *(Holds - HandWrist).ToCompactString(),
			*Held.ToCompactString(), *FromArm.ToCompactString(), *WantOut.ToCompactString(), *WantPalm.ToCompactString(), FMath::Sqrt(Best));
		// the turn that takes the hand's directions to the wanted ones, and the move that puts what it holds on the grip
		const FMatrix From(Out, Across, Palm, FVector::ZeroVector), To(WantOut, WantAcross, WantPalm, FVector::ZeroVector);
		const FQuat Turn = (From.GetTransposed() * To).ToQuat();
		const FTransform WantedMesh(Turn, GripAt - Turn.RotateVector(Holds * Fit.Size), FVector(Fit.Size));

		UPoseableMeshComponent* Hand = NewObject<UPoseableMeshComponent>(GetOwner(),
			MakeUniqueObjectName(GetOwner(), UPoseableMeshComponent::StaticClass(), bLeft ? TEXT("ViewModel98HandL") : TEXT("ViewModel98HandR")), RF_Transient);
		Hand->SetupAttachment(Rigged, Named(TEXT("hand")));
		Hand->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Hand->SetCollisionResponseToAllChannels(ECR_Ignore); // the project's own channels default to Block
		Hand->SetGenerateOverlapEvents(false);
		Hand->SetCastShadow(false);
		Hand->bAffectDistanceFieldLighting = false;
		Hand->SetOnlyOwnerSee(true);
		Hand->SetBoundsScale(8.f);
		Hand->SetRelativeTransform(WantedMesh.GetRelativeTransform(WeaponAtRest[Wrist]));
		Hand->RegisterComponent();
		Hand->SetSkinnedAssetAndUpdate(HandMesh, true);
		for (int32 i = 0; i < FMath::Max(Hand->GetNumMaterials(), 1); ++i)
		{
			Hand->SetMaterial(i, HandSkin);
		}
		// closed round what it holds: every finger joint turned about the knuckles' line, toward the palm
		if (Hand->BoneSpaceTransforms.Num() == HandSkeleton.GetNum())
		{
			FVector Hinge = Across;
			if (FVector::DotProduct(FQuat(Hinge, 0.3f).RotateVector(Out), Palm) < 0)
			{
				Hinge = -Hinge;
			}
			const auto Bend = [&](const TCHAR* Bone, const FVector& About, float Degrees)
			{
				const int32 Index = HandSkeleton.FindBoneIndex(Named(Bone));
				const int32 Parent = Index != INDEX_NONE ? HandSkeleton.GetParentIndex(Index) : INDEX_NONE;
				if (Parent != INDEX_NONE)
				{
					// in the hand's directions at rest, carried by the joints before it
					FTransform Local = HandSkeleton.GetRefBonePose()[Index];
					Local.SetRotation((HandAtRest[Parent].GetRotation().Inverse() * FQuat(About, FMath::DegreesToRadians(Degrees * Fit.Curl))
						* HandAtRest[Index].GetRotation()).GetNormalized());
					Hand->BoneSpaceTransforms[Index] = Local;
				}
			};
			for (const TCHAR* Finger : Fingers)
			{
				for (int32 Joint = 0; Joint < 3; ++Joint)
				{
					Bend(*FString::Printf(TEXT("%s_0%d"), Finger, Joint + 1), Hinge, FingerBend[Joint]);
				}
			}
			// the thumb closes on what is held: each joint turned whichever way brings its end nearer the
			// middle of the grip, the root about the hand's length, the others about the palm's own direction
			FVector Thumb1 = Thumb3, Thumb2 = Thumb3;
			HandAt(TEXT("thumb_01"), Thumb1);
			HandAt(TEXT("thumb_02"), Thumb2);
			const auto Toward = [&](const FVector& Joint, const FVector& About, float Degrees)
			{
				const FVector Reach = Thumb3 - Joint;
				const float Angle = FMath::DegreesToRadians(Degrees);
				const float Plus = FVector::DistSquared(Joint + FQuat(About, Angle).RotateVector(Reach), Holds);
				const float Minus = FVector::DistSquared(Joint + FQuat(-About, Angle).RotateVector(Reach), Holds);
				return Plus <= Minus ? About : -About;
			};
			Bend(TEXT("thumb_01"), Toward(Thumb1, Out, ThumbBend[0]), ThumbBend[0]);
			Bend(TEXT("thumb_02"), Toward(Thumb2, Palm, ThumbBend[1]), ThumbBend[1]);
			Bend(TEXT("thumb_03"), Toward(Thumb2, Palm, ThumbBend[2]), ThumbBend[2]);
			Hand->MarkRefreshTransformDirty();
			Hand->RefreshBoneTransforms();
		}
		Hands.Add(Hand);
	}
	if (Hands.Num() > 0)
	{
		Rigged->ShowMaterialSection(1, 1, false, 0); // the model's own hands give way
		UE_LOG(LogDoomRender, Log, TEXT("'98 view model: %d of Unreal's hands on it"), Hands.Num());
	}
}

void UDoom98ViewModel::Build(const FString& WeaponSprite)
{
	using namespace Doom98ViewModelImpl;
	// the rigged model first: /Game/Doom/Models/View<Weapon>, from Blender
	{
		const FString Name = ModelFor(WeaponSprite);
		auto Load = [&Name](const FString& Asset) { return FString::Printf(TEXT("/Game/Doom/Models/%s/%s.%s"), *Name, *Asset, *Asset); };
		USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, *Load(Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
		UAnimSequence* Idle = LoadObject<UAnimSequence>(nullptr, *Load(Name + TEXT("Armature_Idle")), nullptr, LOAD_NoWarn | LOAD_Quiet);
		UAnimSequence* Fire = LoadObject<UAnimSequence>(nullptr, *Load(Name + TEXT("Armature_Fire")), nullptr, LOAD_NoWarn | LOAD_Quiet);
		UMaterialInterface* SkinMaterial = Mesh && Idle && Fire ? DoomAssets::Doom98SkinMaterial() : nullptr;
		bRigged = SkinMaterial != nullptr;
		if (bRigged)
		{
			if (!Rigged)
			{
				Rigged = NewObject<USkeletalMeshComponent>(GetOwner(), MakeUniqueObjectName(GetOwner(), USkeletalMeshComponent::StaticClass(), TEXT("ViewModel98Rig")), RF_Transient);
				Rigged->SetupAttachment(this);
				Rigged->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Rigged->SetCollisionResponseToAllChannels(ECR_Ignore); // the project's own channels default to Block
				Rigged->SetGenerateOverlapEvents(false);
				Rigged->SetCastShadow(false);
				Rigged->bAffectDistanceFieldLighting = false;
				Rigged->SetOnlyOwnerSee(true);
				// the model is built around the eye; Blender's front (-Y) is the imported mesh's +Y, the camera looks along +X
				Rigged->SetRelativeRotation(FRotator(0, -90, 0));
				Rigged->SetAnimationMode(EAnimationMode::AnimationSingleNode);
				// always posed: it is in front of the camera whatever its bounds say
				Rigged->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
				Rigged->SetBoundsScale(4.f);
				Rigged->RegisterComponent();
				Skin = UMaterialInstanceDynamic::Create(SkinMaterial, this);
			}
			Rigged->SetSkeletalMesh(Mesh);
			for (int32 i = 0; i < FMath::Max(Rigged->GetNumMaterials(), 1); ++i)
			{
				Rigged->SetMaterial(i, Skin);
			}
			UTexture2D* Baked = LoadObject<UTexture2D>(nullptr, *Load(TEXT("T_") + Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (Baked)
			{
				Skin->SetTextureParameterValue(TEXT("Skin"), Baked);
			}
			Skin->SetScalarParameterValue(TEXT("UseSkin"), Baked ? 1.f : 0.f);
			// a weapon's finish: metal pitted finely and oiled (M_Doom98Skin)
			Skin->SetScalarParameterValue(TEXT("Bump"), 0.1f);
			Skin->SetScalarParameterValue(TEXT("BumpScale"), 7.f);
			Skin->SetScalarParameterValue(TEXT("Gloss"), 0.55f);
			IdleAnim = Idle;
			FireAnim = Fire;
			BuildHands(Mesh, Name == TEXT("ViewFist"));
			Rigged->PlayAnimation(IdleAnim, true);
			Playing = TEXT("Idle");
			LastFlash = 0;
			Built = WeaponSprite;
			Triangles = 0;
			const FBoxSphereBounds MeshBounds = Mesh->GetBounds();
			UE_LOG(LogDoomRender, Log, TEXT("'98 view model: %s, rigged (%s), bounds origin %s extent %s"), *WeaponSprite, *Name, *MeshBounds.Origin.ToString(), *MeshBounds.BoxExtent.ToString());
			return;
		}
	}
	if (WeaponSprite != TEXT("PISG") && WeaponSprite != TEXT("SHTG"))
	{
		return; // no model in code for the others: Doom's own picture
	}
	if (!Lit)
	{
		UMaterialInterface* Material = DoomAssets::Doom98ModelMaterial();
		if (!Material)
		{
			return;
		}
		Lit = UMaterialInstanceDynamic::Create(Material, this);
		Bright = UMaterialInstanceDynamic::Create(Material, this);
		Bright->SetVectorParameterValue(TEXT("Light"), FLinearColor::White);
		Body = NewPart(TEXT("ViewModel98Body"), Lit);
		Mover = NewPart(TEXT("ViewModel98Mover"), Lit);
		Flash = NewPart(TEXT("ViewModel98Flash"), Bright);
	}
	FModel Model;
	if (WeaponSprite == TEXT("PISG"))
	{
		BuildPistol(Model);
	}
	else
	{
		BuildShotgun(Model);
	}
	Triangles = Model.Body.Triangles + Model.Mover.Triangles + Model.Flash.Triangles;
	Body->SetMesh(MoveTemp(Model.Body.Mesh));
	Mover->SetMesh(MoveTemp(Model.Mover.Mesh));
	Flash->SetMesh(MoveTemp(Model.Flash.Mesh));
	Built = WeaponSprite;
	RestOffset = Model.Offset;
	RestAim = Model.Aim;
	SlideTravel = Model.SlideTravel;
	Kick = Pitch = Roll = Slide = 0.f;
	UE_LOG(LogDoomRender, Log, TEXT("'98 view model: %s, %d triangles"), *WeaponSprite, Triangles);
}

void UDoom98ViewModel::Update(const ADoomPlayer& Player, const UDoomWorld* World, bool bShow, float DeltaSeconds)
{
	using namespace Doom98ViewModelImpl;
	const FDoomPlayerView& View = Player.GetView();
	bShow = bShow && HasModel(View.WeaponSprite);
	if (bShow && Built != View.WeaponSprite)
	{
		Build(View.WeaponSprite);
	}
	bShow = bShow && (bRigged ? Rigged != nullptr : Body != nullptr) && Built == View.WeaponSprite;
	bShown = bShow;
	if (Body)
	{
		Body->SetVisibility(bShow && !bRigged);
		Mover->SetVisibility(bShow && !bRigged);
		Flash->SetVisibility(bShow && !bRigged && View.FlashFrame != 0);
	}
	if (Rigged)
	{
		Rigged->SetVisibility(bShow && bRigged);
		for (UPoseableMeshComponent* Hand : Hands)
		{
			if (Hand)
			{
				Hand->SetVisibility(bShow && bRigged);
			}
		}
	}
	if (!bShow)
	{
		return;
	}
	// Doom raises the weapon from 128 to 32 and bobs it in 320x200 pixels
	const float Down = FMath::Max(View.WeaponY - 32.f, 0.f) * 0.26f;
	if (bRigged)
	{
		// Fire from its start each time Doom's flash comes up; Idle again when it has played out
		// (a fist and a saw have no flash: they play while Doom's attack frames show; a held trigger
		// starts a short Fire again when it has played out)
		const bool bFinished = Playing == TEXT("Fire") && !Rigged->IsPlaying();
		const bool bFist = Built == TEXT("PUNG"), bSaw = Built == TEXT("SAWG");
		const bool bStriking = bFist ? View.WeaponFrame != 'A' : View.WeaponFrame == 'A' || View.WeaponFrame == 'B';
		const bool bStart = bFist || bSaw ? bStriking && (Playing != TEXT("Fire") || bFinished) : View.FlashFrame != 0 && (LastFlash == 0 || bFinished);
		if (bStart)
		{
			Rigged->PlayAnimation(FireAnim, false);
			Playing = TEXT("Fire");
		}
		else if (Playing == TEXT("Fire") && !Rigged->IsPlaying())
		{
			Rigged->PlayAnimation(IdleAnim, true);
			Playing = TEXT("Idle");
		}
		LastFlash = View.FlashFrame;
		// the screenshot tests stop Doom's clock and compare pixels: the pose holds still with it
		const ADoomGameMode* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<ADoomGameMode>() : nullptr;
		Rigged->GlobalAnimRateScale = GameMode && GameMode->bClockStopped ? 0.f : 1.f;
		SetRelativeLocationAndRotation(FVector(0, View.BobX * 0.09f, -Down - View.BobY * 0.09f), FRotator::ZeroRotator);
		if (World && Skin)
		{
			Skin->SetVectorParameterValue(TEXT("Light"), WeaponLight(Player, *World));
			if (HandSkin)
			{
				HandSkin->SetVectorParameterValue(TEXT("Light"), WeaponLight(Player, *World));
			}
		}
		return;
	}
	// ease towards the frame's pose: Doom's frames last 4 to 7 tics, the model moves between them
	const FPose Target = PoseOf(Built, (TCHAR)View.WeaponFrame);
	const float Alpha = 1.f - FMath::Exp(-DeltaSeconds * 22.f);
	Kick = FMath::Lerp(Kick, Target.Kick, Alpha);
	Pitch = FMath::Lerp(Pitch, Target.Pitch, Alpha);
	Roll = FMath::Lerp(Roll, Target.Roll, Alpha);
	Slide = FMath::Lerp(Slide, Target.Slide, Alpha);

	// Doom raises the weapon from 128 to 32 and bobs it in 320x200 pixels
	const float Lowered = FMath::Max(View.WeaponY - 32.f, 0.f) * 0.26f;
	const FVector Place = RestOffset + FVector(-Kick, View.BobX * 0.09f, -Lowered - View.BobY * 0.09f);
	SetRelativeLocationAndRotation(Place, FRotator(RestAim.Pitch + Pitch, RestAim.Yaw, RestAim.Roll + Roll));
	Mover->SetRelativeLocation(FVector(-Slide * SlideTravel, 0, 0));
	if (Flash->IsVisible())
	{
		Flash->SetRelativeRotation(FRotator(0, 0, View.FlashFrame * 47.f)); // each flash frame a different turn
	}
	if (World)
	{
		Lit->SetVectorParameterValue(TEXT("Light"), WeaponLight(Player, *World));
	}
}
