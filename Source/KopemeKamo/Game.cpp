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

static const TCHAR* SaveSlot = TEXT("Dul");

// ------------------------------------------------------------------ data

int32 Kop::Value(uint8 C)
{
	static const int32 Base[3] = { 3, 6, 16 };
	static const float Mul[4] = { 1, 1.5f, 2.5f, 4 };
	return FMath::RoundToInt(Base[FMath::Min(2, int32(OreOf(C)))] * Mul[StageOf(C) & 3]);
}

FLinearColor Kop::OreColor(EOre O)
{
	switch (O)
	{
	case EOre::Coal: return FLinearColor(.028f, .026f, .032f);
	case EOre::Copper: return FLinearColor(.85f, .26f, .07f);
	default: return FLinearColor(.50f, .58f, .72f);
	}
}

FString Kop::ItemName(uint8 C)
{
	static const TCHAR* N[3] = { TEXT("Uhlí"), TEXT("Měď"), TEXT("Železo") };
	static const TCHAR* S[4] = { TEXT(""), TEXT(" (drcené)"), TEXT(" (ingot)"), TEXT(" (čistý ingot)") };
	return FString(N[FMath::Min(2, int32(OreOf(C)))]) + S[StageOf(C) & 3];
}

const TCHAR* Kop::PickName(int32 L)
{
	static const TCHAR* N[3] = { TEXT("Tupá lžička"), TEXT("Rezavý krumpáč"), TEXT("Ocelák") };
	return N[FMath::Clamp(L, 0, 2)];
}

const TCHAR* Kop::HeldName(int32 H)
{
	static const TCHAR* N[8] = { TEXT(""), TEXT("Pás"), TEXT("Drtič"), TEXT("Pec"), TEXT("Vrták"), TEXT("Podpěra"), TEXT("Lampa"), TEXT("Dynamit") };
	return N[H & 7];
}

const TArray<FShopRow>& Kop::Shop()
{
	static const TArray<FShopRow> R = {
		{ TEXT("Lepší nástroj"), TEXT("Větší díry a tvrdší skála"), -1, 0, int32(ELvl::Pick), { 30, 320 } },
		{ TEXT("Větší krosna"), TEXT("O 3 kousky víc na záda"), -1, 0, int32(ELvl::Bag), { 40, 140, 400 } },
		{ TEXT("Lepší čmuchadlo"), TEXT("Ucítí rudu z větší dálky"), -1, 0, int32(ELvl::Scan), { 60, 200 } },
		{ TEXT("Motor do vrtáků"), TEXT("Všechny vrtáky zrychlí"), -1, 0, int32(ELvl::Drill), { 250, 700 } },
		{ TEXT("Rychlejší boty"), TEXT("Pro kopáče, co nestíhá"), -1, 0, int32(ELvl::Boots), { 50, 180 } },
		{ TEXT("Pásy (6 ks)"), TEXT("Vozí rudu po dvorku"), int32(EKind::Belt), 6, -1, { 12 } },
		{ TEXT("Drtič"), TEXT("Drcená ruda stojí 1,5× víc"), int32(EKind::Crusher), 1, -1, { 110 } },
		{ TEXT("Pec"), TEXT("Z rudy ingoty, topí se uhlím"), int32(EKind::Furnace), 1, -1, { 80 } },
		{ TEXT("Vrták"), TEXT("Těží sám. Patří na bohatou žílu"), int32(EKind::Drill), 1, -1, { 130 } },
		{ TEXT("Podpěry (2 ks)"), TEXT("Drží strop na patře 2"), int32(EKind::Support), 2, -1, { 20 } },
		{ TEXT("Lampy (3 ks)"), TEXT("Ať je dole útulno"), int32(EKind::Lamp), 3, -1, { 10 } },
		{ TEXT("Dynamit (2 ks)"), TEXT("Velká díra. Nestůj u toho"), int32(EKind::Tnt), 2, -1, { 16 } },
		{ TEXT("Šachta k patru 3"), TEXT("CÍL: tady tahle verze končí"), -2, 0, -1, { 3000 } },
	};
	return R;
}

float Kop::FloorZ(int32 F) { return F <= 0 ? 0 : (F == 1 ? Floor1 : Floor2); }
FVector Kop::CellPos(FIntPoint C) { return FVector(C.X * Cell, C.Y * Cell, 0); }
FIntPoint Kop::CellAt(FVector P) { return FIntPoint(FMath::RoundToInt32(P.X / Cell), FMath::RoundToInt32(P.Y / Cell)); }
bool Kop::YardCell(FIntPoint C) { return C.X >= -8 && C.X <= 4 && C.Y >= -4 && C.Y <= 4; }

// ------------------------------------------------------------------ instance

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

AKopState::AKopState()
{
	Items.SetNumZeroed(NumItems);
	Lvls.SetNumZeroed(NumLvls);
}

AKopState* AKopState::Get(const UObject* C) { return C && C->GetWorld() ? C->GetWorld()->GetGameState<AKopState>() : nullptr; }

void AKopState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKopState, Money);
	DOREPLIFETIME(AKopState, Earned);
	DOREPLIFETIME(AKopState, Items);
	DOREPLIFETIME(AKopState, Lvls);
	DOREPLIFETIME(AKopState, bFloor2);
	DOREPLIFETIME(AKopState, bWon);
	DOREPLIFETIME(AKopState, Alarm);
}

void AKopState::MultiToast_Implementation(const FString& Msg, uint8 Tone) { if (AKopHUD* H = AKopHUD::Get(this)) H->Toast(Msg, Tone); }
void AKopState::MultiSfx_Implementation(FName Snd, FVector_NetQuantize Loc, float Vol, float Pitch) { Kop::Sfx(this, *Snd.ToString(), Loc, Vol, Pitch); }
void AKopState::MultiDebris_Implementation(FVector_NetQuantize Loc, FLinearColor Col, uint8 Count, float Size) { Kop::Debris(GetWorld(), Loc, Col, Count, Size, 260); Kop::Puff(GetWorld(), Loc, Col * 1.6f, 1, .35f, .6f); }
void AKopState::MultiPop_Implementation(FVector_NetQuantize Loc, const FString& Msg, FLinearColor Col) { if (AKopHUD* H = AKopHUD::Get(this)) H->Pops.Add({ Msg, Loc, Col, 0 }); }

static void ShakeNear(const UObject* C, FVector P, float Amt, float R)
{
	if (APlayerController* PC = C->GetWorld()->GetFirstPlayerController())
		if (AKopChar* Ch = Cast<AKopChar>(PC->GetPawn())) Ch->Shake = FMath::Max(Ch->Shake, Amt * FMath::Clamp(1.4f - float(FVector::Dist(Ch->GetActorLocation(), P)) / R, 0.f, 1.f));
}

void AKopState::MultiBoom_Implementation(FVector_NetQuantize Loc)
{
	Kop::Sfx(this, TEXT("S_Boom"), Loc, 1, 0);
	Kop::Debris(GetWorld(), Loc, FLinearColor(.28f, .2f, .14f), 26, 15, 700);
	Kop::Puff(GetWorld(), Loc, FLinearColor(1.f, .5f, .15f), 4, 1.6f, .45f);
	Kop::Puff(GetWorld(), Loc, FLinearColor(.3f, .26f, .22f), 8, 2.f, 2.4f);
	ShakeNear(this, Loc, 1.6f, 1800);
}

void AKopState::MultiCave_Implementation(FVector_NetQuantize Loc, uint8 Phase)
{
	if (Phase == 0)
	{
		Kop::Sfx(this, TEXT("S_Rumble"), Loc, 1, 1);
		Kop::Puff(GetWorld(), Loc, FLinearColor(.35f, .37f, .42f), 7, 1.1f, 3);
		ShakeNear(this, Loc, 1.f, 1500);
	}
	else
	{
		Kop::Sfx(this, TEXT("S_Boom"), Loc, .9f, .8f);
		for (int32 i = 0; i < 4; ++i) Kop::Debris(GetWorld(), Loc + FVector(FMath::FRandRange(-190.f, 190.f), FMath::FRandRange(-190.f, 190.f), -20), FLinearColor(.17f, .21f, .29f), 10, 30, 190);
		Kop::Puff(GetWorld(), Loc - FVector(0, 0, 180), FLinearColor(.35f, .37f, .42f), 9, 2.f, 2.6f);
		ShakeNear(this, Loc, 1.8f, 1500);
	}
}

// ------------------------------------------------------------------ pravidla (jen server)

AKopGameMode::AKopGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = AKopChar::StaticClass();
	PlayerControllerClass = AKopPC::StaticClass();
	GameStateClass = AKopState::StaticClass();
	HUDClass = AKopHUD::StaticClass();
}

AKopGameMode* AKopGameMode::Get(const UObject* C) { return C && C->GetWorld() ? C->GetWorld()->GetAuthGameMode<AKopGameMode>() : nullptr; }
AMachine* AKopGameMode::At(FIntPoint C) const { const TWeakObjectPtr<AMachine>* M = Grid.Find(C); return M ? M->Get() : nullptr; }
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
	if (!bMenu && GI && GI->bLoad) Loaded = Cast<UKopSave>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0));
	World = GetWorld()->SpawnActor<AWorldGen>();
	World->Generate(bMenu ? 4242 : (Loaded ? Loaded->Seed : FMath::RandRange(1, 999999)));
	if (Loaded)
	{
		World->Ops = Loaded->Digs;
		World->ApplyOps(Loaded->Digs);
		World->Dead = Loaded->Dead;
		World->OnRep_Dead();
	}
}

void AKopGameMode::StartPlay()
{
	Super::StartPlay();
	UWorld* W = GetWorld();
	auto Fix = [&](EKind K, FVector L, float Yaw, uint8 Dir = 0) { AMachine* M = AMachine::Spawn(W, K, L, FRotator(0, Yaw, 0), Dir); M->bFixed = true; return M; };
	Outlet = Fix(EKind::Outlet, Kop::CellPos({ 4, 3 }), 180, 2);
	Fix(EKind::Seller, Kop::CellPos({ -5, 3 }), 0);
	Fix(EKind::Shop, FVector(-130, -760, 0), 90);
	Fix(EKind::LiftCall, FVector(625, -160, 0), 180);
	for (int32 f = 1; f <= 2; ++f)
	{
		Fix(EKind::Hopper, FVector(Kop::Shaft.X - 330, 330, Kop::FloorZ(f) - 4), 0);
		Fix(EKind::LiftCall, FVector(Kop::Shaft.X - 270, -215, Kop::FloorZ(f) - 4), 180);
	}
	W->SpawnActor<ALift>(FVector(Kop::Shaft.X, 0, 0), FRotator::ZeroRotator);
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	W->SpawnActor<ACart>(Loaded && !Loaded->Cart.IsZero() ? Loaded->Cart + FVector(0, 0, 20) : FVector(330, -190, 60), FRotator::ZeroRotator, P);
	AKopState* G = GetGameState<AKopState>();
	if (Loaded)
	{
		G->Money = Loaded->Money; G->Earned = Loaded->Earned; G->bFloor2 = Loaded->bFloor2; G->bWon = Loaded->bWon;
		if (Loaded->Items.Num() == NumItems) G->Items = Loaded->Items;
		if (Loaded->Lvls.Num() == NumLvls) G->Lvls = Loaded->Lvls;
		for (const FSavedMachine& M : Loaded->Machines) if (M.Kind < NumItems) AMachine::Spawn(W, EKind(M.Kind), M.Loc, M.Rot, M.Dir, M.Node, M.Height);
	}
	else if (!bMenu)
	{
		G->Items[int32(EKind::Belt)] = 4;
		G->Items[int32(EKind::Lamp)] = 3;
	}
	else
	{
		for (int32 x = 3; x > -5; --x) AMachine::Spawn(W, x == 1 ? EKind::Crusher : (x == -2 ? EKind::Furnace : EKind::Belt), Kop::CellPos({ x, 3 }), FRotator(0, 180, 0), 2);
	}
}

void AKopGameMode::RestartPlayer(AController* C)
{
	if (bMenu || !C) return;
	const int32 Ix = NextColor++;
	APawn* P = SpawnDefaultPawnAtTransform(C, FTransform(FRotator::ZeroRotator, FVector(-300, (Ix % 4) * 120, 110)));
	if (!P) return;
	if (AKopChar* K = Cast<AKopChar>(P)) K->ColorIx = Ix % 4;
	C->SetPawn(P);
	FinishRestartPlayer(C, FRotator::ZeroRotator);
	if (AKopChar* K = Cast<AKopChar>(P)) K->OnRep_Color();
	if (Ix > 0 && C->PlayerState) GetGameState<AKopState>()->MultiToast(FString::Printf(TEXT("%s sfáral do party!"), *C->PlayerState->GetPlayerName()), 1);
}

void AKopGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& Id, FString& Error)
{
	// jeden muze mit zapnuty Steam a druhy ne (hra po Wi-Fi), proto tady typ uctu nekontroluju
	Error = GameSession->ApproveLogin(Options);
}

void AKopGameMode::Logout(AController* C)
{
	if (AKopChar* K = C ? Cast<AKopChar>(C->GetPawn()) : nullptr)
		for (uint8 B : K->Bag) AItem::Spawn(GetWorld(), B, K->GetActorLocation(), FMath::VRand() * 100);
	Super::Logout(C);
}

void AKopGameMode::SendUp(uint8 Code, float Delay)
{
	if (Hoist.Num() < 200) Hoist.Add({ Code, float(GetWorld()->GetTimeSeconds()) + Delay });
}

void AKopGameMode::Earn(int32 V, FVector Loc)
{
	AKopState* G = GetGameState<AKopState>();
	G->Money += V;
	G->Earned += V;
	G->MultiPop(Loc, FString::Printf(TEXT("+%d Kč"), V), FLinearColor(1, .8f, .2f));
	G->MultiSfx(TEXT("S_Coin"), Loc, .5f, FMath::FRandRange(.95f, 1.1f));
}

bool AKopGameMode::Buy(int32 Row, AKopPC* PC)
{
	AKopState* G = GetGameState<AKopState>();
	if (!Kop::Shop().IsValidIndex(Row)) return false;
	const FShopRow& R = Kop::Shop()[Row];
	const int32 L = R.Lvl >= 0 ? G->Lvls[R.Lvl] : 0;
	if (R.Lvl >= 0 && L >= R.Price.Num()) return false;
	if (R.Item == -2 && G->bWon) return false;
	const int32 Cost = R.Price[R.Lvl >= 0 ? L : 0];
	if (G->Money < Cost) { if (PC) PC->ClientToast(TEXT("Na to nemáte. Franta na dluh nedává."), 2); return false; }
	G->Money -= Cost;
	if (R.Lvl >= 0) G->Lvls[R.Lvl]++;
	else if (R.Item >= 0) G->Items[R.Item] += R.Count;
	else
	{
		G->bWon = true;
		G->MultiToast(TEXT("DOKÁZALI JSTE TO! Šachta k patru 3 je zaplacená. Zlato čeká v další verzi hry."), 3);
		for (TActorIterator<AKopChar> It(GetWorld()); It; ++It) { It->Knock(FVector(0, 0, 900)); G->MultiSfx(TEXT("S_Win"), It->GetActorLocation(), 1, 1); }
	}
	for (TActorIterator<AMachine> It(GetWorld()); It; ++It) if (It->Kind == EKind::Shop) G->MultiSfx(TEXT("S_Buy"), It->GetActorLocation() + FVector(0, 0, 100), .7f, 1);
	return true;
}

bool AKopGameMode::Place(AKopChar* C, EKind Kind, FVector O, FVector Dir, uint8 Rot)
{
	AKopState* G = GetGameState<AKopState>();
	const int32 I = int32(Kind);
	if (I >= NumItems || G->Items[I] <= 0) return false;
	const FSpot S = FindSpot(C, Kind, O, Dir, Rot);
	if (!S.bOk) return false;
	G->Items[I]--;
	if (Kind == EKind::Tnt)
	{
		FActorSpawnParameters P;
		P.Owner = C;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ATnt* T = GetWorld()->SpawnActor<ATnt>(O + Dir * 60, Dir.Rotation(), P)) T->Body->SetPhysicsLinearVelocity(Dir * 620 + FVector(0, 0, 160) + C->GetVelocity() * .5f);
		return true;
	}
	AMachine::Spawn(GetWorld(), Kind, S.Loc, S.Rot, Rot & 3, S.Node, S.Height);
	G->MultiSfx(TEXT("S_Pop"), S.Loc, 1, .6f);
	G->MultiDebris(S.Loc + FVector(0, 0, 10), FLinearColor(.3f, .22f, .15f), 4, 4);
	return true;
}

void AKopGameMode::Explode(FVector P, AKopChar* By)
{
	AKopState* G = GetGameState<AKopState>();
	G->MultiBoom(P);
	if (World->CanDig(P)) World->ServerDig(P, 235);
	for (int32 i = 0; i < World->Nodes.Num(); ++i)
	{
		const FNode& N = World->Nodes[i];
		if (!World->Alive(i) || N.bVein || N.bBig || FVector::Dist(N.Pos, P) > 270) continue;
		World->KillNode(i);
		for (int32 j = 0; j < 2; ++j) AItem::Spawn(GetWorld(), Kop::Code(N.Ore, 0), N.Pos, (N.Pos - P).GetSafeNormal() * 260 + FVector(0, 0, 260));
	}
	for (TActorIterator<AKopChar> It(GetWorld()); It; ++It)
	{
		const FVector D = It->GetActorLocation() - P;
		const float K = 1 - D.Size() / 560;
		if (K <= 0) continue;
		It->Knock(D.GetSafeNormal() * 1300 * K + FVector(0, 0, 500 + 600 * K));
		It->Hurt(75 * K, *It == By ? TEXT("stál u vlastního dynamitu.") : TEXT("stál moc blízko dynamitu."));
	}
	for (TActorIterator<ACart> It(GetWorld()); It; ++It) if (FVector::Dist(It->GetActorLocation(), P) < 450) { It->Vel += (It->GetActorLocation() - P).GetSafeNormal() * 700 + FVector(0, 0, 450); It->Spill(); }
	for (TActorIterator<AItem> It(GetWorld()); It; ++It) if (!It->Ride.bOn && FVector::Dist(It->GetActorLocation(), P) < 450) Cast<UPrimitiveComponent>(It->GetRootComponent())->AddImpulse((It->GetActorLocation() - P).GetSafeNormal() * 500 + FVector(0, 0, 300), NAME_None, true);
	for (TActorIterator<AMachine> It(GetWorld()); It; ++It)
		if (It->Kind == EKind::Drill && It->Rubble && FVector::Dist(It->GetActorLocation(), P) < 300) { It->Rubble = 0; It->OnRep_Rubble(); }
}

// Zaval: varovani a po trech vterinach strop. Podpera blizko ho udrzi.
void AKopGameMode::StartCave(FVector P)
{
	FHitResult H;
	if (GetWorld()->LineTraceSingleByChannel(H, P, P + FVector(0, 0, 800), ECC_WorldStatic)) P = H.ImpactPoint - FVector(0, 0, 20);
	AKopState* G = GetGameState<AKopState>();
	for (TActorIterator<AMachine> It(GetWorld()); It; ++It)
		if (It->Kind == EKind::Support && FVector::Dist2D(It->GetActorLocation(), P) < 560 && FMath::Abs(It->GetActorLocation().Z - P.Z) < 700)
		{
			AMachine* M = *It;
			G->MultiSfx(TEXT("S_Creak"), M->GetActorLocation(), 1, .8f);
			G->MultiDebris(M->GetActorLocation() + FVector(0, 0, M->Height), FLinearColor(.17f, .21f, .29f), 8, 7);
			if (--M->Hp == 0)
			{
				G->MultiToast(TEXT("Podpěra zachránila strop, ale praskla! Postavte novou."), 2);
				G->MultiDebris(M->GetActorLocation() + FVector(0, 0, 150), Kop::Wood, 14, 13);
				M->Destroy();
			}
			else G->MultiToast(TEXT("Zapraskalo to, ale podpěra strop udržela."), 1);
			return;
		}
	CaveAt = P;
	CaveFall = 3.2f;
	G->MultiCave(P, 0);
	G->MultiToast(TEXT("PATRO 2: STROP PADÁ! Utíkej!"), 2);
}

void AKopGameMode::DropCave()
{
	AKopState* G = GetGameState<AKopState>();
	G->MultiCave(CaveAt, 1);
	for (TActorIterator<AKopChar> It(GetWorld()); It; ++It)
	{
		const FVector D = It->GetActorLocation() - CaveAt;
		if (D.Size2D() < 270 && D.Z < 60 && D.Z > -620) { It->Knock(FVector(D.X, D.Y, 0).GetSafeNormal() * 420 + FVector(0, 0, 240)); It->Hurt(55, TEXT("chytal strop hlavou.")); }
	}
	for (TActorIterator<AMachine> It(GetWorld()); It; ++It)
		if (It->Kind == EKind::Drill && FVector::Dist2D(It->GetActorLocation(), CaveAt) < 420 && FMath::Abs(It->GetActorLocation().Z - CaveAt.Z) < 700) { It->Rubble = 6; It->OnRep_Rubble(); }
	for (int32 i = 0; i < 2; ++i) AItem::Spawn(GetWorld(), Kop::Code(EOre::Iron, 0), CaveAt - FVector(0, 0, 60), FMath::VRand() * 160);
}

void AKopGameMode::Tick(float Dt)
{
	Super::Tick(Dt);
	if (bMenu)
	{
		if ((StepT -= Dt) < 0) { StepT = 2.2f; SendUp(Kop::Code(FMath::RandBool() ? EOre::Copper : (FMath::RandBool() ? EOre::Coal : EOre::Iron), 0), 0); }
		return;
	}
	AKopState* G = GetGameState<AKopState>();
	// pripojenym posilam vykopany teren po davkach
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		if (AKopPC* PC = Cast<AKopPC>(It->Get()))
			for (int32 k = 0; k < 2 && PC->SnapSent >= 0; ++k)
			{
				TArray<FDigOp> Part;
				while (PC->SnapSent < World->Ops.Num() && Part.Num() < 150) Part.Add(World->Ops[PC->SnapSent++]);
				const bool bLast = PC->SnapSent >= World->Ops.Num();
				PC->ClientOps(Part, bLast);
				if (bLast) PC->SnapSent = -1;
			}

	TArray<FVector> Risk;
	int32 Buried = 0;
	for (TActorIterator<AKopChar> It(GetWorld()); It; ++It)
	{
		if (Kop::FloorOf(It->GetActorLocation().Z) != 2) continue;
		Risk.Add(It->GetActorLocation());
		if (!G->bFloor2 && It->GetActorLocation().Z < -1650)
		{
			G->bFloor2 = true;
			CaveT = 60;
			G->MultiToast(TEXT("PATRO 2 OBJEVENO! Výtah teď jezdí až sem. Pozor na strop, stavte podpěry."), 3);
			G->MultiSfx(TEXT("S_Win"), It->GetActorLocation(), 1, 1);
		}
	}
	for (TActorIterator<AMachine> It(GetWorld()); It; ++It) if (It->Kind == EKind::Drill)
	{
		if (Kop::FloorOf(It->GetActorLocation().Z) == 2) Risk.Add(It->GetActorLocation());
		if (It->Rubble) ++Buried;
	}
	G->Alarm = Buried ? FString::Printf(TEXT("PATRO 2: ZASYPANÝ VRTÁK%s! Továrna stojí."), Buried > 1 ? *FString::Printf(TEXT(" (%d×)"), Buried) : TEXT("")) : FString();
	if (CaveFall > 0) { if ((CaveFall -= Dt) <= 0) DropCave(); }
	else if (Risk.Num() && (CaveT -= Dt) <= 0) { CaveT = FMath::FRandRange(75.f, 140.f); StartCave(Risk[FMath::RandHelper(Risk.Num())]); }
	if ((SaveT += Dt) > 30) { SaveT = 0; Save(); }
}

void AKopGameMode::Save()
{
	if (bMenu || !World || FParse::Param(FCommandLine::Get(), TEXT("KopNoSave"))) return;
	const AKopState* G = GetGameState<AKopState>();
	UKopSave* S = NewObject<UKopSave>();
	S->Seed = World->Seed; S->Digs = World->Ops; S->Dead = World->Dead;
	S->Money = G->Money; S->Earned = G->Earned; S->Items = G->Items; S->Lvls = G->Lvls; S->bFloor2 = G->bFloor2; S->bWon = G->bWon;
	for (TActorIterator<AMachine> It(GetWorld()); It; ++It)
	{
		if (It->bFixed) continue;
		FSavedMachine M;
		M.Kind = uint8(It->Kind); M.Dir = It->Dir; M.Loc = It->GetActorLocation(); M.Rot = It->GetActorRotation(); M.Node = It->Node; M.Height = It->Height;
		S->Machines.Add(M);
	}
	for (TActorIterator<ACart> It(GetWorld()); It; ++It) S->Cart = It->GetActorLocation();
	UGameplayStatics::SaveGameToSlot(S, SaveSlot, 0);
}
