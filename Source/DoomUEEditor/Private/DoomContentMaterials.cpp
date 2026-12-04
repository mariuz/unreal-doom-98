// The content builder's materials: the parameter collection and the classic, modern, sky, sprite
// and fuzz materials, with Doom's light diminishing and palette lookups as Custom HLSL nodes.
#include "DoomContentBuilder.h"
#include "DoomContentPrivate.h"
#include "UObject/Linker.h"
#include "Misc/FeedbackContext.h"
#include "DoomGameData.h"
#include "DoomMapTiles.h"
#include "DoomAssets.h"
#include "DoomUE.h"
#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionCollectionParameter.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialExpressionCameraVectorWS.h"
#include "Materials/MaterialExpressionPreSkinnedPosition.h"
#include "Materials/MaterialExpressionVertexInterpolator.h"
#include "Materials/MaterialExpressionPixelDepth.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionSceneColor.h"
#include "Materials/MaterialExpressionSceneTexture.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Engine/Texture2D.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/SavePackage.h"
#include "Misc/PackageName.h"
#include "NiagaraSystem.h"
#include "DoomMapActors.h"
#include "DoomMapCheck.h"
#include "DoomMapGen.h"
#include "DoomWadWriter.h"
#include "DoomAI.h"
#include "DoomWad.h"
#include "DoomSettings.h"
#include "DoomInput.h"
#include "HAL/FileManager.h"
#include "DoomMap.h"
#include "DoomGraphics.h"
#include "DoomInfo.h"
#include "DoomWorld.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "DoomLevel.h"
#include "StaticMeshCompiler.h"
#include "Engine/StaticMesh.h"
#include "DoomWad.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FileHelpers.h"
#include "NiagaraEmitterHandle.h"

namespace
{

	// ---- Doom's light diminishing (r_main.c's scalelight / zlight tables) in HLSL ------------------
	// Inputs: Light (0..255 incl. fake contrast), Kind (0 wall/sprite, 0.5 plane, 1 full bright),
	// Depth (view depth, Unreal units), Extra (gun flash), Fixed (fixed colormap or -1), Scale.
	// Output: the COLORMAP row 0 (bright) .. 31 (dark), or -1 for full bright.
	// Smooth (a float the code before this declares): 1 leaves out Doom's steps (16 light levels,
	// 32 rows), for '98's light sheet, whose gradients would band on them.
	const TCHAR* DoomLevelHLSL = TEXT(R"(
float doomLevel = -1.0;
if (Kind < 0.75)
{
	bool steps = Smooth < 0.5;
	float lightnum = clamp((steps ? floor(Light / 16.0) : Light / 16.0) + Extra, 0.0, 15.0);
	float startmap = (15.0 - lightnum) * 4.0;
	float dist = max(Depth / Scale, 1.0);
	if (Kind > 0.25)
	{
		float idx = min(steps ? floor(dist / 16.0) : dist / 16.0, 127.0);          // zlight: distance
		doomLevel = startmap - (steps ? floor(floor(160.0 / (idx + 1.0)) / 2.0) : 80.0 / (idx + 1.0));
	}
	else
	{
		float idx = min(steps ? floor(2560.0 / dist) : 2560.0 / dist, 47.0);         // scalelight: projected scale
		doomLevel = startmap - (steps ? floor(idx / 2.0) : idx / 2.0);
	}
	doomLevel = clamp(doomLevel, 0.0, 31.0);
}
if (Fixed >= 0.0 && Fixed < 31.5) doomLevel = Fixed;
)");

	// '98's light sheet (Doom98Light.h), before DoomLevelHLSL. The code before this declares Light
	// (the sector's), Fake (fake contrast) and Offset98 (1: sample half a texel in front of the
	// surface, so a wall takes its room's light and not what is behind it). It declares Smooth and
	// lm, the fixtures' coloured light that DoomShadeHLSL adds. The sheet's A is the base light as
	// the map began; the sector light texture's R - G is what the sector has changed by since.
	const TCHAR* Light98HLSL = TEXT(R"(
float Smooth = L98;
float3 lm = float3(0.0, 0.0, 0.0);
if (L98 > 0.5)
{
	float lw, lh;
	LM.GetDimensions(lw, lh);
	float2 lmuv = WP.xy * float2(SU, SV) + float2(BU, BV);
	float3 n = cross(ddx(WP), ddy(WP));
	float nl = length(n);
	if (Offset98 > 0.5 && nl > 1e-8)
	{
		n /= nl;
		if (dot(n, Parameters.CameraVector) < 0.0) n = -n;
		lmuv += n.xy * sign(float2(SU, SV)) * 0.5 / float2(lw, lh);
	}
	float4 lms = LM.SampleLevel(LMSampler, lmuv, 0);
	lm = lms.rgb;
	Light = lms.a * 255.0 + (LightRGB.r - LightRGB.g) * 255.0 + Fake;
}
)");

	// Colour through the chosen colormap row: Doom's rows darken in palette (gamma) space.
	const TCHAR* DoomShadeHLSL = TEXT(R"(
float3 outc = c;
if (Fixed > 31.5)
{
	float g = 1.0 - dot(pow(saturate(c), 1.0 / 2.2), float3(0.299, 0.587, 0.114));
	outc = pow(saturate(g), 2.2).xxx;    // invulnerability: inverted greys
}
else if (doomLevel >= 0.0)
{
	outc = c * (pow((32.0 - doomLevel) / 32.0, 2.2) + (Fixed < 0.0 ? lm : float3(0.0, 0.0, 0.0)));
}
)");

	// '98's built surfaces (docs/Doom98.md), after Light98HLSL: a wall or flat whose texture has a
	// role (the MID's Role98: 1 tech, 2 steel, 3 masonry, 4 padded, 5 floor or ceiling) is drawn as
	// panels made here from the pixel's place in the map, not with the WAD's texture: seams, bevels
	// lit from above, bolts, the padding's rounded inset. It replaces c, the colour Doom's light
	// then shades. Detail fades where a panel is only a few pixels wide.
	// Roles 8 to 10 draw what glows or flows (a liquid in Tint98's colour, a console of screens, a
	// light panel in Tint98's light) and give glow98, light of their own that the code after adds.
	const TCHAR* Surface98HLSL = TEXT(R"(
float3 glow98 = float3(0.0, 0.0, 0.0);
if (L98 > 0.5 && Role98 > 0.5)
{
	float3 sg = cross(ddx(WP), ddy(WP));
	float sgl = length(sg);
	float3 sn = sgl > 1e-8 ? sg / sgl : float3(0.0, 0.0, 1.0);
	if (dot(sn, Parameters.CameraVector) < 0.0) sn = -sn;
	float3 mp = WP / Scale;
	bool level = abs(sn.z) > 0.7;
	float2 st = mp.xy;
	if (!level)
	{
		float2 along = normalize(float2(-sn.y, sn.x) + float2(1e-5, 0.0));
		st = float2(dot(mp.xy, along), mp.z);
	}
	float2 cell = float2(64.0, 128.0);
	float3 base = float3(0.33, 0.33, 0.315); // (the palette: a research lab's. Pale concrete and panels, charcoal, white, orange for what warns)
	float bolts = 1.0, padded = 0.0, bevel = 0.22;
	if (Role98 > 4.5)
	{
		cell = float2(64.0, 64.0); bolts = 0.0;
		base = sn.z > 0.0 ? float3(0.115, 0.12, 0.125) : float3(0.27, 0.275, 0.27);
		bevel = 0.1;
	}
	else if (Role98 > 3.5) { cell = float2(64.0, 64.0); base = float3(0.5, 0.5, 0.475); bolts = 0.0; padded = 1.0; }
	else if (Role98 > 2.5) { cell = float2(64.0, 32.0); base = float3(0.24, 0.23, 0.21); bolts = 0.0; bevel = 0.12; }
	else if (Role98 > 1.5) { cell = float2(32.0, 64.0); base = float3(0.075, 0.08, 0.088); }
	float ribbed = 0.0, rocky = 0.0;
	if (Role98 > 6.5 && Role98 < 7.5) { rocky = 1.0; bolts = 0.0; bevel = 0.0; cell = float2(96.0, 96.0); base = float3(0.105, 0.085, 0.065) * Tint98; }
	else if (Role98 > 5.5 && Role98 < 6.5) { ribbed = 1.0; bolts = 1.0; cell = float2(64.0, 128.0); base = float3(0.2, 0.205, 0.2); }
	float2 q = st / cell;
	if (Role98 > 2.5 && Role98 < 3.5) q.x += 0.5 * fmod(abs(floor(q.y)), 2.0);
	float2 id = floor(q);
	float2 f = q - id;
	float2 edge = min(f, 1.0 - f) * cell;
	float near = min(edge.x, edge.y);
	float fade = saturate(2.2 - 0.3 * length(fwidth(st)));
	float tone = frac(sin(dot(id, float2(127.1, 311.7))) * 43758.5453);
	float3 col = base * (0.92 + 0.16 * tone);
	// the bevel: light on a panel's top and left edges, shade on its bottom and right
	float lit = (1.0 - smoothstep(0.0, 4.0, (1.0 - f.y) * cell.y)) - (1.0 - smoothstep(0.0, 4.0, f.y * cell.y))
		+ 0.4 * ((1.0 - smoothstep(0.0, 4.0, f.x * cell.x)) - (1.0 - smoothstep(0.0, 4.0, (1.0 - f.x) * cell.x)));
	col *= 1.0 + bevel * lit * fade;
	// the seam between panels
	col *= lerp(1.0, lerp(0.3, 1.0, smoothstep(1.0, 2.0, near)), fade * (1.0 - rocky));
	if (ribbed > 0.5)
	{
		// a door: ribs across it, lit on top and shaded underneath
		float rib = frac(st.y / 16.0);
		col *= 1.0 + fade * (0.22 * (1.0 - smoothstep(0.0, 0.18, rib)) - 0.3 * smoothstep(0.75, 1.0, rib));
	}
	if (rocky > 0.5)
	{
		// rock: three sizes of lumps from the same place in the map, and cracks where they meet
		float2 r1 = st / 37.0, r2 = st / 13.0, r3 = st / 5.0;
		float n1 = frac(sin(dot(floor(r1), float2(127.1, 311.7))) * 43758.5453);
		float n2 = frac(sin(dot(floor(r2), float2(269.5, 183.3))) * 43758.5453);
		float n3 = frac(sin(dot(floor(r3), float2(419.2, 371.9))) * 43758.5453);
		float2 e1 = min(frac(r1), 1.0 - frac(r1)) * 37.0;
		float crack = smoothstep(0.6, 2.2, min(e1.x, e1.y));
		col = base * (0.62 + 0.5 * n1 + 0.3 * n2 * fade + 0.16 * n3 * fade) * lerp(1.0, lerp(0.55, 1.0, crack), fade);
	}
	if (bolts > 0.5)
	{
		float2 corner = abs(f - 0.5) * cell - (cell * 0.5 - 7.0);
		float bolt = length(corner);
		col *= lerp(1.0, lerp(0.5, 1.0, smoothstep(1.3, 2.1, bolt)), fade);
		col += base * 0.35 * (1.0 - smoothstep(0.0, 1.0, bolt)) * fade;
	}
	if (padded > 0.5)
	{
		float2 pd = abs(f - 0.5) * cell - (cell * 0.5 - 12.0);
		float sd = length(max(pd, 0.0)) + min(max(pd.x, pd.y), 0.0) - 5.0;
		col *= lerp(1.0, sd < 0.0 ? 1.1 : 0.82, fade);
		col *= lerp(1.0, lerp(0.55, 1.0, smoothstep(0.6, 1.6, abs(sd))), fade);
		col *= 1.0 + 0.12 * fade * saturate(-sd / 10.0) * (f.y - 0.5);
	}
)") TEXT(R"(
#ifndef H98
#define H98(p) frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453)
#define VN98(p) lerp(lerp(H98(floor(p)), H98(floor(p) + float2(1.0, 0.0)), smoothstep(0.0, 1.0, frac(p).x)), lerp(H98(floor(p) + float2(0.0, 1.0)), H98(floor(p) + float2(1.0, 1.0)), smoothstep(0.0, 1.0, frac(p).x)), smoothstep(0.0, 1.0, frac(p).y))
#endif
	const float Finish98 = 1.0; // how much of it: 0 is the clean panels of before
	if (Role98 < 7.5 && Finish98 > 0.001)
	{
		// The finish: nothing in a place like this is clean. Grime in broad patches and a fine grain
		// everywhere; on walls each panel darker toward its foot, with thin streaks run down from the
		// seam above; on floors scuffs and stains; and paint chipped back to bright metal along edges.
		// All of it from the place in the map, so it stays put, and none of it past where it would shimmer.
		float amount = Finish98 * fade;
		float g1 = VN98(st / 41.0), g2 = VN98(st / 11.0 + 7.3), g3 = VN98(st / 3.1 + 19.1);
		float worn = 1.0 - rocky;
		col *= lerp(1.0, 0.6 + 0.55 * saturate(g1 * 0.65 + g2 * 0.35), 0.8 * amount);
		col *= 1.0 - 0.12 * (g3 - 0.5) * amount;
		if (!level)
		{
			col *= lerp(1.0, 0.78 + 0.22 * smoothstep(0.0, 0.55, f.y), amount * worn);
			float streak = VN98(float2(st.x / 2.3, id.y * 9.1));
			float reach = 28.0 + 60.0 * VN98(float2(st.x / 7.0, id.y * 3.7));
			float run = saturate(1.0 - (1.0 - f.y) * cell.y / reach);
			col *= 1.0 - 0.32 * smoothstep(0.62, 0.9, streak) * run * amount * worn;
		}
		else
		{
			float scuff = VN98(float2(st.x / 1.7 + st.y / 23.0, st.y / 29.0));
			col *= 1.0 + 0.2 * smoothstep(0.8, 0.95, scuff) * g1 * amount;
			col *= 1.0 - 0.28 * smoothstep(0.55, 0.9, VN98(st / 67.0 + 3.0)) * amount;
		}
		float chip = smoothstep(0.55, 0.8, VN98(st / 4.3 + 31.0)) * (1.0 - smoothstep(1.5, 5.0, near));
		col = lerp(col, col * 1.55 + 0.015, chip * 0.6 * amount * worn * (1.0 - 0.5 * padded));
	}
	if (Role98 > 4.5 && sn.z > 0.0)
	{
		// a floor: a yellow line along every fourth row of plates
		float row = fmod(abs(id.y), 4.0);
		if (row < 0.5 && f.y > 0.44 && f.y < 0.56) col = lerp(col, float3(0.62, 0.23, 0.015), 0.75 * fade);
	}
	if (Role98 > 7.5)
	{
		float t98 = Tic / 35.0;
		float2 tf = frac(TUV);
		if (Role98 > 13.5)
		{
			// a teleporter pad: rings of light running out from the middle of each plate
			float2 pf = frac(st / 64.0) - 0.5;
			float pr = length(pf);
			float rings = saturate(1.0 - abs(frac(pr * 6.0 - t98 * 0.6) - 0.5) * 6.0) * step(pr, 0.47);
			col = float3(0.03, 0.03, 0.035) * lerp(0.6, 1.0, smoothstep(0.47, 0.5, pr));
			glow98 = Tint98 * rings * 0.9;
		}
		else if (Role98 > 12.5)
		{
			// an exit sign: lit chevrons pointing along it
			float chevron = step(frac(tf.x * 3.0 - abs(tf.y - 0.5) * 1.2), 0.38) * step(0.14, tf.y) * step(tf.y, 0.86);
			col = float3(0.03, 0.03, 0.035);
			glow98 = Tint98 * chevron * 0.9;
		}
		else if (Role98 > 11.5)
		{
			// a key-coloured door frame: a strip of that key's light, breathing
			float band = smoothstep(0.5, 0.18, abs(tf.x - 0.5));
			col = lerp(float3(0.04, 0.04, 0.05), Tint98 * 0.5, band);
			glow98 = Tint98 * band * (0.5 + 0.2 * sin(t98 * 3.0));
		}
		else if (Role98 > 10.5)
		{
			// a switch: a steel plate with a dark box, a lamp in Tint98 (green waiting, red thrown) and a lever slot
			// (bands across the whole plate: a switch's wall can be narrower than its texture)
			float plate = step(abs(tf.y - 0.5), 0.2);
			float lamp = step(abs(abs(tf.y - 0.5) - 0.155), 0.03); // a bar along the plate's top and bottom: one shows however the texture is pegged
			float slot = step(abs(tf.y - 0.6), 0.02) * step(abs(frac(tf.x * 4.0) - 0.5), 0.3);
			col = float3(0.2, 0.21, 0.23) * (0.9 + 0.2 * tone);
			col = lerp(col, float3(0.03, 0.03, 0.035), plate);
			col = lerp(col, float3(0.25, 0.26, 0.28), slot);
			col = lerp(col, Tint98, lamp);
			glow98 = Tint98 * lamp * 1.2;
		}
		else if (Role98 > 9.5)
		{
			// a light panel: a grey frame around strips of light
			float2 lp = frac(st / float2(32.0, 16.0));
			float strip = step(0.1, lp.x) * step(lp.x, 0.9) * step(0.24, lp.y) * step(lp.y, 0.76);
			col = lerp(float3(0.1, 0.105, 0.11), Tint98 * 0.9, strip);
			glow98 = Tint98 * 0.8 * strip;
		}
		else if (Role98 > 8.5)
		{
			// a console: dark casing with a screen in most cells, each with its own lines and blink
			float2 cq = st / 32.0;
			float2 ci = floor(cq);
			float2 cf = cq - ci;
			float ch = frac(sin(dot(ci, float2(41.3, 289.1))) * 43758.5453);
			float inside = step(0.12, cf.x) * step(cf.x, 0.88) * step(0.15, cf.y) * step(cf.y, 0.85);
			col = float3(0.03, 0.033, 0.04) * (0.8 + 0.4 * ch);
			col *= lerp(1.0, lerp(0.4, 1.0, smoothstep(0.5, 1.5, min(min(cf.x, 1.0 - cf.x), min(cf.y, 1.0 - cf.y)) * 32.0)), fade);
			if (ch > 0.3)
			{
				float row = floor(cf.y * 7.0);
				float typed = step(0.4, frac(cf.y * 7.0)) * step(cf.x, 0.2 + 0.6 * frac(ch * 13.0 + row * 0.31));
				float blink = 0.75 + 0.25 * sin(t98 * (2.0 + ch * 5.0) + ch * 40.0);
				float3 screen = ch > 0.75 ? float3(0.95, 0.42, 0.04) : float3(0.08, 0.45, 0.95);
				glow98 = screen * inside * (0.12 + 0.75 * typed * fade) * blink;
				col = lerp(col, float3(0.005, 0.01, 0.02), inside);
			}
		}
		else
		{
			// a liquid: slow ripples in its own colour; down a wall it falls
			float2 lq = st + (level ? float2(0.0, 0.0) : float2(0.0, t98 * 26.0));
			float wave = sin(lq.x / 9.0 + t98 * 1.1) * sin(lq.y / 11.0 - t98 * 0.8) + 0.6 * sin((lq.x + lq.y) / 17.0 + t98 * 1.6);
			col = Tint98 * (0.34 + 0.12 * wave);
			glow98 = Tint98 * 0.04 * (1.0 + wave);
		}
	}
	if (Mark > 0.25 && Mark < 0.75)
	{
		col = float3(0.7, 0.26, 0.015); // warning orange: a railing
	}
	if (Mark > 0.75)
	{
		// a door's lintel: hazard stripes
		col = frac((st.x + st.y) / 14.0) < 0.5 ? float3(0.62, 0.23, 0.015) : float3(0.015, 0.015, 0.015);
		col *= lerp(0.6, 1.0, smoothstep(0.6, 1.6, min(abs(frac(st.y / 10.0) - 0.5) * 10.0, 5.0)));
	}
	c = col;
}
)");

	template <typename T>
	T* Expr(UMaterial* M, int32 X, int32 Y)
	{
		return Cast<T>(UMaterialEditingLibrary::CreateMaterialExpression(M, T::StaticClass(), X, Y));
	}

	UMaterialExpressionCustom* Custom(UMaterial* M, int32 X, int32 Y, const FString& Desc, const FString& Code, ECustomMaterialOutputType Out, std::initializer_list<const TCHAR*> InputNames)
	{
		UMaterialExpressionCustom* C = Expr<UMaterialExpressionCustom>(M, X, Y);
		C->Description = Desc;
		C->Code = Code;
		C->OutputType = Out;
		C->Inputs.Reset();
		for (const TCHAR* N : InputNames)
		{
			FCustomInput In;
			In.InputName = FName(N);
			C->Inputs.Add(In);
		}
		return C;
	}

	void WireIndex(UMaterialExpression* From, int32 OutIndex, UMaterialExpressionCustom* To, const TCHAR* InputName)
	{
		for (FCustomInput& In : To->Inputs)
		{
			if (In.InputName == FName(InputName))
			{
				In.Input.Connect(OutIndex, From);
				return;
			}
		}
		UE_LOG(LogDoomContent, Error, TEXT("No input %s on %s"), InputName, *To->Description);
	}

	/** Connects a named output pin ("" = the first) to a Custom node input. */
	void Wire(UMaterialExpression* From, const TCHAR* FromOutput, UMaterialExpressionCustom* To, const TCHAR* InputName)
	{
		int32 OutIndex = INDEX_NONE;
		const TArray<FExpressionOutput>& Outs = From->GetOutputs();
		for (int32 i = 0; i < Outs.Num(); ++i)
		{
			if (Outs[i].OutputName == FName(FromOutput))
			{
				OutIndex = i;
				break;
			}
		}
		if (OutIndex == INDEX_NONE)
		{
			UE_LOG(LogDoomContent, Error, TEXT("No output '%s' on %s"), FromOutput, *From->GetName());
			OutIndex = 0;
		}
		WireIndex(From, OutIndex, To, InputName);
	}

	UMaterialExpressionScalarParameter* Scalar(UMaterial* M, int32 X, int32 Y, const TCHAR* Name, float Default)
	{
		UMaterialExpressionScalarParameter* P = Expr<UMaterialExpressionScalarParameter>(M, X, Y);
		P->ParameterName = Name;
		P->DefaultValue = Default;
		return P;
	}

	UMaterialExpressionCollectionParameter* Global(UMaterial* M, UMaterialParameterCollection* MPC, int32 X, int32 Y, const TCHAR* Name)
	{
		UMaterialExpressionCollectionParameter* P = Expr<UMaterialExpressionCollectionParameter>(M, X, Y);
		P->Collection = MPC;
		P->ParameterName = Name;
		P->ParameterId = MPC->GetParameterId(Name);
		return P;
	}

	UMaterialExpressionTextureSampleParameter2D* TexParam(UMaterial* M, int32 X, int32 Y, const TCHAR* Name, UTexture* Default, EMaterialSamplerType Type)
	{
		UMaterialExpressionTextureSampleParameter2D* T = Expr<UMaterialExpressionTextureSampleParameter2D>(M, X, Y);
		T->ParameterName = Name;
		T->Texture = Default;
		T->SamplerType = Type;
		return T;
	}

	UMaterial* NewMaterial(const FString& Name)
	{
		UPackage* Pkg = DoomContent::MakePackage(Name);
		UMaterial* M = NewObject<UMaterial>(Pkg, FName(*Name), RF_Public | RF_Standalone | RF_Transactional);
		M->TwoSided = true;
		return M;
	}

	UTexture2D* LinearDefault()
	{
		const FString Name = TEXT("T_DoomLinearWhite");
		if (UTexture2D* Existing = LoadObject<UTexture2D>(nullptr, *(FString(DoomContent::Folder) + Name + TEXT(".") + Name)))
		{
			return Existing;
		}
		UPackage* Pkg = DoomContent::MakePackage(Name);
		UTexture2D* T = NewObject<UTexture2D>(Pkg, FName(*Name), RF_Public | RF_Standalone);
		TArray<FColor> Px;
		Px.Init(FColor(160, 160, 160, 255), 16);
		T->Source.Init(4, 4, 1, 1, TSF_BGRA8, reinterpret_cast<const uint8*>(Px.GetData()));
		T->SRGB = false;
		T->CompressionSettings = TC_VectorDisplacementmap;
		T->Filter = TF_Nearest;
		T->MipGenSettings = TMGS_NoMipmaps;
		T->PostEditChange();
		DoomContent::Save(T);
		return T;
	}

	/** The inputs Light98HLSL reads, wired to a Custom node that lists them: the light sheet (the
	 *  level sets "Lightmap98"), the pixel's world position and the sheet's place (globals). */
	void WireLight98(UMaterial* M, UMaterialParameterCollection* MPC, UMaterialExpressionCustom* To, UTexture* LinearDefaultTex, int32 X, int32 Y)
	{
		UMaterialExpressionTextureObjectParameter* Sheet = Expr<UMaterialExpressionTextureObjectParameter>(M, X, Y);
		Sheet->ParameterName = TEXT("Lightmap98");
		Sheet->Texture = LinearDefaultTex;
		Sheet->SamplerType = SAMPLERTYPE_LinearColor;
		WireIndex(Sheet, 0, To, TEXT("LM"));
		WireIndex(Expr<UMaterialExpressionWorldPosition>(M, X, Y + 100), 0, To, TEXT("WP"));
		Wire(Global(M, MPC, X, Y + 180, TEXT("Light98")), TEXT(""), To, TEXT("L98"));
		Wire(Global(M, MPC, X, Y + 260, TEXT("Light98SU")), TEXT(""), To, TEXT("SU"));
		Wire(Global(M, MPC, X, Y + 340, TEXT("Light98SV")), TEXT(""), To, TEXT("SV"));
		Wire(Global(M, MPC, X, Y + 420, TEXT("Light98BU")), TEXT(""), To, TEXT("BU"));
		Wire(Global(M, MPC, X, Y + 500, TEXT("Light98BV")), TEXT(""), To, TEXT("BV"));
	}

	/** Light texture lookup shared by world and sprite materials: returns the sample expression. */
	UMaterialExpressionTextureSampleParameter2D* SectorLightLookup(UMaterial* M, UMaterialExpression* SectorSource, const TCHAR* SectorOutput, UTexture* LinearTex, int32 X, int32 Y)
	{
		UMaterialExpressionScalarParameter* Rows = Scalar(M, X - 400, Y + 120, TEXT("SectorLightRows"), 1.f);
		UMaterialExpressionCustom* UV = Custom(M, X - 200, Y, TEXT("SectorUV"), TEXT(
			"float s = floor(Sector + 0.5);\n"
			"return float2((fmod(s, 256.0) + 0.5) / 256.0, (floor(s / 256.0) + 0.5) / max(Rows, 1.0));"),
			CMOT_Float2, { TEXT("Sector"), TEXT("Rows") });
		Wire(SectorSource, SectorOutput, UV, TEXT("Sector"));
		Wire(Rows, TEXT(""), UV, TEXT("Rows"));
		UMaterialExpressionTextureSampleParameter2D* L = TexParam(M, X, Y, TEXT("SectorLights"), LinearTex, SAMPLERTYPE_LinearColor);
		L->Coordinates.Connect(0, UV);
		return L;
	}

	/**
	 * '98's bilinear textures. The WAD's textures are created with nearest filtering, and a texture's
	 * filter can't change while it lives, so with the Bilinear global on this blends the four texels
	 * around UV by hand, at the mip the nearest sampler would pick (mip 0 with bMipZero, the sky).
	 * The blend is weighted by alpha, so the transparent texels of masked textures and sprites add
	 * no dark fringe. With Bilinear off it returns Near, the plain sample. Returns RGBA.
	 */
	UMaterialExpressionCustom* Bilinear98(UMaterial* M, UMaterialParameterCollection* MPC, UMaterialExpression* UV, UMaterialExpressionTextureSampleParameter2D* Near,
		UTexture* ColorDefault, int32 X, int32 Y, bool bMipZero = false)
	{
		// the same parameter as the sample node's ("Tex"), as an object the Custom node can sample
		UMaterialExpressionTextureObjectParameter* Obj = Expr<UMaterialExpressionTextureObjectParameter>(M, X - 300, Y + 200);
		Obj->ParameterName = Near->ParameterName;
		Obj->Texture = ColorDefault;
		Obj->SamplerType = SAMPLERTYPE_Color;
		UMaterialExpressionCollectionParameter* Flag = Global(M, MPC, X - 300, Y + 300, TEXT("Bilinear"));
		const FString Lod = bMipZero ? TEXT("float lod = 0.0;\n") : TEXT(
			"float2 dx = ddx(UV) * size, dy = ddy(UV) * size;\n"
			"float lod = clamp(floor(0.5 * log2(max(max(dot(dx, dx), dot(dy, dy)), 1e-8)) + 0.5), 0.0, levels - 1.0);\n");
		UMaterialExpressionCustom* B = Custom(M, X, Y, TEXT("Bilinear98"), FString(TEXT(
			"if (Flag < 0.5) return Near;\n"
			"float w, h, levels;\n"
			"Tex.GetDimensions(0, w, h, levels);\n"
			"float2 size = float2(w, h);\n")) + Lod + TEXT(
			"size = max(floor(size / exp2(lod)), 1.0);\n"
			"float2 st = UV * size - 0.5;\n"
			"float2 i = floor(st), f = st - i;\n"
			"float4 a = Tex.SampleLevel(TexSampler, (i + float2(0.5, 0.5)) / size, lod);\n"
			"float4 b = Tex.SampleLevel(TexSampler, (i + float2(1.5, 0.5)) / size, lod);\n"
			"float4 c = Tex.SampleLevel(TexSampler, (i + float2(0.5, 1.5)) / size, lod);\n"
			"float4 d = Tex.SampleLevel(TexSampler, (i + float2(1.5, 1.5)) / size, lod);\n"
			"float wa = (1.0 - f.x) * (1.0 - f.y) * a.a, wb = f.x * (1.0 - f.y) * b.a, wc = (1.0 - f.x) * f.y * c.a, wd = f.x * f.y * d.a;\n"
			"float sum = wa + wb + wc + wd;\n"
			"float3 rgb = sum > 1e-4 ? (a.rgb * wa + b.rgb * wb + c.rgb * wc + d.rgb * wd) / sum : float3(0, 0, 0);\n"
			"return float4(rgb, sum);"),
			CMOT_Float4, { TEXT("Near"), TEXT("Tex"), TEXT("UV"), TEXT("Flag") });
		Wire(Near, TEXT("RGBA"), B, TEXT("Near"));
		WireIndex(Obj, 0, B, TEXT("Tex"));
		WireIndex(UV, 0, B, TEXT("UV"));
		Wire(Flag, TEXT(""), B, TEXT("Flag"));
		return B;
	}

	UMaterialExpressionComponentMask* Mask98(UMaterial* M, UMaterialExpression* In, bool bAlpha, int32 X, int32 Y)
	{
		UMaterialExpressionComponentMask* Mask = Expr<UMaterialExpressionComponentMask>(M, X, Y);
		Mask->R = !bAlpha; Mask->G = !bAlpha; Mask->B = !bAlpha; Mask->A = bAlpha;
		Mask->Input.Connect(0, In);
		return Mask;
	}

	/**
	 * Palette-exact lighting: the texel's palette index (TexIndex) and the colormap row (Level,
	 * 0 bright .. 31 dark, 32 = the invulnerability greys) pick the colour from the WAD's
	 * COLORMAP rows run through PLAYPAL (the Colormap texture, 256 x 34). With PaletteExact off
	 * the smooth approximation (Approx) is used instead.
	 */
	UMaterialExpression* PaletteExact(UMaterial* M, UMaterialParameterCollection* MPC, UMaterialExpression* UV, UMaterialExpression* Level,
		UMaterialExpression* Approx, UTexture* ColorDefault, UTexture* LinearDefaultTex, int32 X, int32 Y, bool bMipZero = false)
	{
		UMaterialExpressionTextureSampleParameter2D* Index = TexParam(M, X - 600, Y, TEXT("TexIndex"), LinearDefaultTex, SAMPLERTYPE_LinearColor);
		Index->Coordinates.Connect(0, UV);
		if (bMipZero)
		{
			// the sky: no derivative-based mips (its u jumps where atan2 wraps)
			Index->MipValueMode = TMVM_MipLevel;
			UMaterialExpressionConstant* Mip0 = Expr<UMaterialExpressionConstant>(M, X - 800, Y + 100);
			Mip0->R = 0.f;
			Index->MipValue.Connect(0, Mip0);
		}
		// rows: 34 per PLAYPAL palette; Palette picks the screen palette (damage red, pickup gold...)
		UMaterialExpressionCollectionParameter* Pal = Global(M, MPC, X - 600, Y + 200, TEXT("Palette"));
		UMaterialExpressionCollectionParameter* Rows = Global(M, MPC, X - 600, Y + 280, TEXT("PaletteRows"));
		UMaterialExpressionCustom* CmapUV = Custom(M, X - 400, Y, TEXT("ColormapUV"), TEXT(
			"float i = floor(Index * 255.0 + 0.5);\n"
			"float row = floor(Palette + 0.5) * 34.0 + clamp(Level, 0.0, 33.0);\n"
			"return float2((i + 0.5) / 256.0, (row + 0.5) / max(Rows, 34.0));"),
			CMOT_Float2, { TEXT("Index"), TEXT("Level"), TEXT("Palette"), TEXT("Rows") });
		Wire(Index, TEXT("R"), CmapUV, TEXT("Index"));
		WireIndex(Level, 0, CmapUV, TEXT("Level"));
		Wire(Pal, TEXT(""), CmapUV, TEXT("Palette"));
		Wire(Rows, TEXT(""), CmapUV, TEXT("Rows"));
		UMaterialExpressionTextureSampleParameter2D* Cmap = TexParam(M, X - 200, Y, TEXT("Colormap"), ColorDefault, SAMPLERTYPE_Color);
		Cmap->Coordinates.Connect(0, CmapUV);
		Cmap->MipValueMode = TMVM_MipLevel;
		UMaterialExpressionConstant* Zero = Expr<UMaterialExpressionConstant>(M, X - 400, Y + 120);
		Zero->R = 0.f;
		Cmap->MipValue.Connect(0, Zero);
		UMaterialExpressionCollectionParameter* Flag = Global(M, MPC, X - 200, Y + 200, TEXT("PaletteExact"));
		UMaterialExpressionCustom* Final = Custom(M, X, Y, TEXT("PaletteSelect"), TEXT("return Flag > 0.5 ? Exact : Approx;"),
			CMOT_Float3, { TEXT("Exact"), TEXT("Approx"), TEXT("Flag") });
		Wire(Cmap, TEXT("RGB"), Final, TEXT("Exact"));
		WireIndex(Approx, 0, Final, TEXT("Approx"));
		Wire(Flag, TEXT(""), Final, TEXT("Flag"));
		return Final;
	}

	UMaterial* BuildWorld(UMaterialParameterCollection* MPC, UTexture* ColorDefault, UTexture* LinearDefaultTex, bool bModern)
	{
		UMaterial* M = NewMaterial(bModern ? TEXT("M_DoomWorldLit") : TEXT("M_DoomWorld"));
		M->SetShadingModel(bModern ? MSM_DefaultLit : MSM_Unlit);
		// the baked tiles are Nanite: without the flag a cooked game draws them with the default material
		M->SetUsageByFlag(MATUSAGE_Nanite, bModern);
		M->BlendMode = BLEND_Masked;
		M->OpacityMaskClipValue = 0.5f;

		UMaterialExpressionTextureCoordinate* UV0 = Expr<UMaterialExpressionTextureCoordinate>(M, -1400, -200);
		UMaterialExpressionTextureCoordinate* UV1 = Expr<UMaterialExpressionTextureCoordinate>(M, -1400, 200);
		UV1->CoordinateIndex = 1;
		UMaterialExpressionScalarParameter* ScrollU = Scalar(M, -1400, -80, TEXT("ScrollU"), 0.f);
		UMaterialExpressionCollectionParameter* Tic = Global(M, MPC, -1400, 0, TEXT("Tic"));

		// scrolling walls (linedef special 48): one texel per tic
		UMaterialExpressionCustom* Scroll = Custom(M, -1100, -200, TEXT("ScrollUV"), TEXT("return UV + float2(ScrollU * Tic, 0);"), CMOT_Float2,
			{ TEXT("UV"), TEXT("ScrollU"), TEXT("Tic") });
		Wire(UV0, TEXT(""), Scroll, TEXT("UV"));
		Wire(ScrollU, TEXT(""), Scroll, TEXT("ScrollU"));
		Wire(Tic, TEXT(""), Scroll, TEXT("Tic"));

		UMaterialExpressionTextureSampleParameter2D* Tex = TexParam(M, -800, -250, TEXT("Tex"), ColorDefault, SAMPLERTYPE_Color);
		Tex->Coordinates.Connect(0, Scroll);

		UMaterialExpressionComponentMask* SectorMask = Expr<UMaterialExpressionComponentMask>(M, -1150, 200);
		SectorMask->R = 1; SectorMask->G = 0; SectorMask->B = 0; SectorMask->A = 0;
		SectorMask->Input.Connect(0, UV1);
		UMaterialExpressionTextureSampleParameter2D* Light = SectorLightLookup(M, SectorMask, TEXT(""), LinearDefaultTex, -800, 150);

		UMaterialExpressionVertexColor* VC = Expr<UMaterialExpressionVertexColor>(M, -800, 400);
		UMaterialExpressionPixelDepth* Depth = Expr<UMaterialExpressionPixelDepth>(M, -800, 500);
		UMaterialExpressionCollectionParameter* Extra = Global(M, MPC, -800, 580, TEXT("ExtraLight"));
		UMaterialExpressionCollectionParameter* Fixed = Global(M, MPC, -800, 660, TEXT("FixedColormap"));
		UMaterialExpressionCollectionParameter* Scale = Global(M, MPC, -800, 740, TEXT("DoomScale"));

		FString Code;
		if (bModern)
		{
			// Lit: the sector light becomes emissive "ambient" that Lumen spreads; full bright stays bright.
			Code = TEXT(
				"float3 c = TexRGBA.rgb;\n"
				"float Light = LightRGB.r * 255.0 + UV1.y;\n"
				"if (Fixed > 31.5) { float g = 1.0 - dot(pow(saturate(c), 1.0/2.2), float3(0.299,0.587,0.114)); return pow(saturate(g), 2.2).xxx; }\n"
				"if (Kind > 0.75) return c;\n"
				"float b = saturate((Light + Extra * 16.0) / 255.0);\n"
				"return c * pow(b, 2.2) * 0.35;");
		}
		else
		{
			Code = FString(TEXT("float3 c = TexRGBA.rgb;\nfloat Fake = UV1.y;\nfloat Offset98 = 1.0;\nfloat Light = LightRGB.r * 255.0 + Fake;\n"))
				+ Light98HLSL + Surface98HLSL + DoomLevelHLSL + DoomShadeHLSL + TEXT("return outc + (Fixed < 0.0 ? glow98 : float3(0.0, 0.0, 0.0));");
		}
		// the modern renderer with '98's built surfaces (the Look98 global, -look98): the same panels
		// as the base colour of a lit material, under Lumen and the map's real lights
		UMaterialExpressionCustom* LitBase = nullptr;
		if (bModern)
		{
			LitBase = Custom(M, -580, -480, TEXT("Surface98Lit"), FString(TEXT("float3 c = TexRGB;\n")) + Surface98HLSL + TEXT("return c + glow98;"), CMOT_Float3,
				{ TEXT("TexRGB"), TEXT("WP"), TEXT("L98"), TEXT("Role98"), TEXT("Scale"), TEXT("Mark"), TEXT("Tint98"), TEXT("Tic"), TEXT("TUV") });
			WireIndex(Scroll, 0, LitBase, TEXT("TUV"));
			{
				UMaterialExpressionVectorParameter* Tint = Expr<UMaterialExpressionVectorParameter>(M, -800, -360);
				Tint->ParameterName = TEXT("Tint98");
				Tint->DefaultValue = FLinearColor::White;
				WireIndex(Tint, 0, LitBase, TEXT("Tint98"));
				Wire(Tic, TEXT(""), LitBase, TEXT("Tic"));
			}
			Wire(Tex, TEXT("RGB"), LitBase, TEXT("TexRGB"));
			WireIndex(Expr<UMaterialExpressionWorldPosition>(M, -800, -600), 0, LitBase, TEXT("WP"));
			Wire(Global(M, MPC, -800, -520, TEXT("Look98")), TEXT(""), LitBase, TEXT("L98"));
			Wire(Scalar(M, -800, -440, TEXT("Role98"), 0.f), TEXT(""), LitBase, TEXT("Role98"));
			Wire(Scale, TEXT(""), LitBase, TEXT("Scale"));
			WireIndex(VC, 2, LitBase, TEXT("Mark"));
		}
		UMaterialExpressionCustom* Shade = bModern
			? Custom(M, -350, 0, TEXT("DoomLight"), Code, CMOT_Float3,
				{ TEXT("TexRGBA"), TEXT("LightRGB"), TEXT("UV1"), TEXT("Kind"), TEXT("Depth"), TEXT("Extra"), TEXT("Fixed"), TEXT("Scale") })
			: Custom(M, -350, 0, TEXT("DoomLight"), Code, CMOT_Float3,
				{ TEXT("TexRGBA"), TEXT("LightRGB"), TEXT("UV1"), TEXT("Kind"), TEXT("Depth"), TEXT("Extra"), TEXT("Fixed"), TEXT("Scale"),
					TEXT("LM"), TEXT("WP"), TEXT("L98"), TEXT("SU"), TEXT("SV"), TEXT("BU"), TEXT("BV"), TEXT("Role98"), TEXT("Mark"), TEXT("Tint98"), TEXT("Tic"), TEXT("TUV") });
		if (!bModern)
		{
			WireIndex(Scroll, 0, Shade, TEXT("TUV")); // the texture's own tiling: a switch sits where the WAD's does
			UMaterialExpressionVectorParameter* Tint = Expr<UMaterialExpressionVectorParameter>(M, -800, 1600);
			Tint->ParameterName = TEXT("Tint98");
			Tint->DefaultValue = FLinearColor::White;
			WireIndex(Tint, 0, Shade, TEXT("Tint98"));
			Wire(Tic, TEXT(""), Shade, TEXT("Tic"));
			WireIndex(VC, 2, Shade, TEXT("Mark")); // the vertex colour's green: '98's detail marks hazard-striped faces
			WireLight98(M, MPC, Shade, LinearDefaultTex, -800, 900);
			Wire(Scalar(M, -800, 1500, TEXT("Role98"), 0.f), TEXT(""), Shade, TEXT("Role98"));
		}
		UMaterialExpressionCustom* Texel = bModern ? nullptr : Bilinear98(M, MPC, Scroll, Tex, ColorDefault, -580, -250);
		if (Texel)
		{
			WireIndex(Texel, 0, Shade, TEXT("TexRGBA"));
		}
		else
		{
			WireIndex(LitBase, 0, Shade, TEXT("TexRGBA"));
		}
		Wire(Light, TEXT("RGB"), Shade, TEXT("LightRGB"));
		Wire(UV1, TEXT(""), Shade, TEXT("UV1"));
		WireIndex(VC, 1, Shade, TEXT("Kind")); // vertex colour pins are unnamed: 0 RGB, 1 R
		Wire(Depth, TEXT(""), Shade, TEXT("Depth"));
		Wire(Extra, TEXT(""), Shade, TEXT("Extra"));
		Wire(Fixed, TEXT(""), Shade, TEXT("Fixed"));
		Wire(Scale, TEXT(""), Shade, TEXT("Scale"));

		UMaterialExpression* Emissive = Shade;
		if (!bModern)
		{
			UMaterialExpressionCustom* Level = Custom(M, -350, 300, TEXT("DoomLevel"), FString(TEXT("float Smooth = 0.0;\nfloat Light = LightTex * 255.0 + UV1.y;\n")) + DoomLevelHLSL
				+ TEXT("if (Fixed > 31.5) doomLevel = 32.0;\nreturn max(doomLevel, 0.0);"),
				CMOT_Float1, { TEXT("LightTex"), TEXT("UV1"), TEXT("Kind"), TEXT("Depth"), TEXT("Extra"), TEXT("Fixed"), TEXT("Scale") });
			Wire(Light, TEXT("R"), Level, TEXT("LightTex"));
			Wire(UV1, TEXT(""), Level, TEXT("UV1"));
			WireIndex(VC, 1, Level, TEXT("Kind"));
			Wire(Depth, TEXT(""), Level, TEXT("Depth"));
			Wire(Extra, TEXT(""), Level, TEXT("Extra"));
			Wire(Fixed, TEXT(""), Level, TEXT("Fixed"));
			Wire(Scale, TEXT(""), Level, TEXT("Scale"));
			Emissive = PaletteExact(M, MPC, Scroll, Level, Shade, ColorDefault, LinearDefaultTex, 0, 500);
		}
		UMaterialEditingLibrary::ConnectMaterialProperty(Emissive, TEXT(""), MP_EmissiveColor);
		if (Texel)
		{
			UMaterialEditingLibrary::ConnectMaterialProperty(Mask98(M, Texel, true, -350, -250), TEXT(""), MP_OpacityMask);
		}
		else
		{
			UMaterialEditingLibrary::ConnectMaterialProperty(Tex, TEXT("A"), MP_OpacityMask);
		}
		if (bModern)
		{
			UMaterialEditingLibrary::ConnectMaterialProperty(LitBase, TEXT(""), MP_BaseColor);
			UMaterialExpressionConstant* Rough = Expr<UMaterialExpressionConstant>(M, -350, 300);
			Rough->R = 0.8f;
			UMaterialEditingLibrary::ConnectMaterialProperty(Rough, TEXT(""), MP_Roughness);
			UMaterialExpressionConstant* Spec = Expr<UMaterialExpressionConstant>(M, -350, 380);
			Spec->R = 0.3f;
			UMaterialEditingLibrary::ConnectMaterialProperty(Spec, TEXT(""), MP_Specular);
		}
		return M;
	}

	UMaterial* BuildSky(UMaterialParameterCollection* MPC, UTexture* ColorDefault, UTexture* LinearDefaultTex)
	{
		UMaterial* M = NewMaterial(TEXT("M_DoomSky"));
		M->SetShadingModel(MSM_Unlit);
		M->SetUsageByFlag(MATUSAGE_Nanite, true); // sky surfaces are part of the Nanite tiles too
		M->BlendMode = BLEND_Opaque;

		UMaterialExpressionScalarParameter* Height = Scalar(M, -900, 0, TEXT("SkyHeight"), 128.f);
		// Doom maps 1024 columns to a full turn (a 256-wide sky repeats 4 times) and puts
		// row R at slope (100 - R) / 160 from the eye; below row 0 is stretched, it wraps below.
		UMaterialExpressionCustom* UV = Custom(M, -650, 0, TEXT("SkyUV"), TEXT(
			"float3 d = -Parameters.CameraVector;\n"
			"float ang = atan2(-d.y, d.x);\n"
			"float u = -ang / (2.0 * 3.14159265) * 4.0;\n"
			"float slope = d.z / max(length(d.xy), 1e-4);\n"
			"float row = max(100.0 - 160.0 * slope, 0.0);\n"
			"return float2(u, row / max(SkyHeight, 1.0));"),
			CMOT_Float2, { TEXT("SkyHeight") });
		Wire(Height, TEXT(""), UV, TEXT("SkyHeight"));

		UMaterialExpressionTextureSampleParameter2D* Tex = TexParam(M, -400, 0, TEXT("Tex"), ColorDefault, SAMPLERTYPE_Color);
		Tex->Coordinates.Connect(0, UV);
		Tex->MipValueMode = TMVM_MipLevel; // no seam where atan2 wraps
		UMaterialExpressionConstant* Zero = Expr<UMaterialExpressionConstant>(M, -600, 150);
		Zero->R = 0.f;
		Tex->MipValue.Connect(0, Zero);

		UMaterialExpressionCollectionParameter* Fixed = Global(M, MPC, -400, 250, TEXT("FixedColormap"));
		UMaterialExpressionCustom* Out = Custom(M, -150, 0, TEXT("SkyColor"), TEXT(
			"float3 c = TexRGB;\n"
			"if (Fixed > 31.5) { float g = 1.0 - dot(pow(saturate(c), 1.0/2.2), float3(0.299,0.587,0.114)); return pow(saturate(g), 2.2).xxx; }\n"
			"return c;"), CMOT_Float3, { TEXT("TexRGB"), TEXT("Fixed") });
		WireIndex(Mask98(M, Bilinear98(M, MPC, UV, Tex, ColorDefault, -280, -200, true), false, -150, -100), 0, Out, TEXT("TexRGB"));
		Wire(Fixed, TEXT(""), Out, TEXT("Fixed"));

		// classic renderer, exact colours: the sky's palette indices through COLORMAP row 0
		// (or 32 under invulnerability) of the current screen palette
		UMaterialExpressionCustom* SkyLevel = Custom(M, -150, 300, TEXT("SkyLevel"),
			TEXT("return Fixed > 31.5 ? 32.0 : 0.0;"), CMOT_Float1, { TEXT("Fixed") });
		Wire(Fixed, TEXT(""), SkyLevel, TEXT("Fixed"));
		UMaterialExpression* Exact = PaletteExact(M, MPC, UV, SkyLevel, Out, ColorDefault, LinearDefaultTex, 300, 300, true);
		UMaterialExpressionCollectionParameter* Modern = Global(M, MPC, 300, 600, TEXT("Modern"));
		// modern: the view's exposure bias is +1 (UDoomWorld::SetupEnvironment) and the sky is unlit, so
		// half its colour shows the texture's own; at full, Freedoom's pale SKY1 burned out to white (E1M3)
		UMaterialExpressionCustom* Final = Custom(M, 550, 100, TEXT("SkySelect"), TEXT("return Modern > 0.5 ? Lit * 0.5 : Classic;"),
			CMOT_Float3, { TEXT("Lit"), TEXT("Classic"), TEXT("Modern") });
		WireIndex(Out, 0, Final, TEXT("Lit"));
		WireIndex(Exact, 0, Final, TEXT("Classic"));
		Wire(Modern, TEXT(""), Final, TEXT("Modern"));

		// '98's look (the classic pipeline's '98, or the modern renderer with Look98): Unreal Engine's
		// own sky instead of the WAD's picture. A gradient from the horizon to the zenith with the
		// engine's cloud texture (/Engine/EngineSky/T_Sky_Clouds_M, the one BP_Sky_Sphere pans) laid on a
		// plane overhead in two drifting layers, and its stars at night. Sky98Mood, from the WAD sky's
		// number, keeps an episode's mood: 0 day, 1 dusk, 2 a red night. Doom's sky surfaces still draw
		// it, so the sky still hides what Doom's maps count on it hiding.
		UTexture* CloudTex = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineSky/T_Sky_Clouds_M.T_Sky_Clouds_M"));
		UTexture* StarTex = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineSky/T_Sky_Stars.T_Sky_Stars"));
		UMaterialExpressionCollectionParameter* Tic = Global(M, MPC, 300, 900, TEXT("Tic"));
		auto SkyUV = [&](int32 Y, const TCHAR* Code)
		{
			UMaterialExpressionCustom* U = Custom(M, 300, Y, TEXT("Sky98UV"), Code, CMOT_Float2, { TEXT("Tic") });
			Wire(Tic, TEXT(""), U, TEXT("Tic"));
			return U;
		};
		UMaterialExpressionCustom* UVA = SkyUV(1000, TEXT("float3 d = -Parameters.CameraVector;\nreturn d.xy / max(d.z + 0.12, 0.04) * 0.22 + float2(Tic * 0.00035, Tic * 0.00012);"));
		UMaterialExpressionCustom* UVB = SkyUV(1150, TEXT("float3 d = -Parameters.CameraVector;\nreturn d.yx / max(d.z + 0.12, 0.04) * 0.5 + float2(-Tic * 0.0002, Tic * 0.0005);"));
		UMaterialExpressionCustom* UVS = SkyUV(1300, TEXT("float3 d = -Parameters.CameraVector;\nreturn d.xy / max(d.z + 0.3, 0.05) * 1.5;"));
		UMaterialExpressionTextureSampleParameter2D* CloudA = TexParam(M, 550, 1000, TEXT("Sky98CloudsA"), CloudTex ? CloudTex : ColorDefault, SAMPLERTYPE_Color);
		CloudA->Coordinates.Connect(0, UVA);
		UMaterialExpressionTextureSampleParameter2D* CloudB = TexParam(M, 550, 1150, TEXT("Sky98CloudsB"), CloudTex ? CloudTex : ColorDefault, SAMPLERTYPE_Color);
		CloudB->Coordinates.Connect(0, UVB);
		UMaterialExpressionTextureSampleParameter2D* Stars = TexParam(M, 550, 1300, TEXT("Sky98Stars"), StarTex ? StarTex : ColorDefault, SAMPLERTYPE_Color);
		Stars->Coordinates.Connect(0, UVS);
		if (CloudTex)
		{
			CloudA->SamplerType = CloudB->SamplerType = UMaterialExpressionTextureBase::GetSamplerTypeForTexture(CloudTex);
		}
		if (StarTex)
		{
			Stars->SamplerType = UMaterialExpressionTextureBase::GetSamplerTypeForTexture(StarTex);
		}
		UMaterialExpressionCustom* Sky98 = Custom(M, 850, 400, TEXT("Sky98"), TEXT(R"(
if (max(Bilinear, Look98) < 0.5) return Wad;
float3 d = -Parameters.CameraVector;
float el = saturate(d.z);
float dusk = saturate(Mood), night = saturate(Mood - 1.0);
float3 horizon = lerp(lerp(float3(0.5, 0.68, 0.9), float3(0.95, 0.42, 0.16), dusk), float3(0.55, 0.07, 0.02), night);
float3 zenith = lerp(lerp(float3(0.05, 0.16, 0.45), float3(0.08, 0.07, 0.24), dusk), float3(0.06, 0.005, 0.01), night);
float3 sky = lerp(horizon, zenith, pow(el, 0.45));
sky += StarsRGB.r * 0.8 * night * el;
float cover = saturate((CloudsA.r * 0.65 + CloudsB.r * 0.5) * 1.5 - 0.42) * saturate(el * 5.0);
float3 cloud = lerp(lerp(float3(0.95, 0.96, 1.0), float3(1.0, 0.6, 0.35), dusk), float3(0.5, 0.1, 0.05), night);
sky = lerp(sky, cloud * (0.6 + 0.4 * CloudsA.r), cover * 0.85);
if (Fixed > 31.5) { float g = 1.0 - dot(pow(saturate(sky), 1.0 / 2.2), float3(0.299, 0.587, 0.114)); return pow(saturate(g), 2.2).xxx; }
return Modern > 0.5 ? sky * 0.5 : sky;)"), CMOT_Float3,
			{ TEXT("Wad"), TEXT("CloudsA"), TEXT("CloudsB"), TEXT("StarsRGB"), TEXT("Bilinear"), TEXT("Look98"), TEXT("Mood"), TEXT("Fixed"), TEXT("Modern") });
		WireIndex(Final, 0, Sky98, TEXT("Wad"));
		Wire(CloudA, TEXT("RGB"), Sky98, TEXT("CloudsA"));
		Wire(CloudB, TEXT("RGB"), Sky98, TEXT("CloudsB"));
		Wire(Stars, TEXT("RGB"), Sky98, TEXT("StarsRGB"));
		Wire(Global(M, MPC, 550, 1450, TEXT("Bilinear")), TEXT(""), Sky98, TEXT("Bilinear"));
		Wire(Global(M, MPC, 550, 1530, TEXT("Look98")), TEXT(""), Sky98, TEXT("Look98"));
		Wire(Scalar(M, 550, 1610, TEXT("Sky98Mood"), 0.f), TEXT(""), Sky98, TEXT("Mood"));
		Wire(Fixed, TEXT(""), Sky98, TEXT("Fixed"));
		Wire(Modern, TEXT(""), Sky98, TEXT("Modern"));
		UMaterialEditingLibrary::ConnectMaterialProperty(Sky98, TEXT(""), MP_EmissiveColor);
		return M;
	}

	UMaterial* BuildSprite(UMaterialParameterCollection* MPC, UTexture* ColorDefault, UTexture* LinearDefaultTex)
	{
		UMaterial* M = NewMaterial(TEXT("M_DoomSprite"));
		M->SetShadingModel(MSM_Unlit);
		M->BlendMode = BLEND_Masked;
		M->OpacityMaskClipValue = 0.5f;

		UMaterialExpressionTextureCoordinate* UV0 = Expr<UMaterialExpressionTextureCoordinate>(M, -1300, -200);
		UMaterialExpressionScalarParameter* Mirror = Scalar(M, -1300, -100, TEXT("Mirror"), 0.f);
		UMaterialExpressionCustom* MirrorUV = Custom(M, -1050, -200, TEXT("MirrorUV"), TEXT("return float2(Mirror > 0.5 ? 1.0 - UV.x : UV.x, UV.y);"),
			CMOT_Float2, { TEXT("UV"), TEXT("Mirror") });
		Wire(UV0, TEXT(""), MirrorUV, TEXT("UV"));
		Wire(Mirror, TEXT(""), MirrorUV, TEXT("Mirror"));
		UMaterialExpressionTextureSampleParameter2D* Tex = TexParam(M, -800, -250, TEXT("Tex"), ColorDefault, SAMPLERTYPE_Color);
		Tex->Coordinates.Connect(0, MirrorUV);

		UMaterialExpressionScalarParameter* Sector = Scalar(M, -1300, 150, TEXT("Sector"), 0.f);
		UMaterialExpressionTextureSampleParameter2D* Light = SectorLightLookup(M, Sector, TEXT(""), LinearDefaultTex, -800, 150);

		UMaterialExpressionScalarParameter* Bright = Scalar(M, -800, 400, TEXT("FullBright"), 0.f);
		UMaterialExpressionScalarParameter* Fuzz = Scalar(M, -800, 480, TEXT("Fuzz"), 0.f);
		UMaterialExpressionPixelDepth* Depth = Expr<UMaterialExpressionPixelDepth>(M, -800, 560);
		UMaterialExpressionCollectionParameter* Extra = Global(M, MPC, -800, 640, TEXT("ExtraLight"));
		UMaterialExpressionCollectionParameter* Fixed = Global(M, MPC, -800, 720, TEXT("FixedColormap"));
		UMaterialExpressionCollectionParameter* Scale = Global(M, MPC, -800, 800, TEXT("DoomScale"));
		UMaterialExpressionCollectionParameter* Tic = Global(M, MPC, -800, 880, TEXT("Tic"));
		UMaterialExpressionCollectionParameter* Modern = Global(M, MPC, -800, 960, TEXT("Modern"));

		const FString Code = FString(TEXT(
			"float3 c = TexRGBA.rgb;\n"
			"float Fake = 0.0;\n"
			"float Offset98 = 0.0;\n"
			"float Light = LightRGB.r * 255.0;\n"
			"float Kind = FullBright > 0.5 ? 1.0 : 0.0;\n"))
			+ Light98HLSL
			+ DoomLevelHLSL
			+ TEXT("if (Modern > 0.5 && Kind < 0.75 && Fixed < 0.0) doomLevel = clamp((255.0 - Light) / 8.0 - Extra * 2.0, 0.0, 31.0);\n")
			+ DoomShadeHLSL
			+ TEXT(
			"float mask = TexRGBA.a;\n"
			"if (Fuzz > 0.5)\n"
			"{\n"
			"	// spectre fuzz: speckled darkening in Doom's 320x200 grain, reshuffled every tic\n"
			"	float2 p = floor(Parameters.SvPosition.xy / max(View.ViewSizeAndInvSize.y / 200.0, 1.0));\n"
			"	float h = frac(sin(dot(p + floor(Tic) * float2(1.7, 9.3), float2(12.9898, 78.233))) * 43758.5453);\n"
			"	outc = float3(0, 0, 0);\n"
			"	mask = (TexRGBA.a > 0.5 && h > 0.45) ? 1.0 : 0.0;\n"
			"}\n"
			"return float4(outc, mask);");
		UMaterialExpressionCustom* Shade = Custom(M, -350, 0, TEXT("DoomSprite"), Code, CMOT_Float4,
			{ TEXT("TexRGBA"), TEXT("LightRGB"), TEXT("FullBright"), TEXT("Fuzz"), TEXT("Depth"), TEXT("Extra"), TEXT("Fixed"), TEXT("Scale"), TEXT("Tic"), TEXT("Modern"),
				TEXT("LM"), TEXT("WP"), TEXT("L98"), TEXT("SU"), TEXT("SV"), TEXT("BU"), TEXT("BV") });
		WireIndex(Bilinear98(M, MPC, MirrorUV, Tex, ColorDefault, -580, -250), 0, Shade, TEXT("TexRGBA"));
		WireLight98(M, MPC, Shade, LinearDefaultTex, -800, 1100);
		Wire(Light, TEXT("RGB"), Shade, TEXT("LightRGB"));
		Wire(Bright, TEXT(""), Shade, TEXT("FullBright"));
		Wire(Fuzz, TEXT(""), Shade, TEXT("Fuzz"));
		Wire(Depth, TEXT(""), Shade, TEXT("Depth"));
		Wire(Extra, TEXT(""), Shade, TEXT("Extra"));
		Wire(Fixed, TEXT(""), Shade, TEXT("Fixed"));
		Wire(Scale, TEXT(""), Shade, TEXT("Scale"));
		Wire(Tic, TEXT(""), Shade, TEXT("Tic"));
		Wire(Modern, TEXT(""), Shade, TEXT("Modern"));

		UMaterialExpressionComponentMask* RGB = Expr<UMaterialExpressionComponentMask>(M, -100, -50);
		RGB->R = 1; RGB->G = 1; RGB->B = 1; RGB->A = 0;
		RGB->Input.Connect(0, Shade);
		UMaterialExpressionComponentMask* A = Expr<UMaterialExpressionComponentMask>(M, -100, 50);
		A->R = 0; A->G = 0; A->B = 0; A->A = 1;
		A->Input.Connect(0, Shade);

		// the sprite's colormap row (spritelights), then the exact COLORMAP colour
		UMaterialExpressionCustom* Level = Custom(M, -350, 400, TEXT("SpriteLevel"), FString(TEXT(
			"float Smooth = 0.0;\n"
			"float Light = LightTex * 255.0;\n"
			"float Kind = FullBright > 0.5 ? 1.0 : 0.0;\n"))
			+ DoomLevelHLSL
			+ TEXT("if (Modern > 0.5 && Kind < 0.75 && Fixed < 0.0) doomLevel = clamp((255.0 - Light) / 8.0 - Extra * 2.0, 0.0, 31.0);\n"
				"if (Fixed > 31.5) doomLevel = 32.0;\nreturn max(doomLevel, 0.0);"),
			CMOT_Float1, { TEXT("LightTex"), TEXT("FullBright"), TEXT("Depth"), TEXT("Extra"), TEXT("Fixed"), TEXT("Scale"), TEXT("Modern") });
		Wire(Light, TEXT("R"), Level, TEXT("LightTex"));
		Wire(Bright, TEXT(""), Level, TEXT("FullBright"));
		Wire(Depth, TEXT(""), Level, TEXT("Depth"));
		Wire(Extra, TEXT(""), Level, TEXT("Extra"));
		Wire(Fixed, TEXT(""), Level, TEXT("Fixed"));
		Wire(Scale, TEXT(""), Level, TEXT("Scale"));
		Wire(Modern, TEXT(""), Level, TEXT("Modern"));
		UMaterialExpression* Emissive = PaletteExact(M, MPC, MirrorUV, Level, RGB, ColorDefault, LinearDefaultTex, 0, 600);

		UMaterialEditingLibrary::ConnectMaterialProperty(Emissive, TEXT(""), MP_EmissiveColor);
		UMaterialEditingLibrary::ConnectMaterialProperty(A, TEXT(""), MP_OpacityMask);
		return M;
	}

	/**
	 * Spectres: Doom draws their pixels as the background one row above or below, darkened
	 * by colormap 6. A translucent material can read the scene behind it, so it does the same,
	 * shifting by one 320x200 row in a pattern that changes every tic.
	 */
	UMaterial* BuildSpriteFuzz(UMaterialParameterCollection* MPC, UTexture* ColorDefault)
	{
		UMaterial* M = NewMaterial(TEXT("M_DoomSpriteFuzz"));
		M->SetShadingModel(MSM_Unlit);
		M->BlendMode = BLEND_Translucent;

		UMaterialExpressionTextureCoordinate* UV0 = Expr<UMaterialExpressionTextureCoordinate>(M, -1000, -200);
		UMaterialExpressionScalarParameter* Mirror = Scalar(M, -1000, -100, TEXT("Mirror"), 0.f);
		UMaterialExpressionCustom* MirrorUV = Custom(M, -800, -200, TEXT("MirrorUV"), TEXT("return float2(Mirror > 0.5 ? 1.0 - UV.x : UV.x, UV.y);"),
			CMOT_Float2, { TEXT("UV"), TEXT("Mirror") });
		Wire(UV0, TEXT(""), MirrorUV, TEXT("UV"));
		Wire(Mirror, TEXT(""), MirrorUV, TEXT("Mirror"));
		UMaterialExpressionTextureSampleParameter2D* Tex = TexParam(M, -600, -250, TEXT("Tex"), ColorDefault, SAMPLERTYPE_Color);
		Tex->Coordinates.Connect(0, MirrorUV);

		UMaterialExpressionCollectionParameter* Tic = Global(M, MPC, -1000, 100, TEXT("Tic"));
		UMaterialExpressionCustom* Offset = Custom(M, -800, 100, TEXT("FuzzOffset"), TEXT(
			"float2 p = floor(Parameters.SvPosition.xy / max(View.ViewSizeAndInvSize.y / 200.0, 1.0));\n"
			"float h = frac(sin(dot(p + floor(Tic) * float2(1.7, 9.3), float2(12.9898, 78.233))) * 43758.5453);\n"
			"return float2(0.0, (h < 0.5 ? -1.0 : 1.0) / 200.0);"),
			CMOT_Float2, { TEXT("Tic") });
		Wire(Tic, TEXT(""), Offset, TEXT("Tic"));
		UMaterialExpressionSceneColor* Scene = Expr<UMaterialExpressionSceneColor>(M, -600, 100);
		Scene->InputMode = EMaterialSceneAttributeInputMode::OffsetFraction;
		Scene->Input.Connect(0, Offset);
		UMaterialExpressionCustom* Dark = Custom(M, -350, 100, TEXT("FuzzDarken"), TEXT("return SceneRGB * 0.63;"), CMOT_Float3, { TEXT("SceneRGB") });
		WireIndex(Scene, 0, Dark, TEXT("SceneRGB"));
		UMaterialExpressionCustom* Coverage = Custom(M, -350, -150, TEXT("FuzzCoverage"), TEXT("return TexA > 0.5 ? 1.0 : 0.0;"), CMOT_Float1, { TEXT("TexA") });
		Wire(Tex, TEXT("A"), Coverage, TEXT("TexA"));

		UMaterialEditingLibrary::ConnectMaterialProperty(Dark, TEXT(""), MP_EmissiveColor);
		UMaterialEditingLibrary::ConnectMaterialProperty(Coverage, TEXT(""), MP_Opacity);
		return M;
	}

	/**
	 * '98's picture: the tonemapped frame as a 16-bit (5-6-5) framebuffer would hold it, with a 4x4
	 * ordered dither. It runs at the rendering resolution (the classic path has no temporal
	 * upscaler), so with '98's 640x480 the dither's grain is that picture's pixels.
	 */
	UMaterial* BuildDoom98Post()
	{
		UMaterial* M = NewMaterial(TEXT("M_Doom98Post"));
		M->MaterialDomain = MD_PostProcess;
		M->BlendableLocation = BL_SceneColorAfterTonemapping;
		UMaterialExpressionSceneTexture* Scene = Expr<UMaterialExpressionSceneTexture>(M, -500, 0);
		Scene->SceneTextureId = PPI_PostProcessInput0;
		UMaterialExpressionCustom* Out = Custom(M, -200, 0, TEXT("Doom98Dither"), TEXT(
			"float3 c = saturate(Scene.rgb);\n"
			"float2 p = floor(Parameters.SvPosition.xy);\n"
			"const float bayer[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };\n"
			"float t = (bayer[int(fmod(p.x, 4.0)) + int(fmod(p.y, 4.0)) * 4] + 0.5) / 16.0 - 0.5;\n"
			"const float3 steps = float3(31.0, 63.0, 31.0);\n"
			"return saturate(floor(c * steps + 0.5 + t) / steps);"),
			CMOT_Float3, { TEXT("Scene") });
		WireIndex(Scene, 0, Out, TEXT("Scene"));
		UMaterialEditingLibrary::ConnectMaterialProperty(Out, TEXT(""), MP_EmissiveColor);
		return M;
	}

	/**
	 * '98's view models (Doom98ViewModel.h): flat-shaded vertex colours times the "Light" vector the
	 * component sets each frame (the light sheet under the player), and the invulnerability greys.
	 */
	/** bSkin: M_Doom98Skin for the skeletal models (Doom98MonsterModel.h), whose faces turn as they
	 *  animate: the shading comes from the surface's facing here, not from the vertex colours. The FBX import
	 *  keeps the colours' display values, so they are taken to linear here. */
	UMaterial* BuildDoom98Model(UMaterialParameterCollection* MPC, bool bSkin = false)
	{
		UMaterial* M = NewMaterial(bSkin ? TEXT("M_Doom98Skin") : TEXT("M_Doom98Model"));
		M->SetShadingModel(MSM_Unlit);
		M->SetUsageByFlag(MATUSAGE_SkeletalMesh, bSkin);
		M->BlendMode = BLEND_Opaque;
		UMaterialExpressionVertexColor* VC = Expr<UMaterialExpressionVertexColor>(M, -600, 0);
		UMaterialExpressionVectorParameter* Light = Expr<UMaterialExpressionVectorParameter>(M, -600, 200);
		Light->ParameterName = TEXT("Light");
		Light->DefaultValue = FLinearColor::White;
		UMaterialExpressionCollectionParameter* Fixed = Global(M, MPC, -600, 400, TEXT("FixedColormap"));
		UMaterialExpressionCustom* Out = Custom(M, -250, 0, TEXT("Doom98Model"), FString(bSkin
			? TEXT("float3 n98 = normalize(N);\n"
				// Bump: the surface roughened, as hide or pitted metal is, from a pattern in the model's own space before
				// its bones move it (two sizes of it); the light then picks every lump out, which flat faces never gave it
				"#define BUMP98(p) (sin((p).x * 1.7 + sin((p).y * 2.3)) * sin((p).y * 1.9 + sin((p).z * 2.1)) * sin((p).z * 1.3 + sin((p).x * 2.7)) \\\n"
				"  + 0.45 * sin((p).x * 4.1 + sin((p).z * 5.3)) * sin((p).y * 4.7 + sin((p).x * 3.9)) * sin((p).z * 3.7 + sin((p).y * 4.3)))\n"
				"if (Bump > 0.001) { float3 q98 = P * BumpScale; float h0 = BUMP98(q98);\n"
				"  float3 g98 = float3(BUMP98(q98 + float3(0.3, 0, 0)) - h0, BUMP98(q98 + float3(0, 0.3, 0)) - h0, BUMP98(q98 + float3(0, 0, 0.3)) - h0) / 0.3;\n"
				// (faded out where a lump is smaller than a pixel or two: there it would only sparkle)
				"  g98 -= n98 * dot(g98, n98); n98 = normalize(n98 - g98 * Bump * 0.3 * saturate(1.0 - length(fwidth(q98)) * 0.9)); }\n"
				"float facing = dot(n98, normalize(float3(-0.3, -0.35, 0.89))) * 0.5 + 0.5;\nfloat3 own = (UseSkin > 0.5 ? SkinRGB : pow(VC.rgb, 2.2)) * Lift;\n"
				// cloth wound round a hand (Unreal's hands on '98's fists, Doom98ViewModel.h): drawn, from the wrist
				// to short of the knuckles, in the hand's own space before its bones move it; each turn's edge a little darker
				"if (WrapOn > 0.5) { float t = dot(P - WrapAt, WrapAlong); float turn98 = frac(t * 0.55 + P.x * 0.2);\n"
				"  own = lerp(own, float3(0.35, 0.28, 0.165) * (0.7 + 0.3 * smoothstep(0.0, 0.16, turn98)), step(t, WrapTo)); }\n"
				// what has no colour of its own is steel: it takes a highlight from the lamp, skin and cloth a trace of one
				"float steel = 1.0 - saturate((max(own.r, max(own.g, own.b)) - min(own.r, min(own.g, own.b))) * 7.0);\n"
				"float3 half98 = normalize(normalize(float3(-0.3, -0.35, 0.89)) + normalize(V));\n"
				"float nh98 = saturate(dot(n98, half98)), edge98 = pow(1.0 - saturate(dot(n98, normalize(V))), 4.0);\n"
				"float shine = pow(nh98, 26.0) * (0.06 + 0.5 * steel) + edge98 * 0.12 * steel;\n"
				// Gloss: wet hide and oiled metal, as a light close by shows them: a small hard highlight on a broad soft one,
				// shadows that go nearly to black, and a cold edge of light that keeps the shape readable in the dark
				"shine += Gloss * (pow(nh98, 56.0) * 0.8 + pow(nh98, 9.0) * 0.1);\n"
				"float shade98 = lerp(0.3 + 0.7 * facing * facing, 0.16 + 0.95 * pow(facing, 2.4), saturate(Gloss));\n"
				"float3 lit98 = own * Light.rgb * shade98 + Light.rgb * shine + Light.rgb * float3(0.5, 0.65, 1.0) * edge98 * 0.16 * Gloss;\n"
				"float3 c = lerp(own * 2.5, lit98, saturate(VCA));\n") // alpha 0: a face that glows (a muzzle flash)
			: TEXT("float3 c = VC.rgb * Light.rgb;\n")) + TEXT(
			"if (Fixed > 31.5) { float g = 1.0 - dot(pow(saturate(c), 1.0/2.2), float3(0.299,0.587,0.114)); return pow(saturate(g), 2.2).xxx; }\n"
			"return c;"), CMOT_Float3, { TEXT("VC"), TEXT("Light"), TEXT("Fixed"), TEXT("N"), TEXT("VCA"), TEXT("SkinRGB"), TEXT("UseSkin"), TEXT("V"),
			TEXT("P"), TEXT("WrapAt"), TEXT("WrapAlong"), TEXT("WrapOn"), TEXT("WrapTo"), TEXT("Bump"), TEXT("BumpScale"), TEXT("Gloss"), TEXT("Lift") });
		WireIndex(VC, 0, Out, TEXT("VC"));
		{
			// where a hand's wrapping starts and which way it runs (off unless a component turns it on)
			UMaterialExpressionVertexInterpolator* Rest = Expr<UMaterialExpressionVertexInterpolator>(M, -500, 1200);
			Rest->Input.Connect(0, Expr<UMaterialExpressionPreSkinnedPosition>(M, -700, 1200));
			WireIndex(Rest, 0, Out, TEXT("P"));
			UMaterialExpressionVectorParameter* WrapAt = Expr<UMaterialExpressionVectorParameter>(M, -600, 1300);
			WrapAt->ParameterName = TEXT("WrapAt");
			WrapAt->DefaultValue = FLinearColor(0, 0, 0, 0);
			WireIndex(WrapAt, 0, Out, TEXT("WrapAt"));
			UMaterialExpressionVectorParameter* WrapAlong = Expr<UMaterialExpressionVectorParameter>(M, -600, 1500);
			WrapAlong->ParameterName = TEXT("WrapAlong");
			WrapAlong->DefaultValue = FLinearColor(0, 1, 0, 0);
			WireIndex(WrapAlong, 0, Out, TEXT("WrapAlong"));
			Wire(Scalar(M, -600, 1700, TEXT("WrapOn"), 0.f), TEXT(""), Out, TEXT("WrapOn"));
			Wire(Scalar(M, -600, 1800, TEXT("WrapTo"), 0.f), TEXT(""), Out, TEXT("WrapTo"));
			// the monsters' and the weapons' finish (off unless a component asks: things and shots are plain)
			Wire(Scalar(M, -600, 1900, TEXT("Bump"), 0.f), TEXT(""), Out, TEXT("Bump"));
			Wire(Scalar(M, -600, 2000, TEXT("BumpScale"), 0.5f), TEXT(""), Out, TEXT("BumpScale"));
			Wire(Scalar(M, -600, 2100, TEXT("Gloss"), 0.f), TEXT(""), Out, TEXT("Gloss"));
			// how much of its own colour a model shows (a monster's baked hide is dark, and Gloss deepens its shadows)
			Wire(Scalar(M, -600, 2200, TEXT("Lift"), 1.f), TEXT(""), Out, TEXT("Lift"));
		}
		WireIndex(Expr<UMaterialExpressionCameraVectorWS>(M, -600, 1000), 0, Out, TEXT("V"));
		{
			// the model's baked texture (Tools/Art98/make_models.py), when the component gives one
			UMaterialExpressionTextureSampleParameter2D* SkinTex = TexParam(M, -600, 700, TEXT("Skin"),
				LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/DefaultTexture.DefaultTexture")), SAMPLERTYPE_Color);
			Wire(SkinTex, TEXT("RGB"), Out, TEXT("SkinRGB"));
			Wire(Scalar(M, -600, 900, TEXT("UseSkin"), 0.f), TEXT(""), Out, TEXT("UseSkin"));
		}
		WireIndex(VC, 4, Out, TEXT("VCA"));
		WireIndex(Expr<UMaterialExpressionVertexNormalWS>(M, -600, 520), 0, Out, TEXT("N"));
		WireIndex(Light, 0, Out, TEXT("Light"));
		Wire(Fixed, TEXT(""), Out, TEXT("Fixed"));
		UMaterialEditingLibrary::ConnectMaterialProperty(Out, TEXT(""), MP_EmissiveColor);
		return M;
	}

	/**
	 * The live corner face (Doom98FaceRig.h): the head's vertex colours, shaded here by which way the
	 * skin faces a lamp beside the camera (there are no lights where the head is kept), with a little
	 * light through the skin at the shadow's edge and the readout's green along its outline.
	 *
	 * Blood is drawn, not modelled: over the skin (vertex alpha 1), in the head's own space before
	 * the bones move it, spatter at three sizes and a few thin trickles, each with the damage at
	 * which it arrives. "Blood" (0 to 1) is how much there is now.
	 */
	UMaterial* BuildDoom98Face()
	{
		UMaterial* M = NewMaterial(TEXT("M_Doom98Face"));
		M->SetShadingModel(MSM_Unlit);
		M->SetUsageByFlag(MATUSAGE_SkeletalMesh, true);
		M->BlendMode = BLEND_Opaque;
		UMaterialExpressionVertexColor* VC = Expr<UMaterialExpressionVertexColor>(M, -700, 0);
		UMaterialExpressionVertexInterpolator* Rest = Expr<UMaterialExpressionVertexInterpolator>(M, -500, 350);
		Rest->Input.Connect(0, Expr<UMaterialExpressionPreSkinnedPosition>(M, -700, 350));
		UMaterialExpressionCustom* Out = Custom(M, -250, 0, TEXT("Doom98Face"), TEXT(R"(
float3 n = normalize(N);
float3 v = normalize(V);
float3 base = pow(VC.rgb, 2.2);
float2 q = (P / max(Unit, 0.0001)).xz; // across and up the head, in the art script's units
float b = 0.0;
if (VCA > 0.5 && Blood > 0.002)
{
	// six wounds: where (across, up), the damage each arrives at, how far its spatter reaches
	const float4 hit[6] = { float4(-0.33, 0.47, 0.1, 0.2), float4(0.4, -0.1, 0.28, 0.24), float4(0.05, -0.2, 0.44, 0.14),
		float4(0.2, -0.47, 0.56, 0.16), float4(0.5, 0.35, 0.7, 0.22), float4(-0.05, 0.62, 0.84, 0.24) };
	const float run[6] = { 0.8, 0.55, 0.3, 0.45, 0.75, 0.7 };
	float near = 0.0; // how much spatter belongs here now
	for (int k = 0; k < 6; ++k)
	{
		float age = saturate((Blood - hit[k].z) / 0.22); // 0 when it lands, 1 once it has bled a while
		if (age <= 0.0) { continue; }
		float2 d = q - hit[k].xy;
		near = max(near, exp(-dot(d, d) / (hit[k].w * hit[k].w)) * (0.45 + 0.55 * age));
		// the cut itself: a short ragged gash, not a patch
		float turn = k * 1.9 + 0.4;
		float2 along = float2(cos(turn), sin(turn));
		float2 g = float2(dot(d, along), dot(d, float2(-along.y, along.x)));
		float edge = 0.011 + 0.004 * sin(g.x * 90.0 + k);
		b = max(b, smoothstep(edge, edge * 0.4, abs(g.y)) * smoothstep(0.05, 0.035, abs(g.x)));
		// a thin line running down from it, further the longer it has bled, a bead at its end
		float top = hit[k].y, bottom = top - run[k] * age * age;
		float x = hit[k].x + 0.014 * sin(q.y * 14.0 + k * 2.1) + 0.006 * sin(q.y * 37.0 + k);
		float w = 0.009 + 0.004 * sin(q.y * 31.0 + k);
		b = max(b, smoothstep(w, w * 0.4, abs(q.x - x)) * step(bottom, q.y) * step(q.y, top));
		float xb = hit[k].x + 0.014 * sin(bottom * 14.0 + k * 2.1) + 0.006 * sin(bottom * 37.0 + k);
		b = max(b, smoothstep(0.02, 0.011, length(q - float2(xb, bottom))) * step(0.05, age));
	}
	// spatter about the wounds, at three sizes: thick by a cut, a stray speck far from one
	for (int i = 0; i < 3; ++i)
	{
		float s = i == 0 ? 0.1 : i == 1 ? 0.055 : 0.028;
		float2 id = floor(q / s) + i * 17.0;
		float2 f = frac(q / s);
		float h1 = frac(sin(dot(id, float2(12.9898, 78.233))) * 43758.5453);
		float h2 = frac(sin(dot(id, float2(39.346, 11.135))) * 24634.6345);
		float h3 = frac(sin(dot(id, float2(73.156, 52.235))) * 13758.5453);
		if (h3 < near * (i == 0 ? 0.3 : 0.6) + 0.02 * Blood)
		{
			float r = 0.07 + 0.2 * h1 * h1;
			float2 o = (f - (0.3 + 0.4 * float2(h1, h2))) * float2(1.0 + 0.8 * h2, 1.0); // some drawn out as they flew
			b = max(b, smoothstep(r, r * 0.5, length(o)));
		}
	}
}
base = lerp(base, float3(0.2, 0.005, 0.004), b * 0.92);
float3 lamp = normalize(v * 0.6 + float3(0.0, 0.0, 0.75) + cross(float3(0.0, 0.0, 1.0), v) * 0.5);
float nl = dot(n, lamp);
float wrap = saturate(nl * 0.6 + 0.4);
float3 c = base * (0.14 + 1.0 * wrap * wrap);
c += base * float3(0.55, 0.09, 0.05) * saturate(1.0 - abs(nl * 1.8 - 0.1)) * 0.35 * VCA; // light through the skin
float rim = pow(1.0 - saturate(dot(n, v)), 3.0);
c += float3(0.24, 0.11, 0.008) * rim * 0.7;
float nh = saturate(dot(n, normalize(lamp + v)));
c += pow(nh, 40.0) * (0.04 + 0.45 * b); // wet blood shines
c += pow(nh, 14.0) * 0.07 * VCA + pow(nh, 120.0) * 0.9 * (1.0 - VCA); // skin has oil on it; eyes and teeth are wet
c = lerp(c, dot(c, float3(0.3, 0.59, 0.11)) * float3(2.4, 1.8, 0.45), God * 0.8);
return c;)"), CMOT_Float3, { TEXT("VC"), TEXT("VCA"), TEXT("N"), TEXT("V"), TEXT("P"), TEXT("Unit"), TEXT("Blood"), TEXT("God") });
		WireIndex(VC, 0, Out, TEXT("VC"));
		WireIndex(VC, 4, Out, TEXT("VCA"));
		WireIndex(Expr<UMaterialExpressionVertexNormalWS>(M, -700, 200), 0, Out, TEXT("N"));
		WireIndex(Expr<UMaterialExpressionCameraVectorWS>(M, -700, 280), 0, Out, TEXT("V"));
		WireIndex(Rest, 0, Out, TEXT("P"));
		Wire(Scalar(M, -700, 500, TEXT("Unit"), 100.f), TEXT(""), Out, TEXT("Unit"));
		Wire(Scalar(M, -700, 600, TEXT("Blood"), 0.f), TEXT(""), Out, TEXT("Blood"));
		Wire(Scalar(M, -700, 700, TEXT("God"), 0.f), TEXT(""), Out, TEXT("God"));
		UMaterialEditingLibrary::ConnectMaterialProperty(Out, TEXT(""), MP_EmissiveColor);
		return M;
	}

	/** '98's signs over doors: a strip of the sign atlas, glowing, cut out by its alpha. */
	UMaterial* BuildDoom98Sign(UTexture* ColorDefault)
	{
		UMaterial* M = NewMaterial(TEXT("M_Doom98Sign"));
		M->SetShadingModel(MSM_Unlit);
		M->BlendMode = BLEND_Masked;
		M->OpacityMaskClipValue = 0.4f;
		UMaterialExpressionTextureCoordinate* UV0 = Expr<UMaterialExpressionTextureCoordinate>(M, -800, 0);
		UMaterialExpressionTextureSampleParameter2D* Tex = TexParam(M, -550, 0, TEXT("Tex"), ColorDefault, SAMPLERTYPE_Color);
		Tex->Coordinates.Connect(0, UV0);
		UMaterialExpressionCustom* Out = Custom(M, -250, 0, TEXT("SignGlow"), TEXT("return Tex * 1.5;"), CMOT_Float3, { TEXT("Tex") });
		Wire(Tex, TEXT("RGB"), Out, TEXT("Tex"));
		UMaterialEditingLibrary::ConnectMaterialProperty(Out, TEXT(""), MP_EmissiveColor);
		UMaterialEditingLibrary::ConnectMaterialProperty(Tex, TEXT("A"), MP_OpacityMask);
		return M;
	}

	/**
	 * '98's holographic panels: light added to the view, drawn here from the panel's UV: a frame,
	 * cells of typed lines, bar graphs that change and rings, under scan lines and a flicker. UV1.y
	 * tells panels apart.
	 */
	UMaterial* BuildDoom98Holo(UMaterialParameterCollection* MPC)
	{
		UMaterial* M = NewMaterial(TEXT("M_Doom98Holo"));
		M->SetShadingModel(MSM_Unlit);
		M->BlendMode = BLEND_Additive;
		UMaterialExpressionTextureCoordinate* UV0 = Expr<UMaterialExpressionTextureCoordinate>(M, -800, 0);
		UMaterialExpressionTextureCoordinate* UV1 = Expr<UMaterialExpressionTextureCoordinate>(M, -800, 150);
		UV1->CoordinateIndex = 1;
		UMaterialExpressionCollectionParameter* Tic = Global(M, MPC, -800, 300, TEXT("Tic"));
		UMaterialExpressionCustom* Out = Custom(M, -350, 0, TEXT("Holo"), TEXT(R"(
float seed = UV1.y;
float t = Tic / 35.0;
float2 g = UV * float2(4.0, 5.0);
float2 id = floor(g);
float2 f = g - id;
float h = frac(sin(dot(id + seed * 3.1, float2(12.9898, 78.233))) * 43758.5453);
float v = 0.0;
if (h < 0.38)
{
	float row = floor(f.y * 4.0);
	v = step(0.3, frac(f.y * 4.0)) * step(f.x, 0.25 + 0.65 * frac(h * 37.0 + row * 0.37)) * step(0.08, f.x) * 0.8;
}
else if (h < 0.62)
{
	float bar = floor(f.x * 5.0);
	float level = frac(sin(bar * 7.3 + h * 91.0 + floor(t * 2.0) * 3.7) * 917.3);
	v = step(1.0 - f.y, 0.15 + 0.7 * level) * step(0.25, frac(f.x * 5.0)) * step(0.1, f.y);
}
else if (h < 0.78)
{
	float r = length(f - 0.5);
	v = saturate(1.0 - abs(r - 0.3) * 30.0) + saturate(1.0 - abs(r - 0.12) * 40.0) * 0.6;
}
float edge = max(abs(UV.x - 0.5), abs(UV.y - 0.5));
float frame = step(0.465, edge) + step(0.44, edge) * step(edge, 0.447) * 0.5;
float scan = 0.72 + 0.28 * sin(UV.y * 110.0 - t * 5.0);
float flicker = 0.9 + 0.1 * sin(t * 23.0 + seed * 5.0);
return float3(0.07, 0.42, 1.0) * (0.1 + v + frame) * scan * flicker * 1.5;)"), CMOT_Float3, { TEXT("UV"), TEXT("UV1"), TEXT("Tic") });
		Wire(UV0, TEXT(""), Out, TEXT("UV"));
		Wire(UV1, TEXT(""), Out, TEXT("UV1"));
		Wire(Tic, TEXT(""), Out, TEXT("Tic"));
		UMaterialEditingLibrary::ConnectMaterialProperty(Out, TEXT(""), MP_EmissiveColor);
		return M;
	}

	UMaterialParameterCollection* BuildCollection()
	{
		UPackage* Pkg = DoomContent::MakePackage(TEXT("MPC_Doom"));
		UMaterialParameterCollection* MPC = NewObject<UMaterialParameterCollection>(Pkg, TEXT("MPC_Doom"), RF_Public | RF_Standalone);
		auto Add = [&](const TCHAR* Name, float Value)
		{
			FCollectionScalarParameter P;
			P.ParameterName = Name;
			P.DefaultValue = Value;
			MPC->ScalarParameters.Add(P);
		};
		Add(TEXT("Tic"), 0.f);
		Add(TEXT("ExtraLight"), 0.f);
		Add(TEXT("FixedColormap"), -1.f);
		Add(TEXT("Modern"), 0.f);
		Add(TEXT("DoomScale"), 3.f);
		Add(TEXT("PaletteExact"), 1.f);
		Add(TEXT("Palette"), 0.f);
		Add(TEXT("PaletteRows"), 34.f);
		Add(TEXT("Bilinear"), 0.f);
		// '98's light sheet: on, and where it lies: uv = world xy * (SU, SV) + (BU, BV)
		Add(TEXT("Light98"), 0.f);
		Add(TEXT("Light98SU"), 0.f);
		Add(TEXT("Light98SV"), 0.f);
		Add(TEXT("Light98BU"), 0.f);
		Add(TEXT("Light98BV"), 0.f);
		// the modern renderer drawing '98's built surfaces
		Add(TEXT("Look98"), 0.f);
		MPC->PostEditChange();
		DoomContent::Save(MPC);
		return MPC;
	}
}

bool DoomContent::AssetsExist()
{
	return LoadObject<UMaterialParameterCollection>(nullptr, DoomAssets::CollectionPath) != nullptr
		&& LoadObject<UMaterialInterface>(nullptr, DoomAssets::WorldClassicPath) != nullptr
		&& LoadObject<UMaterialInterface>(nullptr, DoomAssets::WorldModernPath) != nullptr
		&& LoadObject<UMaterialInterface>(nullptr, DoomAssets::SkyPath) != nullptr
		&& LoadObject<UMaterialInterface>(nullptr, DoomAssets::SpritePath) != nullptr
		&& LoadObject<UMaterialInterface>(nullptr, DoomAssets::SpriteFuzzPath) != nullptr
		&& LoadObject<UMaterialInterface>(nullptr, DoomAssets::Doom98PostPath) != nullptr
		&& LoadObject<UMaterialInterface>(nullptr, DoomAssets::Doom98ModelPath) != nullptr;
}

bool DoomContent::Build(bool bForce, bool bMaterials, bool bEffects)
{
	BuildGameData(false);
	BuildInput(false);
	BuildAI(false);
	bool bEffectsOk = true;
	if (bEffects && (bForce || !EffectsExist()))
	{
		UE_LOG(LogDoomContent, Display, TEXT("Generating Doom effects in %s"), DoomContent::EffectsFolder);
		bEffectsOk = BuildEffects();
	}
	if (!bMaterials || (!bForce && AssetsExist()))
	{
		UE_LOG(LogDoomContent, Log, TEXT("Doom materials already exist"));
		return bEffectsOk;
	}
	UE_LOG(LogDoomContent, Display, TEXT("Generating Doom materials in %s"), DoomContent::Folder);
	UTexture* ColorDefault = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/DefaultTexture.DefaultTexture"));
	UTexture* Linear = LinearDefault();
	UMaterialParameterCollection* MPC = BuildCollection();

	TArray<UMaterial*> Mats = {
		BuildWorld(MPC, ColorDefault, Linear, false),
		BuildWorld(MPC, ColorDefault, Linear, true),
		BuildSky(MPC, ColorDefault, Linear),
		BuildSprite(MPC, ColorDefault, Linear),
		BuildSpriteFuzz(MPC, ColorDefault),
		BuildDoom98Post(),
		BuildDoom98Model(MPC),
		BuildDoom98Model(MPC, true),
		BuildDoom98Face(),
		BuildDoom98Sign(ColorDefault),
		BuildDoom98Holo(MPC),
	};
	bool bOk = true;
	for (UMaterial* M : Mats)
	{
		M->PreEditChange(nullptr);
		M->PostEditChange();
		const TArray<FString> Errors = UMaterialEditingLibrary::RecompileMaterial(M);
		for (const FString& E : Errors)
		{
			UE_LOG(LogDoomContent, Error, TEXT("%s: %s"), *M->GetName(), *E);
			bOk = false;
		}
		bOk &= DoomContent::Save(M);
	}
	return bOk && bEffectsOk;
}
