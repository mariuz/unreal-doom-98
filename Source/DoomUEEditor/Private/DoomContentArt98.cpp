// -run=DoomContent -art98: the '98 front end's pictures as texture assets. Tools/Art98/make_art.py
// (Blender) writes them to Art/Doom98 as PNGs; this imports them, so the art stays generated:
// change the script, run Blender, run this.
#include "DoomContentBuilder.h"
#include "DoomContentPrivate.h"
#include "DoomAssets.h"
#include "DoomUE.h"
#include "Engine/Texture2D.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "Misc/PackageName.h"

UTexture2D* DoomContent::ImportPicture98(const FString& File, const FString& Name, const TCHAR* InFolder)
{
	{
		FImage Image;
		if (!FImageUtils::LoadImage(*File, Image))
		{
			UE_LOG(LogDoomContent, Error, TEXT("Art98: can't read %s (run Tools/Art98/make_art.py with Blender first)"), *File);
			return nullptr;
		}
		Image.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
		UPackage* Pkg = DoomContent::MakePackage(Name, InFolder);
		UTexture2D* T = NewObject<UTexture2D>(Pkg, FName(*Name), RF_Public | RF_Standalone);
		T->Source.Init(Image.SizeX, Image.SizeY, 1, 1, TSF_BGRA8, Image.RawData.GetData());
		T->SRGB = true;
		T->CompressionSettings = TC_EditorIcon; // as drawn: no block compression on faces this small
		T->MipGenSettings = TMGS_NoMipmaps;
		T->LODGroup = TEXTUREGROUP_UI;
		T->Filter = TF_Bilinear;
		T->NeverStream = true;
		T->PostEditChange();
		UE_LOG(LogDoomContent, Display, TEXT("Art98: %s, %d x %d"), *Name, Image.SizeX, Image.SizeY);
		return DoomContent::Save(T) ? T : nullptr;
	}
}

namespace DoomContentArt98Impl
{
	UTexture2D* ImportPicture(const FString& File, const TCHAR* ObjectPath)
	{
		return DoomContent::ImportPicture98(File, FPackageName::ObjectPathToObjectName(FString(ObjectPath)));
	}
}

bool DoomContent::BuildArt98()
{
	using namespace DoomContentArt98Impl;
	const FString Dir = FPaths::ProjectDir() / TEXT("Art/Doom98");
	const bool bFaces = ImportPicture(Dir / TEXT("faces98.png"), DoomAssets::Doom98FacesPath) != nullptr;
	const bool bHero = ImportPicture(Dir / TEXT("hero98.png"), DoomAssets::Doom98HeroPath) != nullptr;
	const bool bSigns = ImportPicture(Dir / TEXT("signs98.png"), DoomAssets::Doom98SignsPath) != nullptr;
	return bFaces && bHero && bSigns;
}
