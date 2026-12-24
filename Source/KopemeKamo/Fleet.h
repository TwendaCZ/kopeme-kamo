#pragma once

#include "CoreMinimal.h"
#include "Fleet.generated.h"

USTRUCT()
struct FFleetRoute
{
	GENERATED_BODY()

	UPROPERTY() FVector Pos = FVector(-190,100,0);
	UPROPERTY() int32 Load = 0;
	UPROPERTY() int64 Value = 0;
	UPROPERTY() int32 Gold = 0;
	UPROPERTY() float Wait = 0;
	UPROPERTY() bool bReturning = false;
	bool Valid(int Capacity) const;
};

USTRUCT()
struct FShiftCrew
{
	GENERATED_BODY()
	enum EOffer { Miner, Porter, Foreman, Broker, Rake, Lamp, Boots, Blaster, Slots };
	UPROPERTY() TArray<int32> Owned;
	UPROPERTY() TArray<int32> Training;
	UPROPERTY() TArray<FFleetRoute> Porters;
	UPROPERTY() float Work = 0;
	UPROPERTY() float Rush = 0;
	UPROPERTY() int32 Sparks = 0;
	UPROPERTY() int32 Fraction = 0;
	UPROPERTY() bool bRest = false;
	UPROPERTY() bool bStandBy = false;
	UPROPERTY() int64 Cuts = 0;
	UPROPERTY() int64 Hauled = 0;
	UPROPERTY() int64 Commission = 0;

	FShiftCrew() { Owned.Init(0,Slots); Training.Init(0,4); }
	static const TCHAR* Name(int Row);
	static int Limit(int Row);
	bool Valid() const;
	int Size() const { return Owned[Miner]+Owned[Porter]+Owned[Foreman]+Owned[Broker]; }
	int64 Price(int Row) const;
	int Tuition(int Row) const;
	int Capacity() const { return 2 + Training[Porter]; }
	float Pace() const { return 270.f + 45.f*Training[Porter]; }
	float Rate() const { return Owned[Miner]*(1.f+.25f*Training[Miner])/5.f; }
	int RallyPercent() const { return Owned[Foreman]*(12+3*Training[Foreman]); }
	int Margin() const { return Owned[Broker]*(5+Training[Broker]); }
	static int WorkY(int Index, bool bDrill)
	{
		// Leave room for the original tracked drill on the left.
		static constexpr int WithRig[] = {192,-198,154,-98,116,-60,78,40};
		return bDrill ? WithRig[Index] : (Index%2 ? -1 : 1)*(190-Index/2*42);
	}
	int Reach() const { return 235+35*Owned[Rake]; }
	int Radius() const { return 38+5*Owned[Lamp]; }
	int BlastPower() const { return Owned[Blaster] ? 3+2*Owned[Blaster] : 0; }
	int64 Strike(int64 Base) const { return Rush>0 ? (Base*(100+RallyPercent())+50)/100 : Base; }
};

USTRUCT()
struct FRobotFleet
{
	GENERATED_BODY()

	static constexpr int32 RoleCount = 8;
	static constexpr int32 MaxUnits = 120;
	static constexpr int32 MaxTier = 5;
	static constexpr int32 MaxBlueprints = 40;

	// Miner, courier, scanner, refiner, mechanic, generator, fabricator, demolition.
	UPROPERTY() TArray<int32> Counts;
	UPROPERTY() TArray<int32> Enabled;
	UPROPERTY() TArray<int32> Tiers;
	UPROPERTY() TArray<FFleetRoute> Routes;
	UPROPERTY() int32 Priority = 0;
	UPROPERTY() float Heat = 0;
	UPROPERTY() float Boost = 0;
	UPROPERTY() float Cooldown = 0;

	// Keep fractional progress across saves, including unspent processing charges.
	UPROPERTY() float Work = 0;
	UPROPERTY() float Scan = 0;
	UPROPERTY() float Polish = 0;
	UPROPERTY() float Fabrication = 0;
	UPROPERTY() float Blast = 0;
	UPROPERTY() int64 Parts = 0;
	UPROPERTY() int64 Delivered = 0;
	UPROPERTY() int64 Revenue = 0;
	UPROPERTY() int32 Blueprints = 0;

	FRobotFleet();
	bool Valid() const;
	int Total() const;
	int Active(int Role) const;
	int Cap(int Role) const;
	int Required(int Role) const;
	int64 Price(int Role) const;
	int64 BuildParts(int Role) const;
	int64 UpgradeCost(int Role) const;
	bool Buy(int Role, int64& Cash);
	bool Upgrade(int Role);
	void Prestige();

	float Supply() const;
	float Demand() const;
	float Efficiency() const;
	float BoostDuration() const;
	int64 BoostCost() const;
	float Rate(int Role) const;
	int CargoCap() const;
	float CourierSpeed() const;

private:
	float PermanentMultiplier() const;
	float BaseRate(int Role) const;
};
