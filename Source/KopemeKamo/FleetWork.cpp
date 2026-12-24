#include "Kop.h"

namespace
{
	const FVector FleetDock(-400,60,0);

	// Prioritise a short trip when two loads have equal priority. Reserved
	// indices are only valid for this step; removals never swap the tail.
	int SelectCargo(const FMountainRun& R, FVector From, const TBitArray<>& Taken)
	{
		int Best = INDEX_NONE;
		int64 BestValue = -1;
		double BestDistance = 0;
		for (int i=0; i<R.Dirt.Num(); ++i)
		{
			const FMountainClod& D = R.Dirt[i];
			if (D.Carrier != -1 || Taken[i]) continue;
			const int64 Weight = R.Fleet.Priority == 2 ? D.Value :
				(R.Fleet.Priority == 1 && D.bGold ? 1 : 0);
			const double Distance = FVector::DistSquared(From,D.Pos);
			if (Weight > BestValue || (Weight == BestValue && Distance < BestDistance))
			{
				Best = i;
				BestValue = Weight;
				BestDistance = Distance;
			}
		}
		return Best;
	}
}

void AMountainSide::FleetCommand(int32 Action, AKopPC* PC)
{
	if (!HasAuthority() || !PC) return;
	FRobotFleet& F = Run.Fleet;
	if ((Action >= 20 && Action < 28) || (Action >= 60 && Action < 68))
	{
		const int Trade = Action%10;
		const int Batch = Action >= 60 ? 5 : 1;
		int Bought = 0;
		while (Bought < Batch && F.Buy(Trade,Run.Cash)) ++Bought;
		if (!Bought)
		{
			PC->ClientToast(F.Total() < F.Required(Trade) ? TEXT("Nejdřív rozšiř flotilu.") :
				!F.Price(Trade) ? TEXT("Dosažen limit robotů.") : TEXT("Chybí peníze nebo šrouby."),2);
			return;
		}
		PC->ClientToast(FString::Printf(TEXT("Posily +%d   •   Flotila %d / %d"),Bought,F.Total(),FRobotFleet::MaxUnits),1);
	}
	else if (Action >= 30 && Action < 38)
	{
		if (!F.Upgrade(Action-30))
		{
			PC->ClientToast(TEXT("Na vylepšení chybí šrouby nebo robot."),2);
			return;
		}
		PC->ClientToast(TEXT("Výzkum dokončen pro celou skupinu."),1);
	}
	else if (Action >= 40 && Action < 48)
	{
		const int Trade = Action-40;
		if (!F.Counts[Trade]) return;
		F.Enabled[Trade] = 1 - F.Enabled[Trade];
		if (Trade == 1 && !F.Enabled[1])
			for (FFleetRoute& Route : F.Routes) Route.bReturning = true;
	}
	else if (Action == 50)
	{
		if (!F.Total() || F.Boost > 0 || F.Cooldown > 0 || F.Parts < F.BoostCost())
		{
			PC->ClientToast(TEXT("Turbo není připravené. Zkontroluj čas a šrouby."),2);
			return;
		}
		F.Parts -= F.BoostCost();
		F.Boost = F.BoostDuration();
		F.Cooldown = F.Boost + 45.f;
		MultiToast(TEXT("Turbo! Výkon flotily +75 %. Hlídej teplotu."),1);
	}
	else if (Action == 51) F.Priority = (F.Priority+1)%3;
	else if (Action == 52) Run.FleetLane = (Run.FleetLane+1)%3;
	else return;

	Changed();
	if (Action < 40 || Action >= 60)
	{
		MultiSfx(TEXT("S_Buy"),FleetDock,.5f,1.12f);
		if (AKopGameMode* GM = AKopGameMode::Get(this)) GM->Save();
	}
}

void AMountainSide::SimulateFleet(float Dt)
{
	FRobotFleet& F = Run.Fleet;
	bool bDirty = false;
	const bool bOpen = Run.Outside();
	FleetFx = FMath::Max(0.f,FleetFx-Dt);
	F.Boost = FMath::Max(0.f,F.Boost-Dt);
	F.Cooldown = FMath::Max(0.f,F.Cooldown-Dt);

	// The first small squad runs cool. Later the player must balance extraction,
	// transport and power, or accept a warm, slower line that still functions.
	const float Excess = FMath::Max(0.f,F.Demand()-F.Supply());
	const float ThermalLoad = .055f*F.Demand() + .065f*Excess + (F.Boost>0 ? 4.5f : 0);
	F.Heat = FMath::Clamp(F.Heat + Dt*(ThermalLoad-1.25f-.8f*F.Fans-F.Rate(4)),0.f,100.f);
	F.Polish = FMath::Min(100.f,F.Polish+Dt*F.Rate(3));
	F.Fabrication = FMath::Min(100.f,F.Fabrication+Dt*F.Rate(6));
	if (!bOpen)
	{
		F.Scan = FMath::Min(100.f,F.Scan+Dt*F.Rate(2));
		F.Work = FMath::Min(2.f,F.Work+Dt*F.Rate(0));
		F.Blast = FMath::Min(1.f,F.Blast+Dt*F.Rate(7));
		int Free = FMath::Min(Mountain::GroundLimit-Run.Bag(-1),Mountain::MaxLoose-Run.Dirt.Num())-4;
		const int64 Base = Mountain::Power(Run.Levels[0],Run.Escapes);
		const int Dig = Run.FleetLane;
		const FTransform X = FMountainRun::LaneX(Dig);
		auto Hit = [&](double Y, double Z) { return X.TransformPosition(FVector(Run.FaceAt(Dig),Y,Z)); };
		if (F.Active(7) && F.Blast >= 1 && Free > 0 && !Run.Blocked(Dig))
		{
			F.Blast = 0;
			Excavate(Hit(0,140),true,Dig,FMath::Min(Base*12,Mountain::Goal),false,true);
			--Free;
			bDirty = true;
		}
		while (F.Active(0) && F.Work >= 1 && Free > 0 && !Run.Outside() && !Run.Blocked(Dig))
		{
			const bool bGold = !Dig && F.Scan >= 1;
			if (bGold) F.Scan -= 1;
			F.Work -= 1;
			NextMiner = (NextMiner + 1)%F.Active(0);
			const int Y = (NextMiner*83 + 53)%370 - 185;
			const int Z = 50 + (NextMiner*53)%185;
			Excavate(Hit(Y,Z),true,Dig,(Base+1)/2,bGold);
			--Free;
			bDirty = true;
		}
	}

	// Couriers have their own physical cargo. A clod leaves the ground exactly
	// once, then remains in the route save until the vehicle reaches the dock.
	TBitArray<> Taken(false,Run.Dirt.Num());
	const float Speed = F.CourierSpeed();
	const int Capacity = F.CargoCap();
	for (FFleetRoute& Route : F.Routes)
	{
		if (!F.Active(1) && (Route.Load || !Route.Pos.Equals(FleetDock,1.))) Route.bReturning = true;
		if (Route.Load >= Capacity) Route.bReturning = true;
		if (Route.bReturning)
		{
			Route.Pos = FMath::VInterpConstantTo(Route.Pos,FMountainRun::Path(Route.Pos,FleetDock),Dt,Speed);
			if (Route.Pos.Equals(FleetDock,1.))
			{
				int Raws = 0;
				for (int K=0; K<3; ++K)
				{
					StoreRaw(K,Route.Raw[K],Route.RawValue[K]);
					Raws += Route.Raw[K];
				}
				F.Parts += Raws;
				F.Delivered += Raws;
				Award(Raws);
				Settle(Route.Load-Raws,Route.Gold,Route.Value,true);
				Route = FFleetRoute();
				bDirty = true;
			}
			continue;
		}
		if (!F.Active(1)) continue;
		const int i = SelectCargo(Run,Route.Pos,Taken);
		if (i == INDEX_NONE)
		{
			if (Route.Load && (Run.Outside() || (Route.Wait += Dt) >= 1.4f)) Route.bReturning = true;
			continue;
		}
		Taken[i] = true;
		const FMountainClod& D = Run.Dirt[i];
		const FVector Target(D.Pos.X,D.Pos.Y,0);
		Route.Pos = FMath::VInterpConstantTo(Route.Pos,FMountainRun::Path(Route.Pos,Target),Dt,Speed);
		if (FVector::DistSquared(Route.Pos,Target) > 42.*42.) continue;
		++Route.Load;
		if (D.Kind) { ++Route.Raw[D.Kind-1]; Route.RawValue[D.Kind-1] += D.Value; }
		else Route.Value += D.Value;
		if (D.bGold) ++Route.Gold;
		Route.Wait = 0;
		Run.Dirt.RemoveAt(i);
		Taken.RemoveAt(i,1);
		bDirty = true;
	}
	if (bDirty) Refresh();
	if (!bOpen && Run.Outside()) if (AKopGameMode* GM = AKopGameMode::Get(this)) GM->Save();
}
