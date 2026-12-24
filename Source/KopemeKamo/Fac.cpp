#include "Fac.h"
#include "Camera/CameraComponent.h"
#include "Components/SpotLightComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/PlayerState.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"

using namespace Factory;

// ------------------------------------------------------------------ saving and hosting

static const TCHAR* FactorySlot(bool bSolo, int I)
{
	if (bSolo) return I ? TEXT("Tovarna_sam_v1_recovery") : TEXT("Tovarna_sam_v1");
	return I ? TEXT("Tovarna_v1_recovery") : TEXT("Tovarna_v1");
}

bool UFacSave::Valid() const
{
	Plant A, B;
	Market X;
	return Revision >= 0 && Revision < MAX_int64-1 && Winner >= -1 && Winner < 2 && Seconds >= 0 && Hall::Read(A,East) && Hall::Read(B,West) && Hall::Read(X,Trade);
}

bool UKopGameInstance::HasFactory(bool bAlone)
{
	return UGameplayStatics::DoesSaveGameExist(FactorySlot(bAlone,0),0) || UGameplayStatics::DoesSaveGameExist(FactorySlot(bAlone,1),0);
}

void UKopGameInstance::HostFactory(bool bContinue, bool bAlone)
{
	bDuelSlot = false;
	bSolo = bAlone;
	NetError.Reset();
	PendingFactory = nullptr;
	LastRevision = 0;
	NextSlot = 0;
	for (int I=0; I<2; ++I)
	{
		if (!UGameplayStatics::DoesSaveGameExist(FactorySlot(bAlone,I),0)) continue;
		UFacSave* File = Cast<UFacSave>(UGameplayStatics::LoadGameFromSlot(FactorySlot(bAlone,I),0));
		if (!File || !File->Valid() || (PendingFactory && File->Revision <= LastRevision)) continue;
		PendingFactory = File;
		LastRevision = File->Revision;
		NextSlot = 1-I;
	}
	if (!bContinue) PendingFactory = nullptr;
	else if (!PendingFactory)
	{
		NetError = TEXT("Továrnu ani zálohu se nepodařilo načíst. Oba soubory zůstaly beze změny.");
		if (AKopPC* PC = Cast<AKopPC>(GetFirstLocalPlayerController())) PC->OpenMenu(3);
		return;
	}
	SavePrefs();
	UseSteamDriver(!bLan && SteamReady());
	const FString Name = PlayerName.TrimStartAndEnd().Left(16).Replace(TEXT(" "),TEXT("_")).Replace(TEXT("?"),TEXT("")).Replace(TEXT("="),TEXT("")).Replace(TEXT("#"),TEXT(""));
	UGameplayStatics::OpenLevel(this,TEXT("/Game/Maps/Dul"),true,FString::Printf(TEXT("%sgame=/Script/KopemeKamo.FacMode?Kopac=%s"),bAlone ? TEXT("") : TEXT("listen?"),*Name));
}

// ------------------------------------------------------------------ shared state

void AFacState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFacState,East);
	DOREPLIFETIME(AFacState,West);
	DOREPLIFETIME(AFacState,bSolo);
	DOREPLIFETIME(AFacState,Winner);
	DOREPLIFETIME(AFacState,Seconds);
	DOREPLIFETIME(AFacState,Votes);
	DOREPLIFETIME(AFacState,EastWins);
	DOREPLIFETIME(AFacState,WestWins);
	DOREPLIFETIME(AFacState,Trade);
}

void AFacState::SendTrade() { Trade = Hall::Words(M.Save()); ForceNetUpdate(); }

void AFacState::MultiToast_Implementation(const FString& Msg, uint8 Tone)
{
	if (AKopHUD* H = AKopHUD::Get(this)) H->Toast(Msg,Tone);
	if (Tone == 3) Kop::Sfx2D(this,TEXT("S_Win"),.85f);
}

// ------------------------------------------------------------------ rules of the match

AFacMode::AFacMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = AFacChar::StaticClass();
	PlayerControllerClass = AFacPC::StaticClass();
	GameStateClass = AFacState::StaticClass();
	HUDClass = AFacHUD::StaticClass();
}

FString AFacMode::InitNewPlayer(APlayerController* PC, const FUniqueNetIdRepl& Id, const FString& Options, const FString& Portal)
{
	const FString E = Super::InitNewPlayer(PC,Id,Options,Portal);
	const FString N = UGameplayStatics::ParseOption(Options,TEXT("Kopac")).Left(16).Replace(TEXT("_"),TEXT(" "));
	if (PC && PC->PlayerState && !N.IsEmpty()) PC->PlayerState->SetPlayerName(N);
	return E;
}

void AFacMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& Id, FString& Error)
{
	Error = GameSession->ApproveLogin(Options);
	if (GetNumPlayers() >= 2) Error = TEXT("Továrna už má oba hráče.");
}

void AFacMode::InitGameState()
{
	Super::InitGameState();
	AFacState* G = GetGameState<AFacState>();
	UKopGameInstance* GI = GetGameInstance<UKopGameInstance>();
	G->bSolo = GI && GI->bSolo;
	const uint32 Seed = uint32(FMath::Rand())*2+1; // one mountain for both, as in a race on the same seed
	for (int Team=0; Team<2; ++Team)
	{
		AKopHall* H = GetWorld()->SpawnActor<AKopHall>(Hall::Origin(Team),FRotator::ZeroRotator);
		H->Team = Team;
		H->NewGame(Seed);
		(Team ? G->West : G->East) = H;
	}
	G->M.Seed = uint32(FMath::Rand())*2+1;
	if (GI && GI->PendingFactory)
	{
		const UFacSave* File = GI->PendingFactory;
		Hall::Read(G->East->P,File->East);
		Hall::Read(G->West->P,File->West);
		Hall::Read(G->M,File->Trade);
		G->Seconds = File->Seconds;
		G->Winner = File->Winner;
		G->EastWins = File->EastWins;
		G->WestWins = File->WestWins;
		GI->PendingFactory = nullptr;
	}
	G->SendTrade();
}

void AFacMode::Place(APawn* P, int Team)
{
	const FVector At = Hall::Origin(Team)+Hall::Center(GetGameState<AFacState>()->Hall(Team)->P.Home)+FVector(0,0,100);
	P->SetActorLocationAndRotation(At,FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
	if (AController* C = P->GetController()) { C->SetControlRotation(FRotator::ZeroRotator); C->ClientSetRotation(FRotator::ZeroRotator); }
}

void AFacMode::RestartPlayer(AController* C)
{
	if (!C) return;
	const int Team = C->IsLocalController() ? 0 : 1;
	// The saved hall may have a machine right at the start, the start itself stays free of building.
	const FVector At = Hall::Origin(Team)+Hall::Center(GetGameState<AFacState>()->Hall(Team)->P.Home)+FVector(0,0,100);
	APawn* P = SpawnDefaultPawnAtTransform(C,FTransform(FRotator::ZeroRotator,At));
	if (!P) return;
	if (AKopChar* K = Cast<AKopChar>(P)) { K->ColorIx = Team; K->Side = Team; }
	C->SetPawn(P);
	FinishRestartPlayer(C,FRotator::ZeroRotator);
	if (AKopChar* K = Cast<AKopChar>(P)) K->OnRep_Color();
}

void AFacMode::NewRace(bool bSame)
{
	AFacState* G = GetGameState<AFacState>();
	const uint32 Seed = bSame ? G->East->P.Map : uint32(FMath::Rand())*2+1;
	G->East->NewGame(Seed);
	G->West->NewGame(Seed);
	G->M = Market();
	G->M.Seed = uint32(FMath::Rand())*2+1;
	G->SendTrade();
	G->Winner = -1;
	G->Seconds = G->Votes = 0;
	for (TActorIterator<AFacChar> It(GetWorld()); It; ++It) Place(*It,It->Side);
	G->MultiToast(bSame ? TEXT("Stejná hora, nový pokus. Překonáš svůj čas?") : TEXT("Nová hora! Oba máte úplně stejnou. Kdo bude první venku?"),1);
	Save();
}

void AFacMode::Tick(float Dt)
{
	Super::Tick(Dt);
	AFacState* G = GetGameState<AFacState>();
	if (!G || !G->East || !G->West) return;
	int Ready = 0;
	for (TActorIterator<AFacChar> It(GetWorld()); It; ++It) if (It->GetController()) Ready |= 1<<It->Side;
	const bool bRun = G->Winner < 0 && (G->bSolo ? Ready != 0 : Ready == 3);
	G->East->bRun = bRun;
	G->West->bRun = bRun && !G->bSolo;
	if (Ready != 3) G->Votes &= Ready;
	G->West->P.News.clear(); // the guest's own screen reads its own copy
	if (bRun)
	{
		if ((Second += Dt) >= 1) { Second -= 1; ++G->Seconds; }
		if (!G->bSolo)
		{
			const size_t Deals = G->M.Deals.size();
			const int Help = G->M.Help.What;
			for (Clock += Dt; Clock >= Step; Clock -= Step) G->M.Tick(G->Both());
			if (G->M.Help.What && !Help) G->MultiToast(TEXT("ZÁVAL! Odklidíte ho jen spolu. Podívejte se do Obchodu."),2);
			if (Help && !G->M.Help.What) G->MultiToast(TEXT("Zával se nestihl odklidit. Zboží se vrátilo do skladů."),2);
			if (Deals != G->M.Deals.size() || Help != G->M.Help.What) TradeT = 9;
			if ((TradeT += Dt) > 2.5f) { TradeT = 0; G->SendTrade(); }
		}
		for (int Team=0; Team<2 && G->Winner < 0; ++Team)
			if (G->Hall(Team)->P.Out())
			{
				G->Winner = Team;
				++(Team ? G->WestWins : G->EastWins);
				G->MultiToast(Team ? TEXT("ZÁPAD se prorazil ven a vyhrává!") : TEXT("VÝCHOD se prorazil ven a vyhrává!"),3);
				Save();
			}
	}
	if ((SaveT += Dt) >= 30) Save();
}

bool AFacMode::Save()
{
	SaveT = 0;
	if (FParse::Param(FCommandLine::Get(),TEXT("KopNoSave"))) return true;
	AFacState* G = GetGameState<AFacState>();
	UKopGameInstance* GI = GetGameInstance<UKopGameInstance>();
	if (!G || !GI || !G->East || !G->West) return false;
	UFacSave* File = NewObject<UFacSave>();
	File->East = Hall::Words(G->East->P.Save());
	File->West = Hall::Words(G->West->P.Save());
	File->Trade = Hall::Words(G->M.Save());
	File->Seconds = G->Seconds;
	File->Winner = G->Winner;
	File->EastWins = G->EastWins;
	File->WestWins = G->WestWins;
	File->Revision = GI->LastRevision+1;
	if (!File->Valid() || !UGameplayStatics::SaveGameToSlot(File,FactorySlot(G->bSolo,GI->NextSlot),0))
	{
		G->MultiToast(TEXT("Uložení se nezdařilo."),2);
		return false;
	}
	GI->LastRevision = File->Revision;
	GI->NextSlot = 1-GI->NextSlot;
	return true;
}

// ------------------------------------------------------------------ the player

int AFacChar::Aimed(double Reach) const
{
	const AFacState* G = AFacState::Get(this);
	const AKopHall* H = G ? G->Hall(Side) : nullptr;
	return H ? H->Aimed(Eye(),GetBaseAimRotation().Vector(),Reach) : -1;
}

void AFacChar::Tick(float Dt)
{
	Super::Tick(Dt);
	const AFacState* G = AFacState::Get(this);
	AKopHall* H = G ? G->Hall(Side) : nullptr;
	if (!H) return;
	GetCharacterMovement()->MaxWalkSpeed = 640;
	constexpr int Tools[] = { 2, 8, 18, 18, 32, 48 };
	Tool = Tools[FMath::Clamp(H->P.Techs[Hands],0,5)];
	Lamp->SetIntensity(22); // a fresh tunnel is dark until a lamp hangs there
	if (!IsLocallyControlled()) return;
	AFacPC* PC = Cast<AFacPC>(GetController());
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bDrill = Tool >= 18;
	if (PC && bFire && !PC->BuildKind && PC->PickBot < 0 && !PC->Menu.IsValid() && H->bRun && Now-LastSwing >= .42f)
	{
		const int I = Aimed(330);
		const bool bRock = I >= 0 && H->P.Tiles[I].K == Rock;
		if (bRock)
		{
			LastSwing = Now;
			SwingT = 0;
			if (!H->P.CanDig(I)) { PC->ClientToast_Implementation(TEXT("Žula! Chce to lepší nástroj (Tab, Výzkum, Ruce a batoh) nebo nálož."),2); LastSwing = Now+1; }
			else
			{
				PC->Do(Hall::Mine,I);
				Kop::Sfx2D(this,bDrill ? TEXT("S_Machine") : TEXT("S_Dig1"),bDrill ? .12f : .3f,FMath::FRandRange(.85f,1.05f));
				Kop::Debris(GetWorld(),Eye()+GetBaseAimRotation().Vector()*120,FLinearColor(.24f,.19f,.15f),4,6,180);
			}
		}
		else if (I >= 0 && H->P.Ore[I] && !H->P.Tiles[I].K)
		{
			LastSwing = Now;
			SwingT = 0;
			if (H->P.Bagged() >= H->P.BagMax()) PC->ClientToast_Implementation(TEXT("Plný batoh. Odnes ho k výkupu nebo do stroje."),2);
			else
			{
				PC->Do(Hall::Mine,I);
				Kop::Sfx2D(this,bDrill ? TEXT("S_Machine") : TEXT("S_Clink"),bDrill ? .12f : .22f,FMath::FRandRange(.85f,1.05f));
				Kop::Debris(GetWorld(),Hall::Origin(Side)+Hall::Center(I)+FVector(0,0,20),Hall::ItemColor(H->P.Ore[I]),5,7,220);
			}
		}
	}
	const float T = FMath::Min(1.f,SwingT/.34f), Strike = T < .35f ? FMath::Square(T/.35f) : 1-FMath::SmoothStep(.35f,1.f,T);
	const float Walk = FMath::Min(1.f,GetVelocity().Size2D()/500), Bob = Now*9.5f;
	Hand->SetVisibility(!PC || !PC->BuildKind,true);
	Hand->SetRelativeLocation(FVector(46+18*Strike,25-11*Strike,-25+10*Strike)+FVector(0,FMath::Sin(Bob*.5f)*1.6f,FMath::Abs(FMath::Cos(Bob*.5f))*1.8f)*Walk);
	Hand->SetRelativeRotation(FRotator(-34*Strike+14*FMath::Sin(PI*T)*(T < .35f),-12*Strike,5*Strike));
	Cam->SetRelativeLocation(FVector(0,0,60+FMath::Sin(Bob)*1.2f*Walk));
	if (GetCharacterMovement()->IsMovingOnGround() && (StepDist += GetVelocity().Size2D()*Dt) > 190)
	{
		StepDist = 0;
		Kop::Sfx2D(this,TEXT("S_Step"),.12f,FMath::FRandRange(.8f,1.2f));
	}
}

// ------------------------------------------------------------------ controls

AKopHall* AFacPC::MyHall() const
{
	const AFacState* G = AFacState::Get(this);
	const AFacChar* C = Me();
	return G && C && C->ColorIx >= 0 ? G->Hall(C->Side) : nullptr;
}

bool AFacPC::Near(int32 I, double Reach) const
{
	const AFacChar* C = Me();
	return C && Plant::Inside(I) && FVector::Dist2D(C->GetActorLocation(),Hall::Origin(C->Side)+Hall::Center(I)) < Reach;
}

bool AFacPC::CanBuild(int32 I) const
{
	const AKopHall* H = MyHall();
	if (!H || !Plant::Inside(I) || !Near(I,1300)) return false;
	return H->P.Fits(I,Kind(BuildKind)) && (IsLine(Kind(BuildKind)) || !Near(I,105));
}

void AFacPC::Do(uint8 Op, int32 I, int32 A, int32 B, int32 C)
{
	AKopHall* H = MyHall();
	if (!H || !H->bRun) return;
	if (!HasAuthority()) H->Edit(Op,I,A,B,C); // the guest sees it at once, the host confirms
	ServerOp(Op,I,A,B,C);
}

void AFacPC::ServerOp_Implementation(uint8 Op, int32 I, int32 A, int32 B, int32 C)
{
	AKopHall* H = MyHall();
	if (!H || !H->bRun) return;
	const bool bHands = Op == Hall::Mine || Op == Hall::Drop || Op == Hall::Pick || Op == Hall::Repair || Op == Hall::Blast || Op == Hall::Touch || Op == Hall::Seek;
	const bool bPlace = Op == Hall::Build || Op == Hall::Later || Op == Hall::Remove || Op == Hall::Recipe;
	if ((bHands && !Near(I,520)) || (bPlace && !Near(I,1500) && !(Op == Hall::Recipe && Plant::Inside(I) && H->P.Tiles[I].K == Extractor))) { H->Send(); return; }
	if (Op == Hall::Build || Op == Hall::Later)
	{
		// Nobody gets walled in, and the place where players appear stays free.
		if (!IsLine(Kind(A)) && (Near(I,95) || I == H->P.Home)) { H->Send(); return; }
	}
	if (Op == Hall::Mine)
	{
		const float Now = GetWorld()->GetTimeSeconds();
		if (Now < SrvMine) return;
		SrvMine = FMath::Max(Now-.2f,SrvMine)+.36f;
		Me()->MultiSwing();
	}
	H->Edit(Op,I,A,B,C);
}

void AFacPC::ServerTrade_Implementation(uint8 What, int32 Id, const TArray<int32>& V)
{
	AFacState* G = AFacState::Get(this);
	const AFacChar* C = Me();
	if (!G || !C || !G->East || !G->West) return;
	const int Who = C->Side;
	const FString Name = PlayerState ? PlayerState->GetPlayerName() : FString();
	if (What == 6)
	{
		G->Votes ^= 1<<Who;
		if (G->Votes == (G->bSolo ? 1 : 3)) { if (AFacMode* GM = AFacMode::Get(this)) GM->NewRace(); }
		else if (G->Votes & 1<<Who) G->MultiToast(Name+TEXT(" navrhuje novou hru. Potvrď ji v pauze (Esc)."),1);
		return;
	}
	if (What == 7) { if (AFacMode* GM = AFacMode::Get(this); GM && G->bSolo) GM->NewRace(true); return; }
	if (G->bSolo || !G->East->bRun) return;
	const Pair P = G->Both();
	Offer O;
	if (What == 0 || What == 3)
	{
		if (V.Num() != 7) return;
		for (int32 X : V) if (X < 0) return;
		if (V[0] >= NumItems || V[3] >= NumItems) return;
		O.From = Who; O.Give = Item(V[0]); O.GiveN = V[1]; O.GiveCash = V[2]; O.Want = Item(V[3]); O.WantN = V[4]; O.WantCash = V[5]; O.Minutes = V[6];
	}
	bool bOk = false;
	switch (What)
	{
	case 0: bOk = G->M.Post(P,O) != 0; if (bOk) G->MultiToast(Name+TEXT(": nová nabídka! Obchod otevřeš klávesou T."),1); break;
	case 1: bOk = G->M.Accept(P,Id,Who); if (bOk) G->MultiToast(Name+TEXT(": nabídka přijata, obchod platí!"),1); break;
	case 2: bOk = G->M.Cancel(P,Id,Who); break;
	case 3: bOk = G->M.Counter(P,Id,Who,O) != 0; if (bOk) G->MultiToast(Name+TEXT(" smlouvá a posílá protinabídku."),1); break;
	case 4: bOk = G->M.End(Id); if (bOk) G->MultiToast(Name+TEXT(": smlouva ukončena."),2); break;
	case 5:
		bOk = G->M.Donate(P,Who) > 0;
		if (bOk) G->MultiToast(G->M.Help.What ? Name+TEXT(": zboží na odklizení závalu dorazilo.") : FString(TEXT("Zával je pryč! Odměna je rozdělená podle přínosu.")),1);
		break;
	}
	if (!bOk) ClientToast(What == 1 || What == 0 || What == 3 ? TEXT("Nejde to: chybí zboží, peníze, nebo je nabídek moc.") : TEXT("To už neplatí."),2);
	G->East->Send();
	G->West->Send();
	G->SendTrade();
}

// Without money it becomes a plan, and the builder robot finishes it later.
void AFacPC::Place(int32 I, int32 K, int32 Turn)
{
	const Plant& P = MyHall()->P;
	const bool bCash = P.Cash >= Cost[K];
	Do(bCash ? Hall::Build : Hall::Later,I,K,Turn);
	Kop::Sfx2D(this,TEXT("S_Clink"),bCash ? .2f : .1f,bCash ? .9f : 1.4f);
	if (bCash) return;
	bool bBuilder = false;
	for (const Bot& B : P.Bots) bBuilder |= B.Does == Make;
	ClientToast_Implementation(bBuilder ? TEXT("Není na to teď. Stavitel to postaví, až bude.") : TEXT("Chybí peníze. Je to v plánu a postaví to robot stavitel (B)."),1);
}

// Holding the button draws a line of belts that always follows the mouse.
void AFacPC::Drag()
{
	AFacChar* C = Me();
	AKopHall* H = MyHall();
	if (!C || !H || !bHeld || !BuildKind) return;
	const int I = C->Aimed(1200);
	if (I < 0 || I == Last) return;
	if (BuildKind != Belt || Last < 0)
	{
		if (BuildKind != Belt && Last >= 0) return; // machines go down one by one
		if (CanBuild(I)) Place(I,BuildKind,Dir);
		Last = I;
		return;
	}
	for (int Guard=0; Last != I && Guard < 30; ++Guard)
	{
		const int DX = I%Wide-Last%Wide, DY = I/Wide-Last/Wide;
		const int Go = FMath::Abs(DX) >= FMath::Abs(DY) ? (DX > 0 ? 0 : 2) : (DY > 0 ? 1 : 3);
		const int Next = Plant::Next(Last,Go);
		if (Next < 0) break;
		const Tile& Was = H->P.Tiles[Last];
		if (Was.K == Belt && Was.Dir != Go) Do(Hall::Build,Last,Belt,Go);
		Dir = Go;
		Last = Next;
		if (H->P.Tiles[Next].K == Belt && H->P.Tiles[Next].Dir == Go) continue;
		if (!CanBuild(Next)) break;
		Place(Next,Belt,Go);
	}
	Last = I;
}

void AFacPC::PickTile()
{
	AFacChar* C = Me();
	AKopHall* H = MyHall();
	const int I = C ? C->Aimed(4000) : -1;
	if (!H || I < 0 || PickBot >= int(H->P.Bots.size())) return;
	const Bot& B = H->P.Bots[PickBot];
	const Kind K = H->P.Tiles[I].K;
	if (!PickStage)
	{
		const bool bOk = B.Does == Dig ? H->P.Ore[I] && !K : K == Chest || K == Extractor || K == Furnace || K == Assembler || IsLine(K);
		if (!bOk) { ClientToast_Implementation(B.Does == Dig ? TEXT("Tady nic není. Ukaž na volné ložisko.") : TEXT("Ukaž na sklad, stroj nebo pás, odkud má brát."),2); return; }
		PickFrom = I;
		PickStage = 1;
		return;
	}
	if (!K || K == Rock || K == Relic || K == Extractor || I == PickFrom) { ClientToast_Implementation(TEXT("Ukaž na sklad, stroj, pás, výkup nebo štít, kam to má nosit."),2); return; }
	Do(Hall::Assign,PickBot,PickFrom,I,B.Does+NumJobs*B.What);
	ClientToast_Implementation(TEXT("Robot jde pracovat."),1);
	PickBot = -1;
}

// E does the obvious thing: repair, hand over what fits, otherwise open the machine.
void AFacPC::Use()
{
	AFacChar* C = Me();
	AKopHall* H = MyHall();
	if (MenuKind >= 4) { CloseMenu(); return; }
	if (!C || !H || Menu.IsValid()) return;
	const int I = C->Aimed(420);
	if (I < 0) return;
	const Tile& T = H->P.Tiles[I];
	if (T.State == Broken) { Do(Hall::Repair,I); Kop::Sfx2D(this,TEXT("S_Clink"),.4f,.7f); return; }
	if (T.K == Rock)
	{
		if (H->P.Bag[Charge]+H->P.Store[Charge]) { Do(Hall::Blast,I); Kop::Sfx2D(this,TEXT("S_Boom"),.6f); C->Shake = .9f; }
		else ClientToast_Implementation(TEXT("Skálu kopej levým tlačítkem. Nálož (z uhlí a kamene) jí vezme velký kus najednou."),1);
		return;
	}
	if (T.K == Relic)
	{
		Plant Try = H->P;
		if (Try.Touch(I)) { Do(Hall::Touch,I); Kop::Sfx2D(this,T.Set == Gate ? TEXT("S_Rumble") : TEXT("S_Buy"),.6f); return; }
		if (T.Set == Goblin) ClientToast_Implementation(FString::Printf(TEXT("Skřet: Dej mi %d želez a něco za ně dostaneš. Co, to se uvidí."),H->P.GoblinPrice()),1);
		else if (T.Set == Gate) ClientToast_Implementation(H->P.Phase < 1 ? TEXT("Stará brána. Nejdřív proraz první vrstvu.") : H->P.Phase >= Phases-1 ? TEXT("Brána už nepomůže, poslední vrstvu musíš prorazit štítem.") : H->P.SpotAt(I) && H->P.SpotAt(I)->State == 2 ? TEXT("Brána už posloužila.") : TEXT("Stará brána přeskočí celou vrstvu! Chce ze skladu 24 krystalů, 15 náloží a 20 ozubených kol."),1);
		return;
	}
	if (H->P.Bagged() && T.K)
	{
		Plant Try = H->P;
		if (Try.Drop(I)) { Do(Hall::Drop,I); Kop::Sfx2D(this,T.K == Seller ? TEXT("S_Coin") : TEXT("S_Clink"),.35f); return; }
	}
	if (T.K == Furnace || T.K == Assembler || T.K == Chest || T.K == Sorter) { Selected = I; OpenMenu(25); return; }
	if (T.K == Extractor || IsLine(T.K)) Do(Hall::Pick,I);
	else if (T.K == Seller) OpenMenu(24);
	else if (T.K == Shield) OpenMenu(20);
}

void AFacPC::News()
{
	AKopHall* H = MyHall();
	if (!H) return;
	for (uint8 N : H->P.News)
	{
		const TCHAR* Say = nullptr;
		FString Bonus;
		uint8 Tone = 1;
		switch (N)
		{
		case Broke: Say = TEXT("Rozbil se stroj! Oprav ho klávesou E, nebo pošli robota opraváře."); Tone = 2; Kop::Sfx2D(this,TEXT("S_Bonk"),.6f,.7f); break;
		case Fixed: Say = TEXT("Stroj je opravený."); break;
		case VeinRich: Say = TEXT("Objevila se bohatší žíla, jedno ložisko má zásoby navíc."); break;
		case OrderNew: Say = TEXT("Přišla zakázka. Zboží na ni pošli do výkupu."); Kop::Sfx2D(this,TEXT("S_Scan"),.35f); break;
		case OrderDone: Say = TEXT("Zakázka splněná, peníze jsou tvoje!"); Kop::Sfx2D(this,TEXT("S_Buy"),.6f); break;
		case OrderLost: Say = TEXT("Zakázka propadla."); Tone = 2; break;
		case LayerDone: Say = TEXT("Vrstva proražená! Štít popojel dál, natáhni k němu pásy. Teď chce jiné zboží. Klávesou  [K]  si vyber kartu."); Kop::Sfx2D(this,TEXT("S_Rumble"),.7f); Kop::Sfx2D(this,TEXT("S_Buy"),.6f); break;
		case CaveOre: Say = TEXT("Za skálou je ložisko!"); break;
		case CaveCash: Say = TEXT("Ve skále byla truhla s penězi!"); break;
		case CaveEmpty: Say = TEXT("Skála je pryč, máš víc místa."); break;
		case FoundCache: Say = TEXT("Našel jsi zapomenutou bednu! Otevři ji klávesou E."); Kop::Sfx2D(this,TEXT("S_Buy"),.5f); break;
		case FoundGoblin: Say = TEXT("Našel jsi skřeta! Za železo mění vzácné věci."); Kop::Sfx2D(this,TEXT("S_Buy"),.5f); break;
		case FoundGate: Say = TEXT("Našel jsi starou bránu! Umí přeskočit celou vrstvu."); Kop::Sfx2D(this,TEXT("S_Win"),.5f); break;
		case FoundCavern: Say = TEXT("Křišťálová jeskyně! Tady je krystalů spousta."); Kop::Sfx2D(this,TEXT("S_Win"),.5f); break;
		case GasOut: Say = TEXT("Plyn! Stroje v okolí se zastavily, oprav je."); Tone = 2; Kop::Sfx2D(this,TEXT("S_Bonk"),.7f,.5f); break;
		case CacheOpen: Bonus = FString::Printf(TEXT("Bedna je vybraná: %d× %s, další zboží a 120 Kč."),H->P.PrizeN,Hall::ItemName[H->P.Prize]); break;
		case Barter: Bonus = FString::Printf(TEXT("Skřet ti dal: %d× %s"),H->P.PrizeN,Hall::ItemName[H->P.Prize]); break;
		case GateOpen: Say = TEXT("Brána se otevřela a celá vrstva je za tebou!"); break;
		}
		if (Say) ClientToast_Implementation(Say,Tone);
		else if (!Bonus.IsEmpty()) ClientToast_Implementation(Bonus,Tone);
	}
	H->P.News.clear();
}

// ------------------------------------------------------------------ the race against time

const TCHAR* const AFacPC::MomentName[NumMoments] = { TEXT("První vrták"), TEXT("První pec"), TEXT("První ocel"), TEXT("První krystal"), TEXT("První nález v hoře"), TEXT("Stará brána"), TEXT("1. vrstva"), TEXT("2. vrstva"), TEXT("3. vrstva"), TEXT("4. vrstva"), TEXT("5. vrstva"), TEXT("6. vrstva"), TEXT("Venku z hory") };

float* AFacPC::Best()
{
	static float B[NumMoments] = {};
	static bool bRead = false;
	if (!bRead)
	{
		bRead = true;
		for (int I=0; I<NumMoments; ++I) GConfig->GetFloat(TEXT("KopemeKamo"),*FString::Printf(TEXT("Best%d"),I),B[I],GGameUserSettingsIni);
	}
	return B;
}

void AFacPC::Watch(float Dt)
{
	const AFacState* G = AFacState::Get(this);
	if (!G || !Me() || !G->East || !G->West || (WatchT += Dt) < .5f) return;
	const bool bFirst = WatchT < 0; // what happened before I came is no news
	WatchT = 0;
	auto Time = [](float S) { return FString::Printf(TEXT("%d:%02d"),int(S)/60,int(S)%60); };
	for (int T=0; T<2; ++T)
	{
		if (T != Me()->Side && G->bSolo) continue;
		const Plant& P = G->Hall(T)->P;
		const Plant& O = G->Hall(1-T)->P;
		for (int M=0; M<NumMoments; ++M)
		{
			const bool bWas = Told[T][M];
			Told[T][M] = P.Splits[M] > 0;
			if (bWas || !Told[T][M] || bFirst || P.Time-P.Splits[M] > 8) continue;
			FString S = (T == Me()->Side ? FString(MomentName[M]) : FString(TEXT("Kámoš: "))+MomentName[M])+TEXT("  ")+Time(P.Splits[M]);
			if (T == Me()->Side && !G->bSolo) S += O.Splits[M] > 0 ? TEXT("   (kámoš ")+Time(O.Splits[M])+TEXT(")") : FString(TEXT("   Jsi první!"));
			else if (T == Me()->Side && Best()[M] > 0) S += FString::Printf(TEXT("   (%s než rekord o %s)"),P.Splits[M] <= Best()[M] ? TEXT("rychleji") : TEXT("pomaleji"),*Time(FMath::Abs(P.Splits[M]-Best()[M])));
			ClientToast_Implementation(S,T == Me()->Side ? 1 : 2);
		}
		// A whole race from the very start may be a new record.
		constexpr int End = NumMoments-1;
		if (T != Me()->Side || !P.Out() || P.Splits[MLayer1] <= 0 || P.Splits[End] <= 0 || (Best()[End] > 0 && Best()[End] <= P.Splits[End])) continue;
		if (Best()[End] > 0) ClientToast_Implementation(TEXT("Nový osobní rekord: ")+Time(P.Splits[End]),3);
		for (int M=0; M<NumMoments; ++M) Best()[M] = P.Splits[M];
		if (FParse::Param(FCommandLine::Get(),TEXT("KopNoSave")) || FParse::Param(FCommandLine::Get(),TEXT("KopTest"))) continue;
		for (int M=0; M<NumMoments; ++M) GConfig->SetFloat(TEXT("KopemeKamo"),*FString::Printf(TEXT("Best%d"),M),Best()[M],GGameUserSettingsIni);
		GConfig->Flush(false,GGameUserSettingsIni);
	}
}

void AFacPC::SendProbe()
{
	AKopHall* H = MyHall();
	if (!H || !Me()) return;
	const int I = H->CellAt(Me()->GetActorLocation());
	Plant Try = H->P;
	if (!Try.Seek(I))
	{
		ClientToast_Implementation(H->P.Cash < H->P.ProbeCost() ? FString::Printf(TEXT("Sonda stojí %lld Kč."),H->P.ProbeCost()) : FString(TEXT("Sonda teď nemá co hledat.")),2);
		return;
	}
	Do(Hall::Seek,I);
	Kop::Sfx2D(this,TEXT("S_Scan"),.6f);
	ClientToast_Implementation(TEXT("Sonda letí k něčemu ve skále. Směr máš na mapě [M]. Dvě sondy z různých míst ukážou přesné místo."),1);
	// A spark that flies ahead and shows the way also without the map.
	const FVector From = Me()->Eye(), Way = FRotator(0,FMath::RadiansToDegrees(Try.Probes.back().Yaw),0).Vector();
	for (int K=1; K<16; ++K)
	{
		FTimerHandle T;
		GetWorldTimerManager().SetTimer(T,FTimerDelegate::CreateWeakLambda(this,[this,From,Way,K] { Kop::Debris(GetWorld(),From+Way*(60+K*42)+FVector(0,0,K*5),FLinearColor(.15f,1.f,.85f),5,4,70); }),K*.07f,false);
	}
}

void AFacPC::Leave()
{
	if (AFacMode* GM = AFacMode::Get(this)) if (!GM->Save()) { CloseMenu(); return; }
	bLeaving = true;
	Super::Leave();
}

void AFacPC::EndPlay(const EEndPlayReason::Type R)
{
	if (!bLeaving && IsLocalController()) if (AFacMode* GM = AFacMode::Get(this)) GM->Save();
	Content.Reset();
	Super::EndPlay(R);
}

void AFacPC::SetupInputComponent()
{
	APlayerController::SetupInputComponent(); // none of the keys of the digging game
	auto On = [this](FKey K, TFunction<void()> F, EInputEvent E = IE_Pressed, bool bInWindow = false)
	{
		FInputKeyBinding B(FInputChord(K,false,false,false,false),E);
		B.bConsumeInput = false;
		B.KeyDelegate.GetDelegateForManualSet().BindWeakLambda(this,[this,F,E,bInWindow] { if (Me() && (!Menu.IsValid() || E == IE_Released || (bInWindow && MenuKind >= 4))) F(); });
		InputComponent->KeyBindings.Add(B);
	};
	On(EKeys::LeftMouseButton,[this]
	{
		if (PickBot >= 0) { PickTile(); return; }
		if (BuildKind) { bHeld = true; Last = -1; } else Me()->bFire = true;
	});
	On(EKeys::LeftMouseButton,[this] { bHeld = false; Last = -1; Me()->bFire = false; },IE_Released);
	auto Demolish = [this]
	{
		if (PickBot >= 0) { PickBot = -1; return; }
		const int I = Me()->Aimed(1200);
		const AKopHall* H = MyHall();
		const bool bPlan = H && std::any_of(H->P.Plans.begin(),H->P.Plans.end(),[I](const Plan& X) { return X.I == I; });
		if (H && I >= 0 && !BuildKind && H->P.Tiles[I].K == Rock)
		{
			// Robots will dig what is crossed out.
			Do(Hall::Mark,I);
			Kop::Sfx2D(this,TEXT("S_Clink"),.15f,1.5f);
			if (std::none_of(H->P.Bots.begin(),H->P.Bots.end(),[](const Bot& B) { return B.Does == Bore; })) ClientToast_Implementation(TEXT("Označeno pro razicí roboty. Pořídíš je pod klávesou B."),1);
			return;
		}
		if (!H || I < 0 || (!bPlan && (!H->P.Tiles[I].K || H->P.Tiles[I].K == Rock || H->P.Tiles[I].K == Relic))) { BuildKind = 0; return; }
		Do(Hall::Remove,I);
		Kop::Sfx2D(this,TEXT("S_Swing"),.4f,.7f);
	};
	On(EKeys::RightMouseButton,Demolish);
	On(EKeys::X,Demolish);
	On(EKeys::SpaceBar,[this] { Me()->Jump(); });
	On(EKeys::SpaceBar,[this] { Me()->StopJumping(); },IE_Released);
	On(EKeys::R,[this] { Dir = (Dir+1)&3; });
	On(EKeys::MouseScrollUp,[this] { Dir = (Dir+1)&3; });
	On(EKeys::MouseScrollDown,[this] { Dir = (Dir+3)&3; });
	On(EKeys::Q,[this] { BuildKind = 0; PickBot = -1; });
	On(EKeys::E,[this] { Use(); },IE_Pressed,true);
	On(EKeys::Tab,[this] { if (MenuKind) CloseMenu(); else OpenMenu(20); },IE_Pressed,true);
	On(EKeys::B,[this] { if (MenuKind) CloseMenu(); else OpenMenu(21); },IE_Pressed,true);
	On(EKeys::M,[this] { if (MenuKind) CloseMenu(); else OpenMenu(26); },IE_Pressed,true);
	On(EKeys::F,[this] { SendProbe(); });
	On(EKeys::K,[this] { if (MenuKind) CloseMenu(); else OpenMenu(27); },IE_Pressed,true);
	On(EKeys::I,[this] { if (MenuKind) CloseMenu(); else OpenMenu(24); },IE_Pressed,true);
	On(EKeys::T,[this] { if (MenuKind) CloseMenu(); else OpenMenu(23); },IE_Pressed,true);
	const FKey Numbers[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	// On Czech and Slovak layouts the number row sends accented letters, which are different keys for the engine.
	const uint32 Cz[] = { 43, 283, 353, 269, 345, 382, 253, 225, 237 }, Sk[] = { 43, 318, 353, 269, 357, 382, 253, 225, 237 };
	for (int I=0; I<9; ++I)
	{
		const TSet<FKey> Keys = { Numbers[I], FInputKeyManager::Get().GetKeyFromCodes(0,Cz[I]), FInputKeyManager::Get().GetKeyFromCodes(0,Sk[I]) };
		for (const FKey& Key : Keys) On(Key,[this,I] { PickBot = -1; BuildKind = BuildKind == Hotbar[I] ? 0 : Hotbar[I]; Me()->bFire = false; });
	}
	FInputKeyBinding Esc(FInputChord(EKeys::Escape,false,false,false,false),IE_Pressed);
	Esc.KeyDelegate.GetDelegateForManualSet().BindWeakLambda(this,[this]
	{
		if (Menu.IsValid()) CloseMenu();
		else if (BuildKind || PickBot >= 0) { BuildKind = 0; PickBot = -1; }
		else OpenMenu(2);
	});
	InputComponent->KeyBindings.Add(Esc);
}
