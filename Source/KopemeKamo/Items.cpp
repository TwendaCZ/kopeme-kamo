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
	if (Run.Outside() || Run.Dirt.Num() >= Mountain::MaxLoose) return false;
	const FVector Eye = GetActorLocation() + FVector(0,0,60);
	const FVector Aim = GetBaseAimRotation().Vector();
	if (Aim.X < .35) return false;
	const double Reach = (Mountain::Face(Run.Dug) - Eye.X) / Aim.X;
	const FVector Hit = Eye + Aim * Reach;
	return Reach > 0 && Reach <= 275 && FMath::Abs(Hit.Y) < 280 && Hit.Z > 0 && Hit.Z < 320;
}

// -1 dig, 0 collect/sell, 1..4 buy, 5 enter next mountain. Only the server mutates the run.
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
		if (!CanDig(R) || Now - SrvSwing < Mountain::Delay(R.Levels[2]) * .91f) return;
		SrvSwing = Now;
		const FVector Aim = GetBaseAimRotation().Vector();
		const double X = Mountain::Face(R.Dug);
		const FVector Hit = P + FVector(0,0,60) + Aim * ((X-P.X)/Aim.X);
		FMountainClod& D = R.Dirt.AddDefaulted_GetRef();
		D.Value = Mountain::Scoop(R.Dug, R.Power());
		D.Pos = FVector(X - FMath::RandRange(38,95), FMath::Clamp(Hit.Y + FMath::RandRange(-58,58), -225., 225.), 14);
		R.Dug += D.Value;
		R.Cuts.Add(FVector(15 + R.Levels[0]*2, Hit.Y, Hit.Z));
		if (R.Cuts.Num() > 12) R.Cuts.RemoveAt(0);
		MultiSwing();
		G->MultiDebris(Hit - FVector(35,0,0), Kop::Wood, 6 + R.Levels[0]/2, 4 + R.Levels[0]*.22f);
		G->MultiSfx(R.Outside() ? TEXT("S_Win") : TEXT("S_Dig1"), Hit, .7f, FMath::FRandRange(.85f,1.15f));
		if (R.Outside()) G->MultiToast(TEXT("Denní světlo! Cesta ven je volná."), 1);
	}
	else if (Action == 0 && AtCounter())
	{
		int64 Total;
		if (!R.Bag(ColorIx, &Total)) return;
		R.Dirt.RemoveAll([this](const FMountainClod& D){ return D.Carrier == ColorIx; });
		R.Cash += Total;
		PC->ClientToast(FString::Printf(TEXT("+%lld Kč za hlínu"), Total), 1);
		G->MultiSfx(TEXT("S_Coin"), P, .8f, 1);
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
		const int32 Wins = R.Escapes + 1;
		R = FMountainRun();
		R.Escapes = Wins;
		int i = 0;
		for (TActorIterator<AKopChar> It(GetWorld()); It; ++It)
		{
			It->SetActorLocation(FVector(180, (i++ - 1)*95, 100));
			if (AController* C = It->GetController()) C->ClientSetRotation(FRotator::ZeroRotator);
		}
		G->MultiToast(TEXT("Další hora! Trvalý bonus +25 % k síle."), 1);
	}
	else return;
	G->Changed();
	if (Action > 0 || (Action == -1 && R.Outside())) if (AKopGameMode* GM = AKopGameMode::Get(this)) GM->Save();
}
