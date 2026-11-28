// '98's monsters as models (docs/Doom98.md): a skeletal mesh with animation sequences in place of
// Doom's sprite.
//
// The models are made with Blender (Tools/Art98/make_models.py: mesh, skeleton and one action per
// kind of movement) and imported by -run=DoomContent -models98 into /Game/Doom/Models/<Name>.
// Doom's monster code is untouched: this component sits on the monster, watches its state and plays
// the matching animation (Idle, Walk, Attack, Pain, Death; Death backwards for a resurrection),
// turned the way the monster faces and lit by '98's light sheet where it stands. While it shows,
// the monster's sprite is hidden. Monsters without a model keep their sprites; so do all of them
// outside '98, with -nomodels, and on a network client (which isn't told a monster's state).
#pragma once

#include "CoreMinimal.h"
#include "Components/SkeletalMeshComponent.h"
#include "DoomMonster.h"
#include "Doom98MonsterModel.generated.h"

class UAnimSequence;
class UMaterialInstanceDynamic;

UCLASS()
class DOOMUE_API UDoom98MonsterModel : public USkeletalMeshComponent
{
	GENERATED_BODY()

public:
	UDoom98MonsterModel();

	/** Whether a model is listed for a thing's name (FDoomThingDef::Name). */
	static bool HasModel(const FString& ThingName) { return !ModelFor(ThingName).IsEmpty(); }
	/** The model's name (its folder under /Game/Doom/Models) for a thing's name; empty when it has
	 *  none. A spectre is the demon's model, drawn dark. */
	static FString ModelFor(const FString& ThingName);
	/** Gives a monster its model if there is one for its kind and the assets are there. Null otherwise. */
	static UDoom98MonsterModel* Attach(ADoomMonster& Monster);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Whether the model is drawn now, instead of the sprite. */
	bool IsShown() const { return bShown; }
	/** The animation playing, by its action's name in the Blender script ("Walk"), or none. */
	FName GetPlaying() const { return Playing; }
	int32 NumActions() const { return Actions.Num(); }

private:
	void Play(FName Action, bool bLoop, float Rate = 1.f, bool bFromEnd = false);
	void Follow(EMonsterState State, bool bJump);

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UAnimSequence>> Actions;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Skin;

	bool bShown = false;
	bool bFollowed = false;
	EMonsterState Followed = EMonsterState::Idle;
	FName Playing;
	FLinearColor LastLight = FLinearColor(-1, -1, -1, 1);
	/** '98's feedback: the model flashes when the monster is hurt. */
	int32 LastHealth = 0;
	float FlashSeconds = 0.f;

public:
	bool IsFlashing() const { return FlashSeconds > 0.f; }
	static constexpr float HurtFlashSeconds = 0.12f;

private:
	/** A spectre: the model as a dark shape. */
	bool bShadow = false;

	// A corpse doesn't lie there in '98: after a moment it burns to embers and sinks into the floor,
	// and the model is gone. Only the picture: the monster itself stays a corpse in the game (an
	// arch-vile can still raise it, a save still holds it), and the model comes back if it is raised.
	float DeadSeconds = 0.f;
	float RestZ = 0.f;
	bool bGone = false;

public:
	/** Whether the corpse's model has burned away. */
	bool IsCorpseGone() const { return bGone; }
	/** Seconds a corpse lies before it starts to burn, and the burn's length. */
	static constexpr float CorpseLieSeconds = 2.5f;
	static constexpr float CorpseBurnSeconds = 1.8f;
};
