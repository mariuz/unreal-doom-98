// Automation tests: the port's -maptest, -patchtest, -savetest, -exittest, -edittest and
// screenshot switches as Unreal automation tests, under "DoomUE" in the Session Frontend's
// Automation tab, or headless:
//
//   UnrealEditor-Cmd.exe DoomUE.uproject -ExecCmds="Automation RunTests DoomUE; Quit" -unattended -nopause -NullRHI
//
// (Tools/run_tests.bat runs them, the DoomUE.Render screenshots too.) Map and node tests read
// WADs directly; the others play the game in PIE on /Engine/Maps/Entry, the way the switches did in
// a -game run, and the screenshot tests compare against the approved images in Test/Screenshots.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "AutomationBlueprintFunctionLibrary.h"
#include "Editor.h"
#include "Kismet/GameplayStatics.h"
#include "DoomWad.h"
#include "DoomMap.h"
#include "DoomInfo.h"
#include "DoomWorld.h"
#include "DoomGameMode.h"
#include "DoomPlayer.h"
#include "DoomPlayerState.h"
#include "DoomMonster.h"
#include "DoomGraphics.h"
#include "DoomMapInfo.h"
#include "DoomContentBuilder.h"
#include "DoomLevel.h"
#include "Doom98ViewModel.h"
#include "Doom98FrontEnd.h"
#include "Doom98MonsterModel.h"
#include "Doom98FaceRig.h"
#include "Doom98ThingModel.h"
#include "Doom98ShotModel.h"
#include "DoomThing.h"
#include "Doom98Detail.h"
#include "EngineUtils.h"
#include "DoomAssets.h"
#include "DoomTestCommon.h"
#include "DoomUE.h"
#include "HAL/IConsoleManager.h"
#include "DoomSettings.h"
#include "Engine/GameViewportClient.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace DoomTest;

// ---- maps and node formats (-maptest) ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoomMapE1M1Test, "DoomUE.Map.E1M1", DoomTest::Flags)
bool FDoomMapE1M1Test::RunTest(const FString& Parameters)
{
	FDoomWad Wad;
	if (!TestTrue(TEXT("freedoom1.wad loads"), Wad.AddFile(WadPath(TEXT("freedoom1.wad")))))
	{
		return false;
	}
	Wad.Finalize();
	FDoomMap Map;
	if (!TestTrue(TEXT("E1M1 loads"), Map.Load(Wad, TEXT("E1M1"))))
	{
		return false;
	}
	// the Pascal port's reference: 682 subsectors, 6,712,683 square units (6,712,686 here, rounding)
	TestEqual(TEXT("nodes"), Map.NodesFormat, FString(TEXT("vanilla")));
	TestEqual(TEXT("subsectors"), Map.Subsectors.Num(), 682);
	TestNearlyEqual(TEXT("subsector area"), Map.SubsectorArea(), 6712686.0, 2.0);
	TestEqual(TEXT("sectors"), Map.Sectors.Num(), 182);
	TestEqual(TEXT("lines"), Map.Lines.Num(), 1175);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoomMapNodeFormatsTest, "DoomUE.Map.NodeFormats", DoomTest::Flags)
bool FDoomMapNodeFormatsTest::RunTest(const FString& Parameters)
{
	// E1M1 rebuilt with every node format the loader reads, and converted to UDMF: all give the
	// vanilla subsectors (glBSP v1 stores 16-bit vertices, so its area differs slightly)
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *TestWad(TEXT("e1m1_*.wad")), true, false);
	TestTrue(TEXT("test WADs found in Tests/wads"), Files.Num() >= 10);
	for (const FString& File : Files)
	{
		FDoomWad Wad;
		Wad.AddFile(WadPath(TEXT("freedoom1.wad")));
		Wad.AddFile(TestWad(File));
		Wad.Finalize();
		FDoomMap Map;
		if (!TestTrue(File + TEXT(" loads"), Map.Load(Wad, TEXT("E1M1"))))
		{
			continue;
		}
		const double Expected = File.Contains(TEXT("gl_v1")) ? 6709159.0 : 6712686.0;
		TestEqual(File + TEXT(" subsectors"), Map.Subsectors.Num(), 682);
		TestNearlyEqual(File + TEXT(" area"), Map.SubsectorArea(), Expected, 2.0);
		AddInfo(FString::Printf(TEXT("%s: %s nodes"), *File, *Map.NodesFormat));
	}
	return true;
}

// ---- patches (-patchtest) ------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoomPatchDehackedTest, "DoomUE.Patches.DeHackEd", DoomTest::Flags)
bool FDoomPatchDehackedTest::RunTest(const FString& Parameters)
{
	FDoomWadSetup Setup;
	Setup.DehFiles = { TestWad(TEXT("test.deh")) };
	CheckPatches(this, Setup, [this](UDoomWorld* W)
	{
		const FDoomThingDef* Imp = DoomInfo::FindThing(3001);
		const FDoomProjectileDef* Ball = DoomInfo::FindProjectile(TEXT("ImpBall"));
		const FDoomRules& R = DoomInfo::Rules();
		TestEqual(TEXT("Thing 12 (Imp) hit points"), Imp->Health, 1);
		TestEqual(TEXT("Thing 12 (Imp) width"), Imp->Radius, 20.f);
		TestEqual(TEXT("Misc initial health"), R.InitialHealth, 50);
		TestEqual(TEXT("Misc initial bullets"), R.InitialBullets, 20);
		TestEqual(TEXT("Ammo 0 max"), R.MaxAmmo[0], 100);
		TestEqual(TEXT("Ammo 0 per clip"), R.ClipAmmo[0], 7);
		TestEqual(TEXT("Thing 32 (Imp Fireball) speed"), Ball->Speed, 20.f);
		TestEqual(TEXT("Thing 32 (Imp Fireball) damage"), Ball->DamageMul, 1);
		TestEqual(TEXT("[PARS] E1M1"), DoomInfo::ParTime(TEXT("E1M1")), 999);
		TestEqual(TEXT("[STRINGS] GOTCLIP"), DoomInfo::PickupMessage(EPickup::Clip), FString(TEXT("Picked up a DEH clip.Really.")));
	});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoomPatchTextTest, "DoomUE.Patches.TextBlocks", DoomTest::Flags)
bool FDoomPatchTextTest::RunTest(const FString& Parameters)
{
	// Text blocks: sprite and sound renames, and a string replaced by matching its text
	FDoomWadSetup Setup;
	Setup.DehFiles = { TestWad(TEXT("text.deh")) };
	CheckPatches(this, Setup, [this](UDoomWorld* W)
	{
		TestEqual(TEXT("imps use the baron sprite"), DoomInfo::SpriteName(TEXT("TROO")), FString(TEXT("BOSS")));
		TestEqual(TEXT("health bonuses look like armor bonuses"), DoomInfo::SpriteName(TEXT("BON1")), FString(TEXT("BON2")));
		TestEqual(TEXT("the pistol sounds like the shotgun"), DoomInfo::SoundName(TEXT("PISTOL")), FString(TEXT("SHOTGN")));
		TestEqual(TEXT("clip message"), DoomInfo::PickupMessage(EPickup::Clip), FString(TEXT("Got bullets!")));
	});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoomPatchBoomTest, "DoomUE.Patches.BoomLumps", DoomTest::Flags)
bool FDoomPatchBoomTest::RunTest(const FString& Parameters)
{
	// SWITCHES and ANIMATED lumps replace the built-in lists
	FDoomWadSetup Setup;
	Setup.PWads = { TestWad(TEXT("boom.wad")) };
	CheckPatches(this, Setup, [this](UDoomWorld* W)
	{
		FDoomGraphics* G = W->GetGraphics();
		TestEqual(TEXT("SWITCHES pairs SW1BRN1 with STARTAN3"), G->SwitchPartner(TEXT("SW1BRN1")).ToString(), FString(TEXT("STARTAN3")));
		TestEqual(TEXT("SWITCHES keeps SW1GRAY"), G->SwitchPartner(TEXT("SW1GRAY")).ToString(), FString(TEXT("SW2GRAY")));
		TestTrue(TEXT("SWITCHES drops SW1HOT"), G->SwitchPartner(TEXT("SW1HOT")).IsNone());
		TestTrue(TEXT("ANIMATED keeps NUKAGE1"), G->IsAnimated(TEXT("NUKAGE1"), true));
		TestFalse(TEXT("ANIMATED drops FWATER1"), G->IsAnimated(TEXT("FWATER1"), true));
	});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoomPatchUmapinfoTest, "DoomUE.Patches.UMAPINFO", DoomTest::Flags)
bool FDoomPatchUmapinfoTest::RunTest(const FString& Parameters)
{
	FDoomWadSetup Setup;
	Setup.PWads = { TestWad(TEXT("umapinfo.wad")) };
	CheckPatches(this, Setup, [this](UDoomWorld* W)
	{
		const FDoomMapInfo* Info = W->MapInfo(TEXT("E1M1"));
		if (!TestNotNull(TEXT("E1M1 has an entry"), Info))
		{
			return;
		}
		TestEqual(TEXT("E1M1 title"), W->LevelTitle(TEXT("E1M1")), FString(TEXT("T1: Test Hangar")));
		TestEqual(TEXT("E1M1 par time"), DoomInfo::ParTime(TEXT("E1M1")), 123);
		TestEqual(TEXT("E1M1 music"), Info->Music, FString(TEXT("D_E1M5")));
		TestEqual(TEXT("E1M1 sky"), Info->Sky, FString(TEXT("SKY2")));
		TestEqual(TEXT("E1M1 next"), Info->Next, FString(TEXT("E1M3")));
		TestEqual(TEXT("E1M3 title"), W->LevelTitle(TEXT("E1M3")), FString(TEXT("Third Test")));
	});
	return true;
}

// ---- game (-savetest, -exittest) -----------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoomSaveLoadTest, "DoomUE.Game.SaveLoad", DoomTest::Flags)
bool FDoomSaveLoadTest::RunTest(const FString& Parameters)
{
	// a door in motion, corpses, awake monsters with targets, a rocket and a homing tracer in flight:
	// save, scramble the world, load, and the state fingerprint must match the saved one
	StartGame(this);
	LoadMap(this, TEXT("E1M1"));
	ADD_LATENT_AUTOMATION_COMMAND(FStep(this, TEXT("settle"), Wait(1.f)));
	ADD_LATENT_AUTOMATION_COMMAND(FStep(this, TEXT("save, scramble, load"), [this]()
	{
		FString Report;
		const bool bPass = DoomTest::Doom()->RunSaveTest(&Report);
		AddInfo(Report);
		TestTrue(TEXT("the loaded state matches the saved one"), bPass);
		return true;
	}));
	EndGame(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoomExitTest, "DoomUE.Game.ExitToNextMap", DoomTest::Flags)
bool FDoomExitTest::RunTest(const FString& Parameters)
{
	// kill two monsters as the player, exit, sit in the intermission, go on: the next map loads in
	// the background; totals and credit start again, the inventory carries over
	struct FState
	{
		int32 Kills = 0, Credit = 0;
		bool bLoadingInBackground = false;
	};
	TSharedRef<FState> S = MakeShared<FState>();
	StartGame(this);
	LoadMap(this, TEXT("E1M1"));
	ADD_LATENT_AUTOMATION_COMMAND(FStep(this, TEXT("kill two monsters and exit"), [this, S]()
	{
		UDoomWorld* W = DoomTest::Doom();
		ADoomPlayer* P = W->GetPlayer();
		int32 Killed = 0;
		for (const TWeakObjectPtr<ADoomMonster>& M : W->GetMonsters())
		{
			if (Killed < 2 && M.IsValid() && !M->IsDead())
			{
				UGameplayStatics::ApplyDamage(M.Get(), 10000.f, P->GetController(), P, nullptr);
				++Killed;
			}
		}
		P->Inv().Ammo[1] = 17;
		S->Kills = W->Flow().Kills;
		S->Credit = P->GetDoomPlayerState()->LevelKills;
		PlayWorld()->GetAuthGameMode<ADoomGameMode>()->ExitLevel(false);
		TestEqual(TEXT("game state kills"), S->Kills, 2);
		TestEqual(TEXT("player state credit"), S->Credit, 2);
		TestEqual(TEXT("in the intermission"), (int32)W->GetState(), (int32)EDoomGameState::Intermission);
		TestEqual(TEXT("next map"), W->Flow().PendingMap, FString(TEXT("E1M2")));
		return true;
	}));
	// Doom's own intermission waits a second before it can be left
	ADD_LATENT_AUTOMATION_COMMAND(FStep(this, TEXT("the intermission counts 35 tics"), []() { return DoomTest::Doom()->Flow().IntermissionTic >= 35; }));
	ADD_LATENT_AUTOMATION_COMMAND(FStep(this, TEXT("leave the intermission"), [this, S]()
	{
		UDoomWorld* W = DoomTest::Doom();
		PlayWorld()->GetAuthGameMode<ADoomGameMode>()->FinishIntermission();
		S->bLoadingInBackground = W->IsLoadingMap();
		TestTrue(TEXT("E1M2 loads in the background"), S->bLoadingInBackground);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FStep(this, TEXT("E1M2 loaded"), []() { return !DoomTest::Doom()->IsLoadingMap(); }));
	ADD_LATENT_AUTOMATION_COMMAND(FStep(this, TEXT("check E1M2"), [this]()
	{
		UDoomWorld* W = DoomTest::Doom();
		ADoomPlayer* P = W->GetPlayer();
		TestEqual(TEXT("map"), W->GetMapName(), FString(TEXT("E1M2")));
		TestEqual(TEXT("playing"), (int32)W->GetState(), (int32)EDoomGameState::Playing);
		TestEqual(TEXT("kills start again"), W->Flow().Kills, 0);
		TestEqual(TEXT("credit starts again"), P->GetDoomPlayerState()->LevelKills, 0);
		TestEqual(TEXT("shells carried over"), P->GetDoomPlayerState()->Inv.Ammo[1], 17);
		return true;
	}));
	EndGame(this);
	return true;
}

// ---- level collision ----------------------------------------------------------------------------

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FDoomLevelCollisionTest, "DoomUE.Game.LevelCollision", DoomTest::Flags)

void FDoomLevelCollisionTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
	OutBeautifiedNames.Add(TEXT("E1M1"));
	OutTestCommands.Add(TEXT("freedoom1.wad E1M1"));
	OutBeautifiedNames.Add(TEXT("MAP29"));
	OutTestCommands.Add(TEXT("freedoom2.wad MAP29"));
}

bool FDoomLevelCollisionTest::RunTest(const FString& Parameters)
{
	// the level's collision has no holes: a trace across every one-sided wall and every closed door
	// hits (sight and bodies stop there), and a trace down through every subsector lands on its
	// sector's floor (nothing falls through)
	FString IWad, MapName;
	Parameters.Split(TEXT(" "), &IWad, &MapName);
	StartGame(this);
	ADD_LATENT_AUTOMATION_COMMAND(FStep(this, TEXT("load ") + IWad, [this, IWad]()
	{
		FDoomWadSetup Setup;
		Setup.IWad = WadPath(IWad);
		TestTrue(IWad + TEXT(" loads"), DoomTest::Doom()->InitWads(&Setup));
		return true;
	}));
	LoadMap(this, MapName);
	ADD_LATENT_AUTOMATION_COMMAND(FStep(this, TEXT("trace walls and floors"), [this, MapName]()
	{
		UDoomWorld* W = DoomTest::Doom();
		const FDoomMap* M = W->GetMap();
		if (!TestNotNull(TEXT("map"), M))
		{
			return true;
		}
		const FCollisionObjectQueryParams Obj(ECC_WorldStatic);
		const FCollisionQueryParams Q(SCENE_QUERY_STAT(DoomCollisionTest), true);
		int32 Walls = 0, Floors = 0;
		TArray<FString> Misses;
		for (int32 i = 0; i < M->Lines.Num(); ++i)
		{
			const FDoomLine& L = M->Lines[i];
			if (L.FrontSector == INDEX_NONE)
			{
				continue;
			}
			const FDoomSector& F = M->Sectors[L.FrontSector];
			if (L.BackSector != INDEX_NONE)
			{
				const FDoomSector& B = M->Sectors[L.BackSector];
				if (FMath::Min(F.Ceiling, B.Ceiling) - FMath::Max(F.Floor, B.Floor) > 0.f)
				{
					continue; // open: nothing to hit
				}
			}
			const FVector2f A = M->V(L.V1), Bv = M->V(L.V2), D = Bv - A;
			const float Len = D.Size();
			if (Len < 2.f || F.Ceiling - F.Floor < 2.f)
			{
				continue;
			}
			const FVector2f Mid = (A + Bv) * 0.5f;
			FVector2f In = FVector2f(D.Y, -D.X) / Len;
			if (M->SectorAt(Mid + In * 4.f) != L.FrontSector)
			{
				In = -In; // the side facing the front sector
			}
			const float Z = (F.Floor + F.Ceiling) * 0.5f;
			const FVector Room = Doom::ToUE(Mid + In * 8.f, Z), Away = Doom::ToUE(Mid - In * 8.f, Z);
			FHitResult Hit;
			++Walls;
			// from the room, and from behind: the collision is double-sided, as the procedural mesh's was
			const bool bFromRoom = W->GetWorld()->LineTraceSingleByObjectType(Hit, Room, Away, Obj, Q);
			const bool bFromBehind = W->GetWorld()->LineTraceSingleByObjectType(Hit, Away, Room, Obj, Q);
			if (!bFromRoom || !bFromBehind)
			{
				Misses.Add(FString::Printf(TEXT("line %d at (%.0f, %.0f) z %.0f: %s"), i, Mid.X, Mid.Y, Z,
					!bFromRoom ? TEXT("no hit from the room") : TEXT("no hit from behind")));
			}
		}
		for (int32 i = 0; i < M->Subsectors.Num(); ++i)
		{
			const FDoomSubsector& Ss = M->Subsectors[i];
			const FDoomSector& S = M->Sectors[Ss.Sector];
			if (Ss.Polygon.Num() < 3 || S.Ceiling - S.Floor < 2.f)
			{
				continue;
			}
			FVector2f C = FVector2f::ZeroVector;
			for (const FVector2f& P : Ss.Polygon)
			{
				C += P;
			}
			C /= (float)Ss.Polygon.Num();
			FHitResult Hit;
			++Floors;
			const float Top = S.Floor + FMath::Min(S.Ceiling - S.Floor, 32.f) * 0.5f;
			const bool bHit = W->GetWorld()->LineTraceSingleByObjectType(Hit, Doom::ToUE(C, Top), Doom::ToUE(C, S.Floor - 16.f), Obj, Q);
			if (!bHit || FMath::Abs(Hit.ImpactPoint.Z / Doom::Scale - S.Floor) > 1.f)
			{
				Misses.Add(FString::Printf(TEXT("subsector %d (sector %d) at (%.0f, %.0f): floor %.0f, hit %s"), i, Ss.Sector, C.X, C.Y, S.Floor,
					bHit ? *FString::Printf(TEXT("z %.1f"), Hit.ImpactPoint.Z / Doom::Scale) : TEXT("nothing")));
			}
		}
		AddInfo(FString::Printf(TEXT("%s: %d walls and %d floors traced, %d misses"), *MapName, Walls, Floors, Misses.Num()));
		for (int32 i = 0; i < FMath::Min(Misses.Num(), 20); ++i)
		{
			AddError(Misses[i]);
		}
		TestTrue(TEXT("traces found walls and floors"), Walls > 100 && Floors > 100);
		return true;
	}));
	EndGame(this);
	return true;
}

// ---- editor (-edittest) --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoomEditMapTest, "DoomUE.Editor.EditImportedMap", DoomTest::Flags)
bool FDoomEditMapTest::RunTest(const FString& Parameters)
{
	// opens /Game/Doom/Maps/L_E1M1 in the editor, raises the start sector with a sector edit, turns an
	// imp into a baron and saves /Game/Doom/Tests/L_E1M1_Edit (it replaces the level open in the editor)
	TestTrue(TEXT("the preview rebuilds, the edits apply and the level saves"), DoomContent::EditTest(TEXT("E1M1")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoomDrawSectorTest, "DoomUE.Editor.DrawSector", DoomTest::Flags)
bool FDoomDrawSectorTest::RunTest(const FString& Parameters)
{
	// Doom > Draw Sectors in /Game/Doom/Maps/L_E1M1: a room in the void and one in the start room, undo
	// and redo, a sector edit on a drawn sector; saves /Game/Doom/Tests/L_E1M1_Draw
	TestTrue(TEXT("the drawn rooms apply, undo and redo work, and a sector edit works on them"), DoomContent::DrawTest(TEXT("E1M1")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoomDataValidationTest, "DoomUE.Editor.DataValidation", DoomTest::Flags)
bool FDoomDataValidationTest::RunTest(const FString& Parameters)
{
	// Tools > Validate Data: the built-in tables and the saved game data, input and AI assets pass;
	// broken copies of each fail with the expected errors
	TestTrue(TEXT("the Doom assets validate, and broken copies are caught"), DoomContent::ValidateTest());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoomWadTilesTest, "DoomUE.Editor.WadTiles", DoomTest::Flags)
bool FDoomWadTilesTest::RunTest(const FString& Parameters)
{
	// a map played straight from the WAD (no imported level) uses its baked tile set (-baketiles),
	// which is how packaged builds get distance fields for it
	if (!TestTrue(TEXT("E1M2's tile set bakes"), DoomContent::BakeWadTiles(TEXT("E1M2"))))
	{
		return false;
	}
	StartGame(this);
	LoadMap(this, TEXT("E1M2"), true);
	ADD_LATENT_AUTOMATION_COMMAND(FStep(this, TEXT("check the tiles"), [this]()
	{
		const ADoomLevel* Level = DoomTest::Doom()->GetLevel();
		if (TestNotNull(TEXT("level"), Level))
		{
			TestTrue(TEXT("the static chunk is drawn by the saved tile set"), Level->UsesSavedTiles());
			TestTrue(TEXT("tiles"), Level->NumBakedTiles() > 0);
			AddInfo(FString::Printf(TEXT("E1M2: %d saved tiles"), Level->NumBakedTiles()));
		}
		return true;
	}));
	// the new meshes' distance fields build in the background: finish them, or they slow the next tests
	ADD_LATENT_AUTOMATION_COMMAND(FStep(this, TEXT("distance fields"), []()
	{
		UAutomationBlueprintFunctionLibrary::FinishLoadingBeforeScreenshot();
		return true;
	}, 600.f));
	EndGame(this);
	return true;
}

// ---- screenshots (-autotest) ---------------------------------------------------------------------

namespace DoomTest
{
	/** Rendered frames the modern renderer gets before its screenshot: 600 frames is 10 s at 60 fps,
	 *  well past the 6 s the test used to wait on the owner's machine. */
	constexpr uint64 ModernSettleFrames = 600;

	/** E1M1's start in one renderer, compared against the approved image (needs a real RHI). */
	/** PixelRows: the classic renderer's Options > Pixels setting for the capture (0: full). */
	/** bDoom98: the '98 renderer (640x480 by itself: Options > Pixels stays FULL). */
	void Screenshot(FAutomationTestBase* Test, const FString& Name, bool bModern, int32 PixelRows = 0, bool bDoom98 = false)
	{
		if (!FApp::CanEverRender())
		{
			Test->AddWarning(TEXT("Skipped: screenshots need rendering (this run uses -NullRHI)"));
			return;
		}
		StartGame(Test);
		// Doom's clock stops before the map loads, and exactly 35 tics run: monsters, animations and
		// lights are in the same state every run, while the engine keeps rendering
		// the view settings the capture needs (the saved config may hold others): Pixels as asked,
		// modern at HIGH with no upscale
		struct FViewSettings { int32 PixelRows = 0, Quality = 2, ScreenPercent = 100; };
		TSharedRef<FViewSettings> Saved = MakeShared<FViewSettings>();
		ADD_LATENT_AUTOMATION_COMMAND(FStep(Test, TEXT("stop the clock"), [Saved, PixelRows]()
		{
			UDoomSettings* S = GetMutableDefault<UDoomSettings>();
			*Saved = { S->ClassicPixelRows, S->ModernQuality, S->ModernScreenPercent };
			S->ClassicPixelRows = PixelRows;
			S->ModernQuality = 2;
			S->ModernScreenPercent = 100;
			PlayWorld()->GetAuthGameMode<ADoomGameMode>()->bClockStopped = true;
			return true;
		}));
		LoadMap(Test, TEXT("E1M1"), bModern);
		if (bDoom98)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FStep(Test, TEXT("'98"), [Test]()
			{
				DoomTest::Doom()->SetDoom98(true);
				Test->TestTrue(TEXT("'98 is on"), DoomTest::Doom()->IsDoom98());
				Test->TestFalse(TEXT("'98 has smooth colours"), DoomTest::Doom()->IsPaletteExact());
				Test->TestEqual(TEXT("'98 draws the window's own pixels (480 rows only when kept retro)"), DoomTest::Doom()->ClassicPixelRows(),
					DoomTest::Doom()->IsDoom98Retro() ? 480 : 0);
				Test->TestEqual(TEXT("tech walls are built panels"), Doom98::SurfaceRoleOf(TEXT("STARTAN3"), false), 1);
				Test->TestEqual(TEXT("switches are built switches"), Doom98::SurfaceRoleOf(TEXT("SW1BRN1"), false), 11);
				Test->TestTrue(TEXT("a waiting switch is green, a thrown one red"), Doom98::SurfaceTintOf(TEXT("SW1BRN1"), false).G > 0.5f && Doom98::SurfaceTintOf(TEXT("SW2BRN1"), false).R > 0.5f);
				Test->TestEqual(TEXT("the sky stays the WAD's"), Doom98::SurfaceRoleOf(TEXT("F_SKY1"), true), 0);
				Test->TestEqual(TEXT("a name no table knows is a tech wall"), Doom98::SurfaceRoleOf(TEXT("MYPWADTX"), false), 1);
				Test->TestEqual(TEXT("light textures are light panels"), Doom98::SurfaceRoleOf(TEXT("LITE3"), false), 10);
				Test->TestEqual(TEXT("computers are consoles"), Doom98::SurfaceRoleOf(TEXT("COMPTALL"), false), 9);
				Test->TestEqual(TEXT("key-coloured door frames are strips of the key's light"), Doom98::SurfaceRoleOf(TEXT("DOORBLU"), false), 12);
				Test->TestTrue(TEXT("the blue key's frame is blue"), Doom98::SurfaceTintOf(TEXT("DOORBLU"), false).B > 0.5f);
				Test->TestEqual(TEXT("plain floors are plates"), Doom98::SurfaceRoleOf(TEXT("FLOOR4_8"), true), 5);
				Test->TestEqual(TEXT("nukage is a liquid"), Doom98::SurfaceRoleOf(TEXT("NUKAGE1"), true), 8);
				// the detailing pass: E1M1 gets every kind of piece, in a mesh that doesn't collide
				const ADoomLevel* Level = DoomTest::Doom()->GetLevel();
				if (Test->TestNotNull(TEXT("level"), Level))
				{
					int32 Base = 0, Cornices = 0, Pilasters = 0, Frames = 0, Nosings = 0;
					const int32 Pieces = Level->NumDetail98(Base, Cornices, Pilasters, Frames, Nosings);
					Test->AddInfo(FString::Printf(TEXT("'98 detail: %d pieces (%d baseboards, %d cornices, %d pilasters, %d door frames, %d step nosings)"),
						Pieces, Base, Cornices, Pilasters, Frames, Nosings));
					Test->TestTrue(TEXT("the detail is shown"), Level->IsDetail98Shown());
					Test->TestTrue(TEXT("baseboards"), Base > 0);
					Test->TestTrue(TEXT("cornices"), Cornices > 0);
					Test->TestTrue(TEXT("pilasters"), Pilasters > 0);
					Test->TestTrue(TEXT("door frames"), Frames > 0);
					Test->TestTrue(TEXT("step nosings"), Nosings > 0);
					int32 Holos = 0, Signs = 0, Railings = 0;
					Level->NumDetail98Extra(Holos, Signs, Railings);
					Test->AddInfo(FString::Printf(TEXT("'98 detail: %d holographic panels, %d signs, %d railings"), Holos, Signs, Railings));
					Test->TestTrue(TEXT("holographic panels at the computer walls"), Holos > 0);
					Test->TestTrue(TEXT("railings along drops"), Railings > 0);
					// the light sheet: baked, with fixtures, and lit where the player starts
					Test->TestTrue(TEXT("the light sheet is baked"), Level->HasLight98());
					const Doom98::FLightStats& Lights = Level->GetLight98Stats();
					Test->AddInfo(FString::Printf(TEXT("'98 light: %d x %d texels, %d lights (%d things, %d on walls, %d on flats)"),
						Level->GetLight98().Width, Level->GetLight98().Height, Lights.Total(), Lights.ThingLights, Lights.WallLights, Lights.FlatLights));
					Test->TestTrue(TEXT("fixtures give light"), Lights.Total() > 0);
					float Brightest = 0.f, Coloured = 0.f;
					for (const FLinearColor& Texel : Level->GetLight98().Pixels)
					{
						Brightest = FMath::Max(Brightest, Texel.A);
						Coloured = FMath::Max(Coloured, FMath::Max3(Texel.R, Texel.G, Texel.B) - FMath::Min3(Texel.R, Texel.G, Texel.B));
					}
					Test->TestTrue(TEXT("the sheet has base light"), Brightest > 0.5f);
					Test->TestTrue(TEXT("the sheet has coloured light"), Coloured > 0.1f);
				}
				return true;
			}));
			ADD_LATENT_AUTOMATION_COMMAND(FStep(Test, TEXT("'98 view model"), [Test]()
			{
				// the pistol is a model in the view, and the HUD leaves its psprite out
				const ADoomPlayer* Player = DoomTest::Doom()->GetPlayer();
				const UDoom98ViewModel* Model = Player ? Player->GetViewModel98() : nullptr;
				if (!Model || !Model->IsShown())
				{
					return false; // shown from the player's next frame
				}
				// the zombiemen are skeletal models, each shown from its own next frame
				int32 Zombiemen = 0, WithModel = 0;
				for (TActorIterator<ADoomMonster> It(PlayWorld()); It; ++It)
				{
					if (It->GetDef() && It->GetDef()->Name == TEXT("Zombieman"))
					{
						++Zombiemen;
						const UDoom98MonsterModel* Body = It->FindComponentByClass<UDoom98MonsterModel>();
						if (Body && !Body->IsShown())
						{
							return false;
						}
						if (Body && Body->NumActions() == 5 && !Body->GetPlaying().IsNone() && Body->GetSkeletalMeshAsset())
						{
							++WithModel;
						}
					}
				}
				Test->AddInfo(FString::Printf(TEXT("'98 monster models: %d of %d zombiemen"), WithModel, Zombiemen));
				Test->TestTrue(TEXT("E1M1 has zombiemen"), Zombiemen > 0);
				Test->TestEqual(TEXT("every zombieman is a model with its five animations, playing one"), WithModel, Zombiemen);
				Test->TestTrue(TEXT("imps have a model"), UDoom98MonsterModel::HasModel(TEXT("Imp")));
				Test->TestEqual(TEXT("a spectre is the demon's model"), UDoom98MonsterModel::ModelFor(TEXT("Spectre")), FString(TEXT("Demon")));
				Test->TestFalse(TEXT("Commander Keen stays a sprite"), UDoom98MonsterModel::HasModel(TEXT("CommanderKeen")));
				// every monster of the map that has a model listed shows it
				int32 Listed = 0, Modelled = 0;
				for (TActorIterator<ADoomMonster> It(PlayWorld()); It; ++It)
				{
					if (It->GetDef() && UDoom98MonsterModel::HasModel(It->GetDef()->Name))
					{
						++Listed;
						const UDoom98MonsterModel* Body = It->FindComponentByClass<UDoom98MonsterModel>();
						Modelled += Body && Body->NumActions() == 5 && Body->GetSkeletalMeshAsset() ? 1 : 0;
					}
				}
				Test->AddInfo(FString::Printf(TEXT("'98 monster models: %d of %d monsters with a model listed"), Modelled, Listed));
				Test->TestEqual(TEXT("every listed monster has its mesh and five animations"), Modelled, Listed);
				{
					// pickups, barrels and lamps with a model listed show it, not their sprites
					int32 ListedThings = 0, ModelledThings = 0, Turning = 0;
					for (TActorIterator<ADoomThing> It(PlayWorld()); It; ++It)
					{
						if (It->GetDef() && !It->IsEffect() && !It->IsDead() && UDoom98ThingModel::HasModel(It->GetDef()->Name))
						{
							++ListedThings;
							const UDoom98ThingModel* Prop = It->FindComponentByClass<UDoom98ThingModel>();
							ModelledThings += Prop && Prop->IsModelShown() && Prop->GetSkeletalMeshAsset() ? 1 : 0;
							Turning += Prop && Prop->Turns() ? 1 : 0;
						}
					}
					Test->AddInfo(FString::Printf(TEXT("'98 thing models: %d of %d things with a model listed, %d of them pickups that turn"), ModelledThings, ListedThings, Turning));
					Test->TestTrue(TEXT("E1M1 has things with models"), ListedThings > 10);
					Test->TestEqual(TEXT("every listed thing shows its model"), ModelledThings, ListedThings);
					Test->TestTrue(TEXT("pickups turn, barrels don't"), Turning > 0 && Turning < ListedThings);
					Test->TestTrue(TEXT("a barrel has a model"), UDoom98ThingModel::HasModel(TEXT("Barrel")));
					Test->TestTrue(TEXT("a hanging body has a model"), UDoom98ThingModel::HasModel(TEXT("HangingVictim")));
					Test->TestFalse(TEXT("a monster is not a thing model"), UDoom98ThingModel::HasModel(TEXT("Imp")));
					// what flies has a model too
					int32 Shots = 0;
					for (const TCHAR* Shot : { TEXT("ImpBall"), TEXT("CacoBall"), TEXT("BaronBall"), TEXT("Rocket"), TEXT("Plasma"), TEXT("BFGBall"), TEXT("ArachPlasma"), TEXT("FatShot"), TEXT("Tracer") })
					{
						Shots += UDoom98ShotModel::HasModel(Shot) ? 1 : 0;
					}
					Test->TestEqual(TEXT("all nine projectiles have a model"), Shots, 9);
					// every map of the IWAD is an Unreal level with its baked tiles beside it
					TArray<FString> Levels, TileFolders;
					const FString MapsDir = FPaths::ProjectContentDir() / TEXT("Doom/Maps");
					IFileManager::Get().FindFiles(Levels, *(MapsDir / TEXT("L_*.umap")), true, false);
					IFileManager::Get().FindFiles(TileFolders, *(MapsDir / TEXT("*_Tiles")), false, true);
					Test->AddInfo(FString::Printf(TEXT("imported levels: %d, with tiles: %d"), Levels.Num(), TileFolders.Num()));
					Test->TestTrue(TEXT("Freedoom 1's 36 maps are levels"), Levels.Num() >= 36);
					Test->TestTrue(TEXT("each with its tiles"), TileFolders.Num() >= 36);
				}
				{
					// the corner face is a live head: its rig is there, and Doom's face lumps pose it
					const ADoom98FaceRig* Rig = ADoom98FaceRig::Get(*DoomTest::Doom());
					Test->TestNotNull(TEXT("the live face's rig"), Rig);
					Test->TestTrue(TEXT("its nine bones"), Rig && Rig->NumBones() >= 9);
					Test->TestTrue(TEXT("a healthy marine has no blood on him"), Rig && Rig->GetBlood() < 0.01f);
					const auto Pose = [](const TCHAR* Lump) { return ADoom98FaceRig::PoseFor(Lump); };
					Test->TestTrue(TEXT("ouch drops the jaw and lifts the brows"), Pose(TEXT("STFOUCH0")).Jaw > 0.9f && Pose(TEXT("STFOUCH0")).Brow > 0.9f);
					Test->TestTrue(TEXT("turned right and turned left are opposite"), Pose(TEXT("STFTR00")).HeadYaw > 0.f && Pose(TEXT("STFTL00")).HeadYaw == -Pose(TEXT("STFTR00")).HeadYaw);
					Test->TestTrue(TEXT("Doom's three looks: right, ahead, left"),
						Pose(TEXT("STFST00")).EyeYaw > 0.f && Pose(TEXT("STFST01")).EyeYaw == 0.f && Pose(TEXT("STFST02")).EyeYaw < 0.f);
					Test->TestTrue(TEXT("the dead face's eyes are shut"), Pose(TEXT("STFDEAD0")).Lids == 1.f);
					Test->TestTrue(TEXT("a worse bracket hangs the head lower"), Pose(TEXT("STFST41")).HeadPitch > Pose(TEXT("STFST01")).HeadPitch);
					Test->TestTrue(TEXT("a corpse lies a while before it burns away"), UDoom98MonsterModel::CorpseLieSeconds > 1.f && UDoom98MonsterModel::CorpseBurnSeconds > 0.5f);
				}
				{
					Test->AddInfo(FString::Printf(TEXT("'98 view model: %s, %s"), *Model->BuiltFor(), Model->IsRigged() ? TEXT("rigged") : TEXT("built in code")));
					Test->TestEqual(TEXT("the pistol's model"), Model->BuiltFor(), FString(TEXT("PISG")));
					Test->TestTrue(TEXT("the pistol is a rigged model"), Model->IsRigged());
					// every weapon has its model in the hand
					int32 Weapons = 0;
					for (const TCHAR* Sprite : { TEXT("PUNG"), TEXT("PISG"), TEXT("SHTG"), TEXT("SHT2"), TEXT("CHGG"), TEXT("MISG"), TEXT("PLSG"), TEXT("BFGG"), TEXT("SAWG") })
					{
						Weapons += UDoom98ViewModel::HasModel(Sprite) ? 1 : 0;
					}
					Test->TestEqual(TEXT("all nine weapons have a view model"), Weapons, 9);
					Test->TestEqual(TEXT("the chaingun's model"), UDoom98ViewModel::ModelFor(TEXT("CHGG")), FString(TEXT("ViewChaingun")));
					Test->TestEqual(TEXT("it plays Idle"), Model->GetPlaying(), FName(TEXT("Idle")));
					Test->TestTrue(TEXT("shotguns have a model"), UDoom98ViewModel::HasModel(TEXT("SHTG")));
					Test->TestFalse(TEXT("a sprite that is no weapon has no model"), UDoom98ViewModel::HasModel(TEXT("TROO")));
					Test->TestFalse(TEXT("no flash at rest"), Model->IsFlashShown());
					// the front end: the art is there, every face of the status bar has its picture
					Test->TestNotNull(TEXT("the portraits' atlas"), DoomAssets::Doom98Faces());
					Test->TestNotNull(TEXT("the menu's marine"), DoomAssets::Doom98Hero());
					Test->TestTrue(TEXT("the '98 front end is on"), Doom98::FrontEndOn(DoomTest::Doom()));
					Test->TestEqual(TEXT("healthy, looking ahead"), Doom98::FaceCell(TEXT("STFST01")), 0);
					Test->TestEqual(TEXT("healthy, looking right"), Doom98::FaceCell(TEXT("STFST00")), 1);
					Test->TestEqual(TEXT("hurt, turned left"), Doom98::FaceCell(TEXT("STFTL20")), 2 * 8 + 4);
					Test->TestEqual(TEXT("nearly dead, ouch"), Doom98::FaceCell(TEXT("STFOUCH4")), 4 * 8 + 5);
					Test->TestEqual(TEXT("grin"), Doom98::FaceCell(TEXT("STFEVL1")), 1 * 8 + 6);
					Test->TestEqual(TEXT("rampage"), Doom98::FaceCell(TEXT("STFKILL3")), 3 * 8 + 7);
					Test->TestEqual(TEXT("god"), Doom98::FaceCell(TEXT("STFGOD0")), 40);
					Test->TestEqual(TEXT("dead"), Doom98::FaceCell(TEXT("STFDEAD0")), 41);
					Test->TestNotNull(TEXT("the menu's backdrop"), Doom98::Backdrop(*DoomTest::Doom()));
				}
				return true;
			}));
			PixelRows = 0; // '98 draws the window's own pixels since M8 (480 rows only when kept retro)
		}
		if (bModern)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FStep(Test, TEXT("Nanite tiles"), [Test]()
			{
				// the modern renderer draws the static chunk with the baked tiles, built with Nanite
				const ADoomLevel* Level = DoomTest::Doom()->GetLevel();
				if (Test->TestNotNull(TEXT("level"), Level))
				{
					const bool bNanite = DoesPlatformSupportNanite(GMaxRHIShaderPlatform);
					Test->AddInfo(FString::Printf(TEXT("%d tiles, %d with Nanite data; Nanite %s on %s"), Level->NumBakedTiles(), Level->NumNaniteTiles(),
						bNanite ? TEXT("runs") : TEXT("does not run (the fallback meshes draw)"), *LexToString(GMaxRHIShaderPlatform)));
					Test->TestTrue(TEXT("the static chunk is drawn by tiles"), Level->NumBakedTiles() > 0);
					Test->TestEqual(TEXT("every tile has Nanite data"), Level->NumNaniteTiles(), Level->NumBakedTiles());
				}
				return true;
			}));
		}
		ADD_LATENT_AUTOMATION_COMMAND(FStep(Test, TEXT("anti-aliasing"), [Test, bModern]()
		{
			// classic shows the palette pixels exactly: no temporal anti-aliasing blending frames
			const IConsoleVariable* AA = IConsoleManager::Get().FindConsoleVariable(TEXT("r.AntiAliasingMethod"));
			if (Test->TestNotNull(TEXT("r.AntiAliasingMethod"), AA))
			{
				if (bModern)
				{
					Test->TestNotEqual(TEXT("modern keeps the project's anti-aliasing"), AA->GetInt(), 0);
				}
				else
				{
					// classic's pixels stay sharp; '98 at the window's own resolution runs FXAA (method 1)
					const bool bSmooth = DoomTest::Doom()->IsDoom98() && !DoomTest::Doom()->IsDoom98Retro();
					Test->TestEqual(TEXT("classic has no anti-aliasing, '98 has FXAA"), AA->GetInt(), bSmooth ? 1 : 0);
				}
			}
			return true;
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FStep(Test, TEXT("pixels"), [Test, PixelRows]()
		{
			// the player controller sets the screen percentage each frame: give it one
			if (PixelRows <= 0)
			{
				return true;
			}
			FVector2D Size = FVector2D::ZeroVector;
			PlayWorld()->GetGameViewport()->GetViewportSize(Size);
			const float Want = 100.f * PixelRows / FMath::Max(1.f, (float)Size.Y);
			const float Now = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"))->GetFloat();
			if (!FMath::IsNearlyEqual(Now, Want, 0.01f))
			{
				return false;
			}
			Test->AddInfo(FString::Printf(TEXT("%d rows of %.0f: screen percentage %.2f"), PixelRows, Size.Y, Now));
			Test->TestEqual(TEXT("nearest-neighbour upscaling"), IConsoleManager::Get().FindConsoleVariable(TEXT("r.Upscale.Quality"))->GetInt(), 0);
			return true;
		}, 10.f));
		ADD_LATENT_AUTOMATION_COMMAND(FStep(Test, TEXT("run 35 tics"), []()
		{
			for (int32 i = 0; i < 35; ++i)
			{
				DoomTest::Doom()->RunTic();
			}
			return true;
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FStep(Test, TEXT("shaders and distance fields"), []()
		{
			UAutomationBlueprintFunctionLibrary::FinishLoadingBeforeScreenshot();
			return true;
		}, 600.f));
		// Lumen gathers its lighting over frames: the same number of frames on every GPU, so a slow card
		// captures as settled a picture as a fast one (the classic renderer only needs a frame or two)
		ADD_LATENT_AUTOMATION_COMMAND(FStep(Test, TEXT("lighting settles"), bModern ? Frames(Test, ModernSettleFrames) : Wait(1.f), 600.f));
		TSharedRef<bool> bCompared = MakeShared<bool>(false);
		TSharedRef<FDelegateHandle> Handle = MakeShared<FDelegateHandle>();
		ADD_LATENT_AUTOMATION_COMMAND(FStep(Test, TEXT("take ") + Name, [Test, Name, bCompared, Handle]()
		{
			*Handle = FAutomationTestFramework::Get().OnScreenshotTakenAndCompared.AddLambda([bCompared]() { *bCompared = true; });
			FAutomationScreenshotOptions Options = UAutomationBlueprintFunctionLibrary::GetDefaultScreenshotOptionsForGameplay(EComparisonTolerance::Low, 0.f);
			Options.bDisableTonemapping = false; // the renderers set their own tone curve
			Test->TestTrue(TEXT("screenshot requested"), UAutomationBlueprintFunctionLibrary::TakeAutomationScreenshotInternal(PlayWorld(), Name, TEXT("E1M1 start"), Options));
			return true;
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FStep(Test, TEXT("compare ") + Name, [bCompared, Handle]()
		{
			if (*bCompared)
			{
				FAutomationTestFramework::Get().OnScreenshotTakenAndCompared.Remove(*Handle);
			}
			return *bCompared;
		}, 120.f));
		ADD_LATENT_AUTOMATION_COMMAND(FStep(Test, TEXT("the view settings back"), [Saved]()
		{
			UDoomSettings* S = GetMutableDefault<UDoomSettings>();
			S->ClassicPixelRows = Saved->PixelRows;
			S->ModernQuality = Saved->Quality;
			S->ModernScreenPercent = Saved->ScreenPercent;
			return true;
		}));
		EndGame(Test);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoomScreenshotClassicTest, "DoomUE.Render.E1M1Classic", DoomTest::Flags)
bool FDoomScreenshotClassicTest::RunTest(const FString& Parameters)
{
	Screenshot(this, TEXT("DoomUE_E1M1_Classic"), false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoomScreenshotModernTest, "DoomUE.Render.E1M1Modern", DoomTest::Flags)
bool FDoomScreenshotModernTest::RunTest(const FString& Parameters)
{
	Screenshot(this, TEXT("DoomUE_E1M1_Modern"), true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoomScreenshotDoom98Test, "DoomUE.Render.E1M1Doom98", DoomTest::Flags)
bool FDoomScreenshotDoom98Test::RunTest(const FString& Parameters)
{
	// the '98 renderer: bilinear textures, smooth colours, 640x480, a 16-bit dithered picture
	Screenshot(this, TEXT("DoomUE_E1M1_Doom98"), false, 0, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoomScreenshotClassic200Test, "DoomUE.Render.E1M1Classic200", DoomTest::Flags)
bool FDoomScreenshotClassic200Test::RunTest(const FString& Parameters)
{
	// Options > Pixels 320X200: 200 rows scaled up with nearest-neighbour filtering
	Screenshot(this, TEXT("DoomUE_E1M1_Classic200"), false, 200);
	return true;
}

namespace
{
	/** The cvars Options > Quality and Upscale set, as they are now. */
	struct FQualityCVars
	{
		TArray<int32> Groups;
		float ScreenPercentage = 0.f;
		int32 UpscaleQuality = 0;

		static FQualityCVars Now()
		{
			FQualityCVars C;
			for (const TCHAR* Name : { TEXT("sg.ShadowQuality"), TEXT("sg.GlobalIlluminationQuality"), TEXT("sg.ReflectionQuality"), TEXT("sg.EffectsQuality"), TEXT("sg.PostProcessQuality") })
			{
				const IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name);
				C.Groups.Add(V ? V->GetInt() : -1);
			}
			C.ScreenPercentage = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"))->GetFloat();
			C.UpscaleQuality = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Upscale.Quality"))->GetInt();
			return C;
		}

		bool AllGroupsAt(int32 Level) const
		{
			return !Groups.ContainsByPredicate([Level](int32 G) { return G != Level; });
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoomModernQualityTest, "DoomUE.Render.ModernQuality", DoomTest::Flags)
bool FDoomModernQualityTest::RunTest(const FString& Parameters)
{
	// Options > Quality sets the scalability groups and Upscale the screen percentage (TSR keeps its
	// filter); classic, and the end of the game, put the engine's values back
	StartGame(this);
	struct FSaved { int32 PixelRows = 0, Quality = 2, ScreenPercent = 100; FQualityCVars CVars; };
	TSharedRef<FSaved> Saved = MakeShared<FSaved>();
	ADD_LATENT_AUTOMATION_COMMAND(FStep(this, TEXT("LOW at 50%"), [Saved]()
	{
		UDoomSettings* S = GetMutableDefault<UDoomSettings>();
		Saved->PixelRows = S->ClassicPixelRows;
		Saved->Quality = S->ModernQuality;
		Saved->ScreenPercent = S->ModernScreenPercent;
		Saved->CVars = FQualityCVars::Now();
		S->ClassicPixelRows = 0;
		S->ModernQuality = 0;
		S->ModernScreenPercent = 50;
		return true;
	}));
	LoadMap(this, TEXT("E1M1"), true);
	ADD_LATENT_AUTOMATION_COMMAND(FStep(this, TEXT("LOW is set"), [this, Saved]()
	{
		// the player controller applies them on its next tick
		const FQualityCVars C = FQualityCVars::Now();
		if (!C.AllGroupsAt(1) || !FMath::IsNearlyEqual(C.ScreenPercentage, 50.f))
		{
			return false;
		}
		TestNotEqual(TEXT("the upscale is TSR's, not nearest-neighbour"), C.UpscaleQuality, 0);
		GetMutableDefault<UDoomSettings>()->ModernQuality = 1;
		return true;
	}, 10.f));
	ADD_LATENT_AUTOMATION_COMMAND(FStep(this, TEXT("MEDIUM is set"), [this]()
	{
		if (!FQualityCVars::Now().AllGroupsAt(2))
		{
			return false;
		}
		GetMutableDefault<UDoomSettings>()->ModernQuality = 2;
		return true;
	}, 10.f));
	ADD_LATENT_AUTOMATION_COMMAND(FStep(this, TEXT("HIGH leaves the engine's levels"), [this, Saved]()
	{
		if (FQualityCVars::Now().Groups != Saved->CVars.Groups)
		{
			return false;
		}
		GetMutableDefault<UDoomSettings>()->ModernQuality = 0;
		return true;
	}, 10.f));
	ADD_LATENT_AUTOMATION_COMMAND(FStep(this, TEXT("LOW again, then classic"), []()
	{
		if (!FQualityCVars::Now().AllGroupsAt(1))
		{
			return false;
		}
		DoomTest::Doom()->SetModern(false);
		return true;
	}, 10.f));
	ADD_LATENT_AUTOMATION_COMMAND(FStep(this, TEXT("classic puts the engine's values back"), [this, Saved]()
	{
		const FQualityCVars C = FQualityCVars::Now();
		if (C.Groups != Saved->CVars.Groups || !FMath::IsNearlyEqual(C.ScreenPercentage, Saved->CVars.ScreenPercentage))
		{
			return false;
		}
		TestEqual(TEXT("the upscale filter"), C.UpscaleQuality, Saved->CVars.UpscaleQuality);
		DoomTest::Doom()->SetModern(true);
		return true;
	}, 10.f));
	ADD_LATENT_AUTOMATION_COMMAND(FStep(this, TEXT("modern sets them again"), []()
	{
		return FQualityCVars::Now().AllGroupsAt(1);
	}, 10.f));
	EndGame(this);
	ADD_LATENT_AUTOMATION_COMMAND(FStep(this, TEXT("the end of the game puts them back"), [this, Saved]()
	{
		if (PlayWorld())
		{
			return false; // PIE ends over a few frames; the worlds restore the cvars as they go
		}
		const FQualityCVars C = FQualityCVars::Now();
		TestTrue(TEXT("the scalability groups"), C.Groups == Saved->CVars.Groups);
		TestEqual(TEXT("the screen percentage"), C.ScreenPercentage, Saved->CVars.ScreenPercentage);
		UDoomSettings* S = GetMutableDefault<UDoomSettings>();
		S->ClassicPixelRows = Saved->PixelRows;
		S->ModernQuality = Saved->Quality;
		S->ModernScreenPercent = Saved->ScreenPercent;
		return true;
	}));
	return true;
}

#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoom98LitMenuTest, "DoomUE.Game.Doom98LitMenu", DoomTest::Flags)
bool FDoom98LitMenuTest::RunTest(const FString& Parameters)
{
	// The Options page's renderer row reaches '98 LIT (the modern renderer with '98's whole look) and comes back
	// round to CLASSIC, through the menu's own code, with the map rebuilt each time
	StartGame(this);
	LoadMap(this, TEXT("E1M1"), false);
	ADD_LATENT_AUTOMATION_COMMAND(FStep(this, TEXT("the renderer row to '98 LIT"), [this]()
	{
		UDoomWorld* W = DoomTest::Doom();
		if (!UDoomWorld::CanUseModern())
		{
			AddInfo(TEXT("no modern renderer here: '98 LIT is not offered"));
			return true;
		}
		W->Menu.Open(*W, EMenuPage::Options);
		// the row after Sound (named by its neighbour: the editor module's unity build has another name
		// spelled like this row's, and Tools/check_unity_names.py would flag it)
		W->Menu.SetItem(EOptionsRow::Sound + 1);
		for (int32 i = 0; i < 4 && !W->IsLook98Lit(); ++i)
		{
			W->Menu.Right(*W);
		}
		TestTrue(TEXT("'98 LIT is chosen"), W->IsLook98Lit());
		TestTrue(TEXT("it is the modern renderer"), W->IsModern());
		TestFalse(TEXT("and not the classic pipeline's '98"), W->IsDoom98());
		TestTrue(TEXT("with '98's look"), W->IsLook98());
		TestNotNull(TEXT("the map is still loaded"), W->GetMap());
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FStep(this, TEXT("'98 LIT has the detail, the models and the front end"), [this]()
	{
		UDoomWorld* W = DoomTest::Doom();
		if (!W->IsLook98Lit())
		{
			return true;
		}
		const ADoomLevel* Level = W->GetLevel();
		if (!Level || !Level->IsDetail98Shown())
		{
			return false;
		}
		int32 Zombiemen = 0, Shown = 0;
		for (TActorIterator<ADoomMonster> It(PlayWorld()); It; ++It)
		{
			if (It->GetDef() && It->GetDef()->Name == TEXT("Zombieman"))
			{
				++Zombiemen;
				const UDoom98MonsterModel* Body = It->FindComponentByClass<UDoom98MonsterModel>();
				Shown += Body && Body->IsShown() ? 1 : 0;
			}
		}
		if (Shown < Zombiemen)
		{
			return false; // each shows from its own next frame
		}
		AddInfo(FString::Printf(TEXT("'98 LIT: detail shown, %d of %d zombiemen as models"), Shown, Zombiemen));
		TestTrue(TEXT("zombiemen"), Zombiemen > 0);
		TestTrue(TEXT("the '98 front end is on"), Doom98::FrontEndOn(W));
		return true;
	}, 20.f));
	ADD_LATENT_AUTOMATION_COMMAND(FStep(this, TEXT("round to CLASSIC"), [this]()
	{
		UDoomWorld* W = DoomTest::Doom();
		for (int32 i = 0; i < 4 && (W->IsModern() || W->IsDoom98()); ++i)
		{
			W->Menu.Right(*W);
		}
		TestFalse(TEXT("classic again: not modern"), W->IsModern());
		TestFalse(TEXT("classic again: no '98 look"), W->IsLook98());
		TestFalse(TEXT("the setting is off again"), GetDefault<UDoomSettings>()->bDoom98LitLook);
		return true;
	}));
	EndGame(this);
	return true;
}
