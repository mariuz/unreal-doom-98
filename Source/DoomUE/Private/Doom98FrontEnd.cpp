#include "Doom98FrontEnd.h"
#include "DoomScreenPainter.h"
#include "DoomWorld.h"
#include "DoomHUD.h"
#include "DoomMenu.h"
#include "DoomPlayer.h"
#include "DoomPlayerState.h"
#include "DoomGraphics.h"
#include "DoomWad.h"
#include "DoomInfo.h"
#include "DoomAssets.h"
#include "DoomSettings.h"
#include "Doom98FaceRig.h"
#include "Misc/CommandLine.h"
#include "DoomUE.h"
#include "Engine/Texture2D.h"
#include "Engine/Font.h"
#include "Engine/Canvas.h"
#include "TextureResource.h"

#define LOCTEXT_NAMESPACE "Doom98FrontEnd"

namespace Doom98FrontEndImpl
{
	// the print's colours: dark paper, one red ink, one cream ink
	const FColor PaperInk(20, 17, 16), RedInk(150, 24, 18), CreamInk(214, 200, 170);
	// (the front end's inks: pale type, and a suit readout's amber and orange where the reds were;
	// the names are the roles they had)
	const FLinearColor Cream(0.72f, 0.69f, 0.62f, 1.f);
	const FLinearColor Dim(0.2f, 0.2f, 0.2f, 1.f);
	const FLinearColor Red(0.42f, 0.15f, 0.008f, 1.f);
	const FLinearColor BrightRed(0.9f, 0.36f, 0.02f, 1.f);
	const FLinearColor Paper(0.007f, 0.006f, 0.005f, 1.f);

	float Hash(int32 X, int32 Y)
	{
		uint32 H = (uint32)X * 374761393u + (uint32)Y * 668265263u;
		H = (H ^ (H >> 13)) * 1274126177u;
		return ((H ^ (H >> 16)) & 0xFFFF) / 65535.f;
	}

	/** The page's name, typed where Doom shows an M_* title. */
	FText PageTitle(EMenuPage Page)
	{
		switch (Page)
		{
		case EMenuPage::Main: return LOCTEXT("Main", "MAIN MENU");
		case EMenuPage::Episode: return LOCTEXT("Episode", "WHICH EPISODE?");
		case EMenuPage::Skill: return LOCTEXT("Skill", "CHOOSE SKILL LEVEL");
		case EMenuPage::Options: return LOCTEXT("Options", "OPTIONS");
		case EMenuPage::Sound: return LOCTEXT("Sound", "SOUND VOLUME");
		case EMenuPage::Load: return LOCTEXT("Load", "LOAD GAME");
		case EMenuPage::Save: return LOCTEXT("Save", "SAVE GAME");
		case EMenuPage::Controls: return LOCTEXT("Controls", "CONTROLS");
		case EMenuPage::Multiplayer: return LOCTEXT("Multiplayer", "MULTIPLAYER");
		default: return FText::GetEmpty();
		}
	}
}

bool Doom98::FrontEndOn(const UDoomWorld* World)
{
	static const bool bClassicUI = FParse::Param(FCommandLine::Get(), TEXT("classicui"));
	return World && World->IsLook98() && !bClassicUI && GetDefault<UDoomSettings>()->bDoom98FrontEnd
		&& DoomAssets::Doom98Faces() != nullptr && DoomAssets::Doom98Font() != nullptr;
}

int32 Doom98::FaceCell(const FString& FaceLump)
{
	// make_art.py: per bracket, ahead, right, left, turned right, turned left, ouch, grin, rampage
	auto Digit = [&FaceLump](int32 At) { return FaceLump.IsValidIndex(At) ? FMath::Clamp<int32>(FaceLump[At] - '0', 0, 4) : 0; };
	if (FaceLump.StartsWith(TEXT("STFGOD"))) return 40;
	if (FaceLump.StartsWith(TEXT("STFDEAD"))) return 41;
	if (FaceLump.StartsWith(TEXT("STFST")))
	{
		// Doom's three: 0 looks right, 1 ahead, 2 left
		const int32 Look = Digit(6);
		return Digit(5) * 8 + (Look == 0 ? 1 : Look == 2 ? 2 : 0);
	}
	if (FaceLump.StartsWith(TEXT("STFTR"))) return Digit(5) * 8 + 3;
	if (FaceLump.StartsWith(TEXT("STFTL"))) return Digit(5) * 8 + 4;
	if (FaceLump.StartsWith(TEXT("STFOUCH"))) return Digit(7) * 8 + 5;
	if (FaceLump.StartsWith(TEXT("STFEVL"))) return Digit(6) * 8 + 6;
	if (FaceLump.StartsWith(TEXT("STFKILL"))) return Digit(7) * 8 + 7;
	return 0;
}

UTexture2D* Doom98::Backdrop(UDoomWorld& World)
{
	using namespace Doom98FrontEndImpl;
	if (World.Backdrop98)
	{
		return World.Backdrop98;
	}
	FDoomGraphics* Gfx = World.GetGraphics();
	const FDoomWad* Wad = World.GetWad();
	if (!Gfx || !Wad)
	{
		return nullptr;
	}
	const int32 BW = 640, BH = 480;
	// the picture printed: the WAD's FIREBLU through its palette, as brightness
	const TConstArrayView<uint8> Pal = Wad->LumpData(TEXT("PLAYPAL"));
	const FDoomPicture* Src = Gfx->Texture(FName(TEXT("FIREBLU1")));
	const bool bSrc = Src && Src->IsValid() && Src->Indices.Num() == Src->Width * Src->Height && Pal.Num() >= 768;
	auto Texel = [&](int32 X, int32 Y) -> float
	{
		if (!bSrc)
		{
			return Hash(X / 6, Y / 6);
		}
		X = ((X % Src->Width) + Src->Width) % Src->Width;
		Y = ((Y % Src->Height) + Src->Height) % Src->Height;
		const int32 I = Src->Indices[Y * Src->Width + X];
		if (I < 0)
		{
			return 0.f;
		}
		return (Pal[I * 3] * 0.299f + Pal[I * 3 + 1] * 0.587f + Pal[I * 3 + 2] * 0.114f) / 255.f;
	};
	// the picture's own darkest and brightest become the print's: Freedoom's FIREBLU is a dark one
	float Darkest = 1.f, Brightest = 0.f;
	if (bSrc)
	{
		for (int32 Y = 0; Y < Src->Height; ++Y)
		{
			for (int32 X = 0; X < Src->Width; ++X)
			{
				Darkest = FMath::Min(Darkest, Texel(X, Y));
				Brightest = FMath::Max(Brightest, Texel(X, Y));
			}
		}
	}
	if (Brightest - Darkest < 0.05f)
	{
		Darkest = 0.f;
		Brightest = 1.f;
	}
	auto Luma = [&](float U, float V) -> float
	{
		const int32 X0 = FMath::FloorToInt32(U), Y0 = FMath::FloorToInt32(V);
		const float FX = U - X0, FY = V - Y0;
		const float L = FMath::Lerp(FMath::Lerp(Texel(X0, Y0), Texel(X0 + 1, Y0), FX), FMath::Lerp(Texel(X0, Y0 + 1), Texel(X0 + 1, Y0 + 1), FX), FY);
		return (L - Darkest) / (Brightest - Darkest);
	};
	TArray<FColor> Px;
	Px.SetNumUninitialized(BW * BH);
	for (int32 Y = 0; Y < BH; ++Y)
	{
		for (int32 X = 0; X < BW; ++X)
		{
			const float U = X * 0.42f + 9.f * FMath::Sin(Y * 0.021f), V = Y * 0.42f + 7.f * FMath::Sin(X * 0.017f);
			// more ink towards the right: the menu's rows are on the left
			const float Amount = FMath::Lerp(0.22f, 1.f, FMath::SmoothStep(0.25f, 0.95f, (float)X / BW));
			FLinearColor C = FLinearColor(PaperInk);
			// the red ink: a 45-degree dot screen
			const float ScreenA = 0.5f + 0.25f * (FMath::Cos(2.f * PI * (X + Y) / 7.f) + FMath::Cos(2.f * PI * (X - Y) / 7.f));
			if (FMath::SmoothStep(0.15f, 0.8f, Luma(U, V)) * Amount > ScreenA * 0.9f + 0.06f)
			{
				C = FLinearColor(RedInk) * 0.85f;
			}
			// the cream ink, printed out of register on a coarser screen at another angle
			const float RX = X * 0.966f - Y * 0.259f, RY = X * 0.259f + Y * 0.966f;
			const float ScreenB = 0.5f + 0.25f * (FMath::Cos(2.f * PI * RX / 9.f) + FMath::Cos(2.f * PI * RY / 9.f));
			if (FMath::SmoothStep(0.45f, 0.95f, Luma(U + 11.f, V - 6.f)) * Amount > ScreenB * 0.9f + 0.1f)
			{
				C = FMath::Lerp(C, FLinearColor(CreamInk), 0.3f);
			}
			// the layout's furniture: a bar down the left, two rules, a barcode
			if (X >= 28 && X < 40)
			{
				C = FLinearColor(RedInk);
			}
			if ((Y == 70 || Y == 71 || Y == 452) && X >= 48 && X < 612)
			{
				C = FMath::Lerp(C, FLinearColor(CreamInk), 0.6f);
			}
			if (X >= 430 && X < 560 && Y >= 30 && Y < 56 && Hash((X - 430) / 3, 7) > 0.5f)
			{
				C = FLinearColor(CreamInk) * 0.9f;
			}
			// a register mark: a ring and a cross
			{
				const float DX = X - 596.f, DY = Y - 44.f, R = FMath::Sqrt(DX * DX + DY * DY);
				if (FMath::Abs(R - 12.f) < 0.8f || ((FMath::Abs(DX) < 0.8f || FMath::Abs(DY) < 0.8f) && R < 18.f))
				{
					C = FLinearColor(CreamInk);
				}
			}
			// paper grain (FLinearColor(FColor) is linear; back to display values)
			FColor Out = C.ToFColor(true);
			const int32 Grain = FMath::RoundToInt32((Hash(X, Y) - 0.5f) * 10.f);
			Out.R = (uint8)FMath::Clamp(Out.R + Grain, 0, 255);
			Out.G = (uint8)FMath::Clamp(Out.G + Grain, 0, 255);
			Out.B = (uint8)FMath::Clamp(Out.B + Grain, 0, 255);
			Out.A = 255;
			Px[Y * BW + X] = Out;
		}
	}
	// scratches: the plate's wear, the same every time
	FRandomStream Rand(1998);
	for (int32 i = 0; i < 46; ++i)
	{
		float X = Rand.FRandRange(0.f, BW), Y = Rand.FRandRange(0.f, BH);
		const float Angle = Rand.FRandRange(-0.25f, 0.25f) + (Rand.FRand() < 0.3f ? PI / 2.f : 0.f);
		const int32 Len = Rand.RandRange(30, 220);
		for (int32 k = 0; k < Len; ++k)
		{
			const int32 PX = FMath::RoundToInt32(X + FMath::Cos(Angle) * k), PY = FMath::RoundToInt32(Y + FMath::Sin(Angle) * k);
			if (PX >= 0 && PY >= 0 && PX < BW && PY < BH)
			{
				Px[PY * BW + PX] = PaperInk;
			}
		}
	}
	UTexture2D* T = UTexture2D::CreateTransient(BW, BH, PF_B8G8R8A8, TEXT("Doom_Backdrop98"));
	T->SRGB = true;
	T->Filter = TF_Bilinear;
	T->AddressX = T->AddressY = TA_Clamp;
	T->NeverStream = true;
	FTexture2DMipMap& Mip = T->GetPlatformData()->Mips[0];
	FMemory::Memcpy(Mip.BulkData.Lock(LOCK_READ_WRITE), Px.GetData(), Px.Num() * sizeof(FColor));
	Mip.BulkData.Unlock();
	T->UpdateResource();
	World.Backdrop98 = T;
	return T;
}

// ---- the menu ---------------------------------------------------------------------------------

void FDoomScreenPainter::DrawMenu98(double Seconds)
{
	using namespace Doom98FrontEndImpl;
	UDoomWorld* W = World;
	FDoomMenu& M = W->Menu;
	auto FX = [this](float X) { return OX + X * SX; };
	auto FY = [this](float Y) { return OY + Y * SY; };
	// text Height frame rows tall, its left end at X (or its right end with bRight)
	auto Typed = [&](const FString& Text, float X, float Y, float Height, const FLinearColor& C, bool bRight = false)
	{
		const float H = Height * SY;
		Type(Text, bRight ? FX(X) - TypeWidth(Text, H) : FX(X), FY(Y), H, C);
	};
	auto Block = [&](float X, float Y, float Wd, float Ht, const FLinearColor& C) { Fill(FX(X), FY(Y), Wd * SX, Ht * SY, C); };

	// the print behind everything; over a game it lets the view show through
	UTexture2D* Back = Doom98::Backdrop(*W);
	if (W->GetMap())
	{
		FillSurface(FLinearColor(0, 0, 0, 0.55f));
		if (Back)
		{
			Picture(Back, 0, 0, SurfaceWidth, SurfaceHeight, FLinearColor(1, 1, 1, 0.6f));
		}
	}
	else if (Back)
	{
		Picture(Back, 0, 0, SurfaceWidth, SurfaceHeight, FLinearColor::White);
	}
	else
	{
		FillSurface(Paper);
	}

	const FString Prompt = M.Prompt();
	if (!Prompt.IsEmpty())
	{
		TArray<FString> Lines;
		Prompt.ParseIntoArray(Lines, TEXT("\n"), false);
		const float Top = 100 - Lines.Num() * 11 / 2.f;
		Block(0, Top - 8, 320, Lines.Num() * 11 + 16, FLinearColor(0, 0, 0, 0.8f));
		Block(0, Top - 8, 320, 1, Red);
		Block(0, Top + Lines.Num() * 11 + 7, 320, 1, Red);
		float Y = Top;
		for (const FString& L : Lines)
		{
			Type(L, FX(160) - TypeWidth(L, 8 * SY) / 2, FY(Y), 8 * SY, Cream);
			Y += 11;
		}
		return;
	}

	// the page's name on a red label, and the marine on the first page
	const FString Title = PageTitle(M.GetPage()).ToString();
	if (!Title.IsEmpty())
	{
		const float TitleWidth = TypeWidth(Title, 12 * SY) / SX;
		Block(16, 8, TitleWidth + 10, 15, Red);
		Typed(Title, 21, 9.5f, 12, Paper);
	}
	if (M.GetPage() == EMenuPage::Main)
	{
		if (UTexture2D* Hero = DoomAssets::Doom98Hero())
		{
			// 384 x 480 in a frame whose rows are 1.2 times as tall as its columns are wide
			const float Wd = 108, Ht = Wd * 480.f / 384.f / 1.2f;
			Picture(Hero, FX(206), FY(196 - Ht), Wd * SX, Ht * SY, FLinearColor(Cream.R, Cream.G, Cream.B, 0.9f));
		}
	}

	const FIntPoint O = M.Origin();
	const TArray<FMenuRow> Rows = M.Rows(*W);
	const int32 First = M.FirstVisibleRow(Rows.Num());
	const int32 Last = FMath::Min(Rows.Num(), First + M.VisibleRows());
	const float RowH = M.RowHeight();
	const float TextH = FMath::Min(RowH - 2.f, 11.f);
	const bool bBlink = (int32)(Seconds * 4.0) & 1;
	for (int32 i = First; i < Last; ++i)
	{
		const FMenuRow& R = Rows[i];
		const float Y = O.Y + (i - First) * RowH;
		const bool bSelected = i == M.GetItem();
		if (M.IsSaveLoad())
		{
			// a slot: a ruled box with the description typed in it
			const float BoxW = 24 * 8 + 16;
			Block(O.X - 8, Y - 2, BoxW, 13, FLinearColor(0, 0, 0, 0.75f));
			Block(O.X - 8, Y - 2, BoxW, 1, bSelected ? BrightRed : Dim);
			Block(O.X - 8, Y + 10, BoxW, 1, bSelected ? BrightRed : Dim);
			Block(O.X - 8, Y - 2, 2, 13, bSelected ? BrightRed : Dim);
			if (M.IsEditing() && M.GetPage() == EMenuPage::Save && bSelected)
			{
				Typed(M.GetEditText() + (bBlink ? TEXT("_") : TEXT("")), O.X, Y, 9, Cream);
				continue;
			}
			Typed(R.Text, O.X, Y, 9, R.bEnabled || M.GetPage() == EMenuPage::Save ? Cream : Dim);
			continue;
		}
		if (R.Kind == FMenuRow::EKind::Gap)
		{
			continue;
		}
		const FString Text = !R.Text.IsEmpty() ? R.Text : R.Patch.StartsWith(TEXT("M_")) ? R.Patch.Mid(2) : R.Patch;
		const float TextY = Y + FMath::Max((RowH - TextH) * 0.5f - 2.f, 0.f);
		if (bSelected)
		{
			// the chosen row: cream paper, dark type
			Block(O.X - 3, TextY - 1, TypeWidth(Text, TextH * SY) / SX + 6, TextH + 2, Cream);
			Block(O.X - 12, TextY - 1, 6, TextH + 2, BrightRed);
		}
		Typed(Text, O.X, TextY, TextH, !R.bEnabled ? Dim : bSelected ? Paper : Cream);
		if (M.IsCapturing() && bSelected)
		{
			Typed(bBlink ? LOCTEXT("PressAKey", "PRESS A KEY (ESC: KEEP)").ToString() : FString(), O.X + 136, TextY, TextH, BrightRed);
		}
		else if (!R.ValueText.IsEmpty())
		{
			Typed(R.ValueText, O.X + 136, TextY, TextH, Cream);
		}
		if (R.Kind == FMenuRow::EKind::Toggle)
		{
			Typed((R.Value ? LOCTEXT("On", "ON") : LOCTEXT("Off", "OFF")).ToString(), O.X + 136, TextY, TextH, R.Value ? BrightRed : Dim);
		}
		else if (R.Kind == FMenuRow::EKind::Slider)
		{
			// the thermometer's row: a notch per step
			for (int32 k = 0; k < R.Max; ++k)
			{
				Block(O.X + 8 + k * 8, Y + RowH + 3, 6, FMath::Max(RowH - 8.f, 4.f), k <= R.Value ? BrightRed : Dim);
			}
		}
	}

	// a line of small print along the bottom
	const FString Where = W->GetMap() ? W->GetMapName() : FString();
	const FString Foot = Where.IsEmpty() ? LOCTEXT("Foot", "FACILITY TERMINAL  //  SESSION 98").ToString()
		: FText::Format(LOCTEXT("FootMap", "FACILITY TERMINAL  //  SESSION 98  //  {0}"), FText::FromString(Where)).ToString();
	Typed(Foot, 16, 191, 5, Dim);
}

// ---- the status bar ---------------------------------------------------------------------------

void Doom98::DrawStatusBar(ADoomHUD& HUD, const FHudFrame& Frame, ADoomPlayer& Player, UDoomWorld& World, const FString& FaceLump)
{
	using namespace Doom98FrontEndImpl;
	UTexture2D* Faces = DoomAssets::Doom98Faces();
	UFont* Font = DoomAssets::Doom98Font();
	if (!Faces || !Font)
	{
		return;
	}
	// an overlay on the view, not a bar: green type, the portrait in a corner bracket
	// (the readout: amber, as a hazard suit's is; the name is the colour it had)
	const FLinearColor Green(0.9f, 0.4f, 0.02f, 1.f);
	const FLinearColor Faint(0.9f, 0.4f, 0.02f, 0.42f);
	const FLinearColor Shade(0.f, 0.f, 0.f, 0.6f);
	const float SX = Frame.SX, SY = Frame.SY;
	auto FX = [&](float X) { return Frame.OX + X * SX; };
	auto FY = [&](float Y) { return Frame.OY + Y * SY; };
	const float CharHeight = FMath::Max(Font->GetMaxCharHeight(), 1.f);
	// text Height frame rows tall with a soft shadow; bRight: X is its right end
	auto Typed = [&](const FString& Text, float X, float Y, float Height, const FLinearColor& C, bool bRight = false)
	{
		const float Scale = Height * SY / CharHeight;
		float PX = FX(X);
		if (bRight)
		{
			float TW = 0, TH = 0;
			HUD.GetTextSize(Text, TW, TH, Font, Scale);
			PX -= TW;
		}
		const float Drop = FMath::Max(Height * SY * 0.07f, 1.f);
		HUD.AHUD::DrawText(Text, FLinearColor(0, 0, 0, 0.7f * C.A), PX + Drop, FY(Y) + Drop, Font, Scale, false);
		HUD.AHUD::DrawText(Text, C, PX, FY(Y), Font, Scale, false);
	};
	auto Block = [&](float X, float Y, float W, float H, const FLinearColor& C) { HUD.DrawRect(C, FX(X), FY(Y), W * SX, H * SY); };
	// a number with its leading zeros faint, as a counter shows them
	auto Counter = [&](int32 Value, float X, float Y, float Height, const FLinearColor& C, bool bRight = false)
	{
		const FString Digits = FString::Printf(TEXT("%03d"), FMath::Clamp(Value, 0, 999));
		const int32 Zeros = Value >= 100 ? 0 : Value >= 10 ? 1 : 2;
		const float Scale = Height * SY / CharHeight;
		float TW = 0, TH = 0, ZW = 0;
		HUD.GetTextSize(Digits, TW, TH, Font, Scale);
		HUD.GetTextSize(Digits.Left(Zeros), ZW, TH, Font, Scale);
		const float Left = bRight ? X - TW / SX : X;
		if (Zeros > 0)
		{
			Typed(Digits.Left(Zeros), Left, Y, Height, FLinearColor(C.R, C.G, C.B, 0.35f));
		}
		Typed(Digits.Mid(Zeros), Left + ZW / SX, Y, Height, C);
	};
	const FDoomInventory& Inv = Player.Inv();
	const ADoomPlayerState* PS = Player.GetDoomPlayerState();

	// the portrait, bottom left, in a bracket (the player's colour in a network game)
	{
		const float W = 34, H = W * 174.f / 144.f / 1.2f; // the cell is 144 x 174; a frame row is 1.2 columns tall
		const float X = 7, Y = 198 - H;
		static const FLinearColor PlayerColours[4] = { FLinearColor(0.1f, 0.5f, 0.1f), FLinearColor(0.3f, 0.3f, 0.35f), FLinearColor(0.4f, 0.22f, 0.1f), FLinearColor(0.6f, 0.05f, 0.04f) };
		const FLinearColor Bracket = World.IsNetGame() && PS ? PlayerColours[FMath::Clamp(PS->PlayerNumber, 0, 3)] : Green;
		Block(X, Y, W, H, FLinearColor(0, 0, 0, 0.35f));
		Block(X - 2.5f, Y - 2.5f, 0.8f, H + 3.5f, Bracket);          // down the left
		Block(X - 2.5f, Y - 2.5f, W * 0.72f, 0.8f, Bracket);          // along the top, part of the way
		Block(X - 2.5f, Y + H + 0.6f, W + 3.5f, 0.8f, Bracket);       // under it
		for (int32 i = 0; i < 4; ++i)                                  // a readout's ticks above
		{
			Block(X - 2.5f, Y - 11.f + i * 2.f, 7.f - (i % 2) * 2.5f, 1.f, Faint);
		}
		// -autoface=<lump>[,<health>]: that face whatever the game says, for pictures of each
		static const FString Forced = []() { FString Value; FParse::Value(FCommandLine::Get(), TEXT("-autoface="), Value, false); return Value; }();
		FString Lump = FaceLump;
		int32 FaceHealth = Inv.Health;
		if (!Forced.IsEmpty())
		{
			FString HealthText;
			if (Forced.Split(TEXT(","), &Lump, &HealthText))
			{
				FaceHealth = FCString::Atoi(*HealthText);
			}
			else
			{
				Lump = Forced;
			}
		}
		// the head itself, posed and captured (Doom98FaceRig.h); the atlas of stills without it
		ADoom98FaceRig* Rig = ADoom98FaceRig::Get(World);
		if (UTexture* Live = Rig ? Rig->Portrait(World, Lump, FaceHealth) : nullptr)
		{
			HUD.DrawTexture(Live, FX(X), FY(Y), W * SX, H * SY, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Opaque);
		}
		else
		{
			const int32 Cell = FMath::Clamp(FaceCell(Lump), 0, NumFaces - 1);
			const float CU = 1.f / FaceColumns, CV = 1.f / FaceRows;
			HUD.DrawTexture(Faces, FX(X), FY(Y), W * SX, H * SY, (Cell % FaceColumns) * CU, (Cell / FaceColumns) * CV, CU, CV, FLinearColor::White, BLEND_Translucent);
		}
	}

	// health and armour beside it: a label over a counter
	const int32 Health = FMath::Max(Inv.Health, 0);
	Block(47, 180.4f, 3.2f, 3.2f, Green);
	Typed(LOCTEXT("Health", "HEALTH").ToString(), 52, 179, 5.5f, Green);
	Counter(Health, 47, 185, 14, Health < 25 ? FLinearColor(0.8f, 0.08f, 0.04f) : Green);
	Block(99, 180.4f, 3.2f, 3.2f, Green);
	Typed(LOCTEXT("Armor", "ARMOR").ToString(), 104, 179, 5.5f, Green);
	Counter(Inv.Armor, 99, 185, 14, Inv.ArmorClass >= 2 ? FLinearColor(0.2f, 0.45f, 0.9f) : Green);

	// ammo for the weapon in hand, bottom right
	const FDoomWeaponDef& Weapon = DoomInfo::Weapon(Inv.Ready);
	Typed(LOCTEXT("Ammo", "AMMO").ToString(), 304, 179, 5.5f, Green, true);
	Block(306.5f, 180.f, 1.4f, 18.f, Faint);
	Block(309.f, 180.f, 1.4f, 18.f, Faint);
	if (Weapon.Ammo != EDoomAmmo::None)
	{
		Counter(Inv.Ammo[(int32)Weapon.Ammo], 304, 185, 14, Green, true);
		// a gauge of what is left of what can be carried
		const float Left = FMath::Clamp(Inv.Ammo[(int32)Weapon.Ammo] / (float)FMath::Max(DoomInfo::MaxAmmo(Weapon.Ammo, Inv.bBackpack), 1), 0.f, 1.f);
		Block(306.5f, 198.f - 18.f * Left, 3.9f, 18.f * Left, Green);
	}
	else
	{
		Typed(TEXT("---"), 304, 185, 14, Faint, true);
	}

	// small print along the bottom: the arms (or frags), every kind of ammo, the keys
	if (World.IsDeathmatch() && PS)
	{
		Typed(FText::Format(LOCTEXT("FragsCount", "FRAGS {0}"), FText::AsNumber(PS->Frags)).ToString(), 150, 192, 5.5f, Green);
	}
	else
	{
		const bool Owned[6] = {
			Inv.Weapons[(int32)EDoomWeapon::Pistol],
			Inv.Weapons[(int32)EDoomWeapon::Shotgun] || Inv.Weapons[(int32)EDoomWeapon::SuperShotgun],
			Inv.Weapons[(int32)EDoomWeapon::Chaingun], Inv.Weapons[(int32)EDoomWeapon::Rocket],
			Inv.Weapons[(int32)EDoomWeapon::Plasma], Inv.Weapons[(int32)EDoomWeapon::BFG] };
		for (int32 i = 0; i < 6; ++i)
		{
			Typed(FString::FromInt(i + 2), 150 + i * 6, 192, 5.5f, Owned[i] ? Green : FLinearColor(Green.R, Green.G, Green.B, 0.25f));
		}
	}
	const EDoomAmmo Order[4] = { EDoomAmmo::Bullets, EDoomAmmo::Shells, EDoomAmmo::Rockets, EDoomAmmo::Cells };
	const FText Names[4] = { LOCTEXT("Bullets", "B"), LOCTEXT("Shells", "S"), LOCTEXT("Rockets", "R"), LOCTEXT("Cells", "C") };
	for (int32 i = 0; i < 4; ++i)
	{
		const bool bInHand = Weapon.Ammo == Order[i];
		Typed(FString::Printf(TEXT("%s%d"), *Names[i].ToString(), Inv.Ammo[(int32)Order[i]]), 196 + i * 20, 192, 5.5f, bInHand ? Green : Faint);
	}
	static const FLinearColor KeyColours[3] = { FLinearColor(0.1f, 0.25f, 0.9f), FLinearColor(0.9f, 0.7f, 0.05f), FLinearColor(0.8f, 0.04f, 0.03f) };
	for (int32 k = 0; k < 3; ++k)
	{
		const float X = 282 + k * 8;
		Block(X, 172, 6, 4.5f, Shade);
		if (Inv.Keys[k] || Inv.Keys[k + 3])
		{
			Block(X + 0.5f, 172.5f, 5, 3.5f, KeyColours[k]);
			if (Inv.Keys[k + 3])
			{
				Block(X + 2, 173.3f, 2, 2, FLinearColor::Black); // a skull key's eye
			}
		}
	}
}

#undef LOCTEXT_NAMESPACE
