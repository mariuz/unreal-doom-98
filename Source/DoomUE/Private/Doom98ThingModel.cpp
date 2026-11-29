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

bool UDoom98ThingModel::ModelFor(const FString& ThingName, FString& OutModel, float& OutSize, bool& bOutWide)
{
	// PROPS in Tools/Art98/make_models.py. A thing, its model (several things share some) and how tall
	// it stands in the map; the last: how wide it lies instead (what is flat on the floor).
	struct FProp { const TCHAR* Model; float Size; bool bWide; };
	static const TMap<FString, FProp> Props = {
		{ TEXT("Barrel"), { TEXT("Barrel"), 34.f, false } }, { TEXT("Stimpack"), { TEXT("Stimpack"), 12.f, false } },
		{ TEXT("Medikit"), { TEXT("Medikit"), 16.f, false } }, { TEXT("HealthBonus"), { TEXT("HealthBonus"), 16.f, false } },
		{ TEXT("ArmorBonus"), { TEXT("ArmorBonus"), 14.f, false } }, { TEXT("GreenArmor"), { TEXT("GreenArmor"), 24.f, false } },
		{ TEXT("BlueArmor"), { TEXT("BlueArmor"), 24.f, false } }, { TEXT("Clip"), { TEXT("Clip"), 12.f, false } },
		{ TEXT("BoxOfBullets"), { TEXT("BoxOfBullets"), 14.f, false } }, { TEXT("Shells"), { TEXT("Shells"), 10.f, false } },
		{ TEXT("BoxOfShells"), { TEXT("BoxOfShells"), 12.f, false } }, { TEXT("Rocket"), { TEXT("Rocket"), 22.f, false } },
		{ TEXT("BoxOfRockets"), { TEXT("BoxOfRockets"), 16.f, false } }, { TEXT("Cell"), { TEXT("Cell"), 14.f, false } },
		{ TEXT("CellPack"), { TEXT("CellPack"), 18.f, false } }, { TEXT("Backpack"), { TEXT("Backpack"), 24.f, false } },
		{ TEXT("BlueCard"), { TEXT("BlueCard"), 16.f, false } }, { TEXT("YellowCard"), { TEXT("YellowCard"), 16.f, false } },
		{ TEXT("RedCard"), { TEXT("RedCard"), 16.f, false } }, { TEXT("BlueSkull"), { TEXT("BlueSkull"), 16.f, false } },
		{ TEXT("YellowSkull"), { TEXT("YellowSkull"), 16.f, false } }, { TEXT("RedSkull"), { TEXT("RedSkull"), 16.f, false } },
		{ TEXT("Shotgun"), { TEXT("Shotgun"), 14.f, false } }, { TEXT("SuperShotgun"), { TEXT("SuperShotgun"), 14.f, false } },
		{ TEXT("Chaingun"), { TEXT("Chaingun"), 16.f, false } }, { TEXT("RocketLauncher"), { TEXT("RocketLauncher"), 16.f, false } },
		{ TEXT("PlasmaGun"), { TEXT("PlasmaGun"), 16.f, false } }, { TEXT("BFG9000"), { TEXT("BFG9000"), 20.f, false } },
		{ TEXT("Chainsaw"), { TEXT("Chainsaw"), 14.f, false } }, { TEXT("Soulsphere"), { TEXT("Soulsphere"), 24.f, false } },
		{ TEXT("Megasphere"), { TEXT("Megasphere"), 24.f, false } }, { TEXT("Berserk"), { TEXT("Berserk"), 16.f, false } },
		{ TEXT("Invulnerability"), { TEXT("Invulnerability"), 24.f, false } }, { TEXT("Invisibility"), { TEXT("Invisibility"), 24.f, false } },
		{ TEXT("RadiationSuit"), { TEXT("RadiationSuit"), 30.f, false } }, { TEXT("ComputerMap"), { TEXT("ComputerMap"), 20.f, false } },
		{ TEXT("LightAmp"), { TEXT("LightAmp"), 14.f, false } }, { TEXT("FloorLamp"), { TEXT("FloorLamp"), 48.f, false } },
		{ TEXT("TallTechLamp"), { TEXT("TallTechLamp"), 80.f, false } }, { TEXT("ShortTechLamp"), { TEXT("ShortTechLamp"), 60.f, false } },
		{ TEXT("TechColumn"), { TEXT("TechColumn"), 128.f, false } }, { TEXT("Candle"), { TEXT("Candle"), 14.f, false } },
		{ TEXT("Candelabra"), { TEXT("Candelabra"), 60.f, false } }, { TEXT("BurningBarrel"), { TEXT("BurningBarrel"), 44.f, false } },
		{ TEXT("EvilEye"), { TEXT("EvilEye"), 54.f, false } }, { TEXT("FloatingSkull"), { TEXT("FloatingSkull"), 44.f, false } },
		{ TEXT("Stalagmite"), { TEXT("Stalagmite"), 40.f, false } }, { TEXT("TallBlueTorch"), { TEXT("TorchTallBlue"), 72.f, false } },
		{ TEXT("TallGreenTorch"), { TEXT("TorchTallGreen"), 72.f, false } }, { TEXT("TallRedTorch"), { TEXT("TorchTallRed"), 72.f, false } },
		{ TEXT("ShortBlueTorch"), { TEXT("TorchShortBlue"), 48.f, false } }, { TEXT("ShortGreenTorch"), { TEXT("TorchShortGreen"), 48.f, false } },
		{ TEXT("ShortRedTorch"), { TEXT("TorchShortRed"), 48.f, false } }, { TEXT("TallGreenPillar"), { TEXT("PillarGreen"), 52.f, false } },
		{ TEXT("ShortGreenPillar"), { TEXT("PillarGreen"), 40.f, false } }, { TEXT("TallRedPillar"), { TEXT("PillarRed"), 52.f, false } },
		{ TEXT("ShortRedPillar"), { TEXT("PillarRed"), 40.f, false } }, { TEXT("PillarWithHeart"), { TEXT("PillarHeart"), 46.f, false } },
		{ TEXT("PillarWithSkull"), { TEXT("PillarSkull"), 48.f, false } }, { TEXT("BurntTree"), { TEXT("TreeBurnt"), 72.f, false } },
		{ TEXT("BigTree"), { TEXT("TreeBig"), 110.f, false } }, { TEXT("ImpaledHuman"), { TEXT("PoleBody"), 64.f, false } },
		{ TEXT("TwitchingImpaled"), { TEXT("PoleBody"), 64.f, false } }, { TEXT("SkullOnPole"), { TEXT("PoleSkull"), 56.f, false } },
		{ TEXT("SkullKebab"), { TEXT("PoleSkulls"), 60.f, false } }, { TEXT("PileOfSkulls"), { TEXT("SkullPile"), 28.f, false } },
		{ TEXT("HangingVictim"), { TEXT("HangingBody"), 68.f, false } }, { TEXT("HangingArmsOut"), { TEXT("HangingBody"), 84.f, false } },
		{ TEXT("HangingOneLegged"), { TEXT("HangingBody"), 84.f, false } }, { TEXT("HangingPair"), { TEXT("HangingBody"), 68.f, false } },
		{ TEXT("HangingLeg"), { TEXT("HangingBody"), 52.f, false } }, { TEXT("HangingArmsOutNB"), { TEXT("HangingBody"), 84.f, false } },
		{ TEXT("HangingPairNB"), { TEXT("HangingBody"), 68.f, false } }, { TEXT("HangingOneLeggedNB"), { TEXT("HangingBody"), 52.f, false } },
		{ TEXT("HangingLegNB"), { TEXT("HangingBody"), 52.f, false } }, { TEXT("HangingVictimNB"), { TEXT("HangingBody"), 68.f, false } },
		{ TEXT("HangingGuts1"), { TEXT("HangingBody"), 88.f, false } }, { TEXT("HangingGuts2"), { TEXT("HangingBody"), 88.f, false } },
		{ TEXT("HangingTorso1"), { TEXT("HangingBody"), 64.f, false } }, { TEXT("HangingTorso2"), { TEXT("HangingBody"), 64.f, false } },
		{ TEXT("HangingTorso3"), { TEXT("HangingBody"), 64.f, false } }, { TEXT("HangingTorso4"), { TEXT("HangingBody"), 64.f, false } },
		{ TEXT("BloodyMess"), { TEXT("Remains"), 44.f, true } }, { TEXT("BloodyMess2"), { TEXT("Remains"), 44.f, true } },
		{ TEXT("DeadPlayer"), { TEXT("Remains"), 44.f, true } }, { TEXT("DeadZombieman"), { TEXT("Remains"), 44.f, true } },
		{ TEXT("DeadShotgunGuy"), { TEXT("Remains"), 44.f, true } }, { TEXT("DeadImp"), { TEXT("Remains"), 44.f, true } },
		{ TEXT("DeadDemon"), { TEXT("Remains"), 52.f, true } }, { TEXT("DeadCacodemon"), { TEXT("Remains"), 56.f, true } },
		{ TEXT("DeadLostSoul"), { TEXT("Remains"), 28.f, true } }, { TEXT("BrainStem"), { TEXT("Remains"), 24.f, true } },
		{ TEXT("PoolOfBlood"), { TEXT("BloodPool"), 44.f, true } }, { TEXT("PoolOfBlood2"), { TEXT("BloodPool"), 36.f, true } },
		{ TEXT("PoolOfBlood3"), { TEXT("BloodPool"), 28.f, true } } };
	const FProp* Found = Props.Find(ThingName);
	if (!Found)
	{
		return false;
	}
	OutModel = Found->Model;
	OutSize = Found->Size;
	bOutWide = Found->bWide;
	return true;
}

float UDoom98ThingModel::HeightFor(const FString& ThingName)
{
	FString Model;
	float Size = 0.f;
	bool bWide = false;
	return ModelFor(ThingName, Model, Size, bWide) ? Size : 0.f;
}

UDoom98ThingModel* UDoom98ThingModel::Attach(ADoomThing& Thing)
{
	using namespace Doom98ThingModelImpl;
	const FDoomThingDef* Def = Thing.GetDef();
	FString ModelName;
	float Height = 0.f;
	bool bWide = false;
	if (!Def || !ModelFor(Def->Name, ModelName, Height, bWide) || !Thing.GetCapsule())
	{
		return nullptr;
	}
	if (UDoom98ThingModel* Existing = Thing.FindComponentByClass<UDoom98ThingModel>())
	{
		return Existing;
	}
	static TSet<FString> Missing; // looked for once: a build without the models keeps the sprites
	if (Missing.Contains(ModelName))
	{
		return nullptr;
	}
	USkeletalMesh* Mesh = LoadPropAsset<USkeletalMesh>(ModelName, ModelName);
	UMaterialInterface* Material = Mesh ? DoomAssets::Doom98SkinMaterial() : nullptr;
	if (!Mesh || !Material)
	{
		Missing.Add(ModelName);
		UE_LOG(LogDoomRender, Log, TEXT("'98 thing model: none for %s (Tools/Art98/make_models.py -- --props, then -run=DoomContent -models98): its sprite instead"), *Def->Name);
		return nullptr;
	}
	UDoom98ThingModel* Model = NewObject<UDoom98ThingModel>(&Thing, TEXT("Model98"), RF_Transient);
	Model->SetupAttachment(Thing.GetCapsule());
	Model->SetSkeletalMesh(Mesh);
	// to its height in the map, or to its width for what lies flat
	const FVector Extent = Mesh->GetBounds().BoxExtent;
	const float MeshSize = FMath::Max((bWide ? FMath::Max(Extent.X, Extent.Y) : Extent.Z) * 2.f, 1.f);
	const float ModelScale = Height * Doom::Scale / MeshSize;
	Model->SetRelativeScale3D(FVector(ModelScale));
	Model->bTurns = (Def->Flags & EThingFlag::Pickup) != 0;
	Model->bFullBright = (Def->Flags & EThingFlag::FullBright) != 0;
	// on the floor (a pickup a little over it), or hung with its top at the ceiling
	const float HalfHeight = Thing.GetCapsule()->GetScaledCapsuleHalfHeight();
	Model->RestZ = (Def->Flags & EThingFlag::Hanging) ? HalfHeight - Extent.Z * 2.f * ModelScale : -HalfHeight + (Model->bTurns ? Hover * Doom::Scale : 0.f);
	Model->SetRelativeLocation(FVector(0, 0, Model->RestZ));
	Model->SetRelativeRotation(FRotator(0, PropYawOffset, 0));
	const FVector At = Thing.GetActorLocation();
	Model->Phase = FMath::Frac(FMath::Abs(At.X * 0.0137f + At.Y * 0.0071f));
	Model->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	Model->Skin = UMaterialInstanceDynamic::Create(Material, Model);
	if (UTexture2D* Baked = LoadPropAsset<UTexture2D>(ModelName, TEXT("T_") + ModelName))
	{
		Model->Skin->SetTextureParameterValue(TEXT("Skin"), Baked);
		Model->Skin->SetScalarParameterValue(TEXT("UseSkin"), 1.f);
	}
	for (int32 i = 0; i < FMath::Max(Model->GetNumMaterials(), 1); ++i)
	{
		Model->SetMaterial(i, Model->Skin);
	}
	if (Def->Flags & EThingFlag::Barrel)
	{
		// it ends in a burst three times its height across
		Model->BurstMesh = LoadPropAsset<USkeletalMesh>(TEXT("BurstFire"), TEXT("BurstFire"));
		Model->BurstSkin = LoadPropAsset<UTexture2D>(TEXT("BurstFire"), TEXT("T_BurstFire"));
		if (Model->BurstMesh)
		{
			Model->BurstScale = Height * 3.f * Doom::Scale / FMath::Max(Model->BurstMesh->GetBounds().BoxExtent.GetMax() * 2.f, 1.f);
		}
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
	const bool bOn = World && World->IsLook98() && !bNoModels;
	if (bOn && Thing->IsDead() && BurstMesh && bModelShown && BurstSeconds < BurstTime)
	{
		// a barrel bursting: the burst swells in a fifth of its time and shrinks in the rest; the sprite stays hidden
		if (BurstSeconds < 0.f)
		{
			BurstSeconds = 0.f;
			SetSkeletalMesh(BurstMesh);
			if (Skin && BurstSkin)
			{
				Skin->SetTextureParameterValue(TEXT("Skin"), BurstSkin);
				Skin->SetScalarParameterValue(TEXT("UseSkin"), 1.f);
			}
			for (int32 i = 0; i < FMath::Max(GetNumMaterials(), 1); ++i)
			{
				SetMaterial(i, Skin);
			}
		}
		BurstSeconds += DeltaTime;
		const float Swell = BurstTime * 0.2f;
		const float Grown = BurstSeconds < Swell ? FMath::Lerp(0.3f, 1.f, BurstSeconds / Swell) : FMath::Max(1.f - (BurstSeconds - Swell) / (BurstTime - Swell), 0.f);
		SetRelativeScale3D(FVector(FMath::Max(BurstScale * Grown, KINDA_SMALL_NUMBER)));
		SetRelativeLocation(FVector(0, 0, -BurstMesh->GetBounds().Origin.Z * BurstScale * Grown));
		if (BurstSeconds >= BurstTime)
		{
			SetVisibility(false);
		}
		Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
		return;
	}
	if (bOn && Thing->IsDead() && BurstMesh && BurstSeconds >= BurstTime)
	{
		Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
		return; // burst over: nothing to draw until Doom takes the barrel away
	}
	// whole things only (a thing without a burst model ends as Doom's own picture)
	const bool bShow = bOn && !Thing->IsDead();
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
