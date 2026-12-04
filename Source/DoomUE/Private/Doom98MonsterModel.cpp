#include "Doom98MonsterModel.h"
#include "DoomWorld.h"
#include "DoomLevel.h"
#include "DoomMap.h"
#include "DoomInfo.h"
#include "DoomAssets.h"
#include "DoomSpriteComponent.h"
#include "DoomUE.h"
#include "DoomGameMode.h"
#include "Doom98Feel.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Components/CapsuleComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace Doom98MonsterModelImpl
{
	const TCHAR* const ActionNames[] = { TEXT("Idle"), TEXT("Walk"), TEXT("Attack"), TEXT("Pain"), TEXT("Death") };

	/** Blender's front (-Y) comes out of the FBX import as the mesh's +Y (its bounds show it); the actor faces +X. */
	constexpr float YawOffset = -90.f;

	template <typename T>
	T* LoadModelAsset(const FString& Name, const FString& Asset)
	{
		return LoadObject<T>(nullptr, *FString::Printf(TEXT("/Game/Doom/Models/%s/%s.%s"), *Name, *Asset, *Asset), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

UDoom98MonsterModel::UDoom98MonsterModel()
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

FString UDoom98MonsterModel::ModelFor(const FString& ThingName)
{
	// Tools/Art98/make_models.py's BESTIARY, and the zombieman. Commander Keen and the boss brain stay sprites.
	static const TSet<FString> Models = { TEXT("Zombieman"), TEXT("ShotgunGuy"), TEXT("Chaingunner"), TEXT("WolfensteinSS"), TEXT("Imp"), TEXT("Demon"),
		TEXT("LostSoul"), TEXT("Cacodemon"), TEXT("BaronOfHell"), TEXT("HellKnight"), TEXT("Cyberdemon"), TEXT("SpiderMastermind"), TEXT("Arachnotron"),
		TEXT("PainElemental"), TEXT("Revenant"), TEXT("Mancubus"), TEXT("ArchVile") };
	if (ThingName.Equals(TEXT("Spectre")))
	{
		return TEXT("Demon");
	}
	return Models.Contains(ThingName) ? ThingName : FString();
}

UDoom98MonsterModel* UDoom98MonsterModel::Attach(ADoomMonster& Monster)
{
	using namespace Doom98MonsterModelImpl;
	const FDoomThingDef* Def = Monster.GetDef();
	if (UDoom98MonsterModel* Existing = Monster.FindComponentByClass<UDoom98MonsterModel>())
	{
		return Existing;
	}
	const FString ModelName = Def ? ModelFor(Def->Name) : FString();
	if (ModelName.IsEmpty())
	{
		return nullptr;
	}
	static TSet<FString> Missing; // looked for once: a build without the models keeps the sprites
	if (Missing.Contains(ModelName))
	{
		return nullptr;
	}
	USkeletalMesh* Mesh = LoadModelAsset<USkeletalMesh>(ModelName, ModelName);
	UMaterialInterface* Material = DoomAssets::Doom98SkinMaterial();
	if (!Mesh || !Material)
	{
		Missing.Add(ModelName);
		UE_LOG(LogDoomRender, Warning, TEXT("'98 model: no %s for %s (run Tools/Art98/make_models.py, then -run=DoomContent -models98): sprites instead"),
			Mesh ? TEXT("material") : TEXT("mesh"), *Def->Name);
		return nullptr;
	}
	UDoom98MonsterModel* Model = NewObject<UDoom98MonsterModel>(&Monster, TEXT("Model98"), RF_Transient);
	Model->SetupAttachment(Monster.GetCapsuleComponent());
	Model->SetSkeletalMesh(Mesh);
	for (const TCHAR* Action : ActionNames)
	{
		if (UAnimSequence* Sequence = LoadModelAsset<UAnimSequence>(ModelName, ModelName + TEXT("Armature_") + Action))
		{
			Model->Actions.Add(FName(Action), Sequence);
		}
	}
	// feet on the capsule's bottom, Doom's height, facing the actor's front
	const float MeshHeight = FMath::Max(Mesh->GetBounds().BoxExtent.Z * 2.f, 1.f);
	const float Scale = Def->Height * Doom::Scale / MeshHeight;
	Model->SetRelativeScale3D(FVector(Scale));
	Model->RestZ = -Monster.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	Model->SetRelativeLocation(FVector(0, 0, Model->RestZ));
	Model->SetRelativeRotation(FRotator(0, YawOffset, 0));
	Model->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	Model->Skin = UMaterialInstanceDynamic::Create(Material, Model);
	Model->bShadow = (Def->Flags & EThingFlag::Shadow) != 0;
	if (UTexture2D* Baked = LoadModelAsset<UTexture2D>(ModelName, TEXT("T_") + ModelName))
	{
		Model->Skin->SetTextureParameterValue(TEXT("Skin"), Baked);
		Model->Skin->SetScalarParameterValue(TEXT("UseSkin"), 1.f);
		// a monster's finish: a lumpy hide, wet where the light catches it (M_Doom98Skin)
		Model->Skin->SetScalarParameterValue(TEXT("Bump"), 0.5f);
		Model->Skin->SetScalarParameterValue(TEXT("BumpScale"), 0.3f);
		Model->Skin->SetScalarParameterValue(TEXT("Gloss"), 0.6f);
		Model->Skin->SetScalarParameterValue(TEXT("Lift"), 1.8f);
	}
	for (int32 i = 0; i < FMath::Max(Model->GetNumMaterials(), 1); ++i)
	{
		Model->SetMaterial(i, Model->Skin);
	}
	Model->SetVisibility(false);
	Model->RegisterComponent();
	return Model;
}

void UDoom98MonsterModel::Play(FName Action, bool bLoop, float Rate, bool bFromEnd)
{
	UAnimSequence* Sequence = Actions.FindRef(Action);
	if (!Sequence)
	{
		return;
	}
	Playing = Action;
	PlayAnimation(Sequence, bLoop);
	SetPlayRate(Rate);
	if (bFromEnd)
	{
		SetPosition(Sequence->GetPlayLength(), false);
	}
}

void UDoom98MonsterModel::Follow(EMonsterState State, bool bJump)
{
	switch (State)
	{
	case EMonsterState::Idle: Play(TEXT("Idle"), true); break;
	case EMonsterState::Chase:
	case EMonsterState::Charging: Play(TEXT("Walk"), true, 1.25f); break;
	case EMonsterState::Melee:
	case EMonsterState::Missile: Play(TEXT("Attack"), false, 1.2f); break;
	case EMonsterState::Pain: Play(TEXT("Pain"), false, 1.5f); break;
	case EMonsterState::Dying: Play(TEXT("Death"), false); break;
	case EMonsterState::Dead:
		// a corpse: the last pose of Death (bJump: it was dead when we first looked, a loaded game)
		if (Playing != TEXT("Death") || bJump)
		{
			Play(TEXT("Death"), false, 1.f, true);
		}
		break;
	case EMonsterState::Raising: Play(TEXT("Death"), false, -1.f, true); break;
	}
}

void UDoom98MonsterModel::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	const ADoomMonster* Monster = Cast<ADoomMonster>(GetOwner());
	const UDoomWorld* World = Monster ? Monster->GetDoomWorld() : nullptr;
	static const bool bNoModels = FParse::Param(FCommandLine::Get(), TEXT("nomodels"));
	const bool bShow = World && World->IsLook98() && !bNoModels && Monster->HasAuthority() && Actions.Num() > 0;
	if (bShow != bShown)
	{
		bShown = bShow;
		SetVisibility(bShow);
		if (UDoomSpriteComponent* Sprite = Monster ? Monster->GetSprite() : nullptr)
		{
			Sprite->SetHiddenInGame(bShow); // its own visibility stays the sprite code's
		}
		bFollowed = false;
	}
	if (bShown)
	{
		// the screenshot tests stop Doom's clock and compare pixels: the pose holds still with it
		const ADoomGameMode* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<ADoomGameMode>() : nullptr;
		GlobalAnimRateScale = GameMode && GameMode->bClockStopped ? 0.f : 1.f;
		const EMonsterState State = Monster->GetState();
		if (!bFollowed || State != Followed)
		{
			// a corpse that was one when we first looked (a loaded game) has burned away already
			bGone = State == EMonsterState::Dead && !bFollowed;
			DeadSeconds = 0.f;
			Follow(State, !bFollowed);
			bFollowed = true;
			Followed = State;
			SetRelativeLocation(FVector(0, 0, RestZ));
			SetVisibility(!bGone);
		}
		// hurt: a flash through the whole model
		const int32 HealthNow = Monster->GetHealth();
		if (bFollowed && HealthNow < LastHealth && Doom98::FeelOn(World))
		{
			FlashSeconds = HurtFlashSeconds;
		}
		LastHealth = HealthNow;
		// the corpse burns away: embers' glow, then down into the floor
		float Burn = 0.f;
		if (State == EMonsterState::Dead && !bGone)
		{
			DeadSeconds += DeltaTime * GlobalAnimRateScale;
			Burn = FMath::Clamp((DeadSeconds - CorpseLieSeconds) / CorpseBurnSeconds, 0.f, 1.f);
			if (Burn > 0.f)
			{
				const float Height = GetSkeletalMeshAsset() ? GetSkeletalMeshAsset()->GetBounds().BoxExtent.Z * 2.f * GetRelativeScale3D().Z : 100.f;
				SetRelativeLocation(FVector(0, 0, RestZ - Height * 0.6f * FMath::Square(Burn)));
			}
			if (Burn >= 1.f)
			{
				bGone = true;
				SetVisibility(false);
			}
		}
		// the light where it stands: the sheet's, with what its sector has changed by
		FLinearColor Light = FLinearColor::White;
		const FDoomMap* Map = World->GetMap();
		const int32 Sector = World->SectorAt(Monster->GetActorLocation());
		if (Map && Map->Sectors.IsValidIndex(Sector))
		{
			float Base = Map->Sectors[Sector].Light / 255.f;
			FLinearColor Glow(0, 0, 0, 0);
			const ADoomLevel* Level = World->GetLevel();
			if (Level && Level->HasLight98())
			{
				const FLinearColor Sheet = Level->GetLight98().At(Monster->DoomPos());
				Base = Sheet.A + (Map->Sectors[Sector].Light - Map->Sectors[Sector].OriginalLight) / 255.f;
				Glow = Sheet;
			}
			const float Lin = FMath::Pow(FMath::Clamp(Base + 0.08f, 0.06f, 1.f), 2.2f);
			Light = FLinearColor(Lin + Glow.R, Lin + Glow.G, Lin + Glow.B, 1.f);
		}
		if (bShadow)
		{
			Light = Light * 0.07f; // a spectre: a shape darker than the room
		}
		if (FlashSeconds > 0.f)
		{
			Light = FMath::Lerp(Light, FLinearColor(3.2f, 2.7f, 2.2f, 1.f), 0.75f * FlashSeconds / HurtFlashSeconds);
			FlashSeconds = FMath::Max(FlashSeconds - DeltaTime * GlobalAnimRateScale, 0.f);
		}
		if (Burn > 0.f)
		{
			// first the embers come up through it, then it goes dark
			const FLinearColor Ember(2.2f, 0.5f, 0.06f, 1.f);
			const float Up = FMath::Clamp(Burn / 0.45f, 0.f, 1.f), Out = FMath::Clamp((Burn - 0.45f) / 0.55f, 0.f, 1.f);
			Light = FMath::Lerp(FMath::Lerp(Light, Ember, Up), FLinearColor(0.02f, 0.005f, 0.f, 1.f), Out);
		}
		if (Skin && !Light.Equals(LastLight, 0.004f))
		{
			LastLight = Light;
			Skin->SetVectorParameterValue(TEXT("Light"), Light);
		}
	}
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}
