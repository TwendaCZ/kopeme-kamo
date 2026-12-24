#include "Kop.h"

namespace
{
	struct FCrewOffer
	{
		const TCHAR* Title;
		int Cap;
		int Base;
		int FirstIncrease;
		int LaterIncrease;
		int Lessons;
	};

	constexpr FCrewOffer CrewShop[] = {
		{TEXT("Kopáč"),       8,  48,  6, 12, 18},
		{TEXT("Nosič"),       8,  32,  6, 12, 14},
		{TEXT("Předák"),      4, 420, 26, 68, 42},
		{TEXT("Obchodník"),   4, 950, 32, 76, 60},
		{TEXT("Hrábě"),       5,  24, 14, 30,  0},
		{TEXT("Čelovka"),     5,  65, 16, 32,  0},
		{TEXT("Běžecké boty"),5, 120, 19, 36,  0},
		{TEXT("Roznětka"),    5, 280, 24, 42,  0}
	};
	static_assert(UE_ARRAY_COUNT(CrewShop)==FShiftCrew::Slots);
}

const TCHAR* FShiftCrew::Name(int Row) { return CrewShop[Row].Title; }
int FShiftCrew::Limit(int Row) { return CrewShop[Row].Cap; }

int64 FShiftCrew::Price(int Row) const
{
	if (!Owned.IsValidIndex(Row) || Owned[Row]>=Limit(Row)) return 0;
	int64 Cost = CrewShop[Row].Base;
	for (int I=0; I<Owned[Row]; ++I) Cost *= (I ? CrewShop[Row].LaterIncrease : CrewShop[Row].FirstIncrease);
	return Cost;
}

int FShiftCrew::Tuition(int Row) const
{
	if (!Training.IsValidIndex(Row) || !Owned[Row] || Training[Row]>=4) return 0;
	return CrewShop[Row].Lessons << (Training[Row]*2);
}

bool FShiftCrew::Valid() const
{
	if (Owned.Num()!=Slots || Training.Num()!=4) return false;
	for (int I=0; I<Slots; ++I)
	{
		if (Owned[I]<0 || Owned[I]>Limit(I)) return false;
		if (I<4 && (Training[I]<0 || Training[I]>4 || (Training[I] && !Owned[I]))) return false;
	}
	if (Porters.Num()!=Owned[Porter]) return false;
	for (const FFleetRoute& Route : Porters) if (!Route.Valid(Capacity())) return false;
	return FMath::IsFinite(Work) && Work>=0 && Work<=1.5f && FMath::IsFinite(Rush) && Rush>=0 && Rush<=12 &&
		Sparks>=0 && Sparks<=12 && Fraction>=0 && Fraction<100 && Cuts>=0 && Hauled>=0 &&
		Commission>=0 && Commission<=MAX_int64/2;
}

void AMountainSide::CrewCommand(int32 Action, AKopPC* PC)
{
	if (!HasAuthority() || !PC) return;
	FShiftCrew& C = Run.Crew;
	const int Row = Action%10;
	if (Action>=70 && Action<78)
	{
		const int64 Cost = C.Price(Row);
		if (!Cost || Run.Cash<Cost)
		{
			PC->ClientToast(Cost ? TEXT("Na nákup zatím nemáš dost peněz.") : TEXT("Dosažen limit."),2);
			return;
		}
		Run.Cash -= Cost;
		++C.Owned[Row];
		if (Row==FShiftCrew::Porter) C.Porters.AddDefaulted();
		PC->ClientToast(FString::Printf(TEXT("%s   •   %d / %d"),FShiftCrew::Name(Row),C.Owned[Row],C.Limit(Row)),1);
	}
	else if (Action>=80 && Action<84)
	{
		const int Cost = C.Tuition(Row);
		if (!Cost || Run.Fleet.Parts<Cost)
		{
			PC->ClientToast(!C.Owned[Row] ? TEXT("Nejdřív najmi pracovníka.") :
				!Cost ? TEXT("Výcvik dokončen.") : TEXT("Na výcvik potřebuješ další díly."),2);
			return;
		}
		Run.Fleet.Parts -= Cost;
		++C.Training[Row];
		PC->ClientToast(TEXT("Výcvik platí i pro budoucí posily."),1);
	}
	else if (Action==90 && C.Owned[FShiftCrew::Miner]) C.bRest = !C.bRest;
	else if (Action==91 && C.Owned[FShiftCrew::Porter])
	{
		C.bStandBy = !C.bStandBy;
		if (C.bStandBy) for (FFleetRoute& Route : C.Porters) Route.bReturning = true;
	}
	else return;
	Changed();
	if (Action<90)
	{
		MultiSfx(TEXT("S_Buy"),FVector(-190,100,0),.55f,1.05f);
		if (AKopGameMode* GM = AKopGameMode::Get(this)) GM->Save();
	}
}

bool AMountainSide::DigCrew(float Dt)
{
	FShiftCrew& C = Run.Crew;
	C.Rush = FMath::Max(0.f,C.Rush-Dt);
	if (!C.Owned[FShiftCrew::Miner] || C.bRest || Run.Outside()) return false;
	C.Work = FMath::Min(1.5f,C.Work+C.Rate()*Dt);
	if (C.Work<1 || Run.Dirt.Num()>=Mountain::MaxLoose-4 || Run.Bag(-1)>=Mountain::GroundLimit-4) return false;
	// Keep fractional time even when many workers share the same face.
	C.Work -= 1.f;
	const int I = int(C.Cuts % C.Owned[FShiftCrew::Miner]);
	++C.Cuts;
	Excavate(FVector(Mountain::Face(Run.Dug),C.WorkY(I,Run.Drill>0),66),true,C.Strike(Run.Power()));
	return true;
}
