#include "Kop.h"

// Alternate sides so a held button cannot mine every bonus without aiming.
// The target tracks the face, but the drill never consumes it. No clock or random
// stream to synchronize on join or when loading a saved expedition.
FVector FMountainRun::VeinCenter() const
{
	const int64 Step = VeinSequence + 11LL * Escapes;
	const int Sign = (Step % 2 == 0) ? 1 : -1;
	const int Slot = int((Step * 37 + (Step / 7) * 13) % 97);
	const int Height = int((Step * 61 + (Step / 3) * 7) % 111);
	return FVector(Mountain::Face(Dug),Sign*(54+Slot),104+Height);
}

bool FMountainRun::HitsVein(FVector Hit) const
{
	return HasVein() && FVector::DistSquared(Hit,VeinCenter()) <= 38.*38.;
}

namespace
{
	enum class EDelivery { Gold, Any, Backpack, Craft };
	struct FDeliveryOrder
	{
		EDelivery Kind;
		const TCHAR* Title;
		int Start;
		int Growth;
		int PayPerClod;
	};
	const FDeliveryOrder Orders[] = {
		{EDelivery::Gold, TEXT("Prodej zlaté hroudy"), 2, 1, 3},
		{EDelivery::Craft, TEXT("Vyrob v peci"), 2, 2, 5},
		{EDelivery::Any, TEXT("Prodej hroudy"), 8, 5, 1},
		{EDelivery::Backpack, TEXT("Prodej z batohu"), 6, 3, 2},
		{EDelivery::Any, TEXT("Prodej hroudy"), 12, 6, 1}
	};
	const FDeliveryOrder& CurrentOrder(int32 Index)
	{
		return Orders[Index % UE_ARRAY_COUNT(Orders)];
	}
}

FString FMountainRun::OrderName() const
{
	return CurrentOrder(OrderIndex).Title;
}

int FMountainRun::OrderGoal() const
{
	const FDeliveryOrder& Order = CurrentOrder(OrderIndex);
	return Order.Start + Order.Growth * FMath::Min(18,OrderIndex / int32(UE_ARRAY_COUNT(Orders)));
}

int FMountainRun::OrderXP() const
{
	return 8 + OrderGoal() * CurrentOrder(OrderIndex).PayPerClod;
}

int64 FMountainRun::OrderPay() const
{
	return OrderRate * OrderGoal() * CurrentOrder(OrderIndex).PayPerClod;
}

void AMountainSide::RecordSale(int Count, int Gold, bool bCart)
{
	// A sale belongs to one order only. Lock its rate on issue, so upgrades
	// can't change the price retroactively while cargo is on its way.
	const bool bActive = Run.HasOrder();
	Run.Sold += Count;
	if (!bActive)
	{
		if (Run.Sold >= 4 && !Run.Outside()) Run.OrderRate = Run.Power();
		return;
	}

	switch (CurrentOrder(Run.OrderIndex).Kind)
	{
		case EDelivery::Gold: Run.OrderProgress += Gold; break;
		case EDelivery::Backpack: if (!bCart) Run.OrderProgress += Count; break;
		case EDelivery::Any: Run.OrderProgress += Count; break;
		case EDelivery::Craft: break;
	}
	if (Run.OrderProgress < Run.OrderGoal())
	{
		if (Run.Outside() && Run.Dirt.IsEmpty()) Run.OrderRate = 0;
		return;
	}
	FinishOrder();
}

void AMountainSide::RecordCraft()
{
	if (Run.HasOrder() && CurrentOrder(Run.OrderIndex).Kind == EDelivery::Craft && ++Run.OrderProgress >= Run.OrderGoal()) FinishOrder();
}

void AMountainSide::FinishOrder()
{
	const int64 Pay = Run.OrderPay();
	const int Bonus = Run.OrderXP();
	Run.Cash += Pay;
	Award(Bonus);
	MultiToast(FString::Printf(TEXT("Zakázka splněna   •   +%s Kč   •   +%d XP"),*Kop::Num(Pay),Bonus),1);
	MultiSfx(TEXT("S_Buy"),Kop::CartHome,.48f,1.26f);
	++Run.OrderIndex;
	Run.OrderProgress = 0;
	Run.OrderRate = Run.Outside() ? 0 : Run.Power();
}
