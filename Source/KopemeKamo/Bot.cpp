// Samocinny test: -KopBot=host nebo -KopBot=client. V bezne hre nedela nic.
#include "Kop.h"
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
static void Shot(const TCHAR* N) { FScreenshotRequest::RequestScreenshot(OutDir() / (BotRole + TEXT("_") + N + TEXT(".png")), true, false); }

static uint32 Sum(const AWorldGen* W)
{
	uint32 H = 0;
	for (float F : W->D) H = H * 31 + uint32(FMath::RoundToInt(F * 4) + 100000);
	return H;
}

void AKopPC::BotTick(float Dt)
{
	if (!bRoleRead) { bRoleRead = true; FParse::Value(FCommandLine::Get(), TEXT("-KopBot="), BotRole); }
	if (BotRole.IsEmpty()) return;
	BotT += Dt;
	static float QuitT = 0; // -KopQuit=N: kratky test, skonci N sekund po startu programu
	static bool bQuitRead = FParse::Value(FCommandLine::Get(), TEXT("-KopQuit="), QuitT);
	if (bQuitRead && GetWorld()->GetRealTimeSeconds() >= QuitT)
	{
		const UNetDriver* N = GetWorld()->GetNetDriver();
		const AKopState* G0 = AKopState::Get(this);
		const AWorldGen* W0 = AWorldGen::Get(this);
		Say(FString::Printf(TEXT("quit map=%s driver=%s neterror=%s"), *GetWorld()->GetMapName(), N ? *N->GetClass()->GetName() : TEXT("-"), *GetGameInstance<UKopGameInstance>()->NetError));
		if (G0) { int32 Mc = 0; for (TActorIterator<AMachine> It(GetWorld()); It; ++It) ++Mc; Say(FString::Printf(TEXT("quit state money=%d earned=%d machines=%d sum=%08x"), G0->Money, G0->Earned, Mc, W0 ? Sum(W0) : 0)); }
		QuitT = 1e9f;
		UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
	}
	const bool bHost = BotRole == TEXT("host");
	UKopGameInstance* GI = GetGameInstance<UKopGameInstance>();
	AKopState* G = AKopState::Get(this);
	AWorldGen* W = AWorldGen::Get(this);
	AKopChar* C = Ch();
	auto At = [&](int32 Step, float T) { if (BotStep == Step && BotT >= T) { ++BotStep; return true; } return false; };
	auto Go = [&](FVector P, float Yaw, float Pitch) { C->TeleportTo(P, FRotator(0, Yaw, 0), false, true); C->GetCharacterMovement()->StopMovementImmediately(); SetControlRotation(FRotator(Pitch, Yaw, 0)); };
	auto Info = [&](const TCHAR* T)
	{
		int32 It1 = 0, Mc = 0, Ch2 = 0;
		for (TActorIterator<AItem> It(GetWorld()); It; ++It) ++It1;
		for (TActorIterator<AMachine> It(GetWorld()); It; ++It) ++Mc;
		for (TActorIterator<AKopChar> It(GetWorld()); It; ++It) ++Ch2;
		Say(FString::Printf(TEXT("[%5.1f] %-14s pos=%s hp=%.0f bag=%d money=%d earned=%d items=%d machines=%d players=%d sum=%08x alarm='%s' fps=%.0f"), BotT, T,
			C ? *C->GetActorLocation().ToCompactString() : TEXT("-"), C ? C->Hp : 0, C ? C->Bag.Num() : 0, G ? G->Money : -1, G ? G->Earned : -1, It1, Mc, Ch2, W ? Sum(W) : 0, G ? *G->Alarm : TEXT(""), 1 / FMath::Max(.0001f, GetWorld()->GetDeltaSeconds())));
	};

	if (MenuKind == 3)
	{
		if (BotT < 1 && BotStep == 0 && BotT - Dt <= 0)
		{
			const bool bSteamOk = GI->SteamReady();
			int32 Bad = 0; // kod tam a zpatky + preklepy
			for (uint32 i = 1; i < 4000; ++i) { const uint64 Id = 76561197960265728ull + uint64(i) * 1048583u % 4294967296ull; uint64 B = 0; if (!UKopGameInstance::ReadCode(UKopGameInstance::MakeCode(Id).ToLower(), B) || B != Id) ++Bad; }
			Say(FString::Printf(TEXT("steam=%d code_ok=%d code_roundtrip_errors=%d"), bSteamOk, bSteamOk && GI->MyCode().Len() == 8, Bad));
			GI->bLan = !FParse::Param(FCommandLine::Get(), TEXT("KopSteam"));
		}
		if (!GI->NetError.IsEmpty() && BotStep < 90) { Say(TEXT("NETERROR ") + GI->NetError); BotStep = 90; }
		if (At(0, 5)) Shot(TEXT("menu"));
		if (bHost) { if (At(1, 7)) GI->Host(FParse::Param(FCommandLine::Get(), TEXT("KopContinue"))); }
		else if (At(1, 15)) { FString IP = TEXT("127.0.0.1"); FParse::Value(FCommandLine::Get(), TEXT("-KopIP="), IP); GI->Join(IP); }
		return;
	}
	if (!C || !W || !W->bReady || !G) { BotT = FMath::Min(BotT, 1.f); return; }

	if (bHost)
	{
		AKopGameMode* GM = AKopGameMode::Get(this);
		static const bool bGhost = FParse::Param(FCommandLine::Get(), TEXT("KopGhost"));
		if (bGhost) // snimky nahledu vsech staveb
		{
			static const TCHAR* Nm[] = { TEXT("g1_pas"), TEXT("g2_drtic"), TEXT("g3_pec"), TEXT("g4_vrtak"), TEXT("g5_podpera"), TEXT("g6_lampa"), TEXT("g7_nejde") };
			static FVector Aim;
			if (BotStep == 7) SetControlRotation((Aim - C->GetActorLocation() - FVector(0, 0, 60)).Rotation());
			for (int32 i = 0; i < 7; ++i)
			{
				if (At(i * 2, 3 + i * 1.6f))
				{
					for (int32& N : G->Items) N = 5;
					C->Held = i == 6 ? 1 : i + 1;
					if (i < 3) Go(FVector(-60, -60, 110), 90, -22);
					else if (i == 6) Go(FVector(-60, -60, 110), 90, -84); // pod sebe se stavet neda
					else if (i > 3) Go(FVector(420, -100, Kop::Floor2 + 100), 180, -20);
					else for (const FNode& N : W->Nodes) if (N.bVein && Kop::FloorOf(N.Pos.Z) == 2)
					{
						const FVector Dir = FVector(Kop::Shaft.X - N.Pos.X, -N.Pos.Y, 0).GetSafeNormal();
						for (int32 k = 0; k < 4; ++k) W->ServerDig(N.Pos + Dir * (60 + k * 75), 130);
						Aim = N.Pos;
						Go(N.Pos + Dir * 215 - FVector(0, 0, 40), (-Dir).Rotation().Yaw, 0);
						break;
					}
				}
				if (At(i * 2 + 1, 4.2f + i * 1.6f)) { Shot(Nm[i]); Say(FString::Printf(TEXT("ghost %s show=%d ok=%d %s"), Nm[i], C->Spot.bShow, C->Spot.bOk, *C->Spot.Why)); }
			}
			return;
		}
		if (At(0, 3)) { Info(TEXT("start")); Go(FVector(-880, -420, 110), 24, -8); }
		if (At(1, 4)) Shot(TEXT("1_dvorek"));
		if (At(2, 4.6f))
		{
			G->Money = 9000;
			for (int32 i = 0; i < 12; ++i) if (i != 12) GM->Buy(i, this);
			G->Items[int32(EKind::Belt)] = 20; G->Items[int32(EKind::Drill)] = 4; G->Items[int32(EKind::Support)] = 4;
			// stavba pres stejnou cestu, jakou pouziva hrac: postavit se, mirit, polozit
			for (int32 x = 3; x > -5; --x)
			{
				const FVector T = Kop::CellPos({ x, 3 });
				C->TeleportTo(T + FVector(0, -260, 90), FRotator(0, 90, 0), false, true);
				const FVector O = C->GetActorLocation() + FVector(0, 0, 60);
				const bool bOk = GM->Place(C, x == 1 ? EKind::Crusher : (x == -2 ? EKind::Furnace : EKind::Belt), O, (T - O).GetSafeNormal(), 2);
				if (!bOk) Say(FString::Printf(TEXT("PLACE FAIL %d"), x));
			}
			for (int32 i = 0; i < 9; ++i) GM->SendUp(Kop::Code(i < 2 ? EOre::Coal : (i & 1 ? EOre::Copper : EOre::Iron), 0), 0);
			G->Money = 0; G->Earned = 0;
			Go(FVector(-60, -60, 110), 90, -14);
		}
		if (At(3, 12)) { Shot(TEXT("2_tovarna")); Info(TEXT("factory")); }
		if (At(4, 13)) Go(FVector(-130, -480, 110), -90, -4);
		if (At(5, 14)) Shot(TEXT("3_kram"));
		if (At(6, 14.6f)) OpenMenu(1);
		if (At(7, 15.6f)) Shot(TEXT("4_obchod"));
		if (At(8, 16.2f)) { CloseMenu(); Go(FVector(200, 120, 110), -12, 6); }
		if (At(9, 17)) Shot(TEXT("5_vez"));
		if (At(10, 24)) { Info(TEXT("before lift")); Go(FVector(Kop::Shaft.X, 0, 100), 180, -4); }
		if (At(11, 25)) C->ServerLift(1);
		if (At(12, 27)) Info(TEXT("in lift"));
		if (At(13, 30)) { Info(TEXT("floor1")); Shot(TEXT("6_patro1_vytah")); }
		if (At(14, 31)) { Go(FVector(620, 0, Kop::Floor1 + 100), 165, -6); }
		if (At(15, 32)) Shot(TEXT("7_patro1"));
		if (At(16, 32.5f)) { Go(FVector(300, -250, Kop::Floor1 + 100), -95, -6); C->Held = 0; C->bFire = true; }
		if (At(17, 40)) { C->bFire = false; Shot(TEXT("8_kopani")); Info(TEXT("dug")); }
		if (At(18, 41))
		{
			int32 Done = 0;
			for (int32 i = 0; i < W->Nodes.Num() && Done < 3; ++i)
			{
				const FNode& N = W->Nodes[i];
				if (!N.bVein) continue;
				// u zily si udelam misto a polozim vrtak skutecnym umistenim
				const FVector Dir = FVector(Kop::Shaft.X - N.Pos.X, -N.Pos.Y, 0).GetSafeNormal();
				if (Done == 0 || Kop::FloorOf(N.Pos.Z) == 2)
				{
					for (int32 k = 0; k < 4; ++k) W->ServerDig(N.Pos + Dir * (60 + k * 75), 120);
					C->TeleportTo(N.Pos + Dir * 270, FRotator::ZeroRotator, false, true);
				}
				else continue;
				W->Tick(0);
				const bool bOk = GM->Place(C, EKind::Drill, N.Pos + Dir * 270, -Dir, 0);
				Say(FString::Printf(TEXT("drill on vein %d floor %d: %s"), i, Kop::FloorOf(N.Pos.Z), bOk ? TEXT("ok") : *(TEXT("FAIL ") + FindSpot(C, EKind::Drill, N.Pos + Dir * 270, -Dir, 0).Why)));
				if (Done == 0) Go(N.Pos + Dir * 330 + FVector(0, 0, 30), (-Dir).Rotation().Yaw, -10);
				++Done;
			}
			C->Scan();
		}
		if (At(19, 43.5f)) { Shot(TEXT("9_vrtak")); Info(TEXT("drill")); }
		if (At(20, 45)) { Go(FVector(620, -60, Kop::Floor2 + 100), 170, -6); }
		if (At(21, 47)) { Shot(TEXT("10_patro2")); Info(TEXT("floor2")); GM->StartCave(C->GetActorLocation() + FVector(-420, 0, 0)); }
		if (At(22, 49)) Shot(TEXT("11_zaval_varovani"));
		if (At(23, 50.45f)) Shot(TEXT("12_zaval"));
		if (At(24, 52)) for (TActorIterator<AMachine> It(GetWorld()); It; ++It) if (It->Kind == EKind::Drill && Kop::FloorOf(It->GetActorLocation().Z) == 2) { GM->StartCave(It->GetActorLocation()); break; }
		if (At(25, 57)) Info(TEXT("buried"));
		if (At(26, 58)) for (TActorIterator<AMachine> It(GetWorld()); It; ++It) if (It->Rubble)
		{
			const FVector D = It->GetActorForwardVector();
			Go(It->GetActorLocation() - D * 210 + FVector(0, 0, 10), D.Rotation().Yaw, -8);
			C->bFire = true;
			break;
		}
		if (At(27, 59)) Shot(TEXT("13_zasypany_vrtak"));
		if (At(28, 64)) { C->bFire = false; Info(TEXT("unburied")); }
		if (At(29, 65))
		{
			Go(FVector(420, -100, Kop::Floor2 + 100), 180, -8);
			const FVector O = C->GetActorLocation() + FVector(0, 0, 60);
			Say(FString::Printf(TEXT("support: %s"), GM->Place(C, EKind::Support, O, FVector(-1, 0, -.45f).GetSafeNormal(), 0) ? TEXT("ok") : TEXT("FAIL")));
			Say(FString::Printf(TEXT("lamp: %s"), GM->Place(C, EKind::Lamp, O, FVector(-1, .35f, -.6f).GetSafeNormal(), 0) ? TEXT("ok") : TEXT("FAIL")));
			GM->StartCave(C->GetActorLocation() + FVector(-200, 0, 0));
			Say(FString::Printf(TEXT("support held: %s"), GM->CaveFall <= 0 ? TEXT("yes") : TEXT("NO")));
		}
		if (At(30, 66)) Shot(TEXT("14_podpera"));
		if (At(31, 67)) { Go(FVector(-300, 0, 110), 0, -6); C->Bag.Reset(); SetControlRotation(FRotator(-32, 0, 0)); for (TActorIterator<ACart> It(GetWorld()); It; ++It) { It->SetActorLocation(FVector(-120, 0, 60)); for (int32 i = 0; i < 9; ++i) It->Load.Add(Kop::Code(EOre(i % 3), 0)); It->OnRep_Load(); } }
		if (At(32, 68)) { Info(TEXT("cart")); C->Interact(); }
		if (BotStep == 33) C->AddMovementInput(FVector(-1, .35f, 0));
		if (At(33, 70)) { Shot(TEXT("15_vozik")); for (TActorIterator<ACart> It(GetWorld()); It; ++It) Say(FString::Printf(TEXT("cart at %s holder %d load %d"), *It->GetActorLocation().ToCompactString(), It->Holder == C, It->Load.Num())); }
		if (At(34, 74)) { Go(FVector(-520, -250, 110), 0, -6); }
		if (At(35, 77)) { Shot(TEXT("16_kamos")); Info(TEXT("friend")); }
		if (At(36, 79)) { Info(TEXT("end")); GM->Save(); }
		if (At(37, 84)) UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
	}
	else
	{
		if (At(0, 2)) { Info(TEXT("joined")); Shot(TEXT("1_pripojen")); }
		if (BotStep >= 1 && BotStep <= 3) C->AddMovementInput(FVector(1, 0, 0)); // chuze klienta, server ho nesmi vracet
		if (At(1, 3)) Info(TEXT("walk"));
		if (At(2, 4)) Info(TEXT("walk2"));
		if (At(3, 5)) { C->ServerShout(); }
		if (At(4, 30)) Info(TEXT("mid"));
		if (At(5, 48)) { Info(TEXT("late")); Shot(TEXT("2_pozdeji")); }
		if (At(6, 60)) { Info(TEXT("end")); }
		if (At(7, 63)) UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
	}
}
