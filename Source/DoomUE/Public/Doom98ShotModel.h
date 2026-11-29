// '98's projectiles as models (docs/Doom98.md): a fireball, a ball of plasma or a rocket as a mesh
// in place of Doom's sprite while it flies.
//
// The models are PROPS in Tools/Art98/make_models.py (ShotFire, ShotPlasma, ShotRocket...), built
// pointing along a model's front. This component sits on the projectile, turns the model the way
// it flies and shows it until the projectile bursts; then a burst (BurstFire, BurstBlue...) swells
// and shrinks where it landed, in place of Doom's burst frames. Doom's projectile is untouched. Outside '98's look and with -nomodels the sprite flies as before.
#pragma once

#include "CoreMinimal.h"
#include "Components/SkeletalMeshComponent.h"
#include "Doom98ShotModel.generated.h"

class ADoomProjectile;
class UDoomWorld;
class UMaterialInstanceDynamic;
class UTexture2D;

UCLASS()
class DOOMUE_API UDoom98ShotModel : public USkeletalMeshComponent
{
	GENERATED_BODY()

public:
	UDoom98ShotModel();

	/** A projectile's model (FDoomProjectileDef::Name) and how long it is in map units; false when it has none. */
	static bool ModelFor(const FString& ProjectileName, FString& OutModel, float& OutSize);
	static bool HasModel(const FString& ProjectileName);
	/** Gives a projectile its model if there is one for its kind and the assets are there. */
	static UDoom98ShotModel* Attach(ADoomProjectile& Projectile, UDoomWorld* World);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	bool IsModelShown() const { return bModelShown; }
	/** The burst's model for a projectile's model ("ShotPlasma" gives "BurstBlue"). */
	static FString BurstFor(const FString& ShotModel);
	/** Seconds a burst swells for, and shrinks for. */
	static constexpr float BurstSwell = 0.08f;
	static constexpr float BurstShrink = 0.26f;

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Skin;
	TWeakObjectPtr<UDoomWorld> DoomWorld;
	/** The middle of the mesh, to sit on the middle of the missile. */
	FVector Middle = FVector::ZeroVector;
	bool bModelShown = false;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMesh> BurstMesh;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> BurstSkin;
	/** The burst's full size, and how long it has been bursting (under 0: not yet). */
	float BurstScale = 1.f;
	FVector BurstMiddle = FVector::ZeroVector;
	float BurstSeconds = -1.f;
};
