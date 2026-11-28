#include "Doom98ThingModel.h"
#include "DoomThing.h"
#include "DoomWorld.h"
#include "DoomLevel.h"
#include "DoomMap.h"
#include "DoomInfo.h"
#include "DoomAssets.h"
#include "DoomSpriteComponent.h"
#include "DoomUE.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Components/CapsuleComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"

namespace Doom98ThingModelImpl
{
	/** As the monsters: Blender's front comes out of the import as the mesh's +Y; the actor faces +X. */
	constexpr float PropYawOffset = -90.f;
	/** A pickup floats this far over the floor and rises and falls by this much (map units). */
	constexpr float Hover = 4.f, Bob = 1.5f;
	/** Tics for a pickup's whole turn. */
	constexpr float TurnTics = 140.f;

	template <typename T>
	T* LoadPropAsset(const FString& Name, const FString& Asset)
	{
		return LoadObject<T>(nullptr, *FString::Printf(TEXT("/Game/Doom/Models/%s/%s.%s"), *Name, *Asset, *Asset), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

UDoom98ThingModel::UDoom98ThingModel()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCollisionResponseToAllChannels(ECR_Ignore); // the project's own channels default to Block
	SetGenerateOverlapEvents(false);
	SetCastShadow(false);
	bAffectDistanceFieldLighting = false;
	VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
}

float UDoom98ThingModel::HeightFor(const FString& ThingName)
{
	// Tools/Art98/make_models.py's PROPS, and how tall each stands in the map
	static const TMap<FString, float> Heights = {
		{ TEXT("Barrel"), 34.f },
		{ TEXT("Stimpack"), 12.f }, { TEXT("Medikit"), 16.f }, { TEXT("HealthBonus"), 16.f }, { TEXT("ArmorBonus"), 14.f },
		{ TEXT("GreenArmor"), 24.f }, { TEXT("BlueArmor"), 24.f },
		{ TEXT("Clip"), 12.f }, { TEXT("BoxOfBullets"), 14.f }, { TEXT("Shells"), 10.f }, { TEXT("BoxOfShells"), 12.f },
		{ TEXT("Rocket"), 22.f }, { TEXT("BoxOfRockets"), 16.f }, { TEXT("Cell"), 14.f }, { TEXT("CellPack"), 18.f }, { TEXT("Backpack"), 24.f },
		{ TEXT("BlueCard"), 16.f }, { TEXT("YellowCard"), 16.f }, { TEXT("RedCard"), 16.f },
		{ TEXT("BlueSkull"), 16.f }, { TEXT("YellowSkull"), 16.f }, { TEXT("RedSkull"), 16.f },
		{ TEXT("Shotgun"), 14.f }, { TEXT("SuperShotgun"), 14.f }, { TEXT("Chaingun"), 16.f }, { TEXT("RocketLauncher"), 16.f },
		{ TEXT("PlasmaGun"), 16.f }, { TEXT("BFG9000"), 20.f }, { TEXT("Chainsaw"), 14.f },
		{ TEXT("Soulsphere"), 24.f }, { TEXT("Megasphere"), 24.f }, { TEXT("Berserk"), 16.f },
		{ TEXT("FloorLamp"), 48.f }, { TEXT("TallTechLamp"), 80.f }, { TEXT("ShortTechLamp"), 60.f }, { TEXT("TechColumn"), 128.f } };
	const float* Found = Heights.Find(ThingName);
	return Found ? *Found : 0.f;
}

UDoom98ThingModel* UDoom98ThingModel::Attach(ADoomThing& Thing)
{
	using namespace Doom98ThingModelImpl;
	const FDoomThingDef* Def = Thing.GetDef();
	const float Height = Def ? HeightFor(Def->Name) : 0.f;
	if (Height <= 0.f || !Thing.GetCapsule() || (Def->Flags & EThingFlag::Hanging))
	{
		return nullptr;
	}
	if (UDoom98ThingModel* Existing = Thing.FindComponentByClass<UDoom98ThingModel>())
	{
		return Existing;
	}
	static TSet<FString> Missing; // looked for once: a build without the models keeps the sprites
	if (Missing.Contains(Def->Name))
	{
		return nullptr;
	}
	USkeletalMesh* Mesh = LoadPropAsset<USkeletalMesh>(Def->Name, Def->Name);
	UMaterialInterface* Material = Mesh ? DoomAssets::Doom98SkinMaterial() : nullptr;
	if (!Mesh || !Material)
	{
		Missing.Add(Def->Name);
		UE_LOG(LogDoomRender, Log, TEXT("'98 thing model: none for %s (Tools/Art98/make_models.py -- --props, then -run=DoomContent -models98): its sprite instead"), *Def->Name);
		return nullptr;
	}
	UDoom98ThingModel* Model = NewObject<UDoom98ThingModel>(&Thing, TEXT("Model98"), RF_Transient);
	Model->SetupAttachment(Thing.GetCapsule());
	Model->SetSkeletalMesh(Mesh);
	const float MeshHeight = FMath::Max(Mesh->GetBounds().BoxExtent.Z * 2.f, 1.f);
	Model->SetRelativeScale3D(FVector(Height * Doom::Scale / MeshHeight));
	Model->bTurns = (Def->Flags & EThingFlag::Pickup) != 0;
	Model->bFullBright = (Def->Flags & EThingFlag::FullBright) != 0;
	Model->RestZ = -Thing.GetCapsule()->GetScaledCapsuleHalfHeight() + (Model->bTurns ? Hover * Doom::Scale : 0.f);
	Model->SetRelativeLocation(FVector(0, 0, Model->RestZ));
	Model->SetRelativeRotation(FRotator(0, PropYawOffset, 0));
	const FVector At = Thing.GetActorLocation();
	Model->Phase = FMath::Frac(FMath::Abs(At.X * 0.0137f + At.Y * 0.0071f));
	Model->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	Model->Skin = UMaterialInstanceDynamic::Create(Material, Model);
	if (UTexture2D* Baked = LoadPropAsset<UTexture2D>(Def->Name, TEXT("T_") + Def->Name))
	{
		Model->Skin->SetTextureParameterValue(TEXT("Skin"), Baked);
		Model->Skin->SetScalarParameterValue(TEXT("UseSkin"), 1.f);
	}
	for (int32 i = 0; i < FMath::Max(Model->GetNumMaterials(), 1); ++i)
	{
		Model->SetMaterial(i, Model->Skin);
	}
	Model->SetVisibility(false);
	Model->RegisterComponent();
	return Model;
}

void UDoom98ThingModel::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	using namespace Doom98ThingModelImpl;
	const ADoomThing* Thing = Cast<ADoomThing>(GetOwner());
	const UDoomWorld* World = Thing ? Thing->GetDoomWorld() : nullptr;
	static const bool bNoModels = FParse::Param(FCommandLine::Get(), TEXT("nomodels"));
	// whole things only: a burst barrel is its sprite's explosion
	const bool bShow = World && World->IsLook98() && !bNoModels && !Thing->IsDead();
	if (bShow != bModelShown)
	{
		bModelShown = bShow;
		SetVisibility(bShow);
		if (UDoomSpriteComponent* Sprite = Thing ? Thing->GetSprite() : nullptr)
		{
			Sprite->SetHiddenInGame(bShow); // its own visibility stays the sprite code's
		}
		LastTic = -1;
		Frames = 0;
	}
	if (bModelShown)
	{
		const int32 Tic = World->GetTic();
		if (bTurns && Tic != LastTic)
		{
			// by Doom's clock, so a stopped clock holds the picture still
			const float Turn = FMath::Frac(Tic / TurnTics + Phase);
			SetRelativeLocationAndRotation(FVector(0, 0, RestZ + FMath::Sin(Turn * 4.f * PI) * Bob * Doom::Scale), FRotator(0, PropYawOffset + Turn * 360.f, 0));
		}
		LastTic = Tic;
		// the light where it stands, looked up now and then: things mostly stay where they are
		if (Frames++ % 12 == 0)
		{
			FLinearColor Light = FLinearColor::White;
			const FDoomMap* Map = World->GetMap();
			const int32 Sector = World->SectorAt(Thing->GetActorLocation());
			if (!bFullBright && Map && Map->Sectors.IsValidIndex(Sector))
			{
				float Base = Map->Sectors[Sector].Light / 255.f;
				FLinearColor Glow(0, 0, 0, 0);
				const ADoomLevel* Level = World->GetLevel();
				if (Level && Level->HasLight98())
				{
					const FLinearColor Sheet = Level->GetLight98().At(Doom::ToDoom2D(Thing->GetActorLocation()));
					Base = Sheet.A + (Map->Sectors[Sector].Light - Map->Sectors[Sector].OriginalLight) / 255.f;
					Glow = Sheet;
				}
				const float Lin = FMath::Pow(FMath::Clamp(Base + 0.08f, 0.06f, 1.f), 2.2f);
				Light = FLinearColor(Lin + Glow.R, Lin + Glow.G, Lin + Glow.B, 1.f);
			}
			if (Skin && !Light.Equals(LastLight, 0.004f))
			{
				LastLight = Light;
				Skin->SetVectorParameterValue(TEXT("Light"), Light);
			}
		}
	}
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}
