// The '98 renderer's view models (docs/Doom98.md): the weapon as a low-poly mesh in the 3D view
// instead of Doom's psprite on the HUD.
//
// The meshes are made here, in code, from boxes and prisms with flat-shaded vertex colours: no
// imported art. Doom's weapon code is untouched: the model is posed each frame from what the HUD
// would have drawn (FDoomPlayerView's weapon sprite, frame, raise height, bob and flash), so the
// pistol's recoil and the shotgun's pump follow the same tics as the psprite, eased between frames.
// Weapons without a model, and the weapon of an invisible player, stay psprites.
#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Doom98ViewModel.generated.h"

class ADoomPlayer;
class UDoomWorld;
class UDynamicMeshComponent;
class UMaterialInstanceDynamic;

UCLASS()
class DOOMUE_API UDoom98ViewModel : public USceneComponent
{
	GENERATED_BODY()

public:
	UDoom98ViewModel();

	/** Whether there is a model for a weapon's sprite (PISG, SHTG). */
	static bool HasModel(const FString& WeaponSprite);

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
