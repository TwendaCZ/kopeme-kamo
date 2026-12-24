#include "Kop.h"
#include "Components/SphereComponent.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Modules/ModuleManager.h"
#include "Net/UnrealNetwork.h"
#include "Async/Async.h"
#include "OnlineSubsystem.h"
#include "GameFramework/GameSession.h"
#include "Interfaces/OnlineIdentityInterface.h"
#include "Sound/SoundAttenuation.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, KopemeKamo, "KopemeKamo");

static const TCHAR* MountainSlot(bool bDuel, int Index)
{
	if (bDuel) return Index ? TEXT("Duel_v1_recovery") : TEXT("Duel_v1");
	return Index ? TEXT("Hora_v1_recovery") : TEXT("Hora_v1");
}

void UKopGameInstance::Init()
{
	Super::Init();
	Atten = NewObject<USoundAttenuation>(this);
	Atten->Attenuation.bAttenuate = true;
	Atten->Attenuation.bSpatialize = true;
	Atten->Attenuation.AttenuationShapeExtents = FVector(250);
	Atten->Attenuation.FalloffDistance = 2600;
	GConfig->GetString(TEXT("Kopeme"), TEXT("Name"), PlayerName, GGameUserSettingsIni);
	GConfig->GetString(TEXT("Kopeme"), TEXT("IP"), LastIP, GGameUserSettingsIni);
	if (PlayerName.IsEmpty()) PlayerName = TEXT("Kopáč");
	if (GEngine)
	{
		GEngine->OnNetworkFailure().AddWeakLambda(this, [this](UWorld*, UNetDriver*, ENetworkFailure::Type T, const FString& E)
		{
			NetError = T == ENetworkFailure::ConnectionLost || T == ENetworkFailure::ConnectionTimeout ? TEXT("Spojení se ztratilo nebo hostitel neodpovídá. Zkontroluj kód a jestli má kámoš hru zapnutou.") : FString(TEXT("Chyba spojení: ")) + E;
		});
		GEngine->OnTravelFailure().AddWeakLambda(this, [this](UWorld*, ETravelFailure::Type, const FString& E) { NetError = FString(TEXT("Nepovedlo se připojit: ")) + E; });
	}
}

// Po prvnim spusteni umi priprava grafiky zdrzet vypnuti i o minutu. Ulozeno uz je, tak to po chvili utnu.
void UKopGameInstance::Shutdown()
{
	Super::Shutdown();
#if !WITH_EDITOR
	if (IsEngineExitRequested()) Async(EAsyncExecution::Thread, [] { FPlatformProcess::Sleep(6); FPlatformMisc::RequestExit(true); });
#endif
}

void UKopGameInstance::SavePrefs()
{
	if (FParse::Param(FCommandLine::Get(), TEXT("KopNoSave"))) return;
	GConfig->SetString(TEXT("Kopeme"), TEXT("Name"), *PlayerName, GGameUserSettingsIni);
	GConfig->SetString(TEXT("Kopeme"), TEXT("IP"), *LastIP, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

static FString UrlName(FString N)
{
	for (const TCHAR* Bad : { TEXT("?"), TEXT("="), TEXT("&"), TEXT("#"), TEXT("/"), TEXT(":"), TEXT("%") }) N.ReplaceInline(Bad, TEXT(""));
	N.TrimStartAndEndInline();
	return N.IsEmpty() ? FString(TEXT("Kopac")) : N.Left(16).Replace(TEXT(" "), TEXT("_"));
}

// ---- pripojeni pres kod: 32 bitu cisla Steam uctu + 3 kontrolni bity = 7 znaku

static const FString CodeAbc = TEXT("ABCDEFGHJKLMNPQRSTUVWXYZ23456789");
constexpr uint64 SteamBase = 76561197960265728ull;
static uint64 CodeCheck(uint64 A) { uint64 X = A * 2654435761ull; X ^= X >> 17; return (X ^ (X >> 7)) & 7; }

static FUniqueNetIdPtr SteamUser()
{
	IOnlineSubsystem* S = IOnlineSubsystem::Get(STEAM_SUBSYSTEM);
	const IOnlineIdentityPtr I = S ? S->GetIdentityInterface() : nullptr;
	return I.IsValid() && I->GetLoginStatus(0) == ELoginStatus::LoggedIn ? I->GetUniquePlayerId(0) : nullptr;
}

bool UKopGameInstance::SteamReady() const { const FUniqueNetIdPtr U = SteamUser(); return U.IsValid() && U->IsValid(); }
FString UKopGameInstance::MyCode() const { const FUniqueNetIdPtr U = SteamUser(); return U.IsValid() ? MakeCode(FCString::Strtoui64(*U->ToString(), nullptr, 10)) : FString(); }

FString UKopGameInstance::MakeCode(uint64 Id)
{
	if (Id < SteamBase) return FString();
	const uint64 A = (Id - SteamBase) & 0xFFFFFFFFull;
	uint64 V = (A << 3) | CodeCheck(A);
	FString S;
	for (int32 i = 0; i < 7; ++i) { S = FString::Chr(CodeAbc[int32(V & 31)]) + S; V >>= 5; }
	return S.Left(4) + TEXT("-") + S.Right(3);
}

bool UKopGameInstance::ReadCode(const FString& In, uint64& Id)
{
	uint64 V = 0;
	int32 N = 0;
	for (TCHAR C : In.ToUpper())
	{
		if (C == TEXT('-') || FChar::IsWhitespace(C)) continue;
		int32 K;
		if (!CodeAbc.FindChar(C, K)) return false;
		V = (V << 5) | uint64(K);
		++N;
	}
	const uint64 A = V >> 3;
	if (N != 7 || CodeCheck(A) != (V & 7)) return false;
	Id = SteamBase + A;
	return true;
}

void UKopGameInstance::UseSteamDriver(bool bSteam)
{
	for (FNetDriverDefinition& D : GEngine->NetDriverDefinitions)
		if (D.DefName == NAME_GameNetDriver) D.DriverClassName = bSteam ? FName(TEXT("/Script/SteamSockets.SteamSocketsNetDriver")) : FName(TEXT("/Script/OnlineSubsystemUtils.IpNetDriver"));
}

bool UKopGameInstance::HasSave(bool bDuel)
{
	for (int i=0; i<2; ++i)
		if (UGameplayStatics::DoesSaveGameExist(MountainSlot(bDuel,i),0)) return true;
	return false;
}

void UKopGameInstance::Host(bool bContinue, bool bDuel)
{
	bDuelSlot = bDuel;
	NetError.Reset();
	// Select the latest valid snapshot before leaving the menu. A failed
	// Continue must never travel into a fresh world and overwrite the save.
	PendingSave = nullptr;
	LastRevision = 0;
	NextSlot = 0;
	for (int32 i=0; i<2; ++i)
	{
		if (!UGameplayStatics::DoesSaveGameExist(MountainSlot(bDuelSlot,i),0)) continue;
		UKopSave* File = Cast<UKopSave>(UGameplayStatics::LoadGameFromSlot(MountainSlot(bDuelSlot,i),0));
		if (!File || !File->Run.Valid() || !File->WestRun.Valid(bDuelSlot ? 1 : 0) ||
			File->EastSpawn.ContainsNaN() || File->WestSpawn.ContainsNaN() || File->CartPos.ContainsNaN() || File->WestCart.ContainsNaN() ||
			File->Revision < 0 || File->Revision >= MAX_int64-1) continue;
		if (PendingSave && File->Revision <= LastRevision) continue;
		PendingSave = File;
		LastRevision = File->Revision;
		NextSlot = 1-i;
	}
	if (!bContinue) PendingSave = nullptr;
	else if (!PendingSave)
	{
		NetError = TEXT("Pozici ani zálohu se nepodařilo načíst. Oba soubory zůstaly beze změny.");
		if (AKopPC* PC = Cast<AKopPC>(GetFirstLocalPlayerController())) PC->OpenMenu(3);
		return;
	}
	SavePrefs();
	UseSteamDriver(!bLan && SteamReady());
	UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/Dul"), true, FString::Printf(TEXT("listen?Kopac=%s"), *UrlName(PlayerName)));
}

void UKopGameInstance::Join(const FString& IP)
{
	LastIP = IP.TrimStartAndEnd();
	NetError.Reset();
	SavePrefs();
	FString To = LastIP;
	const bool bIp = LastIP.Contains(TEXT(".")) || LastIP.Contains(TEXT(":"));
	if (!bIp)
	{
		uint64 Id = 0;
		if (!ReadCode(LastIP, Id)) NetError = TEXT("Tenhle kód neexistuje, zkontroluj překlepy. Má 7 znaků, třeba ABCD-EFG.");
		else if (!SteamReady()) NetError = TEXT("Na připojení přes kód musí běžet Steam. Zapni ho, přihlas se a spusť hru znovu.");
		else if (MakeCode(Id) == MyCode()) NetError = TEXT("To je tvůj vlastní kód. Pošli ho kámošovi, ať ho zadá on.");
		To = FString::Printf(TEXT("steam.%llu:7777"), Id);
	}
	APlayerController* PC = GetFirstLocalPlayerController();
	if (!NetError.IsEmpty()) { if (AKopPC* K = Cast<AKopPC>(PC)) K->OpenMenu(3); return; }
	UseSteamDriver(!bIp);
	if (PC) PC->ClientTravel(FString::Printf(TEXT("%s?Kopac=%s"), *To, *UrlName(PlayerName)), TRAVEL_Absolute);
}

// ------------------------------------------------------------------ stav
AKopState* AKopState::Get(const UObject* C) { return C && C->GetWorld() ? C->GetWorld()->GetGameState<AKopState>() : nullptr; }

void AMountainSide::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMountainSide, Lane);
	DOREPLIFETIME(AMountainSide, Run);
	DOREPLIFETIME(AMountainSide, CartPos);
	DOREPLIFETIME(AMountainSide, bReturning);
}

void AMountainSide::Changed()
{
	Refresh();
	ForceNetUpdate();
}

void AMountainSide::MultiToast_Implementation(const FString& Msg, uint8 Tone) {
	AKopPC* PC = Cast<AKopPC>(GetWorld()->GetFirstPlayerController());
	if (PC && PC->Ch() && PC->Ch()->Side == Lane)
		if (AKopHUD* H = AKopHUD::Get(this)) H->Toast(Msg,Tone);
}
void AMountainSide::MultiSfx_Implementation(FName Snd, FVector_NetQuantize Loc, float Vol, float Pitch) { Kop::Sfx(this, *Snd.ToString(), Mountain::WorldPoint(Loc,Lane), Vol, Pitch); }
void AMountainSide::MultiDebris_Implementation(FVector_NetQuantize Loc, FLinearColor Col, uint8 Count, float Size) { const FVector P = Mountain::WorldPoint(Loc,Lane); Kop::Debris(GetWorld(), P, Col, Count, Size, 260); Kop::Puff(GetWorld(), P, Col * 1.6f, 1, .35f, .6f); }

AKopGameMode::AKopGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = AKopChar::StaticClass();
	PlayerControllerClass = AKopPC::StaticClass();
	GameStateClass = AKopState::StaticClass();
	HUDClass = AKopHUD::StaticClass();
}

AKopGameMode* AKopGameMode::Get(const UObject* C) { return C && C->GetWorld() ? C->GetWorld()->GetAuthGameMode<AKopGameMode>() : nullptr; }
FString AKopGameMode::InitNewPlayer(APlayerController* PC, const FUniqueNetIdRepl& Id, const FString& Options, const FString& Portal) 
{
	// Steam nebo Windows by jinak vnutily vlastni jmeno (treba jmeno pocitace), plati to z menu
	const FString E = Super::InitNewPlayer(PC, Id, Options, Portal);
	const FString N = UGameplayStatics::ParseOption(Options, TEXT("Kopac")).Left(16).Replace(TEXT("_"), TEXT(" "));
	if (PC && PC->PlayerState && !N.IsEmpty()) PC->PlayerState->SetPlayerName(N);
	return E;
}

void AKopGameMode::InitGameState()
{
	Super::InitGameState();
	bMenu = GetWorld()->GetMapName().Contains(TEXT("Menu"));
	UKopGameInstance* GI = GetGameInstance<UKopGameInstance>();
	AKopState* G = GetGameState<AKopState>();
	for (int32 Lane=0; Lane<2; ++Lane)
	{
		AMountainSide* M = GetWorld()->SpawnActor<AMountainSide>(
			Mountain::WorldPoint(FVector::ZeroVector,Lane), FRotator(0,Lane ? 180 : 0,0));
		M->Lane = Lane;
		if (Lane) G->West = M; else G->East = M;
	}
	if (!bMenu && GI && GI->PendingSave)
	{
		const UKopSave* File = GI->PendingSave;
		G->East->Run = File->Run;
		G->East->CartPos = File->CartPos;
		G->East->bReturning = File->bReturning;
		G->West->Run = File->WestRun;
		// Lower rank thresholds can promote a returning team without losing XP.
		G->East->Run.GainXP(0);
		G->West->Run.GainXP(0);
		G->West->CartPos = File->WestCart;
		G->West->bReturning = File->bWestReturning;
		G->bRace = File->bRace;
		G->Winner = File->Winner;
		G->EastWins = File->EastWins;
		G->WestWins = File->WestWins;
		G->RaceSeconds = File->RaceSeconds;
		G->BestSeconds = File->BestSeconds;
		DuelSpawn[0] = File->EastSpawn;
		DuelSpawn[1] = File->WestSpawn;
		GI->PendingSave = nullptr;
	}
	if (!bMenu && GI && GI->bDuelSlot)
	{
		G->bRace = true;
		G->StartIn = -1;
	}
}

void AKopGameMode::RestartPlayer(AController* C)
{
	if (bMenu || !C) return;
	AKopState* G = GetGameState<AKopState>();
	int TeamSize[2] = {};
	for (TActorIterator<AKopChar> It(GetWorld()); It; ++It)
		if (It->GetController()) ++TeamSize[It->Side];
	const bool bDuel = GetGameInstance<UKopGameInstance>()->bDuelSlot;
	const int Team = C->IsLocalController() || (!bDuel && TeamSize[0] < TeamSize[1]) ? 0 : 1;
	const int32 Ix = bDuel ? Team : (C->IsLocalController() ? 0 : NextColor++);
	const FRotator Facing(0,Team ? 180 : 0,0);
	const FVector Start = Mountain::WorldPoint(bDuel ? DuelSpawn[Team] : FVector(-95, TeamSize[Team]*96,100),Team);
	APawn* P = SpawnDefaultPawnAtTransform(C,FTransform(Facing,Start));
	if (!P) return;
	if (AKopChar* K = Cast<AKopChar>(P)) { K->ColorIx = Ix; K->Side = Team; }
	C->SetPawn(P);
	FinishRestartPlayer(C,Facing);
	if (AKopChar* K = Cast<AKopChar>(P)) K->OnRep_Color();
	if (Team && !G->bRace)
	{
		G->bRace = true;
		G->MultiToast(TEXT("Závod! Kdo první vyjde ze svého tunelu, vyhrává."),1);
	}
	if (AKopPC* PC = Cast<AKopPC>(C))
		PC->ClientToast(Team ? TEXT("Západ  /  oranžový tunel") : TEXT("Východ  /  modrý tunel"),1);
}

void AKopGameMode::Remember(AKopChar* Player)
{
	if (!Player || !GetGameInstance<UKopGameInstance>()->bDuelSlot) return;
	const int Team = Player->Side;
	const FVector Local = Mountain::WorldPoint(Player->GetActorLocation(),Team);
	// A return from the rival tunnel or from on top of the scale starts beside the depot.
	DuelSpawn[Team] = FVector(FMath::Clamp(Local.X,-145.,4460.), FMath::Clamp(Local.Y,-230.,230.),100);
}

void AKopGameMode::Logout(AController* C)
{
	if (AKopState* G = GetGameState<AKopState>())
	{
		G->Votes = 0;
		const UKopGameInstance* GI = GetGameInstance<UKopGameInstance>();
		if (GI && GI->bDuelSlot) G->StartIn = -1;
	}
	Super::Logout(C);
}

void AKopGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& Id, FString& Error)
{
	// jeden muze mit zapnuty Steam a druhy ne (hra po Wi-Fi), proto tady typ uctu nekontroluju
	Error = GameSession->ApproveLogin(Options);
	const UKopGameInstance* GI = GetGameInstance<UKopGameInstance>();
	if (GI && GI->bDuelSlot && GetNumPlayers() >= 2) Error = TEXT("Závod už má oba hráče.");
}

void AKopGameMode::Tick(float Dt)
{
	Super::Tick(Dt);
	if (bMenu) return;
	if (AKopState* G = GetGameState<AKopState>())
	{
		if (G->Locked()) G->UpdateStart();
		if (G->bRace && !G->Locked())
		{
			if (G->Winner < 0 && (G->RaceFraction += Dt) >= 1.f)
			{
				const int Seconds = int(G->RaceFraction);
				G->RaceSeconds += Seconds;
				G->RaceFraction -= Seconds;
			}
			G->FinishRace();
		}
	}
	if ((SaveT += Dt) >= 30) Save();
}

bool AKopGameMode::Save()
{
	SaveT = 0;
	if (bMenu || FParse::Param(FCommandLine::Get(), TEXT("KopNoSave"))) return true;
	AKopState* G = GetGameState<AKopState>();
	UKopGameInstance* GI = GetGameInstance<UKopGameInstance>();
	if (!G || !GI || !IsValid(G->East) || !IsValid(G->West)) return false;
	UKopSave* File = NewObject<UKopSave>();
	File->Revision = GI->LastRevision+1;
	File->Run = G->East->Run;
	File->CartPos = G->East->CartPos;
	File->bReturning = G->East->bReturning;
	File->WestRun = G->West->Run;
	File->WestCart = G->West->CartPos;
	File->bWestReturning = G->West->bReturning;
	File->bRace = G->bRace;
	File->Winner = G->Winner;
	File->EastWins = G->EastWins;
	File->WestWins = G->WestWins;
	File->RaceSeconds = G->RaceSeconds;
	File->BestSeconds = G->BestSeconds;
	if (GI->bDuelSlot)
	{
		for (TActorIterator<AKopChar> It(GetWorld()); It; ++It)
			if (It->GetController()) Remember(*It);
		File->EastSpawn = DuelSpawn[0];
		File->WestSpawn = DuelSpawn[1];
	}
	// In the duel the guest owns a permanent lane. Public co-op guest IDs are temporary.
	for (FMountainRun* R : {&File->Run,&File->WestRun})
		for (FMountainClod& D : R->Dirt)
			if (D.Carrier > 0 && D.Carrier != Mountain::HaulerId && !GI->bDuelSlot) D.Carrier = -1;
	if (!File->Run.Valid() || !File->WestRun.Valid(GI->bDuelSlot ? 1 : 0) || !UGameplayStatics::SaveGameToSlot(File,MountainSlot(GI->bDuelSlot,GI->NextSlot),0))
	{
		G->MultiToast(TEXT("Uložení se nezdařilo. Zkus to znovu."),2);
		return false;
	}
	GI->LastRevision = File->Revision;
	GI->NextSlot = 1-GI->NextSlot;
	return true;
}
