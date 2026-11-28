// '98's corner face, alive (docs/Doom98.md): a head with bones in place of the atlas of still faces.
//
// Tools/Art98/make_art.py exports the sculpted head as FaceRig.fbx: its parts bound to a few bones
// (head, jaw, two eyes, two lids, two brows). This actor holds that head as a poseable mesh far
// under the map, drawn by nothing but its own scene capture, and the status bar shows the capture's
// render target. Doom's face lump still says what the face does (looks about, turns to where the
// damage came from, winces, grins, dies); here that is a pose the head moves to, with breathing and
// blinks between, counted in Doom's tics so that a stopped clock gives the same picture every time.
//
// Blood is not modelled: M_Doom98Face draws it over the skin as spatter and thin trickles, each
// drop arriving at its own amount of damage ("Blood", 0 to 1), so that it gathers as the marine is
// hurt and goes as he is healed.
//
// Without the rig's assets, with -atlasface, or where a scene capture can't be made, the status bar
// draws the atlas as before.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Doom98FaceRig.generated.h"

class UDoomWorld;
class UPoseableMeshComponent;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class UMaterialInstanceDynamic;
class UTexture;

UCLASS(NotPlaceable, Transient)
class DOOMUE_API ADoom98FaceRig : public AActor
{
	GENERATED_BODY()

public:
	ADoom98FaceRig();

	/** The world's rig, made on first use. Null when the assets are missing or with -atlasface. */
	static ADoom98FaceRig* Get(UDoomWorld& World);

	/** Poses the head for a face lump (STFST01, STFOUCH2, ...) and the player's health at the world's
	 *  tic, asks for a capture and returns the picture. Null if the rig can't draw. */
	UTexture* Portrait(const UDoomWorld& World, const FString& FaceLump, int32 Health);

	/** What a face lump asks of the head. */
	struct FPose
	{
		float HeadYaw = 0, HeadPitch = 0, HeadRoll = 0; // degrees
		float EyeYaw = 0, EyePitch = 0;                 // degrees
		float Jaw = 0;                                  // 0 shut to 1 open
		float Brow = 0;                                 // -1 drawn down to 1 raised
		float Lids = 0;                                 // 0 open to 1 shut
		float God = 0;
	};
	static FPose PoseFor(const FString& FaceLump);

	const FPose& GetPose() const { return Now; }
	float GetBlood() const { return Blood; }
	int32 NumBones() const;
	/** The picture's size: the atlas cell's shape, twice over. */
	static constexpr int32 Width = 288;
	static constexpr int32 Height = 348;

private:
	bool Setup();
	void Apply(int32 Tic);

	UPROPERTY(Transient)
	TObjectPtr<UPoseableMeshComponent> Head;
	UPROPERTY(Transient)
	TObjectPtr<USceneCaptureComponent2D> Capture;
	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> Target;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Skin;

	TArray<FTransform> RefLocal, RefComponent;
	FVector Up = FVector::UpVector, Front = FVector::ForwardVector, Side = FVector::RightVector;
	float Unit = 1.f;
	bool bReady = false;

	FPose Now;
	float Blood = 0.f;
	int32 LastTic = -1;
	bool bPosed = false;
};
