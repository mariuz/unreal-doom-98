// The '98 renderer's view models (docs/Doom98.md): the weapon as a low-poly mesh in the 3D view
// instead of Doom's psprite on the HUD.
//
// The models are rigged meshes with animation sequences, made in Blender (Tools/Art98/
// make_models.py: ViewPistol, ViewShotgun, each built around the eye with a gun bone, a slide or
// pump bone and a flash bone) and imported by -run=DoomContent -models98. Doom's weapon code is
// untouched: the component reads what the HUD would have drawn (FDoomPlayerView's weapon sprite,
// raise height, bob and flash), plays Idle, and plays Fire from its start each time Doom's muzzle
// flash comes up, so a shot's animation starts on the tic Doom fires. The animations are as long as
// Doom's own firing cycles.
// Without those assets it falls back to M4's models: boxes and prisms built in code and posed by
// hand from the weapon's frame. Weapons without a model, and the weapon of an invisible player,
// stay psprites.
#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Doom98ViewModel.generated.h"

class ADoomPlayer;
class UDoomWorld;
class UDynamicMeshComponent;
class USkeletalMeshComponent;
class UAnimSequence;
class USkeletalMesh;
class UPoseableMeshComponent;
class UTexture2D;
class UMaterialInstanceDynamic;

UCLASS()
class DOOMUE_API UDoom98ViewModel : public USceneComponent
{
	GENERATED_BODY()

public:
	UDoom98ViewModel();

	/** Whether there is a model for a weapon's sprite (PISG, SHTG). */
	static bool HasModel(const FString& WeaponSprite);
	/** The model's name (its folder under /Game/Doom/Models) for a weapon's sprite; empty when there is none. */
	static FString ModelFor(const FString& WeaponSprite);

	/**
	 * Each frame, from the local player: with bShow and a model for the player's weapon, shows it
	 * posed for the weapon's state; hides everything otherwise.
	 */
	void Update(const ADoomPlayer& Player, const UDoomWorld* World, bool bShow, float DeltaSeconds);

	/** Whether a model is drawn now (the HUD then leaves the psprite and its flash out). */
	bool IsShown() const { return bShown; }
	/** The sprite the meshes were last built for, and their triangles. */
	const FString& BuiltFor() const { return Built; }
	int32 NumTriangles() const { return Triangles; }
	bool IsFlashShown() const;
	/** Whether the weapon shown is a rigged model playing animation sequences (not the code-built fallback). */
	bool IsRigged() const { return bRigged; }
	/** "Idle" or "Fire" for a rigged model. */
	FName GetPlaying() const { return Playing; }

private:
	void Build(const FString& WeaponSprite);
	UDynamicMeshComponent* NewPart(const TCHAR* Name, UMaterialInstanceDynamic* Material);

	/** The gun with the hand that holds it; the part that slides (the pistol's slide, the shotgun's
	 *  pump and the hand on it); the muzzle flash. */
	UPROPERTY(Transient)
	TObjectPtr<UDynamicMeshComponent> Body;
	UPROPERTY(Transient)
	TObjectPtr<UDynamicMeshComponent> Mover;
	UPROPERTY(Transient)
	TObjectPtr<UDynamicMeshComponent> Flash;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Lit;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Bright;

	/** The rigged model: one skeletal mesh for whichever weapon is in hand. */
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Rigged;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> IdleAnim;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> FireAnim;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Skin;
	bool bRigged = false;

	/** Unreal's hands on the weapon's grips (Epic's XR mannequin hands, when the project has them):
	 *  one where the model has a hand_r bone, one, mirrored, where it has a hand_l. The model's own
	 *  hands (its second material slot) are hidden while they show. bWrapped: cloth wound round them
	 *  from the wrist to the knuckles (the fists), drawn by the skin material. */
	void BuildHands(USkeletalMesh* WeaponMesh, bool bWrapped);
	UPROPERTY(Transient)
	TArray<TObjectPtr<UPoseableMeshComponent>> Hands;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> HandSkin;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> HandColour;

public:
	/** How many of Unreal's hands are on the weapon now (0: the model's own). */
	int32 NumUnrealHands() const { return Hands.Num(); }

private:
	FName Playing;
	uint16 LastFlash = 0;

	FString Built;
	int32 Triangles = 0;
	bool bShown = false;
	// the pose now: eased towards the frame's pose
	float Kick = 0, Pitch = 0, Roll = 0, Slide = 0;
	// where the built weapon sits from the camera, how it points, how far its mover slides back
	FVector RestOffset = FVector::ZeroVector;
	FRotator RestAim = FRotator::ZeroRotator;
	float SlideTravel = 0;
};
