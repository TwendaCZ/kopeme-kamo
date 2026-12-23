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
		const FMountainClod& D = Dirt[i];
		if (D.Carrier != -1) continue;
		const double Dist = FVector::Dist2D(P,D.Pos);
		if (Dist >= 235.) continue;
		// Prefer a nearby nugget when normal dirt would bury it in a pile.
		const double Score = Dist - (D.bGold ? 70. : 0.);
		if (Score < Range) { Best = i; Range = Score; }
	}
	return Best;
}

bool AKopChar::AtCounter() const
{
	return FVector::Dist2D(GetActorLocation(), FVector(Mountain::Counter,0,0)) < 195;
}

bool AKopChar::DigTarget(const FMountainRun& Run, FVector& Hit) const
{
	if (Run.Outside() || Run.Dirt.Num() >= Mountain::MaxLoose || Run.Bag(-1) >= Mountain::GroundLimit) return false;
	const FVector Eye = GetActorLocation() + FVector(0,0,60);
	const FVector Aim = GetBaseAimRotation().Vector();
	if (Aim.X < .35) return false;
	const double Reach = (Mountain::Face(Run.Dug) - Eye.X) / Aim.X;
	Hit = Eye + Aim * Reach;
	return Reach > 0 && Reach <= 275 && FMath::Abs(Hit.Y) < 280 && Hit.Z > 0 && Hit.Z < 320;
}

bool AKopChar::CanDig(const FMountainRun& Run) const
{
	FVector Hit;
	return DigTarget(Run,Hit);
}

bool AKopChar::AimingAtVein(const FMountainRun& Run) const
{
	FVector Hit;
	return DigTarget(Run,Hit) && Run.HitsVein(Hit);
}

// -1 dig, 0 collect/sell, 1..4 buy, 5 next mountain, 6..9 robots, 10..15 talents, 16 park cart, 17 held pickup. Only the server mutates the run.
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
		FVector Hit;
		if (Now - SrvSwing < R.SwingDelay() * .91f || !DigTarget(R,Hit)) return;
		SrvSwing = Now;
		MultiSwing();
		G->Excavate(Hit,false);
	}
	else if (Action == 0 && AtCounter())
	{
		const int64 Total = G->Sell(ColorIx);
		if (!Total) return;
		PC->ClientToast(FString::Printf(TEXT("+%lld Kč za hlínu"), Total), 1);
	}
	else if (Action == 0 || (Action == 17 && !AtCounter()))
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
	else if (Action == 16 && R.Cart)
	{
		R.bCartParked = !R.bCartParked;
		G->bReturning = R.bCartParked || R.Bag(Mountain::HaulerId) > 0;
		G->MultiToast(R.bCartParked ? TEXT("Vozík se vrátí k výkupu a zaparkuje.") :
			TEXT("Vozík zase sbírá hlínu."),1);
	}
	else if (Action >= 10 && Action <= 15)
	{
		if (!R.Learn(Action-10)) { PC->ClientToast(TEXT("Tento talent teď nelze vylepšit."),2); return; }
		G->MultiSfx(TEXT("S_Buy"),P,1,1.3f);
	}
	else return;
	G->Changed();
	if ((Action > 0 && Action <= 16 && Action != 8) || (Action == -1 && R.Outside()))
	{
		if (AKopGameMode* GM = AKopGameMode::Get(this)) GM->Save();
	}
}
