#include "Kop.h"
#include "Components/SceneComponent.h"

namespace
{
	const FVector UnloadPoint(-190,100,0);
}

AMountainSide::AMountainSide()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	Cave = CreateDefaultSubobject<USceneComponent>(TEXT("Gallery"));
	SetRootComponent(Cave);
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	SetNetUpdateFrequency(15.f);
}

void AMountainSide::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!Face) return;
	const AKopState* Match = AKopState::Get(this);
	if (!Match || Match->Locked()) return;
	if (HasAuthority())
	{
		if (Run.Drill || Run.Cart) WorkBots(Dt);
		if (Run.Fleet.Total() || Run.Crew.Size())
		{
			// A bounded server step keeps catch-up work predictable after a hitch.
			FleetClock = FMath::Min(.5f,FleetClock + Dt);
			while (FleetClock >= .1f)
			{
				FleetClock -= .1f;
				SimulateFleet(.1f);
			}
		}
	}
	if (GetNetMode() != NM_DedicatedServer)
	{
		if (Run.Drill || Run.Cart) AnimateBots(Dt);
		AnimateFleet(Dt);
		if (Run.Crew.Size() || Workers.Num()) AnimateCrew(Dt);
	}
}

void AMountainSide::Award(int32 Amount)
{
	const int32 OldRank = Run.Rank;
	Run.GainXP(Amount);
	if (Run.Rank > 61 && Run.Rank != OldRank)
		MultiToast(FString::Printf(TEXT("Úroveň %d   •   Mistr hory"),Run.Rank),1);
	else if (Run.Rank != OldRank)
		MultiToast(FString::Printf(TEXT("Úroveň %d   •   Nové body talentů   [T]"), Run.Rank),1);
}

// Calculate the same payout for the backpack preview and the actual sale.
// Carry fractional crowns between sales, including small early deliveries.
int64 FMountainRun::SaleValue(int Count, int64 Raw, int64* BonusHundredths) const
{
	if (Count<=0) return 0;
	const int Refined = FMath::Min(Count,int(Fleet.Polish));
	const int64 Sorted = Raw+(Raw*Refined+Count)/(2*Count);
	const int64 Extra = Sorted*Crew.Margin()+Crew.Fraction;
	if (BonusHundredths) *BonusHundredths = Extra;
	return Sorted+Extra/100;
}

// Use one transaction for people and machines. No payout until a load reaches the counter.
int64 AMountainSide::Sell(int32 OwnerId)
{
	if (OwnerId < 0) return 0;
	int64 Total;
	const int Count = Run.Bag(OwnerId,&Total);
	if (!Count) return 0;
	int Gold = 0;
	for (const FMountainClod& D : Run.Dirt)
		if (D.Carrier == OwnerId && D.bGold) ++Gold;
	Run.Dirt.RemoveAll([OwnerId](const FMountainClod& D){ return D.Carrier == OwnerId; });
	return Settle(Count,Gold,Total,OwnerId == Mountain::HaulerId);
}

int64 AMountainSide::Settle(int32 Count, int32 Gold, int64 Total, bool bCart)
{
	if (!Count) return 0;
	FRobotFleet& F = Run.Fleet;
	const int Refined = FMath::Min(Count,int(F.Polish));
	const int Forged = FMath::Min(Count,int(F.Fabrication));
	int64 Bonus = 0;
	Total = Run.SaleValue(Count,Total,&Bonus);
	Run.Crew.Fraction = int32(Bonus%100);
	Run.Crew.Commission += Bonus/100;
	F.Polish -= Refined;
	F.Fabrication -= Forged;
	F.Parts += Count + Forged;
	if (bCart) { F.Delivered += Count; F.Revenue += Total; }
	Run.Cash += Total;
	Award(Count * (bCart ? 1 : 3) + Gold * 5);
	RecordSale(Count,Gold,bCart);
	MultiSfx(TEXT("S_Coin"),UnloadPoint,bCart ? .24f : .8f,1);
	return Total;
}

void AMountainSide::Excavate(FVector Hit, bool bRobot, int64 Power, bool bGoldCharge, bool bBlast)
{
	FMountainClod& D = Run.Dirt.AddDefaulted_GetRef();
	const int64 Volume = Mountain::Scoop(Run.Dug,Power > 0 ? Power : (bRobot ? Run.DrillPower() : Run.Power()));
	D.bGold = bGoldCharge || (!bRobot && Run.HitsVein(Hit));
	D.Value = Volume * (D.bGold ? 3 : 1);
	if (D.bGold && !bRobot)
	{
		++Run.VeinSequence;
		FShiftCrew& C = Run.Crew;
		if (C.Owned[FShiftCrew::Foreman]) C.Rush = 12.f;
		if (!bBlast && C.BlastPower() && C.Sparks<12)
		{
			++C.Sparks;
			if (C.Sparks==4) MultiToast(TEXT("Odstřel připravený! Zamiř na stěnu a stiskni [Q]."),1);
		}
	}
	D.Pos = FVector(Hit.X - FMath::RandRange(38,95), FMath::Clamp(Hit.Y + FMath::RandRange(-58,58), -225., 225.), 14);
	Run.Dug += Volume;
	Run.Cuts.Add(FVector(15 + (bRobot ? 4*Run.Drill : Run.Levels[0]), Hit.Y, Hit.Z));
	if (Run.Cuts.Num() > 12) Run.Cuts.RemoveAt(0);
	if (!bRobot) Award(1);
	// A threshold can only be crossed once in each mountain, including after reload.
	for (const FMountainSeam& Seam : Mountain::Seams)
	{
		if (Run.Dug - Volume < Seam.Threshold && Run.Dug >= Seam.Threshold)
		{
			Award(Seam.Bonus);
			MultiToast(FString::Printf(TEXT("%s   •   +%d XP"),Seam.Name,Seam.Bonus),1);
			MultiSfx(TEXT("S_Ore"),Hit,.8f,1.1f);
		}
	}
	// Simulate every load but cap the number of particle systems and sounds.
	if (bRobot && Power > 0 && !bBlast && !Run.Outside() && FleetFx > 0) return;
	if (bRobot && Power > 0) FleetFx = .32f;
	MultiDebris(Hit - FVector(35,0,0), D.bGold ? Kop::Yellow : Kop::Wood, bBlast ? 18 : bRobot ? 5 : 6 + Run.Levels[0]/4, 4 + Run.Levels[0]*.12f);
	if (Run.Outside())
	{
		AKopState* Match = AKopState::Get(this);
		if (Match && Match->bRace && Match->Winner < 0)
			Match->MultiToast(Lane ? TEXT("Západ prorazil! Rozhodne doběh do cíle.") :
				TEXT("Východ prorazil! Rozhodne doběh do cíle."),4);
		else
		{
			MultiSfx(TEXT("S_Win"),Hit,1,1);
			MultiToast(TEXT("Denní světlo! Cesta ven je volná."),1);
		}
	}
	else if (bBlast) MultiSfx(TEXT("S_Boom"),Hit,.34f,.95f);
	else if (D.bGold) MultiSfx(TEXT("S_Ore"),Hit,.64f,1.22f);
	else MultiSfx(bRobot ? TEXT("S_Machine") : TEXT("S_Dig1"), Hit, bRobot ? .22f : .7f, FMath::FRandRange(.85f,1.15f));
}

void AMountainSide::WorkBots(float Dt)
{
	if (Run.Drill && !Run.bDrillPaused && !Run.Outside())
	{
		DrillTimer += Dt;
		// Leave space for the crew even if the cart can't keep up.
		if (DrillTimer >= Run.DrillDelay() && Run.Dirt.Num() < Mountain::MaxLoose - 4 &&
			Run.Bag(-1) < Mountain::GroundLimit - 4)
		{
			DrillTimer = 0;
			Excavate(FVector(Mountain::Face(Run.Dug),-155,FMath::RandRange(47,73)),true);
			Changed();
			if (Run.Outside()) if (AKopGameMode* GM = AKopGameMode::Get(this)) GM->Save();
		}
	}
	if (!Run.Cart) return;
	const int Load = Run.Bag(Mountain::HaulerId);
	if (Run.bCartParked && !Load && CartPos.Equals(UnloadPoint,1.))
	{
		bReturning = false;
		return;
	}
	if (Run.bCartParked || Load >= Run.CartCapacity()) bReturning = true;
	if (bReturning)
	{
		CartPos = FMath::VInterpConstantTo(CartPos,UnloadPoint,Dt,Run.CartSpeed());
		if (CartPos.Equals(UnloadPoint,1.))
		{
			Sell(Mountain::HaulerId);
			WaitTimer = 0;
			bReturning = false;
			Changed();
		}
		return;
	}

	// Re-evaluate the closest loose clod every tick. A player can take it first.
	int Best = INDEX_NONE;
	double Distance = 1.e9;
	for (int i=0; i<Run.Dirt.Num(); ++i)
	{
		const FMountainClod& D = Run.Dirt[i];
		if (D.Carrier != -1) continue;
		const double Dist = FVector::Dist2D(CartPos,D.Pos);
		if (Dist < Distance) { Distance = Dist; Best = i; }
	}
	if (Best == INDEX_NONE)
	{
		// Don't wait forever for a full load after a player stops digging.
		if (Load && (Run.Outside() || (WaitTimer += Dt) >= 2.5f)) bReturning = true;
		return;
	}
	WaitTimer = 0;
	FVector Target = Run.Dirt[Best].Pos;
	Target.Z = 0;
	CartPos = FMath::VInterpConstantTo(CartPos,Target,Dt,Run.CartSpeed());
	GatherTimer -= Dt;
	if (GatherTimer <= 0 && FVector::Dist2D(CartPos,Target) <= 48 &&
		Mountain::Collect(Run.Dirt,Best,Mountain::HaulerId,Run.CartCapacity()))
	{
		GatherTimer = .26f / (1 + .13f * Run.Cart);
		MultiSfx(TEXT("S_Pop"),CartPos,.28f,.8f);
		Changed();
	}
}

void FMountainRun::NextMountain(bool bPrestige)
{
	// Reset equipment and the tunnel. Keep player talents across expeditions.
	if (bPrestige) ++Escapes;
	Dug = Cash = 0;
	Crew = FShiftCrew();
	Cart = Drill = 0;
	bDrillPaused = bCartParked = false;
	Sold = VeinSequence = OrderRate = 0;
	OrderIndex = OrderProgress = 0;
	Cuts.Reset();
	Dirt.Reset();
	Levels.Init(0,4);
}
