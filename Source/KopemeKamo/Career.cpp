#include "Kop.h"

int FMountainRun::NeedXP() const
{
	// A full first bag gives 4 dig XP and 12 sale XP. Keep even very
	// long-running careers within the signed 32-bit save field.
	const int N = Rank > 17000 ? 17000 : Rank - 1;
	return 16 + 32 * N + 7 * N * N;
}

void FMountainRun::GainXP(int Amount)
{
	if (Amount <= 0) return;
	int64 Total = int64(XP) + Amount;
	while (Total >= NeedXP())
	{
		if (Rank == MAX_int32)
		{
			XP = NeedXP() - 1;
			return;
		}
		Total -= NeedXP();
		// Rank continues after all sixty possible points have been earned.
		if (Rank <= 60) ++Points;
		++Rank;
	}
	XP = int32(Total);
}

bool FMountainRun::Learn(int Index)
{
	if (Points <= 0 || !Talents.IsValidIndex(Index) || Talents[Index] >= 10) return false;
	if (Index % 2 && Talents[Index - 1] < 3) return false;
	++Talents[Index];
	--Points;
	return true;
}

int64 FMountainRun::PowerAt(int Level) const
{
	const int64 Base = Mountain::Power(Level, Escapes);
	const int64 Boosted = (Base * (10 + Talents[0]) + 9) / 10;
	return Boosted < Mountain::Goal ? Boosted : Mountain::Goal;
}

int FMountainRun::Capacity() const
{
	return Mountain::Capacity(Levels[1]) + 2 * Talents[2];
}

float FMountainRun::SwingDelay() const
{
	return Mountain::Delay(Levels[2]) / ((1.f + .05f * Talents[1]) * (1.f + .12f * Builds[2]));
}

float FMountainRun::WalkSpeed() const
{
	return Mountain::Speed(Levels[3]) * (1.f + .06f * Talents[3]);
}

int64 FMountainRun::BotPrice(int Index) const
{
	if (Index != 0 && Index != 1) return 0;
	const int Level = Index == 0 ? Drill : Cart;
	if (Level >= 10) return 0;
	return (Index == 0 ? 1600LL : 960LL) << (3 * Level);
}

int64 FMountainRun::DrillPower() const
{
	if (!Drill) return 0;
	// Share tool upgrades and escapes, but keep the two talent branches
	// independent. Round only once, including for the starter spoon.
	const int64 Base = Mountain::Power(Levels[0], Escapes);
	const int64 Boosted = (Base * (2 + Drill) * (100 + 12 * Talents[4]) + 999) / 1000;
	return Boosted < Mountain::Goal ? Boosted : Mountain::Goal;
}

float FMountainRun::DrillDelay() const
{
	return 3.2f / ((1.f + .33f * (Drill - 1)) * (1.f + .25f * Builds[4]));
}

int FMountainRun::CartCapacity() const
{
	return Cart ? 1 + 3 * Cart + 2 * Talents[5] : 0;
}

float FMountainRun::CartSpeed() const
{
	return Cart ? (240.f + 90.f * Cart) * (1.f + .25f * Builds[4]) : 0.f;
}
