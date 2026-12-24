#include "Kop.h"

namespace
{
	const FVector FleetDock(-190,100,0);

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
				!F.Price(Trade) ? TEXT("Dosažen limit robotů.") : TEXT("Chybí peníze nebo díly."),2);
			return;
		}
		PC->ClientToast(FString::Printf(TEXT("Posily +%d   •   Flotila %d / %d"),Bought,F.Total(),FRobotFleet::MaxUnits),1);
	}
	else if (Action >= 30 && Action < 38)
	{
		if (!F.Upgrade(Action-30))
		{
			PC->ClientToast(TEXT("Ověř počet dílů, vlastnictví robota a úroveň výzkumu."),2);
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
			PC->ClientToast(TEXT("Turbo není připravené. Zkontroluj čas a díly."),2);
			return;
		}
		F.Parts -= F.BoostCost();
		F.Boost = F.BoostDuration();
		F.Cooldown = F.Boost + 45.f;
		MultiToast(TEXT("Turbo! Výkon flotily +75 %. Hlídej teplotu."),1);
	}
	else if (Action == 51) F.Priority = (F.Priority+1)%3;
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
	const bool bOpen = Run.Outside();
	bool bDirty = DigCrew(Dt);
	FleetFx = FMath::Max(0.f,FleetFx-Dt);
	F.Boost = FMath::Max(0.f,F.Boost-Dt);
	F.Cooldown = FMath::Max(0.f,F.Cooldown-Dt);

	// The first small squad runs cool. Later the player must balance extraction,
	// transport and power, or accept a warm, slower line that still functions.
	const float Excess = FMath::Max(0.f,F.Demand()-F.Supply());
	const float ThermalLoad = .055f*F.Demand() + .065f*Excess + (F.Boost>0 ? 4.5f : 0);
	F.Heat = FMath::Clamp(F.Heat + Dt*(ThermalLoad-1.25f-F.Rate(4)),0.f,100.f);
	F.Polish = FMath::Min(100.f,F.Polish+Dt*F.Rate(3));
	F.Fabrication = FMath::Min(100.f,F.Fabrication+Dt*F.Rate(6));
	if (!Run.Outside())
	{
		F.Scan = FMath::Min(100.f,F.Scan+Dt*F.Rate(2));
		F.Work = FMath::Min(2.f,F.Work+Dt*F.Rate(0));
		F.Blast = FMath::Min(1.1f,F.Blast+Dt*F.Rate(7));
		int Free = FMath::Min(Mountain::GroundLimit-Run.Bag(-1),Mountain::MaxLoose-Run.Dirt.Num())-4;
		const int64 Base = Mountain::Power(Run.Levels[0],Run.Escapes);
		if (F.Active(7) && F.Blast >= 1 && Free > 0)
		{
			F.Blast -= 1.f;
			Excavate(FVector(Mountain::Face(Run.Dug),0,140),true,Base*12,false,true);
			--Free;
			bDirty = true;
		}
		while (F.Active(0) && F.Work >= 1 && Free > 0 && !Run.Outside())
		{
			const bool bGold = F.Scan >= 1;
			if (bGold) F.Scan -= 1;
			F.Work -= 1;
			NextMiner = (NextMiner + 1)%F.Active(0);
			const int Y = (NextMiner*83 + 53)%370 - 185;
			const int Z = 50 + (NextMiner*53)%185;
			Excavate(FVector(Mountain::Face(Run.Dug),Y,Z),true,(Base+1)/2,bGold);
			--Free;
			bDirty = true;
		}
	}

	// Couriers have their own physical cargo. A clod leaves the ground exactly
	// once, then remains in the route save until the vehicle reaches the dock.
	TBitArray<> Taken(false,Run.Dirt.Num());
	TBitArray<> Picked(false,Run.Dirt.Num());
	int Unclaimed = Run.Bag(-1);
	bool bCollected = false;
	// Share reservations between the two professions so a courier and a
	// porter never head for the same clod. One route owns each collected load.
	auto MoveLoad = [&](FFleetRoute& Route, bool bActive, float Speed, int Capacity, bool bPorter, int Preferred)
	{
		if (!bActive && (Route.Load || !Route.Pos.Equals(FleetDock,1.))) Route.bReturning = true;
		if (Route.Load >= Capacity) Route.bReturning = true;
		if (Route.bReturning)
		{
			Route.Pos = FMath::VInterpConstantTo(Route.Pos,FleetDock,Dt,Speed);
			if (Route.Pos.Equals(FleetDock,1.))
			{
				const FFleetRoute Delivery = Route;
				Route = FFleetRoute();
				if (bPorter) Run.Crew.Hauled += Delivery.Load;
				Settle(Delivery.Load,Delivery.Gold,Delivery.Value,true);
				bDirty = true;
			}
			return;
		}
		if (!bActive) return;
		// Reuse the initial pick unless a closer carrier got there first.
		int i = INDEX_NONE;
		if (Unclaimed)
			i = Preferred!=INDEX_NONE && !Taken[Preferred] ? Preferred : SelectCargo(Run,Route.Pos,Taken);
		if (i == INDEX_NONE)
		{
			if (Route.Load && (Run.Outside() || (Route.Wait += Dt) >= 1.4f)) Route.bReturning = true;
			return;
		}
		Taken[i] = true;
		--Unclaimed;
		const FMountainClod& D = Run.Dirt[i];
		const FVector Target(D.Pos.X,D.Pos.Y,0);
		Route.Pos = FMath::VInterpConstantTo(Route.Pos,Target,Dt,Speed);
		if (FVector::DistSquared(Route.Pos,Target) > 42.*42.) return;
		++Route.Load;
		Route.Value += D.Value;
		if (D.bGold) ++Route.Gold;
		Route.Wait = 0;
		Picked[i] = true;
		bCollected = true;
		bDirty = true;
	};
	// A porter leaving the counter used to reserve the best clod even if a
	// courier was right over it. Give the shortest pickup time first choice.
	struct FPickup
	{
		FFleetRoute* Route;
		float Speed;
		int Capacity;
		bool bPorter;
		double TimeSquared;
		int Preferred;
	};
	TArray<FPickup,TInlineAllocator<40>> Queue;
	auto Dispatch = [&](FFleetRoute& Route, bool bActive, float Speed, int Capacity, bool bPorter)
	{
		if (!bActive || Route.bReturning || Route.Load>=Capacity || !Unclaimed)
		{
			MoveLoad(Route,bActive,Speed,Capacity,bPorter,INDEX_NONE);
			return;
		}
		const int Pick = SelectCargo(Run,Route.Pos,Taken);
		if (Pick==INDEX_NONE) return;
		const double ETA = FVector::DistSquared(Route.Pos,Run.Dirt[Pick].Pos)/(Speed*Speed);
		int At = Queue.Num();
		while (At>0 && Queue[At-1].TimeSquared>ETA) --At;
		Queue.Insert(FPickup{&Route,Speed,Capacity,bPorter,ETA,Pick},At);
	};
	const float Speed = F.CourierSpeed();
	for (FFleetRoute& Route : Run.Crew.Porters)
		Dispatch(Route,!Run.Crew.bStandBy,Run.Crew.Pace(),Run.Crew.Capacity(),true);
	for (FFleetRoute& Route : F.Routes)
		Dispatch(Route,F.Active(1)>0,Speed,F.CargoCap(),false);
	for (const FPickup& Job : Queue)
		MoveLoad(*Job.Route,true,Job.Speed,Job.Capacity,Job.bPorter,Job.Preferred);
	// Keep every reservation index stable until all routes have been serviced.
	if (bCollected)
		for (int I=Run.Dirt.Num()-1; I>=0; --I)
			if (Picked[I]) Run.Dirt.RemoveAt(I);
	if (bDirty) Refresh();
	if (!bOpen && Run.Outside()) if (AKopGameMode* GM = AKopGameMode::Get(this)) GM->Save();
}
