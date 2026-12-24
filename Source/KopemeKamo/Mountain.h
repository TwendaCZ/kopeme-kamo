#pragma once
#include <cmath>

namespace Mountain
{
using Amount = long long;
constexpr Amount Goal = 100000000000LL;
constexpr int HaulerId = 1000000000;
constexpr int GroundLimit = 56;
constexpr int MaxLoose = 320; // Includes four players' bags and the cart in transit.
// Level 64 costs ~156 billion crowns cumulatively. A mix of gold, orders
// and processed cargo can fund it during one 100-billion-unit mountain.
constexpr int Limit(int row) { return row == 0 ? 64 : 12; }
constexpr int SavedLimit(int row) { return row == 0 ? 108 : Limit(row); }

// One early purchase per short trip, then three paid steps per doubling.
// 1, 2, 3, 4, 5, 6, 8, 10, 12, 16 ...
constexpr Amount BasePower(int level)
{
	if (level < 3) return level + 1;
	return (4LL + level % 3) << ((level - 3) / 3);
}
constexpr Amount Power(int level, int escapes)
{
	const Amount base = BasePower(level);
	if (escapes / 4LL > Goal / base) return Goal;
	const Amount boosted = base + (base * (escapes % 4) + 3) / 4 + base * (escapes / 4LL);
	return boosted < Goal ? boosted : Goal;
}
constexpr Amount Price(int row, int level)
{
	if (row < 0 || row > 3 || level < 0 || level >= Limit(row)) return 0;
	if (row != 0)
	{
		Amount cost = 6 + row * 2;
		for (int i = 0; i < level; ++i) cost *= 7;
		return cost;
	}
	// Preserve the first eight steps. Later purchases take progressively
	// more loads even as bigger bags and the drill increase throughput.
	const Amount depth = level > 8 ? level - 8 : 0;
	return BasePower(level) * (4 + 2 * level + level * level / 4 + depth * depth * depth / 20);
}
inline bool Buy(int row, int& level, Amount& cash)
{
	const Amount cost = Price(row,level);
	if (!cost || cost > cash) return false;
	cash -= cost;
	++level;
	return true;
}

template<class Dirt>
int Count(const Dirt& dirt, int owner, Amount* value = nullptr)
{
	int n = 0;
	Amount total = 0;
	for (const auto& d : dirt)
		if (d.Carrier == owner) { ++n; total += d.Value; }
	if (value) *value = total;
	return n;
}

template<class Dirt>
bool Collect(Dirt& dirt, int index, int owner, int capacity)
{
	if (owner < 0 || dirt[index].Carrier >= 0 || Count(dirt,owner) >= capacity) return false;
	dirt[index].Carrier = owner;
	return true;
}

constexpr int Capacity(int level) { return 4 + level * 3; }
constexpr float Delay(int level) { return .72f / (1 + .5f * level); }
constexpr int Speed(int level) { return 420 + 55 * level; }
constexpr Amount Scoop(Amount dug, Amount power) { return power < Goal - dug ? power : Goal - dug; }
// Each order of magnitude opens another gallery. Keep the actual percentage exact.
inline double Face(Amount dug) { return 380. + 165. * std::log1p(dug / 16.); }
constexpr int Exit = 4140;
constexpr int Counter = -320;
}
