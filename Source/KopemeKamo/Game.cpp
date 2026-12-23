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

static const TCHAR* SaveSlot = TEXT("Hora_v1");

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

bool UKopGameInstance::HasSave() { return UGameplayStatics::DoesSaveGameExist(SaveSlot, 0); }

void UKopGameInstance::Host(bool bContinue)
{
	bLoad = bContinue;
	NetError.Reset();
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

void AKopState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKopState, Run);
}

void AKopState::Changed()
{
	Refresh();
	ForceNetUpdate();
}

void AKopState::MultiToast_Implementation(const FString& Msg, uint8 Tone) { if (AKopHUD* H = AKopHUD::Get(this)) H->Toast(Msg, Tone); }
void AKopState::MultiSfx_Implementation(FName Snd, FVector_NetQuantize Loc, float Vol, float Pitch) { Kop::Sfx(this, *Snd.ToString(), Loc, Vol, Pitch); }
void AKopState::MultiDebris_Implementation(FVector_NetQuantize Loc, FLinearColor Col, uint8 Count, float Size) { Kop::Debris(GetWorld(), Loc, Col, Count, Size, 260); Kop::Puff(GetWorld(), Loc, Col * 1.6f, 1, .35f, .6f); }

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
	if (!bMenu && GI && GI->bLoad)
	{
		UKopSave* Loaded = Cast<UKopSave>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0));
		if (Loaded && Loaded->Run.Valid())
			GetGameState<AKopState>()->Run = Loaded->Run;
	}
}

void AKopGameMode::RestartPlayer(AController* C)
{
	if (bMenu || !C) return;
	const int32 Ix = NextColor++;
	APawn* P = SpawnDefaultPawnAtTransform(C, FTransform(FRotator::ZeroRotator, FVector(180, (Ix % 4 == 3 ? -95 : (Ix % 4) * 95), 100)));
	if (!P) return;
	if (AKopChar* K = Cast<AKopChar>(P)) K->ColorIx = Ix;
	C->SetPawn(P);
	FinishRestartPlayer(C, FRotator::ZeroRotator);
	if (AKopChar* K = Cast<AKopChar>(P)) K->OnRep_Color();
	if (Ix > 0 && C->PlayerState) GetGameState<AKopState>()->MultiToast(FString::Printf(TEXT("%s se přidal!"), *C->PlayerState->GetPlayerName()), 1);
}

void AKopGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& Id, FString& Error)
{
	// jeden muze mit zapnuty Steam a druhy ne (hra po Wi-Fi), proto tady typ uctu nekontroluju
	Error = GameSession->ApproveLogin(Options);
}

void AKopGameMode::Logout(AController* C)
{
	if (AKopChar* K = C ? Cast<AKopChar>(C->GetPawn()) : nullptr)
	{
		if (AKopState* G = GetGameState<AKopState>())
		{
			for (FMountainClod& D : G->Run.Dirt)
				if (D.Carrier == K->ColorIx) D.Carrier = -1;
			G->Changed();
		}
	}
	Super::Logout(C);
}

void AKopGameMode::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bMenu && (SaveT += Dt) >= 30) Save();
}

void AKopGameMode::Save()
{
	SaveT = 0;
	AKopState* G = GetGameState<AKopState>();
	if (bMenu || !G || FParse::Param(FCommandLine::Get(), TEXT("KopNoSave"))) return;
	UKopSave* File = NewObject<UKopSave>();
	File->Run = G->Run;
	// Session IDs are temporary. Return unsold loads to their original pickup spots.
	for (FMountainClod& D : File->Run.Dirt) D.Carrier = -1;
	if (!UGameplayStatics::SaveGameToSlot(File, SaveSlot, 0))
		G->MultiToast(TEXT("Uložení se nezdařilo."), 2);
}
