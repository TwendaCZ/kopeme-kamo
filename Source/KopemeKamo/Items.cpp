#include "Kop.h"
#include "EngineUtils.h"

int FMountainRun::Bag(int32 Id, int64* Value) const
{
	return Mountain::Count(Dirt,Id,Value);
}

int FMountainRun::Nearest(FVector P) const
{
	int Best = INDEX_NONE;
	double Range = 235;
	for (int i = 0; i < Dirt.Num(); ++i)
	{
		const double Dist = FVector::Dist2D(P, Dirt[i].Pos);
		if (Dirt[i].Carrier < 0 && Dist < Range) { Best = i; Range = Dist; }
	}
	return Best;
}

bool AKopChar::AtCounter() const
{
	return FVector::Dist2D(GetActorLocation(), FVector(Mountain::Counter,0,0)) < 195;
}

bool AKopChar::CanDig(const FMountainRun& Run) const
{
	if (Run.Outside() || Run.Bag(-1) >= Mountain::GroundLimit || Run.Dirt.Num() >= Mountain::MaxLoose) return false;
	const FVector Eye = GetActorLocation() + FVector(0,0,60);
	const FVector Aim = GetBaseAimRotation().Vector();
	if (Aim.X < .35) return false;
	const double Reach = (Mountain::Face(Run.Dug) - Eye.X) / Aim.X;
	const FVector Hit = Eye + Aim * Reach;
	return Reach > 0 && Reach <= 275 && FMath::Abs(Hit.Y) < 280 && Hit.Z > 0 && Hit.Z < 320;
}

// -1 dig, 0 collect/sell, 1..4 buy, 5 next mountain, 6..9 robots, 10..15 talents. Only the server mutates the run.
void AKopChar::ServerUse_Implementation(int32 Action)
{
	AKopState* G = AKopState::Get(this);
	AKopPC* PC = Cast<AKopPC>(GetController());
	if (!G || !PC || ColorIx < 0) return;
	FMountainRun& R = G->Run;
	const FVector P = GetActorLocation();
	if (Action == -1)
	{
		const float Now = GetWorld()->GetTimeSeconds();
		if (!CanDig(R) || Now - SrvSwing < R.SwingDelay() * .91f) return;
		SrvSwing = Now;
		const FVector Aim = GetBaseAimRotation().Vector();
		const double X = Mountain::Face(R.Dug);
		const FVector Hit = P + FVector(0,0,60) + Aim * ((X-P.X)/Aim.X);
		MultiSwing();
		G->Excavate(Hit,false);
	}
	else if (Action == 0 && AtCounter())
	{
		const int64 Total = G->Sell(ColorIx);
		if (!Total) return;
		PC->ClientToast(FString::Printf(TEXT("+%lld Kč za hlínu"), Total), 1);
	}
	else if (Action == 0)
	{
		const int i = R.Nearest(P);
		if (i < 0) return;
		if (!Mountain::Collect(R.Dirt,i,ColorIx,R.Capacity())) { PC->ClientToast(TEXT("Plný batoh. Zpátky k výkupu!"), 2); return; }
		G->MultiSfx(TEXT("S_Pop"), P, .65f, 1.1f);
	}
	else if (Action >= 1 && Action <= 4 && AtCounter())
	{
		int32& Level = R.Levels[Action-1];
		if (!Mountain::Buy(Action-1, Level, R.Cash)) { PC->ClientToast(TEXT("Na tohle vylepšení zatím nemáš."), 2); return; }
		G->MultiSfx(TEXT("S_Buy"), P, 1, 1);
	}
	else if (Action == 5 && R.Outside() && P.X >= Mountain::Exit && PC->IsLocalController())
	{
		if (R.Dirt.Num()) { PC->ClientToast(TEXT("Nejdřív prodejte všechnu hlínu."), 2); return; }
		R.NextMountain();
		G->CartPos = FVector(-190,100,0);
		G->DrillTimer = G->GatherTimer = G->WaitTimer = 0;
		G->bReturning = false;
		int i = 0;
		for (TActorIterator<AKopChar> It(GetWorld()); It; ++It)
		{
			It->SetActorLocation(FVector(180, (i++ - 1)*95, 100));
			if (AController* C = It->GetController()) C->ClientSetRotation(FRotator::ZeroRotator);
		}
		G->MultiToast(TEXT("Další hora! Trvalý bonus +25 % k síle."), 1);
	}
	else if ((Action == 6 || Action == 7) && AtCounter())
	{
		const int64 Cost = R.BotPrice(Action-6);
		if (!Cost || R.Cash < Cost) { PC->ClientToast(TEXT("Na tento nákup nemáš dost peněz."),2); return; }
		R.Cash -= Cost;
		if (Action == 6) ++R.Drill; else ++R.Cart;
		G->MultiSfx(TEXT("S_Buy"),P,1,.85f);
		G->MultiToast(Action == 6 ? TEXT("Vrták je připravený. [R] zapne nebo pozastaví práci.") :
			TEXT("Vozík sbírá a prodává hlínu. [F] ho pošle k výkupu."),1);
	}
	else if (Action == 8 && R.Drill && !R.Outside())
	{
		R.bDrillPaused = !R.bDrillPaused;
		G->MultiToast(R.bDrillPaused ? TEXT("Vrták stojí.") : TEXT("Vrták zase kope."),1);
	}
	else if (Action == 9 && R.Cart)
	{
		if (!R.Bag(Mountain::HaulerId)) { PC->ClientToast(TEXT("Vozík je prázdný."),2); return; }
		G->bReturning = true;
		PC->ClientToast(TEXT("Vozík míří k výkupu."),1);
		return;
	}
	else if (Action >= 10 && Action <= 15)
	{
		if (!R.Learn(Action-10)) { PC->ClientToast(TEXT("Tento talent teď nelze vylepšit."),2); return; }
		G->MultiSfx(TEXT("S_Buy"),P,1,1.3f);
	}
	else return;
	G->Changed();
	if ((Action > 0 && Action != 8) || (Action == -1 && R.Outside()))
	{
		if (AKopGameMode* GM = AKopGameMode::Get(this)) GM->Save();
	}
}
