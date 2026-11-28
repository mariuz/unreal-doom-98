#include "Doom98FaceRig.h"
#include "DoomWorld.h"
#include "DoomAssets.h"
#include "DoomUE.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "ReferenceSkeleton.h"

namespace Doom98FaceRigImpl
{
	const FName BoneHead(TEXT("head")), BoneJaw(TEXT("jaw")), BoneEyeL(TEXT("eye_l")), BoneEyeR(TEXT("eye_r")),
		BoneLidL(TEXT("lid_l")), BoneLidR(TEXT("lid_r")), BoneBrowL(TEXT("brow_l")), BoneBrowR(TEXT("brow_r"));

	/** The eyes are this far apart in the art script's units (FACE_BONES): the rig's measure. */
	constexpr float EyesApart = 0.6f;
	/** Which way a positive turn goes about the rig's Up, Side and Front: set by looking at the pictures. */
	constexpr float YawSign = 1.f, PitchSign = 1.f, TipSign = 1.f;
	/** Under every map, and seen by the capture alone. */
	const FVector FarBelow(0, 0, -200000.0);

	float Toward(float Value, float Target, float Rate)
	{
		return Value + (Target - Value) * Rate;
	}

	/** The rig of each world that has drawn one. */
	TMap<TWeakObjectPtr<UWorld>, TWeakObjectPtr<ADoom98FaceRig>>& Rigs()
	{
		static TMap<TWeakObjectPtr<UWorld>, TWeakObjectPtr<ADoom98FaceRig>> Map;
		return Map;
	}
}

ADoom98FaceRig::ADoom98FaceRig()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	SetCanBeDamaged(false);
	Head = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("Head"));
	SetRootComponent(Head);
	Head->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Head->SetCollisionResponseToAllChannels(ECR_Ignore); // the project's own channels default to Block
	Head->SetGenerateOverlapEvents(false);
	Head->SetCastShadow(false);
	Head->bAffectDistanceFieldLighting = false;
	Head->bVisibleInSceneCaptureOnly = true;
	Head->SetBoundsScale(4.f);
	Capture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Capture"));
	Capture->SetupAttachment(Head);
	Capture->ProjectionType = ECameraProjectionMode::Orthographic;
	Capture->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;
	Capture->bCaptureEveryFrame = false;
	Capture->bCaptureOnMovement = false;
	Capture->bAlwaysPersistRenderingState = true;
	Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	Capture->ShowFlags.SetFog(false);
	Capture->ShowFlags.SetAtmosphere(false);
	Capture->ShowFlags.SetLighting(false);
	Capture->ShowFlags.SetDynamicShadows(false);
	Capture->ShowFlags.SetAntiAliasing(false);
}

ADoom98FaceRig* ADoom98FaceRig::Get(UDoomWorld& World)
{
	using namespace Doom98FaceRigImpl;
	static const bool bAtlas = FParse::Param(FCommandLine::Get(), TEXT("atlasface"));
	UWorld* W = World.GetWorld();
	if (bAtlas || !W || W->GetNetMode() == NM_DedicatedServer)
	{
		return nullptr;
	}
	if (const TWeakObjectPtr<ADoom98FaceRig>* Found = Rigs().Find(W))
	{
		return Found->Get(); // null too: tried, and it could not be made
	}
	for (auto It = Rigs().CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ADoom98FaceRig* Rig = W->SpawnActor<ADoom98FaceRig>(FarBelow, FRotator::ZeroRotator, Params);
	if (Rig && !Rig->Setup())
	{
		UE_LOG(LogDoomRender, Warning, TEXT("'98 face: no rig (run Tools/Art98/make_art.py, then -run=DoomContent -models98 and -materials): the atlas instead"));
		Rig->Destroy();
		Rig = nullptr;
	}
	Rigs().Add(W, Rig);
	return Rig;
}

bool ADoom98FaceRig::Setup()
{
	using namespace Doom98FaceRigImpl;
	USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, DoomAssets::Doom98FaceRigPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	UMaterialInterface* Material = DoomAssets::Doom98FaceMaterial();
	if (!Mesh || !Material)
	{
		return false;
	}
	const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton();
	const int32 EyeL = Skeleton.FindBoneIndex(BoneEyeL), EyeR = Skeleton.FindBoneIndex(BoneEyeR), HeadBone = Skeleton.FindBoneIndex(BoneHead);
	for (const FName& Bone : { BoneHead, BoneJaw, BoneEyeL, BoneEyeR, BoneLidL, BoneLidR, BoneBrowL, BoneBrowR })
	{
		if (Skeleton.FindBoneIndex(Bone) == INDEX_NONE)
		{
			return false;
		}
	}
	Head->SetSkinnedAssetAndUpdate(Mesh, true);
	if (Head->BoneSpaceTransforms.Num() != Skeleton.GetNum())
	{
		return false;
	}
	RefLocal = Skeleton.GetRefBonePose();
	RefComponent.SetNum(RefLocal.Num());
	for (int32 i = 0; i < RefLocal.Num(); ++i)
	{
		const int32 Parent = Skeleton.GetParentIndex(i);
		RefComponent[i] = Parent >= 0 ? RefLocal[i] * RefComponent[Parent] : RefLocal[i];
	}
	// the head's own directions, from where its bones are: nothing here assumes how the importer turned it
	const FVector Eyes = (RefComponent[EyeL].GetLocation() + RefComponent[EyeR].GetLocation()) * 0.5;
	Unit = FMath::Max(FVector::Dist(RefComponent[EyeL].GetLocation(), RefComponent[EyeR].GetLocation()) / EyesApart, KINDA_SMALL_NUMBER);
	Up = FVector::UpVector;
	Front = FVector::VectorPlaneProject(Eyes - RefComponent[HeadBone].GetLocation(), Up).GetSafeNormal();
	if (Front.IsNearlyZero())
	{
		return false;
	}
	Side = FVector::CrossProduct(Up, Front);

	Skin = UMaterialInstanceDynamic::Create(Material, this);
	Skin->SetScalarParameterValue(TEXT("Unit"), Unit);
	for (int32 i = 0; i < FMath::Max(Head->GetNumMaterials(), 1); ++i)
	{
		Head->SetMaterial(i, Skin);
	}
	Target = NewObject<UTextureRenderTarget2D>(this, TEXT("Portrait"), RF_Transient);
	Target->RenderTargetFormat = RTF_RGBA8;
	Target->ClearColor = FLinearColor(0.004f, 0.008f, 0.004f, 1.f);
	Target->bAutoGenerateMips = false;
	Target->InitAutoFormat(Width, Height);
	Target->UpdateResourceImmediate(true);

	// head and shoulders: from under the collar to over the hair, the atlas cell's shape
	const float Tall = 2.35f * Unit;
	const FVector Centre = Eyes - Up * 0.36f * Unit - Front * FVector::DotProduct(Eyes - RefComponent[HeadBone].GetLocation(), Front);
	Capture->OrthoWidth = Tall * Width / Height;
	Capture->SetRelativeLocationAndRotation(Centre + Front * 6.f * Unit, (-Front).Rotation());
	Capture->TextureTarget = Target;
	Capture->ShowOnlyComponent(Head);
	bReady = true;
	return true;
}

int32 ADoom98FaceRig::NumBones() const
{
	return RefLocal.Num();
}

ADoom98FaceRig::FPose ADoom98FaceRig::PoseFor(const FString& FaceLump)
{
	FPose Pose;
	const auto Digit = [&FaceLump](int32 At) { return FaceLump.IsValidIndex(At) && FChar::IsDigit(FaceLump[At]) ? FaceLump[At] - TEXT('0') : 0; };
	int32 Hurt = 0; // Doom's pain bracket, 0 to 4
	if (FaceLump.StartsWith(TEXT("STFDEAD")))
	{
		Pose.Lids = 1.f;
		Pose.Jaw = 0.45f;
		Pose.HeadPitch = 26.f;
		Pose.HeadRoll = 13.f;
		return Pose;
	}
	if (FaceLump.StartsWith(TEXT("STFGOD")))
	{
		Pose.God = 1.f;
		Pose.Brow = 0.25f;
		return Pose;
	}
	if (FaceLump.StartsWith(TEXT("STFST")))
	{
		Hurt = Digit(5);
		const float Look = 1.f - Digit(6); // Doom's three: 0 looks right, 1 ahead, 2 left
		Pose.EyeYaw = Look * 15.f;
		Pose.HeadYaw = Look * 5.f;
	}
	else if (FaceLump.StartsWith(TEXT("STFTR")) || FaceLump.StartsWith(TEXT("STFTL")))
	{
		Hurt = Digit(5);
		const float Way = FaceLump[4] == TEXT('R') ? 1.f : -1.f;
		Pose.HeadYaw = Way * 24.f;
		Pose.EyeYaw = Way * 10.f;
		Pose.Brow = -0.5f;
	}
	else if (FaceLump.StartsWith(TEXT("STFOUCH")))
	{
		Hurt = Digit(7);
		Pose.Jaw = 1.f;
		Pose.Brow = 1.f;
		Pose.HeadPitch = -7.f;
	}
	else if (FaceLump.StartsWith(TEXT("STFEVL")))
	{
		Hurt = Digit(6);
		Pose.Brow = -1.f;
		Pose.HeadPitch = 8.f;
		Pose.EyePitch = -8.f;
		Pose.Jaw = 0.3f;
		Pose.Lids = 0.25f;
	}
	else if (FaceLump.StartsWith(TEXT("STFKILL")))
	{
		Hurt = Digit(7);
		Pose.Brow = -1.f;
		Pose.Jaw = 0.75f;
		Pose.HeadPitch = 3.f;
	}
	// the worse he is hurt, the more he hangs his head and the heavier his eyes
	Pose.HeadPitch += Hurt * 1.6f;
	Pose.Lids = FMath::Min(Pose.Lids + Hurt * 0.07f, 1.f);
	Pose.Brow = FMath::Max(Pose.Brow - Hurt * 0.1f, -1.f);
	return Pose;
}

UTexture* ADoom98FaceRig::Portrait(const UDoomWorld& World, const FString& FaceLump, int32 Health)
{
	using namespace Doom98FaceRigImpl;
	if (!bReady || !Target || !Skin)
	{
		return nullptr;
	}
	const int32 Tic = World.GetTic();
	const FPose Want = PoseFor(FaceLump);
	const float WantBlood = FaceLump.StartsWith(TEXT("STFDEAD")) ? 1.f : FMath::Clamp((100 - Health) / 80.f, 0.f, 1.f);
	if (!bPosed || Tic < LastTic)
	{
		// the first look, or a new level: as asked, at once
		Now = Want;
		Blood = WantBlood;
	}
	else
	{
		for (int32 Step = FMath::Min(Tic - LastTic, 35); Step > 0; --Step)
		{
			const float Rate = 0.3f;
			Now.HeadYaw = Toward(Now.HeadYaw, Want.HeadYaw, Rate);
			Now.HeadPitch = Toward(Now.HeadPitch, Want.HeadPitch, Rate);
			Now.HeadRoll = Toward(Now.HeadRoll, Want.HeadRoll, Rate);
			Now.EyeYaw = Toward(Now.EyeYaw, Want.EyeYaw, 0.5f); // eyes are quicker than heads
			Now.EyePitch = Toward(Now.EyePitch, Want.EyePitch, 0.5f);
			Now.Jaw = Toward(Now.Jaw, Want.Jaw, 0.45f);
			Now.Brow = Toward(Now.Brow, Want.Brow, 0.4f);
			Now.Lids = Toward(Now.Lids, Want.Lids, 0.4f);
			Now.God = Toward(Now.God, Want.God, 0.2f);
			// blood comes quickly and goes slowly
			Blood = Toward(Blood, WantBlood, WantBlood > Blood ? 0.2f : 0.03f);
		}
	}
	bPosed = true;
	LastTic = Tic;
	Apply(Tic);
	Skin->SetScalarParameterValue(TEXT("Blood"), Blood);
	Skin->SetScalarParameterValue(TEXT("God"), Now.God);
	Capture->CaptureSceneDeferred();
	return Target;
}

void ADoom98FaceRig::Apply(int32 Tic)
{
	using namespace Doom98FaceRigImpl;
	const FReferenceSkeleton& Skeleton = Head->GetSkinnedAsset()->GetRefSkeleton();
	// A bone turned by Turn, moved by Move and stretched by Stretch, all three in the head's own
	// directions as they are at rest, and carried by whatever its parent does.
	const auto Set = [this, &Skeleton](FName Bone, const FQuat& Turn, const FVector& Move = FVector::ZeroVector, const FVector& Stretch = FVector::OneVector)
	{
		const int32 Index = Skeleton.FindBoneIndex(Bone);
		const int32 Parent = Skeleton.GetParentIndex(Index);
		const FTransform ParentAtRest = Parent >= 0 ? RefComponent[Parent] : FTransform::Identity;
		FTransform Local = RefLocal[Index];
		Local.SetRotation((ParentAtRest.GetRotation().Inverse() * Turn * RefComponent[Index].GetRotation()).GetNormalized());
		Local.AddToTranslation(ParentAtRest.InverseTransformVector(Move));
		if (!Stretch.Equals(FVector::OneVector))
		{
			// each of the bone's own axes takes the stretch of the direction it lies nearest
			FVector Scale = RefLocal[Index].GetScale3D();
			const FQuat Rest = RefComponent[Index].GetRotation();
			const FVector Axes[3] = { Rest.GetAxisX(), Rest.GetAxisY(), Rest.GetAxisZ() };
			for (int32 i = 0; i < 3; ++i)
			{
				const FVector Lies(FMath::Abs(FVector::DotProduct(Axes[i], Side)), FMath::Abs(FVector::DotProduct(Axes[i], Front)), FMath::Abs(FVector::DotProduct(Axes[i], Up)));
				Scale[i] *= Lies.X >= Lies.Y && Lies.X >= Lies.Z ? Stretch.X : Lies.Y >= Lies.Z ? Stretch.Y : Stretch.Z;
			}
			Local.SetScale3D(Scale);
		}
		Head->BoneSpaceTransforms[Index] = Local;
	};
	const auto About = [](const FVector& Axis, float Degrees) { return FQuat(Axis, FMath::DegreesToRadians(Degrees)); };

	// what is alive in him whatever Doom says: breath, a wandering eye, a blink
	const float T = (float)Tic;
	const float Alive = 1.f - Now.Lids; // a dead man does none of it
	const float Breath = FMath::Sin(T * 0.08f) * 0.8f * Alive, Sway = FMath::Sin(T * 0.05f + 1.f) * 0.6f * Alive, Wander = FMath::Sin(T * 0.21f) * 1.5f * Alive;
	const int32 Phase = Tic % 150;
	const float Blink = Phase < 6 ? FMath::Sin(PI * (Phase + 0.5f) / 6.f) : 0.f;
	const float Shut = FMath::Clamp(FMath::Max(Now.Lids, Blink), 0.f, 1.f);

	Set(BoneHead, About(Up, Now.HeadYaw * YawSign) * About(Side, (Now.HeadPitch + Breath) * PitchSign) * About(Front, Now.HeadRoll + Sway));
	Set(BoneJaw, About(Side, Now.Jaw * 13.f * PitchSign), -Up * Now.Jaw * 0.02f * Unit);
	const FQuat Eye = About(Up, (Now.EyeYaw + Wander) * YawSign) * About(Side, Now.EyePitch * PitchSign);
	Set(BoneEyeL, Eye);
	Set(BoneEyeR, Eye);
	const FVector LidMove = (-Up * 0.095f + Front * 0.025f) * Shut * Unit;
	const FVector LidStretch(1.f, 1.f + 0.12f * Shut, 1.f + 1.3f * Shut);
	Set(BoneLidL, FQuat::Identity, LidMove, LidStretch);
	Set(BoneLidR, FQuat::Identity, LidMove, LidStretch);
	// brows: up when raised, down and tipped in to the nose when drawn
	const FVector BrowMove = Up * (Now.Brow > 0 ? 0.075f : 0.05f) * Now.Brow * Unit;
	const float Tip = -FMath::Min(Now.Brow, 0.f) * 14.f + FMath::Max(Now.Brow, 0.f) * -5.f;
	Set(BoneBrowL, About(Front, Tip * TipSign), BrowMove);
	Set(BoneBrowR, About(Front, -Tip * TipSign), BrowMove);
	Head->MarkRefreshTransformDirty();
	Head->RefreshBoneTransforms();
}
