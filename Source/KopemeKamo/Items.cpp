#include "Kop.h"
#include "EngineUtils.h"

int FMountainRun::Bag(int32 Id, int64* Value) const
{
	return Mountain::Count(Dirt,Id,Value);
}

int FMountainRun::Nearest(FVector P) const
{
	int Best = INDEX_NONE;
	double Range = Crew.Reach();
	for (int i = 0; i < Dirt.Num(); ++i)
	{
		const FMountainClod& D = Dirt[i];
		if (D.Carrier != -1) continue;
		const double Dist = FVector::Dist2D(P,D.Pos);
		if (Dist >= Crew.Reach()) continue;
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
	const FVector Eye = Mountain::WorldPoint(GetActorLocation(),Side) + FVector(0,0,60);
	FVector Aim = GetBaseAimRotation().Vector();
	if (Side) { Aim.X = -Aim.X; Aim.Y = -Aim.Y; }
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

// -2 dig with rake held, -1 dig, 0 collect/sell, 1..4 buy, 5 next mountain, 6..9 robots, 10..15 talents, 16 park cart, 17 held pickup, 18 charged blast. Only the server mutates the run.
void AKopChar::ServerUse_Implementation(int32 Action)
{
	AKopState* State = AKopState::Get(this);
	AMountainSide* G = State ? State->LaneFor(Side) : nullptr;
	AKopPC* PC = Cast<AKopPC>(GetController());
	if (!G || !PC || ColorIx < 0 || State->Locked()) return;
	FMountainRun& R = G->Run;
	const FVector P = Mountain::WorldPoint(GetActorLocation(),Side);
	if (Action >= 70)
	{
		G->CrewCommand(Action,PC);
		return;
	}
	if (Action >= 20)
	{
		G->FleetCommand(Action,PC);
		return;
	}
	const bool bDig = Action==-2 || Action==-1 || Action==18;
	if (bDig)
	{
		const bool bBlast = Action==18;
		if (bBlast && (!R.Crew.BlastPower() || R.Crew.Sparks<4))
		{
			PC->ClientToast(R.Crew.BlastPower() ? TEXT("Zasáhni zlato ručně. Na odstřel potřebuješ 4 zásahy.") :
				TEXT("Nejdřív si pořiď roznětku ve výbavě [V]."),2);
			return;
		}
		const float Now = GetWorld()->GetTimeSeconds();
		FVector Hit;
		// Allow one early network packet without increasing sustained swing rate.
		const float Interval = R.SwingDelay();
		const float NextSwing = SrvSwing + Interval;
		const float Tolerance = FMath::Min(.045f,Interval*.45f);
		if (!bBlast && Now+Tolerance<NextSwing) return;
		if (!DigTarget(R,Hit))
		{
			if (bBlast) PC->ClientToast(TEXT("Přistup ke stěně, zamiř a uvolni místo na hlínu."),2);
			return;
		}
		SrvSwing = bBlast ? Now : FMath::Max(Now,NextSwing);
		MultiSwing();
		if (bBlast) R.Crew.Sparks -= 4;
		const int64 Strike = R.Crew.Strike(R.Power());
		G->Excavate(Hit,false,bBlast ? Strike*R.Crew.BlastPower() : Strike,false,bBlast);
		// Give an active player a chance to fill a backpack order even at full automation.
		if (Action==-2 && R.Crew.Owned[FShiftCrew::Rake] && FVector::Dist2D(P,R.Dirt.Last().Pos)<R.Crew.Reach())
			Mountain::Collect(R.Dirt,R.Dirt.Num()-1,ColorIx,R.Capacity());
	}
	else if (Action == 0 && AtCounter())
	{
		const int64 Total = G->Sell(ColorIx);
		if (!Total) return;
		PC->ClientToast(TEXT("Prodej   •   +")+Mountain::Money(Total), 1);
	}
	else if (Action == 0 || (Action == 17 && !AtCounter()))
	{
		const int i = R.Nearest(P);
		if (i < 0) return;
		if (!Mountain::Collect(R.Dirt,i,ColorIx,R.Capacity())) { PC->ClientToast(TEXT("Plný batoh. Zpátky k výkupu!"), 2); return; }
		for (int n=0; n<R.Crew.Owned[FShiftCrew::Rake]; ++n)
		{
			const int Next = R.Nearest(P);
			if (Next<0 || !Mountain::Collect(R.Dirt,Next,ColorIx,R.Capacity())) break;
		}
		G->MultiSfx(TEXT("S_Pop"), P, .65f, 1.1f);
	}
	else if (Action >= 1 && Action <= 4 && AtCounter())
	{
		int32& Level = R.Levels[Action-1];
		if (!Mountain::Buy(Action-1, Level, R.Cash)) { PC->ClientToast(TEXT("Na tohle vylepšení zatím nemáš."), 2); return; }
		G->MultiSfx(TEXT("S_Buy"), P, 1, 1);
	}
	else if (Action == 5)
	{
		State->Vote(this);
		return;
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
	if ((Action > 0 && Action <= 16 && Action != 8) || (bDig && R.Outside()))
	{
		if (AKopGameMode* GM = AKopGameMode::Get(this)) GM->Save();
	}
}
