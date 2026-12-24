#pragma once

#include "CoreMinimal.h"
#include "Fleet.generated.h"

USTRUCT()
struct FFleetRoute
{
	GENERATED_BODY()

	UPROPERTY() FVector Pos = FVector(-400,60,0);
	UPROPERTY() int32 Load = 0;
	UPROPERTY() int64 Value = 0;
	UPROPERTY() int32 Gold = 0;
	UPROPERTY() int32 Raw[3] = {};        // iron, coal, crystal; part of Load, not of Value
	UPROPERTY() int64 RawValue[3] = {};
	UPROPERTY() float Wait = 0;
	UPROPERTY() bool bReturning = false;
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
	UPROPERTY() int32 Plant = 0;           // levels of the generator and ventilation buildings
	UPROPERTY() int32 Fans = 0;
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
