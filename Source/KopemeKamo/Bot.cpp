// Samocinny test: -KopBot=host nebo -KopBot=client. V bezne hre nedela nic.
#include "Fac.h"
#include "Components/BoxComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Engine/NetDriver.h"

static FString BotRole;
static bool bRoleRead = false;

static FString OutDir() { return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Bot")); }
static void Say(const FString& S)
{
	FFileHelper::SaveStringToFile(S + LINE_TERMINATOR, *(OutDir() / BotRole + TEXT(".txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
}
static uint64 Frame0 = 0; // speed of the picture, for the test
static double Time0 = 0;
static void Shot(const TCHAR* N) { FScreenshotRequest::RequestScreenshot(OutDir() / (BotRole + TEXT("_") + N + TEXT(".png")), true, false); }

// Projde vsechny mechaniky nove hory: -KopBot=mech. Prachy a vrstvy si obcas prida, at to netrva hodiny.
void AKopPC::MechTick(float Dt)
{
	static int32 S = 0, Tries = 0, Pass = 0, Bad = 0, SeamIx = 0;
	static float Wait = 3, Clock = 0;
	static int64 Mark = 0, Mark2 = 0;
	static FMountainRun Kept;
	Clock += Dt;
	auto Check = [&](bool bOk, const FString& N) { ++(bOk ? Pass : Bad); Say((bOk ? TEXT("PASS ") : TEXT("FAIL ")) + N); };
	auto Quit = [&] { Say(FString::Printf(TEXT("SUMMARY pass=%d fail=%d"),Pass,Bad)); S = 1000; UKismetSystemLibrary::QuitGame(this,this,EQuitPreference::Quit,false); };
	if (S >= 1000) return;
	if (Clock > 200) { Check(false,FString::Printf(TEXT("timeout in step %d"),S)); Quit(); return; }
	if ((Wait -= Dt) > 0) return;
	Wait = .25f;
	static const bool bOnlyBelts = FParse::Param(FCommandLine::Get(),TEXT("KopBelts"));
	const bool bDisk = !FParse::Param(FCommandLine::Get(),TEXT("KopNoSave"));
	UKopGameInstance* GI = GetGameInstance<UKopGameInstance>();
	if (MenuKind == 3)
	{
		if (S == 0) { Shot(TEXT("00_menu")); S = 1; Wait = 1; return; }
		if (S != 1 && S != 90) return;
		GI->bLan = !FParse::Param(FCommandLine::Get(),TEXT("KopSteam"));
		if (S == 90) Check(UKopGameInstance::HasSave(),TEXT("save file exists"));
		GI->Host(S == 90);
		S = S == 90 ? 91 : 2;
		Wait = 2;
		return;
	}
	AKopState* Match = AKopState::Get(this);
	AMountainSide* G = Match ? Match->East : nullptr;
	AKopChar* C = Ch();
	if (!C || !G || C->ColorIx < 0) return;
	FMountainRun& R = G->Run;
	auto Total = [](const FMountainRun& Q) { FMountainRun T; int64 X = Q.XP; for (T.Rank = 1; T.Rank < Q.Rank; ++T.Rank) X += T.NeedXP(); return X; };
	auto GoTo = [&](FVector To) { C->SetActorLocation(FVector(To.X,To.Y,86),false,nullptr,ETeleportType::TeleportPhysics); C->GetCharacterMovement()->StopMovementImmediately(); };
	auto Aim = [&](FVector T) { SetControlRotation((T - C->GetActorLocation() - FVector(0,0,60)).Rotation()); };
	auto Go = [&](double X) { GoTo(FVector(X,0,0)); };
	auto At = [&](int N) { const FVector Q = Kop::Stations[N-1]; GoTo(FVector(Q.X,Q.Y*.51,0)); SetControlRotation(FRotator(0,Q.Y > 0 ? 90 : -90,0)); };
	auto Side = [&](int L) { const FTransform X = FMountainRun::LaneX(L); GoTo(X.TransformPosition(FVector(R.FaceAt(L)-180,0,0))); SetControlRotation(X.Rotator()); };
	auto Key = [&](const FKey& K) { for (EInputEvent E : {IE_Pressed,IE_Released}) InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,E,0)); ProcessPlayerInput(.01f,false); };
	auto AtFace = [&] { Go(Mountain::Face(R.Dug)-180); SetControlRotation(FRotator::ZeroRotator); };
	auto Shop = [&] { At(1); };
	auto Retry = [&](int32 Max) { if (++Tries < Max) { --S; return true; } return false; };
	const int32 Now = S++;
	if (Now != S - 1) return;
	if (Now != 6 && Now != 20 && Now != 12 && Now != 31 && Now != 36 && Now != 50 && Now != 52 && Now != 56 && Now != 73 && Now != 79 && Now != 89) Tries = Now >= 2 && Now < 6 ? Tries : 0;
	switch (Now)
	{
	case 2:
		Check(GetNetDriver() != nullptr,FString::Printf(TEXT("server listens (%s)"),GetNetDriver() ? *GetNetDriver()->GetClass()->GetName() : TEXT("-")));
		Check(!R.Dug && !R.Cash && !R.Levels[0] && R.Power() == 1 && R.Capacity() == 4,TEXT("starts with a spoon, power 1, bag 4"));
		Shot(TEXT("01_lzicka"));
		AtFace();
		Wait = 1;
		if (bOnlyBelts) S = 82;
		break;
	case 3: C->ServerUse(-1); Wait = .85f; if (R.Dug < 4 && Retry(8)) return; Check(R.Dug == 4 && R.Dirt.Num() == 4,TEXT("four spoon digs, four clods")); break;
	case 4: for (int32 i=0; i<5; ++i) C->ServerUse(0); Check(R.Bag(C->ColorIx) == 4,TEXT("manual pickup fills the bag")); Shop(); Wait = .5f; break;
	case 5: C->ServerUse(0); Check(R.Cash == 4 && !R.Dirt.Num(),TEXT("dirt sold for 4")); Check(R.Rank == 2 && R.Points == 1,TEXT("first level and talent point")); Check(R.HasOrder() && R.HasVein(),TEXT("first order and gold vein appear")); Tries = 0; break;
	case 6: // as typed on a Czech keyboard, VK 1 with the character +
	{
		if (Tries == 0) { At(3); ++Tries; --S; Wait = .3f; return; }
		if (Tries == 1) { Key(EKeys::E); ++Tries; --S; Wait = .3f; return; }
		Check(MenuKind == 6,TEXT("E opens the workshop"));
		Key(FInputKeyManager::Get().GetKeyFromCodes(49,43));
		Wait = .4f;
		break;
	}
	case 7: Check(R.Levels[0] == 1 && R.Power() == 2 && !R.Cash,TEXT("pickaxe bought with the Czech number row"));
		C->ServerUse(11); Check(!R.Talents[1],TEXT("second talent is locked")); C->ServerUse(10); Check(R.Talents[0] == 1 && !R.Points,TEXT("talent learned")); break;
	case 8: Key(EKeys::E); Check(!MenuKind,TEXT("E closes the window")); OpenMenu(9); Wait = .4f; break;
	case 9: Shot(TEXT("02_talenty")); Wait = .5f; break;
	case 10: CloseMenu(); AtFace(); Aim(R.VeinCenter()); Wait = .9f; break;
	case 11: Shot(TEXT("03_zlato")); Wait = .3f; break;
	case 12: // dve zlate hroudy
		C->ServerUse(-1);
		Aim(R.VeinCenter()); // the view follows on the next frame
		Wait = .9f;
		if (R.VeinSequence < 2 && Retry(8)) return;
		Check(R.VeinSequence == 2 && R.Dirt.Num() == 2 && R.Dirt[0].bGold && R.Dirt[1].bGold,TEXT("gold is mined by aiming"));
		C->ServerUse(0); C->ServerUse(0);
		break;
	case 13: Shop(); Mark = R.Cash; Wait = .4f; break;
	case 14: C->ServerUse(0); Check(R.OrderIndex == 1 && R.Cash > Mark + 12,FString::Printf(TEXT("gold order pays, cash %lld"),R.Cash)); break;
	case 15: R.Cash = 2000000; R.Put(4,6,60); C->ServerUse(1); At(3); for (int32 a : {1,2,3,4}) C->ServerUse(a); At(4); C->ServerUse(6); C->ServerUse(7); Check(R.Levels[0] == 2 && R.Levels[1] == 1 && R.Levels[2] == 1 && R.Levels[3] == 1 && R.Drill == 1 && R.Cart == 1,TEXT("all tools and both robots bought")); break;
	case 16: C->ServerUse(6); C->ServerUse(6); C->ServerUse(7); C->ServerUse(7); Check(R.Drill == 3 && R.Cart == 3,TEXT("robots upgraded")); Wait = .4f; break;
	case 17: OpenMenu(7); Wait = .5f; Mark = R.Dug; Mark2 = R.Sold; break;
	case 18: Shot(TEXT("04_roboti")); Wait = .4f; break;
	case 19: CloseMenu(); Go(150); SetControlRotation(FRotator(-10,-8,0)); Wait = 5; break;
	case 20: if (!Tries) { Shot(TEXT("05_roboti")); Check(R.Dug > Mark,TEXT("drill digs on its own")); } Wait = .5f; if (R.Sold == Mark2 && Retry(40)) return; Check(R.Sold > Mark2,TEXT("cart collects and sells")); break;
	case 21: C->ServerUse(8); Check(R.bDrillPaused,TEXT("drill pauses")); C->ServerUse(16); Mark = R.Dug; break;
	case 31: Wait = .5f; if ((!G->CartPos.Equals(Kop::CartHome,1.) || R.Bag(Mountain::HaulerId)) && Retry(40)) return; Check(R.Dug == Mark && G->CartPos.Equals(Kop::CartHome,1.),TEXT("drill stands, cart parked")); R.Dirt.Reset(); Side(1); Wait = .9f; break;
	case 50: // three galleries, furnace, braces, buildings
		C->ServerUse(-1); Wait = .9f;
		if (R.Bag(-1) < 4 && Retry(12)) return;
		Check(R.Side[0] > 0 && R.Dirt.Num() && R.Dirt[0].Kind == 1,TEXT("left gallery gives iron"));
		Shot(TEXT("10_zelezo"));
		break;
	case 51: for (int32 i=0; i<4; ++i) C->ServerUse(0); Side(2); Wait = .9f; break;
	case 52:
		C->ServerUse(-1); Wait = .9f;
		if (R.Dirt.Last().Kind != 2 && Retry(6)) return;
		Check(R.Side[1] > 0 && R.Dirt.Last().Kind == 2,TEXT("right gallery gives coal"));
		Shot(TEXT("11_uhli"));
		for (int32 i=0; i<3; ++i) C->ServerUse(0);
		break;
	case 53: At(2); Wait = .4f; break;
	case 54: Key(EKeys::E); Check(R.Stock[0] >= 2 && R.Stock[1] >= 1 && !R.Bag(C->ColorIx),TEXT("materials go to the store")); Key(EKeys::E); Key(EKeys::One); Wait = 1; break;
	case 55: Check(MenuKind == 5 && R.Mode == 1 && R.Job == 1,TEXT("furnace melts steel")); Shot(TEXT("12_pec")); Wait = 6; break;
	case 56: Wait = .5f; if (!R.Stock[3] && Retry(8)) return; Check(R.Stock[3] >= 1 && R.StockValue[3] >= 9,TEXT("steel is made and worth more")); CloseMenu(); Mark = R.Cash; At(1); Wait = .4f; break;
	case 57: Key(EKeys::E); Check(MenuKind == 4,TEXT("sale has its own window")); Key(EKeys::Two); Check(R.Cash > Mark && !R.Stock[3],TEXT("steel is sold at the counter")); Wait = .5f; break;
	case 58: Shot(TEXT("13_vykup")); Wait = .3f; break;
	case 59: CloseMenu(); R.Mode = 2; R.Put(3,60,600); R.Put(2,1,10); R.Dug = 100; R.Dirt.Reset(); G->Changed(); AtFace(); Wait = .9f; break;
	case 60: Mark = R.Stock[3]; C->ServerUse(-1); Check(R.Dug == 100 && !R.Dirt.Num(),TEXT("no way out without a brace")); Shot(TEXT("14_vyztuz")); Key(EKeys::V); Check(R.Braces[0] == 1 && R.Stock[3] == Mark-2,TEXT("brace is built")); Wait = .9f; break;
	case 61: C->ServerUse(-1); Check(R.Dug > 100,TEXT("digging goes on behind the brace")); At(5); Wait = 12; break;
	case 62: Check(R.Stock[4] >= 1,TEXT("furnace makes parts")); R.Mode = 0; R.Put(3,60,600); R.Put(4,60,600); R.Cash = 9000000; OpenMenu(8); Key(EKeys::Two); Key(EKeys::Three); Check(R.Builds[1] == 1 && !R.Builds[2],TEXT("energy limits buildings"));
		Key(EKeys::One); Key(EKeys::Three); Key(EKeys::Four); Key(EKeys::Five); Key(EKeys::Six); Check(R.Builds[0] == 1 && R.Builds[2] == 1 && R.Builds[3] == 1 && R.Builds[4] == 1 && !R.Builds[5],TEXT("generator powers more buildings")); Wait = .6f; break;
	case 63: Shot(TEXT("15_stavby")); Wait = .4f; break;
	case 64: CloseMenu(); Go(-1150); SetControlRotation(FRotator(-6,180,0)); Wait = .6f; break;
	case 65: Shot(TEXT("16_stavby_svet")); Wait = .3f; break;
	case 66: Go(-1700); SetControlRotation(FRotator(-4,0,0)); Wait = .6f; break;
	case 67: Shot(TEXT("17_zakladna")); Wait = .3f; break;
	case 68: Go(-150); SetControlRotation(FRotator(-3,0,0)); Wait = .6f; break;
	case 69: Shot(TEXT("18_krizovatka")); Mark = R.Cash; R.Dirt.Reset(); AtFace(); Wait = .9f; break;
	case 70: C->ServerUse(-1); Wait = 2; break;
	case 71: Check(R.Cash > Mark && !R.Bag(-1),TEXT("belt takes dirt away")); Side(2); R.Side[1] = 60; G->Changed(); Side(2); Wait = .9f; break;
	case 72: Key(EKeys::V); Check(R.Braces[2] == 1,TEXT("right gallery gets a brace")); Wait = .9f; break;
	case 73: { C->ServerUse(-1); Wait = .9f; bool bGem = false; for (const FMountainClod& D : R.Dirt) bGem |= D.Kind == 3; if (!bGem && Retry(8)) return; Check(bGem,TEXT("crystals appear behind the brace")); Shot(TEXT("19_krystaly")); R.Builds.Init(0,Kop::NumBuilds); R.DrillLane = 0; R.Fleet.Plant = R.Fleet.Fans = 0; break; }
	case 74: // robot army: buy, send left for iron, watch couriers bring it to the store
		R.Fleet.Parts = 100000; R.Cash = 900000000; R.Dirt.Reset(); R.Dug = 5000; R.Braces[0] = 1; G->Changed();
		Key(EKeys::B);
		Check(bFleet,TEXT("B opens the robot army"));
		for (int32 a : {20,21,60,61,22,23,24,25,26,30,31}) C->ServerUse(a);
		Check(R.Fleet.Total() >= 14 && R.Fleet.Tiers[0] == 1 && R.Fleet.Valid(),FString::Printf(TEXT("army is bought and upgraded, %d robots"),R.Fleet.Total()));
		Mark = R.Dug; Mark2 = R.Fleet.Delivered; Wait = 1; break;
	case 75: Shot(TEXT("20_armada")); Wait = .4f; break;
	case 76: Key(EKeys::B); Go(-60); SetControlRotation(FRotator(6,0,0)); Wait = 12; break;
	case 77: Shot(TEXT("21_armada_svet")); Check(R.Dug > Mark,TEXT("army digs")); Check(R.Fleet.Delivered > Mark2,TEXT("couriers deliver")); Wait = .4f; break;
	case 78: C->ServerUse(52); Check(R.FleetLane == 1,TEXT("army turns left")); R.Dirt.Reset(); Mark = R.Stock[0]; Mark2 = R.Dug; Go(60); SetControlRotation(FRotator(6,-90,0)); Wait = 14; break;
	case 79:
		if (Tries == 0) { ++Tries; --S; Shot(TEXT("22_armada_zelezo")); Check(R.Stock[0] > Mark && R.Valid(),FString::Printf(TEXT("army brings iron, %d"),int32(R.Stock[0]-Mark))); Check(R.Dug == Mark2,TEXT("straight gallery waits meanwhile")); Wait = .4f; return; }
		if (Tries == 1) { ++Tries; --S; Go(-100); SetControlRotation(FRotator(10,180,0)); Wait = .6f; return; }
		Shot(TEXT("23_armada_zakladna")); Tries = 0; Wait = .4f; break;
	case 80: R.FleetLane = 0; R.Dirt.Reset(); R.Dug = 10000; G->Changed(); Wait = 4; break;
	case 81: Check(R.Dug == 10000,TEXT("army stops at the brace")); R.Fleet = FRobotFleet(); break;
	case 82: // conveyors in all three galleries
		R.Dug = 10000; R.Side[0] = R.Side[1] = 50000; R.Braces[0] = R.Braces[1] = R.Braces[2] = 1; R.Builds[1] = 3; R.Dirt.Reset();
		for (int L=0; L<3; ++L)
			for (int i=0; i<16; ++i)
			{
				FMountainClod D;
				D.Pos = FMountainRun::LaneX(L).TransformPosition(FVector(R.FaceAt(L)-60-(i%4)*45,-190+(i%5)*85,14));
				D.Value = 1; D.Kind = L == 2 && i%3 == 0 ? 3 : L; D.bGold = !L && i%5 == 2;
				R.Dirt.Add(D);
			}
		Mark = R.Cash; Mark2 = R.Stock[0]; G->Changed();
		GoTo(FVector(1010,-40,0)); SetControlRotation(FRotator(-17,42,0)); Wait = 5; break;
	case 83: Shot(TEXT("24_pasy")); Check(R.Cash > Mark && R.Stock[0] > Mark2 && R.Bag(-1) < 36,TEXT("belts empty all three galleries")); Wait = .4f; break;
	case 84: GoTo(FVector(720,-20,0)); SetControlRotation(FRotator(-19,140,0)); Wait = 1; break;
	case 85: Shot(TEXT("25_nasypka")); Wait = .4f; break;
	case 86: GoTo(FVector(30,-560,0)); SetControlRotation(FRotator(-17,-52,0)); Wait = 1; break;
	case 87: Shot(TEXT("26_pasy_zelezo")); Wait = .4f; break;
	case 88: Go(-1480); SetControlRotation(FRotator(-12,62,0)); Wait = .8f; break;
	case 89: if (!Tries) { ++Tries; --S; Shot(TEXT("27_stavba_pasy")); Wait = .4f; return; } R.Builds.Init(0,Kop::NumBuilds); R.Dirt.Reset(); G->Changed(); if (bOnlyBelts) { Wait = 1; S = 48; } break;
	case 36: // vrstvy hory
	{
		if (SeamIx >= UE_ARRAY_COUNT(Mountain::Seams)) { Check(true,TEXT("all seven layers visited")); break; }
		R.Dirt.Reset();
		R.Dug = Mountain::Seams[SeamIx].Threshold - 1;
			R.Braces[0] = SeamIx;
		G->Changed();
		AtFace();
		Wait = .9f;
		break;
	}
	case 37:
		if (SeamIx < UE_ARRAY_COUNT(Mountain::Seams))
		{
			Mark = Total(R);
			C->ServerUse(-1);
			Check(R.Dug >= Mountain::Seams[SeamIx].Threshold && Total(R) == Mark + 1 + Mountain::Seams[SeamIx].Bonus,FString::Printf(TEXT("layer %d gives +%d XP"),SeamIx+1,Mountain::Seams[SeamIx].Bonus));
			Wait = .3f;
		}
		break;
	case 38:
		if (SeamIx < UE_ARRAY_COUNT(Mountain::Seams)) { Shot(*FString::Printf(TEXT("06_vrstva%d"),SeamIx+1)); ++SeamIx; S = 36; }
		break;
	case 39: R.Braces[0] = 7; R.Dug = Mountain::Goal-1; R.Dirt.Reset(); G->Changed(); AtFace(); Wait = .9f; break;
	case 40: C->ServerUse(-1); Check(R.Outside(),TEXT("tunnel breaks through")); Wait = .5f; break;
	case 41: Shot(TEXT("07_ven")); Wait = .3f; break;
	case 42: Go(4250); C->ServerUse(5); Check(R.Outside(),TEXT("unsold dirt blocks the next mountain")); R.Dirt.Reset(); Kept = R; C->ServerUse(5); Wait = .6f; break;
	case 43:
		Check(R.Escapes == 1 && !R.Dug && !R.Cash && !R.Drill && !R.Cart && !R.Levels[0] && R.Power() == 3,TEXT("next mountain resets tools, keeps bonus"));
		Check(R.Rank == Kept.Rank && R.XP == Kept.XP && R.Points == Kept.Points && R.Talents == Kept.Talents && !R.Stock[3] && !R.Braces[0],TEXT("career survives"));
		Check(C->GetActorLocation().X < 400,TEXT("player is back at the start"));
		Shot(TEXT("08_dalsi_hora"));
		AtFace();
		Wait = 1;
		break;
	case 44: C->ServerUse(-1); Wait = 1; break;
	case 45: C->ServerUse(0); Check(R.Bag(0) == 1,TEXT("digging works in the second mountain")); break;
	case 46: OpenMenu(2); Wait = .5f; break;
	case 47: Shot(TEXT("09_pauza")); Wait = .3f; break;
	case 48: if (!bDisk) { Quit(); return; } Kept = R; S = 90; Leave(); return;
	case 91:
		Check(R.Valid() && R.Dug == Kept.Dug && R.Rank == Kept.Rank && R.XP == Kept.XP && R.Escapes == Kept.Escapes && R.Talents == Kept.Talents && R.Bag(0) == 1,TEXT("saved game is restored"));
		Quit();
		return;
	default: break;
	}
	// mezery v cislovani preskoc
	if (S > 21 && S < 31) S = 31;
	if (S > 31 && S < 36) S = 50;
	if (S == 90) S = 36;
}

void AKopPC::BotTick(float Dt)
{
	if (!bRoleRead) { bRoleRead = true; FParse::Value(FCommandLine::Get(), TEXT("-KopBot="), BotRole); }
	if (BotRole.StartsWith(TEXT("fac")))
	{
		// fac = alone, fachost and facjoin = two windows on this computer
		if (MenuKind == 3 && !BotStep && BotT < 2 && BotT+Dt >= 2 && BotRole == TEXT("fachost")) Shot(TEXT("0_menu"));
	if (MenuKind != 3 || BotStep || (BotT += Dt) < (BotRole == TEXT("facjoin") ? 14 : 3)) return;
		BotStep = 1;
		UKopGameInstance* GI = GetGameInstance<UKopGameInstance>();
		GI->bLan = true;
		if (BotRole == TEXT("facjoin")) GI->Join(TEXT("127.0.0.1")); else GI->HostFactory(false,BotRole != TEXT("fachost"));
		return;
	}
	if (BotRole == TEXT("mech")) { MechTick(Dt); return; }
	if (BotRole.IsEmpty() || !FParse::Param(FCommandLine::Get(), TEXT("KopNoSave"))) return;
	BotT += Dt;
	const bool bHost = BotRole == TEXT("host");
	UKopGameInstance* GI = GetGameInstance<UKopGameInstance>();
	if (MenuKind == 3)
	{
		GI->bLan = true;
		if (BotStep == 0 && BotT > (bHost ? 3 : 12))
		{
			++BotStep;
			if (bHost) GI->Host(false,FParse::Param(FCommandLine::Get(),TEXT("KopDuel"))); else GI->Join(TEXT("127.0.0.1"));
		}
		return;
	}
	AKopState* G = AKopState::Get(this);
	AKopChar* C = Ch();
	if (!C || !G || C->ColorIx < 0) return;
	if (G->Locked()) return;
	const FMountainRun& R = G->ForSide(0);
	if (BotStep == 0)
	{
		if (bHost && G->PlayerArray.Num()<2) return;
		if (bHost) for (TActorIterator<AKopChar> It(GetWorld()); It; ++It) It->SetActorLocation(Mountain::WorldPoint(FVector(180,It->ColorIx*95,100),It->Side));
		Shot(TEXT("spoon"));
		BotStep = 1;
		BotT = 0;
	}
	if (bHost && BotStep < 9 && BotT > BotStep)
	{
		C->ServerUse(BotStep%2 ? -1 : 0);
		if (BotStep == 1) Shot(TEXT("first"));
		++BotStep;
	}
	if (bHost && BotStep == 9 && BotT > 9)
	{
		if (R.Dug != 4 || R.Bag(C->ColorIx) != 4 || R.Cash != 0) { Say(TEXT("FAIL pickup")); BotStep=99; return; }
		C->SetActorLocation(FVector(-420,-110,90));
		SetControlRotation(FRotator(0,180,0));
		C->ServerUse(0);
		Shot(TEXT("sale"));
		++BotStep;
	}
	if (bHost && BotStep == 10 && BotT > 11) { C->SetActorLocation(FVector(-740,-110,90)); C->ServerUse(1); ++BotStep; }
	if (BotStep < 90 && R.Dug == 4 && R.Cash == 0 && !R.Dirt.Num() && R.Power() == 2)
	{
		Say(TEXT("PASS mountain"));
		Shot(TEXT("upgrade"));
		BotStep = 90;
		BotT = 0;
	}
	// The friend digs and walks too, so both directions of the connection are covered.
	if (!bHost && BotStep == 90 && BotT > 1) { BotFrom = C->GetActorLocation().X; C->ServerUse(-1); BotStep = 91; }
	if (BotStep == 91 && BotT > 1.5f && BotT < 2.5f) C->AddMovementInput(FVector(C->Side ? 1 : -1,0,0));
	if (BotStep == 91 && BotT > 3)
	{
		Say((C->Side ? G->ForSide(1).Dug == 1 : R.Dug == 6) ? TEXT("PASS client digs") : TEXT("FAIL client digs"));
		Say(FMath::Abs(BotFrom - C->GetActorLocation().X) > 150 ? TEXT("PASS client walks") : TEXT("FAIL client walks"));
		BotStep = 92;
	}
	if ((BotStep == 90 && bHost && BotT > 6) || BotStep == 92)
		UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}

// The hall of the first versions inside the mountain: the tests know their way around it.
static void Classic(Factory::Plant& P, int Team)
{
	using namespace Factory;
	P.Layout(5);
	P.Home = Plant::At(4,MidY-1);
	P.Head = OldWide+1;
	P.Spots.clear();
	P.Mountain(2,MidY-9,OldWide+1,MidY+8);
	auto At = [](int X, int Y) { return Plant::At(X+2,Y+MidY-9); };
	for (int Y=0; Y<OldHigh; ++Y) for (int X=0; X<OldWide; ++X)
	{
		const int I = At(X,Y);
		P.Tiles[I] = Tile(); P.Ore[I] = None; P.Left[I] = 0;
		if (X >= 15 && (Y < 6 || Y > 11)) P.Tiles[I].K = Rock;
	}
	auto Patch = [&](int X, int Y, int R, Item What, int Each) { for (int A=-R; A<=R; ++A) for (int B=-R; B<=R; ++B) if (FMath::Abs(A)+FMath::Abs(B) <= R) { P.Ore[At(X+A,Y+B)] = What; P.Left[At(X+A,Y+B)] = Each; } };
	Patch(5,3,1,Stone,400); Patch(4,9,Team ? 1 : 2,IronOre,320); Patch(5,14,1,Coal,320); Patch(11,14,1,CopperOre,260); Patch(16,14,1,Coal,200);
	P.Tiles[At(1,6)].K = Seller;
	for (int Y=8; Y<11; ++Y) P.Tiles[At(OldWide-1,Y)].K = Shield;
	P.Explore();
}

// A short tour of the factory with pictures. Builds a real line and checks that it earns.
void AFacPC::FacBot(float Dt)
{
	if (!BotRole.StartsWith(TEXT("fac")) ) return;
#if !WITH_EDITOR
	if (!FParse::Param(FCommandLine::Get(),TEXT("KopNoSave"))) return; // never touch the saves of a real player
#endif
	if (BotRole == TEXT("factrailer")) { Film(Dt); return; }
	static int32 S = 0;
	static float Wait = 2, Total = 0;
	static int64 Mark = 0;
	using namespace Factory;
	AKopHall* H = MyHall();
	AFacChar* C = Me();
	const AFacState* G = AFacState::Get(this);
	auto Check = [](bool bOk, const TCHAR* N) { Say(FString(bOk ? TEXT("PASS ") : TEXT("FAIL "))+N); };
	auto Quit = [this] { S = 1000; UKismetSystemLibrary::QuitGame(this,this,EQuitPreference::Quit,false); };
	if (S >= 1000) return;
	if ((Total += Dt) > 100) { Check(false,*FString::Printf(TEXT("timeout in step %d"),S)); Quit(); return; }
	static float Alone = 0;
	Alone = H && !H->bRun && G->Winner < 0 ? Alone+Dt : 0;
	if (Alone > 6 && S > 18) { Say(TEXT("END")); Quit(); return; } // the other window has finished
	if (!H || !C || (!H->bRun && G->Winner < 0) || (Wait -= Dt) > 0) return;
	Wait = .5f;
	auto At = [](int X, int Y) { return Plant::At(X+2,Y+MidY-9); };
	auto Stand = [&](double X, double Y, FRotator Look)
	{
		C->SetActorLocation(Hall::Origin(C->Side)+FVector((X+2)*150,(Y+MidY-9)*150,100),false,nullptr,ETeleportType::TeleportPhysics);
		SetControlRotation(Look);
	};
	if (BotRole == TEXT("facsave"))
	{
		static TWeakObjectPtr<AKopHall> Before;
		if (S == 0)
		{
			S = 1;
			Before = H;
			Classic(H->P,0);
			H->P.Cash = 7000;
			Do(Hall::Build,At(9,9),Chest,0,Coal); Do(Hall::Research,0,Belts); Do(Hall::BuyBot,0); Do(Hall::Assign,0,At(5,14),At(9,9),Dig);
			H->P.Store[Steel] = 77; Do(Hall::Limit,Motor,500);
			AFacMode* GM = AFacMode::Get(this);
			Check(GM && GM->Save(),TEXT("save"));
			H->P.Store[Steel] = 5; // must come back from the disk, not from memory
			Check(UKopGameInstance::HasFactory(true),TEXT("the save is on the disk"));
			GetGameInstance<UKopGameInstance>()->HostFactory(true,true);
			return;
		}
		Check(Before.Get() != H,TEXT("the hall was really loaded again"));
		Check(H->P.Limit[Motor] == 500 && H->P.Tiles[At(9,9)].K == Chest && H->P.Tiles[At(9,9)].Set == Coal && H->P.Store[Steel] == 77 && H->P.Techs[Belts] == 1 && H->P.Bots.size() == 1 && H->P.Bots[0].Does == Dig && H->P.Cash > 6000,TEXT("everything is back after loading"));
		Quit();
		return;
	}
	if (BotRole == TEXT("facmine"))
	{
		// From the tiny cave into the mountain.
		static int Rocks = 0, Old = 0;
		static TArray<int> Sites;
		auto Real = [&](double X, double Y, FRotator Look) { Stand(X-2,Y-MidY+9,Look); };
		auto Count = [&] { int N = 0; for (const Tile& T : H->P.Tiles) N += T.K == Rock; return N; };
		// The picture comes first and alone, the step after it may already move or close something.
		static const TMap<int,const TCHAR*> Names = { {1,TEXT("1_cave")}, {3,TEXT("2_dig")}, {5,TEXT("3_probe")}, {7,TEXT("4_marked")}, {8,TEXT("5_map")}, {10,TEXT("6_tunnel")}, {12,TEXT("7_bigmap")}, {14,TEXT("8_cache")}, {15,TEXT("9_goblin")}, {16,TEXT("10_gate")}, {17,TEXT("11_passage")}, {18,TEXT("12_back")}, {20,TEXT("13_choose")}, {21,TEXT("14_hud")}, {22,TEXT("15_overview")} };
		static int Taken = 0;
		if (const TCHAR* const* Name = Names.Find(S); Name && Taken != S) { Taken = S; Shot(*Name); Wait = .4f; return; }
		switch (S++)
		{
		case 0: H->P.Layout(77); Real(6.2,24.5,FRotator(-6,0,0)); Wait = 2; break;
		case 1: Real(5.2,24.5,FRotator(-3,180,0)); Rocks = Count(); Wait = .6f; break;
		case 2: C->bFire = true; Wait = 5.5f; break;
		case 3: C->bFire = false; Check(Count() < Rocks && H->P.Store[Stone] > 0,TEXT("rock is dug by hand")); break;
		case 4: H->P.Cash = 9000; SendProbe(); Wait = .5f; break;
		case 5: Check(H->P.Probes.size() == 1,TEXT("a probe shows the way")); break;
		case 6:
			for (int I=0; I<4; ++I) { Do(Hall::BuyBot,0); Do(Hall::Assign,I,-1,-1,Bore); }
			Real(8.5,23,FRotator(-6,60,0)); Do(Hall::MarkBlock,Plant::At(9,33)); Rocks = Count(); Wait = 1; break;
		case 7: OpenMenu(26); Wait = 1.2f; break;
		case 8: CloseMenu(); Wait = 18; break;
		case 9: Check(Count() < Rocks-6,TEXT("digger robots dig a passage")); Real(8.5,26,FRotator(-6,90,0)); Wait = 1; break;
		case 10:
			// The rest at once: passages to all places, as after an hour of play.
			for (const Spot& Q : H->P.Spots) for (int K=0; K<2; ++K)
			{
				H->P.Marks.clear(); H->P.MarkBlock(Q.I);
				const auto All = H->P.Marks;
				for (int I : All) if (H->P.Tiles[I].K == Rock) { H->P.Store[Charge] = 1; H->P.Blast(I); }
			}
			H->P.Marks.clear();
			for (const Spot& Q : H->P.Spots) if (Q.What < Cavern) Sites.Add(Q.I);
			Wait = 4; break;
		case 11: Check(std::all_of(H->P.Spots.begin(),H->P.Spots.end(),[](const Spot& Q) { return Q.State != 0; }),TEXT("all places are open")); OpenMenu(26); Wait = 1.2f; break;
		case 12: CloseMenu(); [[fallthrough]];
		case 13: case 14: case 15:
		{
			S = FMath::Max(S,13);
			const int What = S-13;
			for (const Spot& Q : H->P.Spots) if (Q.What == What && What < Cavern)
			{
				for (const FIntPoint D : { FIntPoint(-1,0), FIntPoint(0,-1), FIntPoint(0,1), FIntPoint(1,0) })
					if (H->P.Known(Plant::At(Q.I%Wide+D.X,Q.I/Wide+D.Y))) { Real(Q.I%Wide+.5+D.X*2.1,Q.I/Wide+.5+D.Y*2.1,FRotator(-8,FVector(-D.X,-D.Y,0).Rotation().Yaw,0)); break; }
				break;
			}
			Wait = 1.5f; break;
		}
		case 16:
		{
			H->P.Store[Iron] = 30; H->P.Phase = 1; for (const Need& D : GateNeed) H->P.Store[D.What] = D.N;
			Old = H->P.Head;
			for (int I : Sites) if (H->P.Tiles[I].K == Relic) H->P.Touch(I);
			Check(H->P.Phase == 2 && H->P.Head == Old+6,TEXT("the old gate skips a layer and the shield drives on"));
			Real(15.5,24.5,FRotator(0,0,0)); Wait = 3; break;
		}
		case 17: Real(20,24.5,FRotator(-4,180,0)); Wait = 8; Frame0 = GFrameCounter; Time0 = FPlatformTime::Seconds(); break;
		case 18: Say(FString::Printf(TEXT("FPS %.0f"),(GFrameCounter-Frame0)/(FPlatformTime::Seconds()-Time0))); Say(FString::Printf(TEXT("SNAP %d words, plain %d"),Hall::Pack(H->P.Save()).Num(),Hall::Words(H->P.Save()).Num())); break;
		case 19: OpenMenu(27); Wait = 1.2f; break;
		case 20: Do(Hall::Choose,0,0); Check(H->P.Picks == 1 && H->P.Got(H->P.CardAt(0,0)) && H->P.Owed(),TEXT("a card is chosen, one more waits")); CloseMenu(); Wait = .6f; break;
		case 21: OpenMenu(20); Wait = 1.2f; break;
		case 22: Say(TEXT("END")); Quit(); break;
		}
		return;
	}
	if (BotRole == TEXT("facevent"))
	{
		AFacState* GS = GetWorld()->GetGameState<AFacState>();
		static uint32 OldOre = 0;
		static int New = -1;
		const int Mill = At(6,8), Hole = At(16,12);
		switch (S++)
		{
		case 0:
			Classic(H->P,0);
			H->P.Cash = 5000; H->P.Phase = 1; H->P.OrderIn = 9999;
			Do(Hall::Build,Mill,Furnace,0,1); Do(Hall::Build,At(8,8),Assembler,0);
			H->P.Tiles[Mill].State = Broken; H->P.News.push_back(Broke);
			Stand(4,10,FRotator(-14,-28,0)); Wait = 2.7f; break;
		case 1: Shot(TEXT("1_broken")); { FTimerHandle T; GetWorldTimerManager().SetTimer(T,[] { Shot(TEXT("0_alarm")); },.3f,false); } Wait = 1; break;
		case 2: Do(Hall::BuyBot,0); Do(Hall::Assign,0,-1,-1,Fix); Wait = 9; Frame0 = GFrameCounter; Time0 = FPlatformTime::Seconds(); break;
		case 3: Say(FString::Printf(TEXT("FPS %.0f"),(GFrameCounter-Frame0)/(FPlatformTime::Seconds()-Time0))); Check(H->P.Tiles[Mill].State != Broken,TEXT("the repair robot fixes a broken machine")); Shot(TEXT("2_fixed")); break;
		case 4:
			New = At(16,13);
			H->P.Store[Charge] = 1; OldOre = H->OreLook();
			Stand(14.2,10.6,FRotator(-16,42,0)); Wait = 1; break;
		case 5: Shot(TEXT("3_before")); break;
		case 6: Do(Hall::Blast,Hole); Wait = .25f; break;
		case 7: Shot(TEXT("4_blast")); Wait = 2.5f; break;
		case 8:
			Check(New >= 0 && H->P.Ore[New] != None && H->P.Tiles[New].K == Empty && H->OreLook() != OldOre,TEXT("the new deposit is drawn"));
			Shot(TEXT("5_deposit")); Do(Hall::Build,New,Extractor,0); Wait = 6; break;
		case 9:
			Check(H->P.Tiles[New].K == Extractor && H->P.Tiles[New].Ready > 0,TEXT("a drill works on the new deposit"));
			H->P.OrderIn = 0; Stand(4.5,6.5,FRotator(-8,180,0)); Wait = 1; break;
		case 10: Check(H->P.Want.What != None,TEXT("an order comes")); Shot(TEXT("6_order")); break;
		case 11: Mark = H->P.Cash; H->P.Bag = {}; H->P.Bag[H->P.Want.What] = H->P.Want.N; Do(Hall::Drop,At(1,6)); Wait = 1; break;
		case 12: Check(H->P.Want.What == None && H->P.Cash > Mark,TEXT("the finished order pays")); Shot(TEXT("7_paid")); break;
		case 13: GS->M.Help = Joint(); GS->M.Help.What = Brick; GS->M.Help.N = 40; GS->M.Help.Left = 300; GS->M.Help.Pay = 900; Stand(20,9.5,FRotator(5,0,0)); Wait = .3f; break;
		case 14: Shot(TEXT("8_fall")); Wait = 2.5f; break;
		case 15: Check(H->Stones() == 26,TEXT("the rock fall lies on the cutter")); Shot(TEXT("9_rubble")); break;
		case 16: H->P.Store[Brick] = 30; GS->M.Donate(GS->Both(),0); Wait = 2.5f; break;
		case 17: Check(H->Stones() == 7,TEXT("the pile shrinks with the goods")); Shot(TEXT("10_smaller")); Mark = H->P.Cash; break;
		case 18: H->P.Store[Brick] = 10; GS->M.Donate(GS->Both(),0); Wait = 1; break;
		case 19: Check(!H->Stones() && H->P.Cash >= Mark+900,TEXT("the cleared rock fall pays")); Shot(TEXT("11_clear")); break;
		case 20: Say(TEXT("END")); Quit(); break;
		}
		return;
	}
	const bool bGuest = BotRole == TEXT("facjoin");
	switch (S++)
	{
	case 0: if (HasAuthority()) { Classic(H->P,0); Classic(G->West->P,1); H->P.Cash = 5000; H->Send(); G->West->P.Cash = 500; G->West->Send(); } Stand(2,8,FRotator(-12,0,0)); Wait = 4; break;
	case 1: Shot(TEXT("1_start")); Mark = H->P.Cash; Stand(4.5,7.5,FRotator(-60,90,0)); break;
	case 2:
		if (bGuest) { for (int I=0; I<3; ++I) { FTimerHandle T; GetWorldTimerManager().SetTimer(T,[this] { Do(Hall::Mine,Plant::At(5,MidY)); },.5f*(I+1),false); } Wait = 6; break; }
		C->bFire = true; Wait = 2.5f; break;
	case 3: C->bFire = false; Check(H->P.Bagged() > 0,TEXT("digging by hand")); Shot(TEXT("2_dig")); break;
	case 4:
		Stand(8,7.5,FRotator(-20,180,0));
		if (bGuest) break; // the guest checks the connection, the host builds
		Do(Hall::Build,At(4,8),Extractor,3); Do(Hall::Build,At(5,9),Extractor,3); Do(Hall::Build,At(5,3),Extractor,1);
		for (int Y=7; Y>6; --Y) Do(Hall::Build,At(4,Y),Belt,3);
		Do(Hall::Build,At(4,6),Furnace,2,1);
		for (int X=3; X>1; --X) Do(Hall::Build,At(X,6),Belt,2);
		for (int Y=8; Y>6; --Y) Do(Hall::Build,At(5,Y),Belt,3);
		Do(Hall::Build,At(5,6),Belt,2);
		Do(Hall::Build,At(5,4),Belt,0);
		for (int X=6; X<10; ++X) Do(Hall::Build,At(X,4),Belt,0);
		Do(Hall::Build,At(10,4),Belt,1); Do(Hall::Build,At(10,5),Belt,1);
		Do(Hall::Build,At(10,6),Assembler,0); Do(Hall::Build,At(8,6),Generator,0); Do(Hall::Build,At(7,8),Chest,0); Do(Hall::Build,At(8,8),Sorter,0,Coal); Do(Hall::Build,At(9,8),Splitter,0); Do(Hall::Build,At(10,8),Tunnel,0);
		Do(Hall::BuyBot,0); Do(Hall::BuyBot,0); Do(Hall::BuyBot,0);
		Do(Hall::Assign,0,At(5,14),At(8,6),Dig); Do(Hall::Assign,1,At(4,10),At(7,8),Dig); Do(Hall::Assign,2,-1,-1,Fix);
		Do(Hall::BuyBot,0); Do(Hall::BuyBot,0);
		Do(Hall::Assign,3,At(5,14),-1,Haul); Do(Hall::Assign,4,-1,-1,Make);
		for (int X=11; X<14; ++X) Do(Hall::Later,At(X,9),X == 12 ? Furnace : Belt,0);
		Wait = 1;
		break;
	case 5: Mark = H->P.Cash; Wait = 12; Frame0 = GFrameCounter; Time0 = FPlatformTime::Seconds(); break;
	case 6: Say(FString::Printf(TEXT("FPS %.0f"),(GFrameCounter-Frame0)/(FPlatformTime::Seconds()-Time0))); Shot(TEXT("3_line")); if (!bGuest) Check(H->P.Press[Iron] > 0,TEXT("the first line sells iron")); if (!bGuest) { Say(FString::Printf(TEXT("HEARD drill %d furnace %d press %d generator %d robot %d sale %d"),H->Heard[0],H->Heard[1],H->Heard[2],H->Heard[3],H->Heard[4],H->Heard[5])); Check(H->Heard[0] && H->Heard[1] && H->Heard[4] && H->Heard[5],TEXT("the factory can be heard")); } break;
	case 7: Stand(9,10.5,FRotator(-28,-125,0)); BuildKind = Furnace; Wait = 1.5f; break;
	case 8: Shot(TEXT("4_build")); break;
	case 9: BuildKind = 0; Stand(16,9,FRotator(-4,0,0)); Wait = 1; break;
	case 10:
		Shot(TEXT("5_shield"));
		if (!bGuest) { H->P.Phase = 1; H->P.Given = {}; H->Send(); Wait = 2; } break;
	case 11:
		if (!bGuest)
		{
			const AFacHUD* Hud = Cast<AFacHUD>(GetHUD());
			Check(Hud && !Hud->Advised.IsEmpty(),TEXT("the adviser speaks in the second layer"));
			if (Hud) Say(TEXT("ADVICE ")+Hud->Advised);
			H->P.Phase = 0; H->Send();
		}
		OpenMenu(20); Wait = 1; break;
	case 12: Shot(TEXT("6_overview")); break;
	case 13: Do(Hall::Limit,Gear,50); OpenMenu(21); Wait = 1; break;
	case 14: Shot(TEXT("7_robots")); { FTimerHandle T, U; GetWorldTimerManager().SetTimer(T,[this] { Shown = DrillBit; OpenMenu(24); },.6f,false); GetWorldTimerManager().SetTimer(U,[] { Shot(TEXT("12_store")); },1.6f,false); } Wait = 2.4f; break;
	case 15: Check(G->East->P.Map == G->West->P.Map && G->East->P.Lay && !G->East->P.Craft && !G->West->P.Craft && G->East->P.CardAt(0,1) == G->West->P.CardAt(0,1),TEXT("both sides have the same rules, layers and cards")); Check(H->P.Limit[Gear] == 50 && H->P.Limit[Iron] == 200,TEXT("the stock limit can be changed")); OpenMenu(22); Wait = 1; break;
	case 16: Shot(TEXT("8_research")); { FTimerHandle T, U; GetWorldTimerManager().SetTimer(T,[this] { OpenMenu(2); },.6f,false); GetWorldTimerManager().SetTimer(U,[] { Shot(TEXT("13_pause")); },1.6f,false); } Wait = 2.4f; break;
	case 17:
		OpenMenu(23); Wait = 2;
		if (BotRole == TEXT("fachost")) { H->P.Store[Coal] = 50; H->P.Store[Stone] = 300; ServerTrade(0,0,{ Coal, 20, 0, 0, 0, 60, 0 }); }
		break;
	case 18: Shot(TEXT("9_trade")); if (bGuest) { Check(G->M.Offers.size() == 1,TEXT("the offer reached the guest")); const auto Tips = Market::Tips(Pair{ { &G->East->P, &G->West->P } },1); Check(Tips.size() && Tips[0].Want == Stone,TEXT("the guest is advised to buy stone")); if (G->M.Offers.size()) ServerTrade(1,G->M.Offers[0].Id,{}); } Wait = 5; break;
	case 19:
		if (bGuest) Check(H->P.Store[Coal] >= 20 && G->M.Offers.empty(),TEXT("the guest got the goods"));
		CloseMenu();
		if (!bGuest) { Selected = At(10,6); Stand(10,7.5,FRotator(-20,-90,0)); OpenMenu(25); }
		Wait = 1;
		break;
	case 20: Shot(TEXT("10_machine")); if (!bGuest) for (AKopHall* Q : { G->East, G->West }) { Q->P.Phase = 1; Q->Send(); } Wait = 1; break;
	case 21:
	{
		const AKopHall* Other = G->Hall(1-C->Side);
		static int Tries = 0;
		if (H->P.Owed()) Do(Hall::Choose,0,bGuest ? 2 : 1);
		if ((!H->P.Picks || !Other->P.Picks) && ++Tries < 30) { --S; return; }
		Check(H->P.Got(H->P.CardAt(0,bGuest ? 2 : 1)) && Other->P.Got(H->P.CardAt(0,bGuest ? 1 : 2)),TEXT("each took a card and sees the other one"));
		OpenMenu(27); Wait = 1.5f; break;
	}
	case 22:
		if (static bool bTaken = false; !bTaken) { bTaken = true; --S; Shot(TEXT("14_cards")); return; }
		if (!bGuest)
		{
			Check(H->P.Plans.empty() && H->P.Tiles[At(12,9)].K == Furnace,TEXT("the builder finished the plan"));
			H->P.Phase = Phases-1;
			for (int I=0; I<3; ++I) H->P.Given[I] = H->P.Asks(Phases-1)[I].N;
			--H->P.Given[2];
			H->P.Give(Plant::At(H->P.Head,MidY),H->P.Asks(Phases-1)[2].What);
			H->Send();
		}
		CloseMenu(); Stand(17,9,FRotator(4,0,0)); Wait = 4;
		break;
	case 23: Check(G->Winner == 0,TEXT("the first one out wins")); Shot(TEXT("11_out")); Wait = 2; break;
	case 24: ServerTrade(6,0,{}); Wait = 5; break;
	case 25: Check(G->Winner < 0 && !H->P.Phase && H->P.Bots.empty() && H->bRun,TEXT("both agreed and a new race runs")); Say(TEXT("END")); Wait = bGuest ? 0 : 8; break;
	case 26: Quit(); break; // the host stays a little longer, so the guest can finish its checks
	}
}
