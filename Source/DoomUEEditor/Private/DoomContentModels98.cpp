// -run=DoomContent -models98: '98's models as assets. Tools/Art98/make_models.py (Blender) writes
// rigged, animated FBX files to Art/Doom98/Models; this imports each one into /Game/Doom/Models as
// a skeletal mesh, its skeleton and one animation sequence per action. The models stay generated:
// change the script, run Blender, run this.
#include "DoomContentBuilder.h"
#include "DoomContentPrivate.h"
#include "DoomUE.h"
#include "AssetToolsModule.h"
#include "IAssetTools.h"
#include "AutomatedAssetImportData.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Misc/PackageName.h"
#include "AssetRegistry/AssetRegistryModule.h"

bool DoomContent::BuildModels98()
{
	const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Art/Doom98/Models"));
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(Dir / TEXT("*.fbx")), true, false);
	if (Files.Num() == 0)
	{
		UE_LOG(LogDoomContent, Error, TEXT("Models98: no FBX in %s (run Tools/Art98/make_models.py with Blender first)"), *Dir);
		return false;
	}
	IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get();
	bool bOk = true;
	// -only98=<Name>[+<Name>]: just those models
	FString Only;
	FParse::Value(FCommandLine::Get(), TEXT("-only98="), Only);
	TArray<FString> Wanted;
	Only.ParseIntoArray(Wanted, TEXT("+"));
	for (const FString& File : Files)
	{
		const FString Name = FPaths::GetBaseFilename(File);
		if (Wanted.Num() > 0 && !Wanted.Contains(Name))
		{
			continue;
		}
		// a clean folder each time: importing over existing assets re-imports the mesh alone and
		// leaves the old animations, which then no longer fit the new skeleton's rest pose
		{
			const FString Package = FString(TEXT("/Game/Doom/Models/")) + Name;
			FString ModelFolder;
			if (FPackageName::TryConvertLongPackageNameToFilename(Package, ModelFolder) && IFileManager::Get().DirectoryExists(*ModelFolder))
			{
				IFileManager::Get().DeleteDirectory(*ModelFolder, false, true);
				FAssetRegistryModule& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
				Registry.Get().ScanPathsSynchronous({ TEXT("/Game/Doom/Models") }, true);
			}
		}
		UAutomatedAssetImportData* Data = NewObject<UAutomatedAssetImportData>();
		Data->Filenames = { Dir / File };
		Data->DestinationPath = FString(TEXT("/Game/Doom/Models/")) + Name;
		Data->bReplaceExisting = true;
		Data->bSkipReadOnly = true;
		const TArray<UObject*> Imported = AssetTools.ImportAssetsAutomated(Data);
		int32 Meshes = 0, Anims = 0;
		for (UObject* Asset : Imported)
		{
			if (!Asset)
			{
				continue;
			}
			Meshes += Asset->IsA<USkeletalMesh>() ? 1 : 0;
			Anims += Asset->IsA<UAnimSequence>() ? 1 : 0;
			UE_LOG(LogDoomContent, Display, TEXT("Models98: %s (%s)"), *Asset->GetPathName(), *Asset->GetClass()->GetName());
			bOk &= DoomContent::Save(Asset);
		}
		// the model's baked texture, beside its FBX
		const FString Skin = Dir / (Name + TEXT(".png"));
		if (FPaths::FileExists(Skin))
		{
			bOk &= DoomContent::ImportPicture98(Skin, TEXT("T_") + Name, *(FString(TEXT("/Game/Doom/Models/")) + Name + TEXT("/"))) != nullptr;
		}
		if (Meshes == 0 || Anims == 0)
		{
			UE_LOG(LogDoomContent, Error, TEXT("Models98: %s gave %d skeletal meshes and %d animations"), *Name, Meshes, Anims);
			bOk = false;
		}
	}
	return bOk;
}
