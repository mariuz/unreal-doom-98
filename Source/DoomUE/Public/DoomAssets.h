// The few authored assets the port uses: materials and a material parameter
// collection, all generated in code by the DoomUEEditor module (see DoomContentBuilder).
#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
class UMaterialParameterCollection;
class UNiagaraSystem;

/** Modern-renderer particle bursts (Niagara lightweight emitters, see DoomContentBuilder). */
enum class EDoomParticles : uint8
{
	Sparks,     // bullet puffs
	Blood,
	Explosion,  // rockets, barrels, fireballs
	Plasma,
	BFG,
	Count
};

class UStaticMesh;

namespace DoomAssets
{
	inline const TCHAR* WorldClassicPath = TEXT("/Game/Doom/Materials/M_DoomWorld.M_DoomWorld");
	inline const TCHAR* WorldModernPath = TEXT("/Game/Doom/Materials/M_DoomWorldLit.M_DoomWorldLit");
	inline const TCHAR* SkyPath = TEXT("/Game/Doom/Materials/M_DoomSky.M_DoomSky");
	inline const TCHAR* SpritePath = TEXT("/Game/Doom/Materials/M_DoomSprite.M_DoomSprite");
	inline const TCHAR* SpriteFuzzPath = TEXT("/Game/Doom/Materials/M_DoomSpriteFuzz.M_DoomSpriteFuzz");
	inline const TCHAR* Doom98PostPath = TEXT("/Game/Doom/Materials/M_Doom98Post.M_Doom98Post");
	inline const TCHAR* Doom98ModelPath = TEXT("/Game/Doom/Materials/M_Doom98Model.M_Doom98Model");
	inline const TCHAR* Doom98SkinPath = TEXT("/Game/Doom/Materials/M_Doom98Skin.M_Doom98Skin");
	inline const TCHAR* Doom98FacePath = TEXT("/Game/Doom/Materials/M_Doom98Face.M_Doom98Face");
	inline const TCHAR* Doom98FaceRigPath = TEXT("/Game/Doom/Models/FaceRig/FaceRig.FaceRig");
	// '98's front end: pictures rendered with Blender (Tools/Art98, -run=DoomContent -art98)
	inline const TCHAR* Doom98FacesPath = TEXT("/Game/Doom/Materials/T_Doom98Faces.T_Doom98Faces");
	inline const TCHAR* Doom98HeroPath = TEXT("/Game/Doom/Materials/T_Doom98Hero.T_Doom98Hero");
	inline const TCHAR* Doom98SignsPath = TEXT("/Game/Doom/Materials/T_Doom98Signs.T_Doom98Signs");
	inline const TCHAR* Doom98SignPath = TEXT("/Game/Doom/Materials/M_Doom98Sign.M_Doom98Sign");
	inline const TCHAR* Doom98HoloPath = TEXT("/Game/Doom/Materials/M_Doom98Holo.M_Doom98Holo");
	inline const TCHAR* Doom98FontPath = TEXT("/Engine/EngineFonts/DroidSansMono.DroidSansMono");
	inline const TCHAR* CollectionPath = TEXT("/Game/Doom/Materials/MPC_Doom.MPC_Doom");

	DOOMUE_API UMaterialInterface* WorldMaterial(bool bModern);
	DOOMUE_API UMaterialInterface* SkyMaterial();
	DOOMUE_API UMaterialInterface* SpriteMaterial();
	DOOMUE_API UMaterialInterface* SpriteFuzzMaterial();
	/** The '98 renderer's post-process material (16-bit colour, ordered dithering); null when missing. */
	DOOMUE_API UMaterialInterface* Doom98PostMaterial();
	/** '98's view models: vertex colours times the "Light" vector. */
	DOOMUE_API UMaterialInterface* Doom98ModelMaterial();
	/** '98's skeletal models: vertex colours shaded by the surface's facing, times "Light". */
	DOOMUE_API UMaterialInterface* Doom98SkinMaterial();
	/** The live corner face's material (Doom98FaceRig.h). Null, quietly, when it hasn't been generated. */
	DOOMUE_API UMaterialInterface* Doom98FaceMaterial();
	/** '98's front end. Null when missing: the game then keeps Doom's own menu and status bar. */
	DOOMUE_API UTexture2D* Doom98Faces();
	DOOMUE_API UTexture2D* Doom98Hero();
	/** '98's signs over doors (an atlas of rows) and the materials of the detail's own sections. */
	DOOMUE_API UTexture2D* Doom98Signs();
	DOOMUE_API UMaterialInterface* Doom98SignMaterial();
	DOOMUE_API UMaterialInterface* Doom98HoloMaterial();
	/** The engine's monospaced font, for '98's typed text. */
	DOOMUE_API UFont* Doom98Font();
	/** The unit quad every sprite draws (UDoomSpriteComponent): Y right 0..1, Z up 0..1, facing -X,
	 *  built once at runtime from a mesh description (it needs no asset, so packaged builds have it too). */
	DOOMUE_API UStaticMesh* SpriteQuad();
	DOOMUE_API UMaterialParameterCollection* Collection();
	DOOMUE_API const TCHAR* ParticlesPath(EDoomParticles Kind);
	DOOMUE_API UNiagaraSystem* Particles(EDoomParticles Kind);
}
