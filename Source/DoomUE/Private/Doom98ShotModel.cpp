#include "Doom98ShotModel.h"
#include "DoomProjectile.h"
#include "DoomWorld.h"
#include "DoomInfo.h"
#include "DoomAssets.h"
#include "DoomSpriteComponent.h"
#include "DoomUE.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"

namespace Doom98ShotModelImpl
{
	/** As the other models: Blender's front comes out of the import as the mesh's +Y; a missile flies along its +X. */
	const FRotator ShotTurn(0.f, -90.f, 0.f);

	template <typename T>
	T* LoadShotAsset(const FString& Name, const FString& Asset)
	{
		return LoadObject<T>(nullptr, *FString::Printf(TEXT("/Game/Doom/Models/%s/%s.%s"), *Name, *Asset, *Asset), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

UDoom98ShotModel::UDoom98ShotModel()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCollisionResponseToAllChannels(ECR_Ignore); // the project's own channels default to Block
	SetGenerateOverlapEvents(false);
	SetCastShadow(false);
	bAffectDistanceFieldLighting = false;
	SetUsingAbsoluteRotation(true); // turned to the flight here, whatever the actor does
}

bool UDoom98ShotModel::ModelFor(const FString& ProjectileName, FString& OutModel, float& OutSize)
{
	struct FShot { const TCHAR* Model; float Size; };
	static const TMap<FString, FShot> Shots = {
		{ TEXT("ImpBall"), { TEXT("ShotFire"), 26.f } }, { TEXT("FatShot"), { TEXT("ShotFire"), 34.f } },
		{ TEXT("CacoBall"), { TEXT("ShotPurple"), 28.f } }, { TEXT("BaronBall"), { TEXT("ShotGreen"), 32.f } },
		{ TEXT("Plasma"), { TEXT("ShotPlasma"), 18.f } }, { TEXT("ArachPlasma"), { TEXT("ShotPlasmaGreen"), 18.f } },
		{ TEXT("BFGBall"), { TEXT("ShotBFG"), 44.f } },
		{ TEXT("Rocket"), { TEXT("ShotRocket"), 34.f } }, { TEXT("Tracer"), { TEXT("ShotTracer"), 28.f } } };
	const FShot* Found = Shots.Find(ProjectileName);
	if (!Found)
	{
		return false;
	}
	OutModel = Found->Model;
	OutSize = Found->Size;
	return true;
}

bool UDoom98ShotModel::HasModel(const FString& ProjectileName)
{
	FString Model;
	float Size = 0.f;
	return ModelFor(ProjectileName, Model, Size);
}

UDoom98ShotModel* UDoom98ShotModel::Attach(ADoomProjectile& Projectile, UDoomWorld* World)
{
	using namespace Doom98ShotModelImpl;
	const FDoomProjectileDef* Def = Projectile.GetDef();
	FString ModelName;
	float Size = 0.f;
	if (!Def || !World || !Projectile.GetRootComponent() || !ModelFor(Def->Name, ModelName, Size))
	{
		return nullptr;
	}
	if (UDoom98ShotModel* Existing = Projectile.FindComponentByClass<UDoom98ShotModel>())
	{
		return Existing;
	}
	static TSet<FString> Missing; // looked for once: a build without the models keeps the sprites
	if (Missing.Contains(ModelName))
	{
		return nullptr;
	}
	USkeletalMesh* Mesh = LoadShotAsset<USkeletalMesh>(ModelName, ModelName);
	UMaterialInterface* Material = Mesh ? DoomAssets::Doom98SkinMaterial() : nullptr;
	if (!Mesh || !Material)
	{
		Missing.Add(ModelName);
		return nullptr;
	}
	UDoom98ShotModel* Model = NewObject<UDoom98ShotModel>(&Projectile, TEXT("Model98"), RF_Transient);
	Model->SetupAttachment(Projectile.GetRootComponent());
	Model->SetSkeletalMesh(Mesh);
	Model->DoomWorld = World;
	// as long as its table says, by the mesh's longest side
	const FBoxSphereBounds MeshBounds = Mesh->GetBounds();
	const float Longest = FMath::Max(MeshBounds.BoxExtent.GetMax() * 2.f, 1.f);
	const float ModelScale = Size * Doom::Scale / Longest;
	Model->SetRelativeScale3D(FVector(ModelScale));
	Model->Middle = MeshBounds.Origin * ModelScale;
	Model->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	Model->Skin = UMaterialInstanceDynamic::Create(Material, Model);
	if (UTexture2D* Baked = LoadShotAsset<UTexture2D>(ModelName, TEXT("T_") + ModelName))
	{
		Model->Skin->SetTextureParameterValue(TEXT("Skin"), Baked);
		Model->Skin->SetScalarParameterValue(TEXT("UseSkin"), 1.f);
	}
	Model->Skin->SetVectorParameterValue(TEXT("Light"), FLinearColor::White); // it is its own light
	for (int32 i = 0; i < FMath::Max(Model->GetNumMaterials(), 1); ++i)
	{
		Model->SetMaterial(i, Model->Skin);
	}
	Model->SetVisibility(false);
	Model->RegisterComponent();
	return Model;
}

void UDoom98ShotModel::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	using namespace Doom98ShotModelImpl;
	const ADoomProjectile* Projectile = Cast<ADoomProjectile>(GetOwner());
	const UDoomWorld* World = DoomWorld.Get();
	static const bool bNoModels = FParse::Param(FCommandLine::Get(), TEXT("nomodels"));
	// while it flies: the burst is Doom's own picture
	const bool bShow = Projectile && World && World->IsLook98() && !bNoModels && !Projectile->HasExploded();
	if (bShow != bModelShown)
	{
		bModelShown = bShow;
		SetVisibility(bShow);
		if (UDoomSpriteComponent* Sprite = Projectile ? Projectile->GetSprite() : nullptr)
		{
			Sprite->SetHiddenInGame(bShow);
		}
	}
	if (bModelShown)
	{
		// nose to where it is going (a revenant's missile turns as it homes)
		const UProjectileMovementComponent* Movement = Projectile->GetMovement();
		const FVector Flight = Movement ? Movement->Velocity : FVector::ZeroVector;
		const FQuat Facing = (Flight.IsNearlyZero() ? Projectile->GetActorForwardVector() : Flight).ToOrientationQuat() * ShotTurn.Quaternion();
		SetWorldRotation(Facing);
		SetRelativeLocation(Projectile->GetActorQuat().UnrotateVector(-Facing.RotateVector(Middle)));
	}
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}
