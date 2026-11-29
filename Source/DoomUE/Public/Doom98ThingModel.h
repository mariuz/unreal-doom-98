// '98's things as models (docs/Doom98.md): pickups, the barrel and the lamps as meshes in place of
// Doom's sprites.
//
// Tools/Art98/make_models.py builds them (PROPS: one bone, one still action each, a baked texture)
// and -run=DoomContent -models98 imports them beside the monsters. Doom's thing code is untouched:
// this component sits on the thing and shows the mesh while the thing is whole; a taken pickup is
// destroyed with its actor, and a burst barrel gets its sprite back for the explosion. Pickups
// turn and bob, by Doom's tics (a stopped clock holds them still for the screenshot tests). The
// model is lit by '98's light sheet where it stands; its glowing faces shine regardless.
// Things without a model keep their sprites; so do all of them outside '98 and with -nomodels.
#pragma once

#include "CoreMinimal.h"
#include "Components/SkeletalMeshComponent.h"
#include "Doom98ThingModel.generated.h"

class ADoomThing;
class UDoomWorld;
class UMaterialInstanceDynamic;
class UTexture2D;

UCLASS()
class DOOMUE_API UDoom98ThingModel : public USkeletalMeshComponent
{
	GENERATED_BODY()

public:
	UDoom98ThingModel();

	/** The height in map units a thing's model is drawn at (FDoomThingDef::Name); 0 when it has none. */
	static float HeightFor(const FString& ThingName);
	/** A thing's model (its folder under /Game/Doom/Models; several things share some), the size it is
	 *  drawn at in map units, and whether that is its width (what lies flat) rather than its height. */
	static bool ModelFor(const FString& ThingName, FString& OutModel, float& OutSize, bool& bOutWide);
	static bool HasModel(const FString& ThingName) { return HeightFor(ThingName) > 0.f; }
	/** Gives a thing its model if there is one for its kind and the assets are there. Null otherwise. */
	static UDoom98ThingModel* Attach(ADoomThing& Thing);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Whether the model is drawn now, instead of the sprite. */
	bool IsModelShown() const { return bModelShown; }
	/** A pickup: it turns and bobs. */
	bool Turns() const { return bTurns; }
	/** A barrel that has burst is showing its burst. */
	bool IsBursting() const { return BurstSeconds >= 0.f && BurstSeconds < BurstTime; }
	static constexpr float BurstTime = 0.4f;

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Skin;

	bool bModelShown = false;
	bool bTurns = false;
	bool bFullBright = false;
	float RestZ = 0.f;
	/** Each thing starts its turn somewhere else, by where it is on the map. */
	float Phase = 0.f;
	int32 LastTic = -1;
	int32 Frames = 0;
	FLinearColor LastLight = FLinearColor(-1, -1, -1, 1);

	// a barrel's end: a burst that swells and shrinks, in place of Doom's explosion frames
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMesh> BurstMesh;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> BurstSkin;
	float BurstScale = 1.f;
	float BurstSeconds = -1.f;
};
