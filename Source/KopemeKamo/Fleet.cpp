#include "Fleet.h"
#include "Mountain.h"

namespace
{
	struct FFleetSpec
	{
		int32 Limit;
		int32 UnlockAt;
		int64 Cost;
		int32 NextPercent;
		int32 Assembly;
		int32 Research;
		int32 Watts;
		float Output;
	};

	// Cash scales by role, while assembly and research compete for the same
	// pool of parts. A larger tool alone cannot buy every fleet upgrade.
	constexpr FFleetSpec FleetSpecs[] = {
		// Cap  Crew    Cash  Next%  Parts  Lab  Power  Output per second
		{ 24,    0,     220,  204,    12,  24,   2,    .24f },  // Miner
		{ 32,    0,     140,  171,     8,  16,   1,    0.f  },  // Courier
		{ 12,    3,    1300,  365,    18,  32,   2,    .09f },  // Scanner
		{ 12,    7,    5500,  320,    24,  40,   2,    .24f },  // Refiner
		{ 12,   12,   26000,  280,    32,  48,   1,   1.6f  },  // Mechanic
		{ 12,   16,   90000,  245,    40,  60,   0,  15.f   },  // Generator
		{ 12,   24,  500000,  206,    64,  72,   3,    .30f },  // Fabricator
		{ 12,   40, 6000000,  176,   100, 100,   5,    .035f}   // Demolition
	};
	static_assert(UE_ARRAY_COUNT(FleetSpecs) == FRobotFleet::RoleCount);

	bool IsFleetRole(int Role)
	{
		return Role >= 0 && Role < FRobotFleet::RoleCount;
	}

	bool InFleetRange(float Value, float Limit)
	{
		return FMath::IsFinite(Value) && Value >= 0.f && Value <= Limit;
	}
}

FRobotFleet::FRobotFleet()
{
	Counts.Init(0, RoleCount);
	Enabled.Init(1, RoleCount);
	Tiers.Init(0, RoleCount);
}

bool FRobotFleet::Valid() const
{
	if (Counts.Num() != RoleCount || Enabled.Num() != RoleCount || Tiers.Num() != RoleCount) return false;
	if (Blueprints < 0 || Blueprints > MaxBlueprints || Priority < 0 || Priority > 2 || Plant < 0 || Plant > 3 || Fans < 0 || Fans > 3) return false;
	if (Parts < 0 || Parts > 2 * Mountain::Goal || Delivered < 0 || Delivered > Mountain::Goal ||
		Revenue < 0 || Revenue > MAX_int64 / 2) return false;
	// Specs are sorted by unlock size. A later role cannot unlock an earlier one.
	int Size = 0;
	for (int I = 0; I < RoleCount; ++I)
	{
		if (Counts[I] < 0 || Counts[I] > Cap(I) || Enabled[I] < 0 || Enabled[I] > 1) return false;
		if (Tiers[I] < 0 || Tiers[I] > MaxTier || (Tiers[I] && !Counts[I])) return false;
		if (Counts[I] && Size < Required(I)) return false;
		Size += Counts[I];
	}
	if (Size > MaxUnits || Routes.Num() != Counts[1]) return false;
	if (!InFleetRange(Heat, 100.f) || !InFleetRange(Boost, BoostDuration()) || !InFleetRange(Cooldown, 3600.f)) return false;
	for (float Charge : {Work, Scan, Polish, Fabrication, Blast})
		if (!InFleetRange(Charge, 100.f)) return false;
	for (const FFleetRoute& Route : Routes)
	{
		if (Route.Pos.ContainsNaN() || Route.Pos.X < -1000. || Route.Pos.X > 4150. ||
			FMath::Abs(Route.Pos.Y) > 2300. || Route.Pos.Z != 0. || !InFleetRange(Route.Wait, 3600.f)) return false;
		if (Route.Load < 0 || Route.Load > CargoCap() || Route.Gold < 0 || Route.Gold > Route.Load) return false;
		int RawLoad = 0;
		for (int I = 0; I < 3; ++I)
		{
			if (Route.Raw[I] < 0 || Route.Raw[I] > Route.Load || Route.RawValue[I] < 0 || Route.RawValue[I] > 16 * Mountain::Goal * Route.Raw[I]) return false;
			RawLoad += Route.Raw[I];
		}
		if (RawLoad > Route.Load || Route.Value < 0 || Route.Value > 16 * Mountain::Goal * Route.Load) return false;
	}
	return true;
}

int FRobotFleet::Total() const
{
	int Sum = 0;
	for (int Count : Counts) Sum += Count;
	return Sum;
}

int FRobotFleet::Active(int Role) const
{
	return IsFleetRole(Role) && Enabled[Role] ? Counts[Role] : 0;
}

int FRobotFleet::Cap(int Role) const
{
	return IsFleetRole(Role) ? FleetSpecs[Role].Limit : 0;
}

int FRobotFleet::Required(int Role) const
{
	return IsFleetRole(Role) ? FMath::Max(0, FleetSpecs[Role].UnlockAt - Blueprints) : MaxUnits + 1;
}

int64 FRobotFleet::Price(int Role) const
{
	if (!IsFleetRole(Role) || Counts[Role] >= Cap(Role) || Total() >= MaxUnits) return 0;
	const FFleetSpec& Spec = FleetSpecs[Role];
	int64 Cost = Spec.Cost;
	// Whole crowns, deterministic for both the shop preview and the server.
	for (int N = 0; N < Counts[Role]; ++N) Cost = (Cost * Spec.NextPercent + 99) / 100;
	return Cost;
}

int64 FRobotFleet::BuildParts(int Role) const
{
	if (!IsFleetRole(Role) || Counts[Role] >= Cap(Role) || Total() >= MaxUnits) return 0;
	const int N = Counts[Role];
	return FleetSpecs[Role].Assembly * (24 + N * N) / 24;
}

int64 FRobotFleet::UpgradeCost(int Role) const
{
	if (!IsFleetRole(Role) || Tiers[Role] >= MaxTier) return 0;
	int64 Cost = FleetSpecs[Role].Research;
	for (int N = 0; N < Tiers[Role]; ++N) Cost *= 5;
	return Cost;
}

bool FRobotFleet::Buy(int Role, int64& Cash)
{
	const int64 Cost = Price(Role);
	const int64 Materials = BuildParts(Role);
	if (!Cost || Total() < Required(Role) || Cash < Cost || Parts < Materials) return false;
	Cash -= Cost;
	Parts -= Materials;
	++Counts[Role];
	if (Role == 1) Routes.AddDefaulted();
	return true;
}

bool FRobotFleet::Upgrade(int Role)
{
	const int64 Cost = UpgradeCost(Role);
	if (!Cost || !Counts[Role] || Parts < Cost) return false;
	Parts -= Cost;
	++Tiers[Role];
	return true;
}

void FRobotFleet::Prestige()
{
	const int Size = Total();
	const int Earned = 1 + (Size >= 40) + (Size >= 100);
	const int Plans = FMath::Min(MaxBlueprints, Blueprints + Earned);
	*this = FRobotFleet();
	Blueprints = Plans;
}

float FRobotFleet::PermanentMultiplier() const
{
	return 1.f + .015f * Blueprints;
}

float FRobotFleet::BaseRate(int Role) const
{
	return Active(Role) * FleetSpecs[Role].Output * (1.f + .24f * Tiers[Role]) * PermanentMultiplier();
}

float FRobotFleet::Supply() const
{
	return 22.f + 12.f * Plant + BaseRate(5);
}

float FRobotFleet::Demand() const
{
	float Load = 0.f;
	for (int I = 0; I < RoleCount; ++I) Load += Active(I) * FleetSpecs[I].Watts;
	return Load;
}

float FRobotFleet::Efficiency() const
{
	const float Power = FMath::Min(1.f, Supply() / FMath::Max(1.f, Demand()));
	const float Cooling = 1.f - FMath::Max(0.f, Heat - 70.f) / 60.f;
	// Even a fully overheated, undersupplied fleet can unload and recover.
	return FMath::Max(.3f, Power * Cooling) * (Boost > 0.f ? 1.75f : 1.f);
}

float FRobotFleet::BoostDuration() const
{
	return 18.f + .3f * Blueprints;
}

int64 FRobotFleet::BoostCost() const
{
	return 12 + Total();
}

float FRobotFleet::Rate(int Role) const
{
	if (!IsFleetRole(Role)) return 0.f;
	if (Role == 1) return float(Active(Role));
	const float Base = BaseRate(Role);
	// Generators supply the grid independently. Efficiency itself needs Supply().
	if (!Base || Role == 5) return Base;
	const float Effective = Base * Efficiency();
	if (Role == 0) return FMath::Min(15.f, Effective);
	if (Role == 7) return FMath::Min(1.f, Effective);
	return Effective;
}

int FRobotFleet::CargoCap() const
{
	return 3 + 2 * Tiers[1];
}

float FRobotFleet::CourierSpeed() const
{
	return 390.f * (1.f + .18f * Tiers[1]) * PermanentMultiplier() * Efficiency();
}
