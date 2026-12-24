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

int AKopChar::Station() const
{
	const FVector P = Mountain::WorldPoint(GetActorLocation(),Side);
	for (int i=0; i<int(UE_ARRAY_COUNT(Kop::Stations)); ++i)
		if (FVector::Dist2D(P,Kop::Stations[i]) < 160) return i+1;
	return 0;
}

bool AKopChar::AimFace(const FMountainRun& Run, FVector& Hit, int& Lane) const
{
	if (Run.Outside()) return false;
	const FVector EyeAt = Mountain::WorldPoint(GetActorLocation(),Side) + FVector(0,0,60);
	FVector Look = GetBaseAimRotation().Vector();
	if (Side) { Look.X = -Look.X; Look.Y = -Look.Y; }
	for (Lane=0; Lane<3; ++Lane)
	{
		const FTransform X = FMountainRun::LaneX(Lane);
		const FVector Eye = X.InverseTransformPosition(EyeAt);
		const FVector Aim = X.InverseTransformVector(Look);
		if (Aim.X < .35) continue;
		const double Reach = (Run.FaceAt(Lane) - Eye.X) / Aim.X;
		const FVector P = Eye + Aim * Reach;
		if (Reach <= 0 || Reach > 275 || FMath::Abs(P.Y) >= 280 || P.Z <= 0 || P.Z >= 320) continue;
		Hit = X.TransformPosition(P);
		return true;
	}
	return false;
}

bool AKopChar::DigTarget(const FMountainRun& Run, FVector& Hit, int& Lane) const
{
	if (Run.Dirt.Num() >= Mountain::MaxLoose || Run.Bag(-1) >= Mountain::GroundLimit) return false;
	return AimFace(Run,Hit,Lane) && !Run.Blocked(Lane);
}

bool AKopChar::CanDig(const FMountainRun& Run) const
{
	FVector Hit;
	int Lane;
	return DigTarget(Run,Hit,Lane);
}

bool AKopChar::AimingAtVein(const FMountainRun& Run) const
{
	FVector Hit;
	int Lane;
	return DigTarget(Run,Hit,Lane) && !Lane && Run.HitsVein(Hit);
}

// -1 dig, 0 collect/sell, 1..4 buy, 5 next mountain, 6..9 robots, 10..15 talents, 16 park cart, 17 held pickup,
// 20..67 robot fleet, 121/122 furnace recipe, 123/124 sell steel/parts, 125 better furnace, 126/127 send drill/cart to the next gallery,
// 128 build a brace, 130..135 buildings. Only the server mutates the run.
void AKopChar::ServerUse_Implementation(int32 Action)
{
	AKopState* State = AKopState::Get(this);
	AMountainSide* G = State ? State->LaneFor(Side) : nullptr;
	AKopPC* PC = Cast<AKopPC>(GetController());
	if (!G || !PC || ColorIx < 0 || State->Locked()) return;
	FMountainRun& R = G->Run;
	const FVector P = Mountain::WorldPoint(GetActorLocation(),Side);
	if (Action >= 20 && Action < 100)
	{
		G->FleetCommand(Action,PC);
		return;
	}
	if (Action == -1)
	{
		const float Now = GetWorld()->GetTimeSeconds();
		FVector Hit;
		int Lane;
		if (Now + .1f < SrvSwing || !DigTarget(R,Hit,Lane)) return; // SrvSwing = next allowed time, .1 s absorbs network jitter
		SrvSwing = FMath::Max(SrvSwing,Now) + R.SwingDelay() * .91f;
		MultiSwing();
		G->Excavate(Hit,false,Lane);
	}
	else if (Action == 0 && AtCounter())
	{
		const int64 Total = G->Sell(ColorIx);
		if (!Total) return;
		PC->ClientToast(FString::Printf(TEXT("+%s Kč za batoh"), *Kop::Num(Total)), 1);
	}
	else if (Action == 0 && AtFurnace() && R.Bag(ColorIx))
	{
		const int Count = G->Unload(ColorIx);
		if (!Count) { PC->ClientToast(TEXT("Do pece patří ruda, uhlí a krystaly. Hlínu prodej u výkupu."),2); return; }
		PC->ClientToast(FString::Printf(TEXT("Do skladu   +%d"),Count),1);
	}
	else if (Action == 121 || Action == 122)
	{
		if (!AtFurnace()) return;
		const uint8 Want = uint8(Action-120);
		R.Mode = R.Mode == Want ? 0 : Want;
		G->MultiToast(R.Mode == 1 ? TEXT("Pec taví ocel.") : R.Mode == 2 ? TEXT("Pec vyrábí součástky.") : TEXT("Pec po téhle dávce zhasne."),1);
	}
	else if (Action == 123 || Action == 124)
	{
		if (!AtCounter()) return;
		const int64 Value = R.Take(Action-120,MAX_int32);
		if (!Value) { PC->ClientToast(TEXT("Nemáš co prodat."),2); return; }
		R.Cash += Value;
		G->MultiSfx(TEXT("S_Coin"),P,.8f,1.1f);
		G->MultiToast(FString::Printf(TEXT("+%s Kč za %s"),*Kop::Num(Value),Action == 123 ? TEXT("ocel") : TEXT("součástky")),1);
	}
	else if (Action == 125)
	{
		const int64 Cost = R.FurnacePrice();
		if (!AtFurnace()) return;
		if (!Cost || R.Cash < Cost) { PC->ClientToast(Cost ? TEXT("Na lepší pec zatím nemáš.") : TEXT("Už máš nejvyšší stupeň."),2); return; }
		R.Cash -= Cost;
		++R.Furnace;
		G->MultiSfx(TEXT("S_Buy"),P,1,.9f);
	}
	else if (Station() == 4 && ((Action == 126 && R.Drill) || (Action == 127 && R.Cart)))
	{
		static const TCHAR* To[] = { TEXT("rovně k východu"), TEXT("doleva na železo"), TEXT("doprava na uhlí") };
		uint8& Lane = Action == 126 ? R.DrillLane : R.CartLane;
		Lane = (Lane + 1) % 3;
		G->MultiToast(FString::Printf(TEXT("%s jede %s."),Action == 126 ? TEXT("Vrták") : TEXT("Vozík"),To[Lane]),1);
	}
	else if (Action >= 130 && Action < 130+Kop::NumBuilds && Station() == 5)
	{
		const int B = Action-130;
		const int64 Cost = R.BuildCash(B);
		if (!Cost) { PC->ClientToast(TEXT("Už máš nejvyšší stupeň."),2); return; }
		if (R.EnergyUsed() + FMountainRun::EnergyFor(B) > R.EnergyMax()) { PC->ClientToast(TEXT("Nemáš dost energie. Postav nebo vylepši generátor."),2); return; }
		if (!R.Builds[B])
			for (TActorIterator<AKopChar> It(GetWorld()); It; ++It)
			{
				const FVector Off = Mountain::WorldPoint(It->GetActorLocation(),Side) - Kop::Site(B);
				if (FMath::Abs(Off.X) < 115 && FMath::Abs(Off.Y) < 100) { PC->ClientToast(TEXT("Na stavbě někdo stojí."),2); return; }
			}
		if (R.Cash < Cost || R.Stock[3] < R.BuildSteel(B) || R.Stock[4] < R.BuildParts(B)) { PC->ClientToast(TEXT("Na tuhle stavbu ti ještě něco chybí."),2); return; }
		R.Cash -= Cost;
		R.Take(3,R.BuildSteel(B));
		R.Take(4,R.BuildParts(B));
		++R.Builds[B];
		R.Fleet.Plant = R.Builds[0];
		R.Fleet.Fans = R.Builds[2];
		G->Award(15*R.Builds[B]);
		G->MultiSfx(TEXT("S_Buy"),P,1,.75f);
		G->MultiToast(TEXT("Postaveno!"),1);
	}
	else if (Action == 128)
	{
		FVector Hit;
		int Lane;
		if (!AimFace(R,Hit,Lane) || !R.AtGate(Lane)) return;
		if (R.Stock[3] < R.BraceCost(Lane)) { PC->ClientToast(FString::Printf(TEXT("Na výztuž potřebuješ %d oceli, ve skladu je %d."),R.BraceCost(Lane),R.Stock[3]),2); return; }
		R.Take(3,R.BraceCost(Lane));
		++R.Braces[Lane];
		G->Award(10*R.Braces[Lane]);
		G->MultiSfx(TEXT("S_Clink"),P,1,.7f);
		G->MultiToast(Lane == 0 ? TEXT("Výztuž stojí. Cesta ven pokračuje!") : Lane == 1 ? TEXT("Výztuž stojí. Železo je teď bohatší.") : TEXT("Výztuž stojí. Uhlí je bohatší a objevují se krystaly."),1);
	}
	else if (Action == 0 || (Action == 17 && !Station()))
	{
		const int i = R.Nearest(P);
		if (i < 0) return;
		if (!Mountain::Collect(R.Dirt,i,ColorIx,R.Capacity())) { PC->ClientToast(TEXT("Plný batoh. Vrať se do základny."), 2); return; }
		G->MultiSfx(TEXT("S_Pop"), P, .65f, 1.1f);
	}
	else if (Action >= 1 && Action <= 4 && Station() == 3)
	{
		int32& Level = R.Levels[Action-1];
		const int Steel = Action == 1 && Mountain::Price(0,Level) ? R.SteelFor(Level) : 0;
		if (R.Stock[3] < Steel) { PC->ClientToast(FString::Printf(TEXT("Potřebuješ ještě ocel: %d / %d. Vyrob ji v peci."),R.Stock[3],Steel),2); return; }
		if (!Mountain::Buy(Action-1, Level, R.Cash)) { PC->ClientToast(Mountain::Price(Action-1,Level) ? TEXT("Na tohle vylepšení zatím nemáš.") : TEXT("Už máš nejvyšší stupeň."), 2); return; }
		R.Take(3,Steel);
		G->MultiSfx(TEXT("S_Buy"), P, 1, 1);
	}
	else if (Action == 5)
	{
		State->Vote(this);
		return;
	}
	else if ((Action == 6 || Action == 7) && Station() == 4)
	{
		const int64 Cost = R.BotPrice(Action-6);
		if (!Cost || R.Cash < Cost) { PC->ClientToast(Cost ? TEXT("Na tento nákup nemáš dost peněz.") : TEXT("Už máš nejvyšší stupeň."),2); return; }
		const int Parts = R.PartsFor(Action-6);
		if (R.Stock[4] < Parts) { PC->ClientToast(FString::Printf(TEXT("Potřebuješ součástky: %d / %d. Vyrob je v peci."),R.Stock[4],Parts),2); return; }
		R.Take(4,Parts);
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
	if ((Action > 0 && Action != 8 && Action != 17) || (Action == -1 && R.Outside()))
	{
		if (AKopGameMode* GM = AKopGameMode::Get(this)) GM->Save();
	}
}
