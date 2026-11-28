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
			IdleAnim = Idle;
			FireAnim = Fire;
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
