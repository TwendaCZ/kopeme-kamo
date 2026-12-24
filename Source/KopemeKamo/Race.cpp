#include "Kop.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/CharacterMovementComponent.h"

void AKopState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKopState, East);
	DOREPLIFETIME(AKopState, West);
	DOREPLIFETIME(AKopState, bRace);
	DOREPLIFETIME(AKopState, Winner);
	DOREPLIFETIME(AKopState, Votes);
	DOREPLIFETIME(AKopState, StartIn);
	DOREPLIFETIME(AKopState, EastWins);
	DOREPLIFETIME(AKopState, WestWins);
	DOREPLIFETIME(AKopState, RaceSeconds);
	DOREPLIFETIME(AKopState, BestSeconds);
}

const FMountainRun& AKopState::ForSide(int Team) const
{
	// On a joining client the character can arrive before the lane actor.
	static const FMountainRun Empty;
	const AMountainSide* M = LaneFor(Team);
	return IsValid(M) ? M->Run : Empty;
}

void AKopState::MultiToast_Implementation(const FString& Msg, uint8 Tone)
{
	if (AKopHUD* H = AKopHUD::Get(this))
	{
		H->Toast(Msg,Tone);
		if (Tone == 3) Kop::Sfx2D(this,TEXT("S_Win"),.85f);
		else if (Tone == 4) Kop::Sfx2D(this,TEXT("S_Alarm"),.3f,1.35f);
	}
}

void AKopState::FinishRace()
{
	if (Votes && GetWorld()->GetTimeSeconds() > VoteUntil)
	{
		Votes = 0;
		MultiToast(TEXT("Návrh nového závodu vypršel."),2);
	}
	if (Winner >= 0 || !East || !West) return;
	// Compare the fraction of this server tick each runner needed to reach
	// the stripe. A faster runner can end farther ahead yet cross second.
	double First = 2.;
	for (TActorIterator<AKopChar> It(GetWorld()); It; ++It)
	{
		if (!It->GetController()) continue;
		const double X = Mountain::WorldPoint(It->GetActorLocation(),It->Side).X;
		const double Prev = It->bExitSample ? It->PreviousExitX : X;
		It->PreviousExitX = X;
		It->bExitSample = true;
		if (X < Mountain::Exit || !ForSide(It->Side).Outside()) continue;
		const double Crossing = Prev>=Mountain::Exit ? 0. : (Mountain::Exit-Prev)/(X-Prev);
		if (Crossing>=First) continue;
		First = Crossing;
		Winner = It->Side;
	}
	if (Winner < 0) return;
	if (!BestSeconds || RaceSeconds < BestSeconds) BestSeconds = RaceSeconds;
	if (Winner == 0) ++EastWins; else ++WestWins;
	Votes = 0;
	MultiToast(FString::Printf(TEXT("Vítězí %s!    Východ %d   /   Západ %d"),
		Winner ? TEXT("Západ") : TEXT("Východ"), EastWins, WestWins),3);
	ForceNetUpdate();
	if (AKopGameMode* GM = AKopGameMode::Get(this)) GM->Save();
}

void AKopState::Vote(AKopChar* Player)
{
	if (!HasAuthority() || !Player || !East || !West) return;
	if (!bRace)
	{
		if (Player->Side || !East->Run.Outside() || Player->GetActorLocation().X < Mountain::Exit) return;
		const bool bCargo = !East->Run.Dirt.IsEmpty() || East->Run.InTransit();
		if (bCargo) { MultiToast(TEXT("Nejdřív doprav všechnu hlínu k výkupu."),2); return; }
		RestartRace(true);
		return;
	}
	if (!Player->AtCounter()) return;
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now > VoteUntil) Votes = 0;
	Votes ^= 1 << Player->Side;
	VoteUntil = Now + 45;
	if (Votes == 3)
	{
		RestartRace(Winner >= 0);
		return;
	}
	MultiToast(!Votes ? TEXT("Návrh zrušen.") : Votes == 1 ?
		TEXT("Východ navrhuje nový závod. Západ má 45 s na potvrzení u pultu.") :
		TEXT("Západ navrhuje nový závod. Východ má 45 s na potvrzení u pultu."),1);
	ForceNetUpdate();
}

void AMountainSide::RestartShift(bool bPrestige)
{
	if (bPrestige)
	{
		Run.Fleet.Prestige();
		Run.NextMountain(true);
	}
	else
	{
		// A mutual early restart gives no extra blueprints or escape multiplier.
		const int32 Plans = Run.Fleet.Blueprints;
		Run.Fleet = FRobotFleet();
		Run.Fleet.Blueprints = Plans;
		Run.NextMountain(false);
	}
	CartPos = FVector(-190,100,0);
	DrillTimer = GatherTimer = WaitTimer = FleetClock = FleetFx = 0;
	bReturning = false;
	NextMiner = 0;
	Changed();
}

void AKopState::RestartRace(bool bPrestige)
{
	East->RestartShift(bPrestige);
	if (bRace) West->RestartShift(bPrestige);
	Votes = 0;
	Winner = -1;
	RaceSeconds = 0;
	RaceFraction = 0;
	if (bRace)
	{
		StartIn = 3;
		LaunchAt = GetWorld()->GetTimeSeconds()+3.f;
	}
	int Slots[2] = {};
	for (TActorIterator<AKopChar> It(GetWorld()); It; ++It)
	{
		const int Team = It->Side;
		const FRotator Facing(0,Team ? 180 : 0,0);
		It->bExitSample = false;
		It->GetCharacterMovement()->StopMovementImmediately();
		It->SetActorLocationAndRotation(Mountain::WorldPoint(FVector(-95,Slots[Team]++*96,100),Team),Facing,
			false,nullptr,ETeleportType::TeleportPhysics);
		if (AController* C = It->GetController())
		{
			C->SetControlRotation(Facing);
			C->ClientSetRotation(Facing);
		}
	}
	MultiToast(bPrestige ? TEXT("Nová hora! Trvalý bonus +25 % síly a nové plány.") :
		TEXT("Nový závod od lžičky. Kdo bude první venku?"),1);
	ForceNetUpdate();
	if (AKopGameMode* GM = AKopGameMode::Get(this)) GM->Save();
}

void AKopPC::ServerReadyForRace_Implementation()
{
	if (Ch()) bRaceReady = true;
}

void AKopState::UpdateStart()
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (StartIn < 0)
	{
		int Teams = 0;
		for (TActorIterator<AKopChar> It(GetWorld()); It; ++It)
			if (const AKopPC* PC = Cast<AKopPC>(It->GetController()))
				if (PC->bRaceReady) Teams |= 1 << It->Side;
		if (Teams != 3) return;
		// Resuming a completed duel should show the result, not a fresh countdown.
		LaunchAt = Winner>=0 ? Now : Now+3.f;
	}
	const int Seconds = FMath::Max(0,FMath::CeilToInt(LaunchAt-Now));
	if (StartIn == Seconds) return;
	StartIn = Seconds;
	ForceNetUpdate();
	if (!StartIn && Winner<0) MultiToast(TEXT("Start! První, kdo vyběhne ze svého tunelu, vyhrává."),1);
}
