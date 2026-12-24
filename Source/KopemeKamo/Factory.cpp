#include "Factory.h"
#include <cmath>
#include <cstdlib>
#include <iterator>

namespace Factory
{
float Plant::Progress() const
{
	if (Out()) return 1;
	float Sum = 0, All = 0;
	for (int i = 0; i < 3; ++i)
	{
		const Need& N = Asks(Phase)[i];
		Sum += float(Given[i] * Price[N.What]);
		All += float(N.N * Price[N.What]);
	}
	return (Phase + Sum / All) / Phases;
}

float Plant::WorkRate(Kind K) const
{
	if (K == Extractor) return (1 + .25f * Techs[Drills]) * (Got(CDrill) ? 1.5f : 1.f) * (Has(Rich) ? 1.3f : 1.f);
	const bool bBest = (K == Furnace && Way == Smelter) || (K == Assembler && Way == Engineer);
	return (1 + .25f * Techs[Machines]) * (bBest ? 1.6f : 1.f)
		* (Got(K == Furnace ? CFurnace : CAssembler) ? 1.5f : 1.f)
		* (Has(Frost) ? (K == Furnace ? .8f : 1.4f) : 1.f) * (Has(Volcano) && K == Furnace ? 1.2f : 1.f);
}

// ---------------------------------------------------------------- the mountain

int Plant::Hard(int I) const
{
	const int X = I % Wide, Y = I / Wide;
	const float DX = float(X - Home % Wide), DY = float(Y - Home / Wide);
	const float D = std::sqrt(DX * DX + DY * DY) + float(Hash(5000 + X / 3 + Y / 3 * 64) % 7) - 3;
	return D < 10 ? 0 : D < 17 ? 1 : D < 26 ? 2 : 3;
}

bool Plant::Hisses(int I) const
{
	for (const Spot& S : Spots) if (S.What == Gas && !S.State && std::abs(S.I % Wide - I % Wide) <= 2 && std::abs(S.I / Wide - I / Wide) <= 2) return true;
	return false;
}

void Plant::Mountain(int X0, int Y0, int X1, int Y1)
{
	uint32_t R = Map;
	auto Roll = [&](uint32_t N) { R = R * 1664525u + 1013904223u; return (R >> 8) % N; };
	auto Out = [&](int X, int Y) { return X < X0 || X > X1 || Y < Y0 || Y > Y1; };
	auto Far = [&](int I) { const float DX = float(I % Wide - Home % Wide), DY = float(I / Wide - Home / Wide); return std::sqrt(DX * DX + DY * DY); };
	for (int I = 0; I < Wide * High; ++I) if (Out(I % Wide, I / Wide)) { Tiles[I] = Tile(); Tiles[I].K = Rock; Ore[I] = None; Left[I] = 0; }
	std::vector<int> Taken;
	// The shield will cut a passage to the east, nothing important may lie in its way.
	auto Pick = [&](float Min, float Max, int Size) -> int
	{
		const int Start = int(Roll(Wide * High));
		for (int K = 0; K < Wide * High; ++K)
		{
			const int I = (Start + K * 1117) % (Wide * High), X = I % Wide, Y = I / Wide;
			if (X < 1 + Size || Y < 1 + Size || X > Wide - 2 - Size || Y > High - 2 - Size || Far(I) < Min || Far(I) > Max) continue;
			if (X >= X0 - Size - 1 && X <= X1 + Size + 1 && Y >= Y0 - Size - 1 && Y <= Y1 + Size + 1) continue;
			if (X > Home % Wide && std::abs(Y - MidY) < 3 + Size) continue;
			if (std::any_of(Taken.begin(), Taken.end(), [&](int J) { return std::abs(J % Wide - X) + std::abs(J / Wide - Y) < 6; })) continue;
			Taken.push_back(I);
			return I;
		}
		return -1;
	};
	auto Patch = [&](Item What, float Min, float Max, int Size, bool bHollow = false) -> int
	{
		const int I = Pick(Min, Max, Size);
		if (I < 0) return I;
		// The further, the richer: digging on always pays.
		const int Each = (160 + int(8 * Far(I)) + int(Roll(80))) * (Has(Rich) ? 3 : 2) / 2;
		for (int A = -Size; A <= Size; ++A) for (int B = -Size; B <= Size; ++B)
		{
			if (std::abs(A) + std::abs(B) > Size) continue;
			const int J = At(I % Wide + A, I / Wide + B);
			Ore[J] = What; Left[J] = Each;
			if (bHollow) Tiles[J] = Tile();
		}
		return I;
	};
	auto Room = [&](Site What, float Min, float Max)
	{
		const int I = Pick(Min, Max, 1);
		if (I < 0) return;
		for (int A = -1; A < 2; ++A) for (int B = -1; B < 2; ++B) Tiles[At(I % Wide + A, I / Wide + B)] = Tile();
		if (What < Cavern) { Tiles[I].K = Relic; Tiles[I].Set = What; }
		Spots.push_back({ What, I, 0 });
	};
	// Close to the start there is one of everything the first layers need.
	Patch(Coal, 6, 12, 1); Patch(CopperOre, 6, 12, 1); Patch(Stone, 6, 13, 1); Patch(IronOre, 8, 14, 1);
	Patch(Crystal, 13, 20, 1);
	Room(Cache, 9, 17); Room(Goblin, 11, 19); Room(Cache, 17, 26); Room(Gate, 22, 34); Room(Cache, 24, 36); Room(Cache, 30, 56);
	if (const int I = Patch(Crystal, 20, 32, 2, true); I >= 0) Spots.push_back({ Cavern, I, 0 });
	Patch(IronOre, 14, 24, 1); Patch(Coal, 14, 24, 1); Patch(CopperOre, 14, 24, 1); Patch(Stone, 14, 24, 1);
	for (int K = 0; K < (Has(Gassy) ? 9 : 5); ++K) Room(Gas, 10.f + 5 * (K % 5), 22.f + 7 * (K % 5));
	if (Has(Gassy)) { Room(Cache, 9, 18); Room(Cache, 14, 24); Room(Cache, 18, 30); }
	if (Has(Goblins)) { Room(Goblin, 8, 16); Room(Goblin, 16, 28); }
	if (Has(Crystals)) { Patch(Crystal, 7, 14, 1); Patch(Crystal, 12, 22, 2); Patch(Crystal, 18, 30, 2); }
	constexpr Item More[] = { IronOre, Coal, CopperOre, Crystal, Stone, Crystal };
	for (int K = 0; K < 14; ++K) Patch(More[(K + Map) % 6], 20, 56, 1 + int(Roll(3) == 0));
}

void Plant::Explore()
{
	for (int I = 0; I < Wide * High; ++I) Hidden[I] = Tiles[I].K != Rock;
	if (Inside(Home) && Hidden[Home]) Reveal(Home);
}

void Plant::Reveal(int I)
{
	std::vector<int> Todo{ I };
	Hidden[I] = 0;
	while (!Todo.empty())
	{
		const int J = Todo.back();
		Todo.pop_back();
		for (Spot& S : Spots) if (S.I == J && !S.State) Discover(S);
		for (int D = 0; D < 4; ++D)
			if (const int N = Next(J, D); N >= 0 && Hidden[N] && Tiles[N].K != Rock) { Hidden[N] = 0; Todo.push_back(N); }
	}
}

void Plant::Discover(Spot& S)
{
	S.State = S.What < Cavern ? 1 : 2;
	const int N = int(&S - Spots.data());
	Probes.erase(std::remove_if(Probes.begin(), Probes.end(), [N](const Probe& X) { return X.To == N; }), Probes.end());
	constexpr Note Say[NumSites] = { FoundCache, FoundGoblin, FoundGate, FoundCavern, GasOut };
	News.push_back(Say[S.What]);
	if (S.What != Gas) { Stamp(MSite); return; }
	// Gas stops every machine around until somebody repairs it.
	for (int Y = -6; Y < 7; ++Y) for (int X = -6; X < 7; ++X)
		if (const int A = S.I % Wide + X, B = S.I / Wide + Y; In(A, B))
			if (Tile& T = Tiles[At(A, B)]; T.K == Extractor || T.K == Furnace || T.K == Assembler) T.State = Broken;
}

void Plant::Open(int I)
{
	Tiles[I] = Tile();
	Hidden[I] = 1;
	Marks.erase(std::remove(Marks.begin(), Marks.end(), I), Marks.end());
	for (int D = 0; D < 4; ++D) if (const int N = Next(I, D); N >= 0 && Known(N)) { Reveal(I); break; }
}

void Plant::Crack(int I)
{
	if (Store[Stone] < 200) ++Store[Stone];
	if (Hash(uint32_t(9000 + I)) % 45 == 0) { Cash += 40 + 30 * Hard(I); News.push_back(CaveCash); }
	const bool bOre = Ore[I] != None;
	Open(I);
	bool bNew = bOre;
	for (int D = 0; D < 4; ++D) if (const int N = Next(I, D); N >= 0 && Ore[N] == Ore[I] && Known(N)) bNew = false;
	if (bNew) News.push_back(CaveOre);
}

bool Plant::Mark(int I)
{
	if (!Inside(I) || Tiles[I].K != Rock) return false;
	if (Marked(I)) Marks.erase(std::remove(Marks.begin(), Marks.end(), I), Marks.end());
	else if (int(Marks.size()) < MaxMarks) Marks.push_back(I);
	else return false;
	return true;
}

bool Plant::MarkBlock(int I)
{
	if (!Inside(I)) return false;
	const int BX = I % Wide / 4 * 4, BY = I / Wide / 4 * 4;
	std::vector<int> All;
	for (int Y = BY; Y < BY + 4; ++Y) for (int X = BX; X < BX + 4; ++X)
		if (Tiles[At(X, Y)].K == Rock && X > 0 && Y > 0 && X < Wide - 1 && Y < High - 1) All.push_back(At(X, Y));
	if (All.empty()) return false;
	if (std::all_of(All.begin(), All.end(), [&](int J) { return Marked(J); }))
	{
		for (int J : All) Mark(J);
		return true;
	}
	// The passage starts at the closest open place and is two tiles wide.
	int Best = -1, D = 9999;
	for (int J = 0; J < Wide * High; ++J)
		if (Known(J)) if (const int V = std::abs(J % Wide - BX - 1) + std::abs(J / Wide - BY - 1); V < D) { D = V; Best = J; }
	if (Best >= 0)
		for (int X = Best % Wide, Y = Best / Wide, G = 0; G < 200 && (X != BX + 1 || Y != BY + 1); ++G)
		{
			const bool bX = std::abs(BX + 1 - X) >= std::abs(BY + 1 - Y);
			(bX ? X : Y) += (bX ? BX + 1 > X : BY + 1 > Y) ? 1 : -1;
			All.push_back(At(X, Y));
			if (In(X + !bX, Y + bX)) All.push_back(At(X + !bX, Y + bX));
		}
	bool bAny = false;
	for (int J : All) if (Tiles[J].K == Rock && !Marked(J)) bAny |= Mark(J);
	return bAny;
}

bool Plant::Seek(int From)
{
	if (!Inside(From) || Cash < ProbeCost() || int(Probes.size()) >= MaxProbes) return false;
	int Best = -1; float D = 1e9f;
	for (size_t N = 0; N < Spots.size(); ++N)
	{
		if (Spots[N].State || Spots[N].What == Gas) continue;
		const float DX = float(Spots[N].I % Wide - From % Wide), DY = float(Spots[N].I / Wide - From / Wide);
		if (DX * DX + DY * DY < D) { D = DX * DX + DY * DY; Best = int(N); }
	}
	if (Best < 0) return false;
	Cash -= ProbeCost();
	// Not quite exact: two probes from different places show where to dig.
	const float Yaw = std::atan2(float(Spots[Best].I / Wide - From / Wide), float(Spots[Best].I % Wide - From % Wide)) + (float(Hash(uint32_t(700 + From)) % 100) - 50) * .0014f;
	Probes.push_back({ From, uint8_t(Best), Yaw });
	return true;
}

bool Plant::Touch(int I)
{
	if (!Inside(I) || Tiles[I].K != Relic) return false;
	const auto S = std::find_if(Spots.begin(), Spots.end(), [I](const Spot& X) { return X.I == I; });
	if (S == Spots.end() || S->State != 1) return false;
	auto Add = [this](Item What, int N) { Store[What] = std::min(StoreMax, Store[What] + N); Prize = What; PrizeN = N; };
	if (S->What == Cache)
	{
		constexpr Need Loot[][2] = { { { Charge, 6 }, { Gear, 15 } }, { { Crystal, 8 }, { Steel, 14 } }, { { Brick, 25 }, { Motor, 6 } }, { { Wire, 30 }, { Circuit, 7 } } };
		for (const Need& N : Loot[Hash(uint32_t(300 + I)) % 4]) Add(N.What, N.N);
		Cash += 120;
		S->State = 2;
		Tiles[I] = Tile();
		News.push_back(CacheOpen);
		return true;
	}
	if (S->What == Goblin)
	{
		if (Bag[GoblinWants.What] + Store[GoblinWants.What] < GoblinPrice()) return false;
		const int Own = std::min(Bag[GoblinWants.What], GoblinPrice());
		Bag[GoblinWants.What] -= Own;
		Store[GoblinWants.What] -= GoblinPrice() - Own;
		// The same row of luck for both players, so the race stays fair.
		constexpr Need Luck[] = { { Charge, 6 }, { Gear, 5 }, { Crystal, 8 }, { Stone, 15 }, { Steel, 4 }, { DrillBit, 2 }, { Wire, 12 }, { Motor, 2 }, { Coal, 20 }, { Circuit, 3 } };
		const Need& N = Luck[Hash(uint32_t(400 + Pulls++)) % 10];
		Add(N.What, N.N);
		News.push_back(Barter);
		return true;
	}
	if (Phase < 1 || Phase >= Phases - 1) return false;
	for (const Need& N : GateNeed) if (Store[N.What] < N.N) return false;
	for (const Need& N : GateNeed) Store[N.What] -= N.N;
	S->State = 2;
	Stamp(MGate);
	News.push_back(GateOpen);
	Break();
	return true;
}

int Plant::Toward(Item What) const
{
	int Best = -1; float D = 1e9f, BX = 0, BY = 0;
	for (int I = 0; I < Wide * High; ++I)
	{
		if (Ore[I] != What || Known(I) || Left[I] <= 0) continue;
		const float DX = float(I % Wide - Home % Wide), DY = float(I / Wide - Home / Wide);
		if (DX * DX + DY * DY < D) { D = DX * DX + DY * DY; Best = I; BX = DX; BY = DY; }
	}
	return Best < 0 ? -1 : (int(std::lround(std::atan2(BY, BX) / .7853982f)) + 8) & 7;
}

// The shield moves on after every layer and opens new ground behind itself. Belts to it have to follow.
void Plant::Break()
{
	++Phase;
	Given = {};
	News.push_back(LayerDone);
	Stamp(MLayer1 + Phase - 1);
	if (!Head) return;
	const int By = std::clamp((Wide - 3 - Head) / std::max(1, Phases - Phase + 1), 0, 6);
	if (!By) return;
	const int Old = Head;
	Head += By;
	for (int Y = MidY - 1; Y < MidY + 2; ++Y) Tiles[At(Old, Y)] = Tile();
	for (int Y = MidY - 1; Y < MidY + 2; ++Y) for (int X = Old + 1; X <= Head; ++X)
	{
		const int I = At(X, Y);
		if (Tiles[I].K == Rock) Open(I);
		else if (X == Head) for (int K = 0; K < 2; ++K) Remove(I); // a plan first, then what stands there
	}
	for (int Y = MidY - 1; Y < MidY + 2; ++Y)
	{
		Tiles[At(Head, Y)] = Tile();
		Tiles[At(Head, Y)].K = Shield;
		for (Bot& R : Bots) if (R.B == At(Old, Y)) R.B = At(Head, Y);
	}
	Explore();
}

// Both players get exactly the same.
void Plant::Layout(uint32_t NewSeed)
{
	*this = Plant();
	Seed = Map = NewSeed;
	Lay = 1;
	Home = At(8, MidY);
	Head = 14;
	Mountain(4, MidY - 3, 14, MidY + 3);
	for (int Y = MidY - 3; Y < MidY + 4; ++Y) for (int X = 4; X < 15; ++X)
	{
		const float A = (X - 9) / 5.f, B = (Y - MidY) / 3.4f;
		if (A * A + B * B > 1.01f) Tiles[At(X, Y)].K = Rock;
	}
	for (const auto& [X, Y] : { std::pair{ 9, 2 }, std::pair{ 8, 2 }, std::pair{ 10, 2 }, std::pair{ 9, 1 }, std::pair{ 9, 3 } }) { Ore[At(X, MidY + Y)] = IronOre; Left[At(X, MidY + Y)] = 300; }
	Tiles[At(5, MidY - 2)].K = Seller;
	for (int Y = MidY - 1; Y < MidY + 2; ++Y) Tiles[At(Head, Y)].K = Shield;
	Explore();
	News.clear();
}

// ---------------------------------------------------------------- building

bool Plant::Fits(int I, Kind K) const
{
	if (!Inside(I) || K <= Empty || K >= NumKinds || K == Rock || K == Relic || K == Seller || K == Shield || Hidden[I] || ShieldSpot(I)) return false;
	// A belt or a sorter may replace another one directly, that is how lines get redrawn.
	return (Tiles[I].K == Empty || (IsLine(Tiles[I].K) && IsLine(K))) && (K != Extractor || Ore[I] != None);
}

bool Plant::AddPlan(int I, Kind K, int Dir)
{
	if (!Fits(I, K)) return false;
	Plans.erase(std::remove_if(Plans.begin(), Plans.end(), [&](const Plan& X) { return X.I == I; }), Plans.end());
	if (int(Plans.size()) >= MaxPlans) return false;
	Plans.push_back({ I, K, uint8_t(Dir & 3) });
	return true;
}

bool Plant::Build(int I, Kind K, int Dir, int Set)
{
	if (!Fits(I, K) || Cash < Cost[K]) return false;
	Tile& T = Tiles[I];
	Plans.erase(std::remove_if(Plans.begin(), Plans.end(), [&](const Plan& X) { return X.I == I; }), Plans.end());
	if (T.K != Empty) Remove(I);
	Cash -= Cost[K];
	T = Tile();
	T.K = K;
	T.Dir = uint8_t(Dir & 3);
	if (Set) SetRecipe(I, Set);
	if (K == Extractor) { Stamp(MDrill); if (Ore[I] == Crystal) Stamp(MCrystal); }
	if (K == Furnace) Stamp(MFurnace);
	return true;
}

void Plant::Refund(int I)
{
	Tile& T = Tiles[I];
	if (T.Load) ++Store[T.Load];
	if ((T.K == Furnace || T.K == Assembler) && T.Set)
	{
		const Recipe& R = Recipes[T.Set - 1];
		// Pieces already being worked on are finished only once, so they go back as material.
		const int Busy = T.T > 0 ? 1 : 0;
		Store[R.A] += T.A + Busy * R.NA;
		if (R.B) Store[R.B] += T.B + Busy * R.NB;
		Store[R.Out] += T.Ready;
	}
	if (T.K == Extractor) Store[Ore[I]] += T.Ready;
	if (T.K == Generator) Store[Coal] += T.A;
	T.Load = None;
	T.A = T.B = T.Ready = 0;
	T.T = 0;
}

bool Plant::Remove(int I)
{
	if (!Inside(I)) return false;
	const Kind K = Tiles[I].K;
	const auto Was = std::find_if(Plans.begin(), Plans.end(), [&](const Plan& X) { return X.I == I; });
	if (Was != Plans.end()) { Plans.erase(Was); return true; }
	if (K == Empty || K == Seller || K == Shield || K == Rock || K == Relic) return false;
	Refund(I);
	Cash += Cost[K];
	Tiles[I] = Tile();
	return true;
}

bool Plant::SetRecipe(int I, int Set)
{
	if (!Inside(I)) return false;
	Tile& T = Tiles[I];
	if (T.K == Sorter || T.K == Chest)
	{
		if (Set < 0 || Set >= NumItems) return false;
		if (T.K == Chest && Set && !T.Set && Outlets() >= MaxOutlets) return false;
	}
	else if (T.K == Extractor)
	{
		if (Set < 0 || Set > 1) return false;
		if (T.State != Broken) T.State = Set ? Off : NoInput;
	}
	else if (T.K == Furnace || T.K == Assembler)
	{
		if (Set < 0 || Set > NumRecipes || (Set && Recipes[Set - 1].Machine != T.K)) return false;
		if (Set != T.Set) Refund(I);
	}
	else return false;
	T.Set = uint8_t(Set);
	return true;
}

bool Plant::SetLimit(int I, int N)
{
	if (I <= None || I >= NumItems || std::find(std::begin(Limits), std::end(Limits), N) == std::end(Limits)) return false;
	Limit[I] = N;
	return true;
}

bool Plant::Rests(const Bot& R) const
{
	if (!Carries(R.Does) || R.Load || R.B < 0) return false;
	const Tile& T = Tiles[R.B];
	return (T.K == Furnace || T.K == Assembler) && T.Set && Enough(Recipes[T.Set - 1].Out);
}

bool Plant::Accept(int I, Item What, int Dir)
{
	Tile& T = Tiles[I];
	switch (T.K)
	{
	case Belt: case Splitter: case Sorter: case Tunnel:
		if (T.Load || (T.K == Belt && ((T.Dir + 2) & 3) == Dir) || (T.K == Tunnel && T.Dir != Dir)) return false;
		if (T.K == Tunnel) T.Turn = 0;
		T.Load = What;
		T.From = uint8_t(Dir);
		T.T = 0;
		T.Fresh = true;
		return true;
	case Furnace: case Assembler:
	{
		if (!T.Set) return false;
		const Recipe& R = Recipes[T.Set - 1];
		if (What == R.A && T.A < R.NA * 3) { ++T.A; return true; }
		if (R.B && What == R.B && T.B < R.NB * 3) { ++T.B; return true; }
		return false;
	}
	case Chest: Keep(What); return true;
	case Seller: Sell(What); return true;
	case Generator: if (What != Coal || T.A >= 5) return false; ++T.A; return true;
	case Shield:
		if (Out()) return false;
		for (int i = 0; i < 3; ++i)
		{
			if (Asks(Phase)[i].What != What || Given[i] >= Asks(Phase)[i].N) continue;
			++Given[i];
			++Fed;
			bool bDone = true;
			for (int j = 0; j < 3; ++j) bDone &= Given[j] >= Asks(Phase)[j].N;
			if (bDone) Break();
			return true;
		}
		return false;
	default: return false;
	}
}

void Plant::Keep(Item What)
{
	if (Store[What] < StoreMax) { ++Store[What]; return; }
	Change += Price[What] * .3f;
	const int Whole = int(Change + .001f);
	Cash += Whole;
	Change = std::max(0.f, Change - Whole);
}

void Plant::Sell(Item What)
{
	++Sales;
	if (Want.What == What && Want.Have < Want.N)
	{
		if (++Want.Have == Want.N) { Cash += Want.Pay; Want = Order(); OrderIn = 90; News.push_back(OrderDone); }
		return;
	}
	Change += SellPrice(What);
	const int Whole = int(Change + .001f);
	Cash += Whole;
	Change = std::max(0.f, Change - Whole);
	Press[What] += .012f * (1 - Press[What]);
}

// ---------------------------------------------------------------- the player's hands

bool Plant::Mine(int I)
{
	if (!Inside(I)) return false;
	if (HitAt != I) { HitAt = I; Hits = 0; }
	if (Tiles[I].K == Rock)
	{
		if (!CanDig(I)) return false;
		if (++Hits < RockHits(I)) return true;
		Hits = 0;
		Crack(I);
		return true;
	}
	if (Ore[I] == None || Tiles[I].K != Empty || Bagged() >= BagMax()) return false;
	if (++Hits < HitsNeeded() * (Left[I] > 0 ? 1 : 4)) return true;
	Hits = 0;
	if (Left[I] > 0) --Left[I];
	++Bag[Ore[I]];
	if (Ore[I] == Crystal) Stamp(MCrystal);
	return true;
}

bool Plant::Give(int I, Item What) { return Inside(I) && What && Accept(I, What, Tiles[I].Dir); }

int Plant::Drop(int I)
{
	int N = 0;
	for (int V = 1; V < NumItems; ++V)
		while (Bag[V] > 0 && Give(I, Item(V))) { --Bag[V]; ++N; }
	return N;
}

bool Plant::Take(int I, Item& What)
{
	if (!Inside(I)) return false;
	Tile& T = Tiles[I];
	Item Got = None;
	if (T.K == Chest)
	{
		Got = What ? What : Item(T.Set);
		for (int V = 1; V < NumItems && !Got; ++V) if (Store[V]) Got = Item(V);
		if (!Got || Store[Got] <= 0) return false;
		--Store[Got];
	}
	else if (T.K == Extractor || ((T.K == Furnace || T.K == Assembler) && T.Set))
	{
		Got = T.K == Extractor ? Ore[I] : Recipes[T.Set - 1].Out;
		if (T.Ready <= 0 || (What && What != Got)) return false;
		--T.Ready;
	}
	else if (IsLine(T.K))
	{
		Got = T.Load;
		if (!Got || (What && What != Got)) return false;
		T.Load = None;
		T.T = 0;
	}
	else return false;
	What = Got;
	return true;
}

bool Plant::Blast(int I)
{
	if (!Inside(I) || Tiles[I].K != Rock) return false;
	if (Bag[Charge]) --Bag[Charge]; else if (Store[Charge]) --Store[Charge]; else return false;
	const int CX = I % Wide, CY = I / Wide;
	bool bOre = false;
	std::vector<int> All;
	const int R2 = Got(CBlast) ? 13 : 5;
	for (int Y = CY - 3; Y <= CY + 3; ++Y) for (int X = CX - 3; X <= CX + 3; ++X)
		if (In(X, Y) && (X - CX) * (X - CX) + (Y - CY) * (Y - CY) <= R2 && Tiles[At(X, Y)].K == Rock) { All.push_back(At(X, Y)); bOre |= Ore[At(X, Y)] != None; }
	// From the middle outwards, so everything the blast opened is reachable.
	std::sort(All.begin(), All.end(), [&](int A, int B) { auto D = [&](int J) { return std::abs(J % Wide - CX) + std::abs(J / Wide - CY); }; return D(A) < D(B); });
	for (int Pass = 0; Pass < 2; ++Pass) for (int J : All) if (!Pass || Hidden[J]) Open(J);
	News.push_back(bOre ? CaveOre : CaveEmpty);
	return true;
}

bool Plant::Repair(int I)
{
	if (!Inside(I) || Tiles[I].State != Broken) return false;
	Tiles[I].State = NoInput;
	Tiles[I].Wear = 0;
	News.push_back(Fixed);
	return true;
}

bool Plant::Research(int T)
{
	if (T < 0 || T >= NumTechs || Techs[T] >= MaxTech) return false;
	const int L = Techs[T];
	if (Cash < TechCash[L] || Store[TechGoods[L].What] < TechGoods[L].N) return false;
	Cash -= TechCash[L];
	Store[TechGoods[L].What] -= TechGoods[L].N;
	++Techs[T];
	return true;
}

bool Plant::Choose(int P)
{
	if (Way != NoPath || Phase < 1 || P < Smelter || P > Merchant) return false;
	Way = uint8_t(P);
	return true;
}

Perk Plant::CardAt(int N, int K) const
{
	std::array<uint8_t, NumCards> D{};
	for (int I = 0; I < NumCards; ++I) D[I] = uint8_t(I);
	for (int I = NumCards - 1; I > 0; --I) std::swap(D[I], D[Hash(840 + uint32_t(I)) % uint32_t(I + 1)]);
	return Perk(D[std::clamp(N * 3 + K, 0, NumCards - 1)]);
}

bool Plant::PickCard(int K)
{
	if (K < 0 || K > 2 || Out() || !Owed()) return false;
	const Perk C = CardAt(Picks, K);
	Perks |= 1u << C;
	if (C == CBots) for (int I = 0; I < 2 && Bots.size() < MaxBots; ++I) { Cash += BotCost(); BuyBot(); }
	if (C == CCash) Cash += 800 + 500 * Picks;
	// The shield takes a part of the current layer for free, never the last piece.
	if (C == CEase) for (int i = 0; i < 3; ++i) if (const int N = Asks(Phase)[i].N) Given[i] = std::max(Given[i], std::min(N - 1, Given[i] + N * 2 / 5));
	++Picks;
	return true;
}

// ---------------------------------------------------------------- robots

bool Plant::BuyBot()
{
	if (int(Bots.size()) >= MaxBots || Cash < BotCost()) return false;
	Cash -= BotCost();
	Bots.push_back(Bot());
	if (Home) { Bots.back().X = float(Home % Wide); Bots.back().Y = float(Home / Wide); }
	return true;
}

bool Plant::Assign(int N, int Does, int A, int B, Item What)
{
	if (N < 0 || N >= int(Bots.size()) || Does < Idle || Does >= NumJobs || A < -1 || B < -1 || A >= Wide * High || B >= Wide * High || What >= NumItems) return false;
	if (Does == Dig && A >= 0 && !Ore[A]) return false;
	Bot& R = Bots[N];
	if (R.Load) Store[R.Load] += R.N; // nothing gets lost on the way
	if (R.Does != Does) R.Skill *= .5f;
	R.Load = None; R.N = 0; R.T = 0; R.Busy = false;
	R.Does = uint8_t(Does); R.A = A; R.B = B; R.What = What;
	return true;
}

bool Plant::Go(Bot& R, int I)
{
	int To = I;
	if (R.Goal != I) { R.Goal = I; R.Via = -1; }
	if (R.Via >= 0 && std::abs(R.X - R.Via % Wide) + std::abs(R.Y - R.Via / Wide) < .1f) R.Via = -1;
	if (R.Via < 0) R.Via = Around(R, I);
	To = R.Via;
	const float DX = float(To % Wide) - R.X, DY = float(To / Wide) - R.Y, D = std::sqrt(DX * DX + DY * DY);
	const float V = Step * 2.4f * (1 + .2f * Techs[Drones]) * (1 + .4f * R.Skill) * (R.Does == Haul ? .6f : 1.f) * (Got(CSwift) ? 1.5f : 1.f) * (Has(Magnet) ? .8f : 1.f);
	if (D <= V) { R.X += DX; R.Y += DY; return To == I; }
	R.X += DX / D * V;
	R.Y += DY / D * V;
	return false;
}

bool Plant::Clear(float X, float Y, int To) const
{
	const float DX = float(To % Wide) - X, DY = float(To / Wide) - Y;
	const int N = int(std::sqrt(DX * DX + DY * DY) * 4) + 1;
	for (int K = 1; K < N; ++K)
	{
		const int I = At(int(X + DX * K / N + .5f), int(Y + DY * K / N + .5f));
		if (Inside(I) && I != To && Tiles[I].K == Rock) return false;
	}
	return true;
}

// The next tile on the way around the rock: as far as the robot can see along the shortest way.
int Plant::Around(const Bot& R, int To) const
{
	if (Clear(R.X, R.Y, To)) return To;
	const int From = At(std::clamp(int(R.X + .5f), 0, Wide - 1), std::clamp(int(R.Y + .5f), 0, High - 1));
	std::vector<int> Prev(Wide * High, -1), Row{ To };
	Prev[To] = To;
	for (size_t N = 0; N < Row.size() && Prev[From] < 0; ++N)
		for (int D = 0; D < 4; ++D)
			if (const int J = Next(Row[N], D); J >= 0 && Prev[J] < 0 && (Tiles[J].K != Rock || J == From)) { Prev[J] = Row[N]; Row.push_back(J); }
	if (Prev[From] < 0) return To; // no way there: better through the rock than never
	int Best = Prev[From];
	for (int J = Best; J != To && Clear(R.X, R.Y, J); J = Prev[J]) Best = J;
	return Best;
}

void Plant::Work(Bot& R)
{
	const float Rate = Step * (1 + .2f * Techs[Drones]) * (1 + R.Skill);
	const int Full = Capacity(R);
	auto Learn = [&](float V) { R.Skill = std::min(1.f, R.Skill + V); };
	R.Busy = false;
	if (R.Does == Fix)
	{
		if (R.A < 0 || Tiles[R.A].State != Broken)
		{
			R.A = -1;
			R.T = 0;
			float Best = 1e9f;
			for (int I = 0; I < Wide * High; ++I)
			{
				if (Tiles[I].State != Broken) continue;
				bool bTaken = false;
				for (const Bot& O : Bots) bTaken |= &O != &R && O.Does == Fix && O.A == I;
				const float DX = float(I % Wide) - R.X, DY = float(I / Wide) - R.Y, D = DX * DX + DY * DY;
				if (!bTaken && D < Best) { Best = D; R.A = I; }
			}
		}
		if (R.A < 0 || !Go(R, R.A)) return;
		R.Busy = true;
		if ((R.T += Rate) >= 4) { R.T = 0; Repair(R.A); R.A = -1; Learn(.05f); }
		return;
	}
	if (R.Does == Bore)
	{
		if (R.A < 0 || !Marked(R.A))
		{
			R.A = -1; R.T = 0;
			float Best = 1e9f;
			for (int I : Marks)
			{
				const float DX = float(I % Wide) - R.X, DY = float(I / Wide) - R.Y, D = DX * DX + DY * DY;
				if (D >= Best || !Exposed(I) || std::any_of(Bots.begin(), Bots.end(), [&](const Bot& O) { return &O != &R && O.Does == Bore && O.A == I; })) continue;
				Best = D; R.A = I;
			}
		}
		if (R.A < 0 || !Go(R, R.A)) return;
		R.Busy = true;
		if ((R.T += Rate * (1 + .25f * Techs[Drills])) < 1.8f * (1 + Hard(R.A))) return;
		R.T = 0;
		Crack(R.A);
		R.A = -1;
		Learn(.01f);
		return;
	}
	if (R.Does == Make)
	{
		// Takes the oldest plan there is money for.
		auto Ready = [&](const Plan& X) { return Cash >= Cost[X.K]; };
		auto Mine = std::find_if(Plans.begin(), Plans.end(), [&](const Plan& X) { return X.I == R.A && Ready(X); });
		if (Mine == Plans.end())
		{
			R.T = 0;
			Mine = std::find_if(Plans.begin(), Plans.end(), [&](const Plan& X)
			{
				for (const Bot& O : Bots) if (&O != &R && O.Does == Make && O.A == X.I) return false;
				return Ready(X);
			});
			R.A = Mine == Plans.end() ? -1 : Mine->I;
		}
		if (R.A < 0 || !Go(R, R.A)) return;
		R.Busy = true;
		if ((R.T += Rate) < .8f) return;
		const Plan X = *Mine;
		R.T = 0;
		R.A = -1;
		if (Build(X.I, X.K, X.Dir)) Learn(.01f); else Plans.erase(std::remove_if(Plans.begin(), Plans.end(), [&](const Plan& Y) { return Y.I == X.I; }), Plans.end()); // the place got taken meanwhile
		return;
	}
	if ((R.Does != Dig && !Carries(R.Does)) || R.A < 0) return;
	if (R.Load && (R.N >= Full || R.T < 0)) // T below zero = on the way to the destination
	{
		R.T = -1;
		int To = R.B;
		for (int I = 0; I < Wide * High && To < 0; ++I) if (Tiles[I].K == Seller) To = I;
		if (To < 0 || !Go(R, To)) return;
		if (!Give(To, R.Load)) return;
		R.Busy = true;
		if (!--R.N) { R.Load = None; R.T = 0; Learn(.004f); }
		return;
	}
	if (Rests(R)) return;
	if (!Go(R, R.A)) return;
	if (R.Does == Dig)
	{
		if (Tiles[R.A].K != Empty || !Ore[R.A]) return;
		R.Busy = true;
		if ((R.T += Rate * (Left[R.A] > 0 ? 1.f : .25f)) < 1.4f) return;
		R.T = 0;
		if (Left[R.A] > 0) --Left[R.A];
		R.Load = Ore[R.A];
		++R.N;
		return;
	}
	Item Got = R.Load ? R.Load : R.What;
	if (Take(R.A, Got)) { R.Load = Got; ++R.N; R.T = 0; R.Busy = true; }
	else if (R.Load && (R.T += Step) > 2.5f) R.T = -1; // does not wait forever for a full load
}

// ---------------------------------------------------------------- one step of time

// Lines that meet on one belt take turns. Otherwise a full belt would starve one of them for good.
bool Plant::MyTurn(int I, int To, int Dir) const
{
	auto Points = [this](int J, int D) { const Kind K = Tiles[J].K; return (K == Belt || K == Extractor || K == Furnace || K == Assembler) && Tiles[J].Dir == D; };
	if (Tiles[To].K != Belt || !Points(I, Dir)) return true;
	auto Rank = [&](int D) { return (D - Tiles[To].From - 1) & 3; };
	for (int D = 0; D < 4; ++D)
	{
		const int J = Next(To, D + 2);
		if (D == Dir || J < 0 || Rank(D) > Rank(Dir) || D == ((Tiles[To].Dir + 2) & 3) || !Points(J, D)) continue;
		const Tile& O = Tiles[J];
		if (O.K == Belt ? O.Load && !O.Fresh && O.T >= 1 : O.Ready > 0 && O.State != Broken && O.State != Off) return false;
	}
	return true;
}

void Plant::MoveBelt(int I)
{
	Tile& T = Tiles[I];
	if (!T.Load || T.Fresh) return;
	T.T += Step * BeltRate();
	if (T.T < 1) return;
	const float Over = std::min(.95f, T.T - 1);
	T.T = 1;
	LastPush = -1;
	const Item What = T.Load;
	bool bGone = false;
	if (T.K == Belt) bGone = Push(I, T.Dir, What);
	else if (T.K == Tunnel)
	{
		// What came from the surface looks for the other end, up to four tiles in between.
		int To = -1;
		int J = Next(I, T.Dir);
		for (int D = 0; !T.Turn && J >= 0 && D < 5 && To < 0; ++D, J = Next(J, T.Dir))
			if (Tiles[J].K == Tunnel && Tiles[J].Dir == T.Dir) To = J;
		if (To < 0) bGone = Push(I, T.Dir, What);
		else if (Accept(To, What, T.Dir)) { Tiles[To].Turn = 1; LastPush = To; bGone = true; }
	}
	else if (T.K == Sorter)
	{
		if (What == T.Set) bGone = Push(I, T.From, What);
		else
			for (int i = 0; i < 2 && !bGone; ++i)
			{
				bGone = Push(I, T.From + (T.Turn ? 1 : 3), What);
				T.Turn ^= 1;
			}
	}
	else
		for (int i = 0; i < 3 && !bGone; ++i)
		{
			constexpr int Ways[] = { 0, 1, 3 };
			bGone = Push(I, T.From + Ways[T.Turn], What);
			T.Turn = uint8_t((T.Turn + 1) % 3);
		}
	if (!bGone) return;
	T.Load = None;
	T.T = 0;
	if (LastPush >= 0 && Tiles[LastPush].Load && Tiles[LastPush].Fresh) Tiles[LastPush].T = Over;
}

void Plant::Work(int I)
{
	Tile& T = Tiles[I];
	if (T.K == Chest)
	{
		// A chest with a chosen item also hands it out in the direction it faces.
		if (T.Set && Store[T.Set] > 0 && (T.T += Step) >= .5f)
		{
			T.T = 0;
			if (Push(I, T.Dir, Item(T.Set))) --Store[T.Set];
		}
		return;
	}
	const bool bDig = T.K == Extractor;
	if (!bDig && !T.Set) { T.State = NoRecipe; return; }
	if (T.State == Broken) return;
	if (bDig && T.Set) { T.State = Off; return; }
	const Recipe R = bDig ? Recipe{ Extractor, None, 0, None, 0, Ore[I], 1, 2 } : Recipes[T.Set - 1];
	if (T.Ready > 0 && Push(I, T.Dir, R.Out)) --T.Ready;
	// An exhausted deposit still gives a little, so nobody can get stuck for good.
	const bool bPoor = bDig && Left[I] <= 0;
	if (T.T <= 0)
	{
		if (T.Ready >= Yield(R) * 2) { T.State = OutputFull; return; }
		// Only what goes straight into a chest is held back; a line to the seller keeps running.
		if (const int To = Next(I, T.Dir); To >= 0 && Tiles[To].K == Chest && Enough(R.Out)) { T.State = Plenty; return; }
		if (bDig)
		{
			if (Left[I] > 0) --Left[I];
		}
		else
		{
			if (T.A < R.NA || T.B < R.NB) { T.State = NoInput; return; }
			T.A -= R.NA;
			T.B -= R.NB;
		}
	}
	T.State = Power < .5f ? NoPower : bPoor ? Depleted : Working;
	T.T += Step * Power * WorkRate(T.K) * (bPoor ? .2f : 1.f);
	if (T.T < R.Time) return;
	T.T = 0;
	T.Ready += Yield(R);
	Made[R.Out] += Yield(R);
	if (R.Out == Steel) Stamp(MSteel);
	// The first layer is for learning, breakdowns come after it.
	if (Phase > 0 && !Got(CTough) && ++T.Wear > 220 + I * 37 % 160) { T.State = Broken; News.push_back(Broke); }
}

void Plant::Events()
{
	for (float& P : Press) P *= 1 - .0025f;
	if (Out() || !Phase) return;
	if (Want.What)
	{
		if ((Want.Left -= Step) <= 0)
		{
			Cash += Want.Have * Price[Want.What]; // what was delivered is at least paid normally
			Want = Order();
			OrderIn = 90;
			News.push_back(OrderLost);
		}
	}
	else if ((OrderIn -= Step) <= 0)
	{
		// Something the current or the previous layer already taught the player to make.
		const uint32_t Luck = Hash(1000 + ++Called);
		const int L = Phase - int(Luck % 2);
		const Need& Q = Asks(L)[Luck / 2 % 2];
		Want.What = Q.What;
		Want.N = std::max(8, Q.N / 2);
		Want.Left = 300;
		Want.Pay = Price[Q.What] * Want.N * 5 / 2;
		News.push_back(OrderNew);
	}
	if ((VeinIn -= Step) > 0) return;
	++Grown;
	VeinIn = 200.f + float(Hash(2000u + Grown) % 120);
	int Pick = -1; uint32_t Low = ~0u;
	for (int I = 0; I < Wide * High; ++I)
		if (Ore[I] && Known(I)) if (const uint32_t V = Hash(uint32_t(I) * 512 + 3000 + Grown); V < Low) { Low = V; Pick = I; }
	if (Pick < 0) return;
	for (int Y = -1; Y < 2; ++Y) for (int X = -1; X < 2; ++X)
	{
		const int PX = Pick % Wide + X, PY = Pick / Wide + Y;
		if (In(PX, PY) && Ore[At(PX, PY)] == Ore[Pick]) Left[At(PX, PY)] = std::min(30000, Left[At(PX, PY)] + 80);
	}
	News.push_back(VeinRich);
}

void Plant::Tick()
{
	Supply = FreePower + 4.f * Techs[Energy] + (Got(CPower) ? 20 : 0) + (Has(River) ? 14 : 0);
	Demand = 0;
	if (!Out()) Time += Step;
	for (Tile& T : Tiles)
	{
		T.Fresh = false;
		if (T.K == Generator)
		{
			if (T.T <= 0 && T.A > 0) { --T.A; T.T = BurnTime(); }
			T.State = T.T > 0 ? Working : NoInput;
			if (T.T > 0) { Supply += PlantPower * (1 + .2f * Techs[Energy]); T.T -= Step; }
		}
		else if (T.State == Working || T.State == NoPower || T.State == Depleted) Demand += Watts[T.K];
	}
	Power = Demand > Supply ? Supply / Demand : 1;
	for (int I = 0; I < Wide * High; ++I)
	{
		const Kind K = Tiles[I].K;
		if (IsLine(K)) MoveBelt(I);
		else if (K == Extractor || K == Furnace || K == Assembler || K == Chest) Work(I);
	}
	for (Bot& R : Bots) Work(R);
	Events();
}

// ---------------------------------------------------------------- saving

struct Writer
{
	std::vector<uint8_t>& Bytes;
	bool Ok = true;
	template<class V> void operator()(V& X) { const auto* P = reinterpret_cast<const uint8_t*>(&X); Bytes.insert(Bytes.end(), P, P + sizeof(V)); }
};
struct Reader
{
	const uint8_t* P;
	size_t Left;
	bool Ok = true;
	template<class V> void operator()(V& X)
	{
		if (Left < sizeof(V)) { Ok = false; X = V(); return; }
		std::memcpy(&X, P, sizeof(V));
		P += sizeof(V);
		Left -= sizeof(V);
	}
};
// Stored as V, used as X.
template<class V, class S, class X> static void As(S& Ar, X& Value) { V Raw = V(Value); Ar(Raw); Value = X(Raw); }

template<class S> void Plant::Visit(S& Ar)
{
	uint8_t Version = 5; // 1 had no limits, 2 had no crafts, 3 had a hall of a fixed size, 4 had the same layers in every race
	Ar(Version);
	const bool bOld = Version < 4;
	if (Version < 1 || Version > 5) { Ar.Ok = false; return; }
	if (Version > 2) Ar(Craft);
	if (Version > 1) for (int& V : Limit) As<uint16_t>(Ar, V);
	Ar(Cash); As<uint8_t>(Ar, Phase); Ar(Change); Ar(Way); Ar(Seed); Ar(OrderIn); Ar(VeinIn); As<uint8_t>(Ar, Hits);
	if (bOld)
	{
		// The old hall becomes a cave in the big mountain, with new rock on all sides.
		Map = Seed | 1;
		Home = At(4, MidY - 1);
		Head = OldWide + 1;
		Mountain(2, MidY - 9, OldWide + 1, MidY + 8);
	}
	else
	{
		Ar(Map); As<int16_t>(Ar, Home); As<uint8_t>(Ar, Head); As<int16_t>(Ar, HitAt); As<uint16_t>(Ar, Pulls); Ar(Time);
		for (float& V : Splits) Ar(V);
		if (Version > 4) { Ar(Lay); Ar(Perks); Ar(Picks); Ar(Called); Ar(Grown); }
		uint8_t A = uint8_t(Spots.size()), B = uint8_t(Probes.size()), C = uint8_t(Marks.size());
		Ar(A); Ar(B); Ar(C);
		if (A > 40 || B > MaxProbes || C > MaxMarks) { Ar.Ok = false; return; }
		Spots.resize(A); Probes.resize(B); Marks.resize(C);
		for (Spot& X : Spots) { Ar(X.What); As<int16_t>(Ar, X.I); Ar(X.State); }
		for (Probe& X : Probes) { As<int16_t>(Ar, X.I); Ar(X.To); Ar(X.Yaw); }
		for (int& X : Marks) As<int16_t>(Ar, X);
	}
	if (Version < 5) Picks = uint8_t(std::min(Phase, Draws));
	auto New = [](int I) { return I < 0 || I >= OldWide * OldHigh ? -1 : At(I % OldWide + 2, I / OldWide + MidY - 9); };
	for (int& V : Store) As<uint16_t>(Ar, V);
	for (int& V : Bag) As<uint8_t>(Ar, V);
	for (int& V : Given) As<uint16_t>(Ar, V);
	for (int& V : Techs) As<uint8_t>(Ar, V);
	for (float& V : Press) Ar(V);
	Ar(Want.What); As<uint16_t>(Ar, Want.N); As<uint16_t>(Ar, Want.Have); Ar(Want.Left); Ar(Want.Pay);
	uint8_t N = uint8_t(Bots.size());
	Ar(N);
	if (N > MaxBots) { Ar.Ok = false; return; }
	Bots.resize(N);
	for (Bot& B : Bots)
	{
		Ar(B.Does); As<int16_t>(Ar, B.A); As<int16_t>(Ar, B.B); Ar(B.What); Ar(B.Load); As<uint8_t>(Ar, B.N);
		Ar(B.X); Ar(B.Y); Ar(B.T); Ar(B.Skill);
		if (bOld) { B.A = New(B.A); B.B = New(B.B); B.X += 2; B.Y += MidY - 9; }
	}
	uint8_t Later = uint8_t(Plans.size());
	Ar(Later);
	if (Later > MaxPlans) { Ar.Ok = false; return; }
	Plans.resize(Later);
	for (Plan& X : Plans) { As<int16_t>(Ar, X.I); Ar(X.K); Ar(X.Dir); if (bOld) X.I = New(X.I); }
	constexpr int All = Wide * High;
	for (int J0 = 0; J0 < (bOld ? OldWide * OldHigh : All); ++J0)
	{
		const int I = bOld ? New(J0) : J0;
		Tile& T = Tiles[I];
		// Long rows of plain rock or floor take two bytes.
		auto Plain = [&](int J) { return (Tiles[J].K == Empty || Tiles[J].K == Rock) && !Ore[J]; };
		uint8_t First = uint8_t(T.K | (Ore[I] ? 128 : Plain(I) && !bOld ? 64 : 0)), Same = 1;
		Ar(First);
		T.K = Kind(First & (bOld ? 127 : 63));
		if (!bOld && (First & 64))
		{
			while (I + Same < All && Same < 255 && Plain(I + Same) && Tiles[I + Same].K == T.K) ++Same;
			Ar(Same);
			if (!Same || I + Same > All || !Ar.Ok) { Ar.Ok = false; return; }
			for (int J = I; J < I + Same; ++J) Tiles[J].K = T.K;
			J0 += Same - 1;
			continue;
		}
		if (First & 128) { Ar(Ore[I]); As<int16_t>(Ar, Left[I]); }
		if (!T.K || T.K == Rock) continue;
		uint8_t Bits = uint8_t(T.Dir | T.From << 2 | T.Turn << 4);
		Ar(Bits);
		T.Dir = Bits & 3;
		T.From = Bits >> 2 & 3;
		T.Turn = Bits >> 4 & 3;
		Ar(T.Set);
		Ar(T.Load);
		if (IsLine(T.K)) { uint8_t Q = uint8_t(T.T * 100 + .5f); Ar(Q); T.T = Q / 100.f; continue; }
		As<uint8_t>(Ar, T.State); As<uint8_t>(Ar, T.A); As<uint8_t>(Ar, T.B); As<uint8_t>(Ar, T.Ready); As<uint16_t>(Ar, T.Wear);
		uint8_t Q = uint8_t(std::clamp(T.T, 0.f, 12.f) * 20 + .5f);
		Ar(Q);
		T.T = Q / 20.f;
	}
}

std::vector<uint8_t> Plant::Save() const
{
	std::vector<uint8_t> Bytes;
	Writer Ar{ Bytes };
	Plant Copy = *this; // the visitor rounds what it writes
	Copy.Visit(Ar);
	return Bytes;
}

bool Plant::Load(const uint8_t* Data, size_t Size)
{
	Plant Q;
	Reader Ar{ Data, Size };
	Q.Visit(Ar);
	auto Fine = [](float V) { return std::isfinite(V); };
	bool Ok = Ar.Ok && !Ar.Left && Q.Cash >= 0 && Q.Phase <= Phases && Q.Way <= Merchant && Q.Craft < NumCrafts && Q.Lay < 2 && Q.Picks <= Draws && Q.Perks < 1u << NumCards && Q.Want.What < NumItems
		&& Fine(Q.Change) && Fine(Q.OrderIn) && Fine(Q.VeinIn) && Fine(Q.Want.Left);
	for (int V : Q.Techs) Ok &= V <= MaxTech;
	for (int V : Q.Limit) Ok &= std::find(std::begin(Limits), std::end(Limits), V) != std::end(Limits);
	for (float V : Q.Press) Ok &= Fine(V) && V >= 0 && V <= 1;
	for (const Bot& B : Q.Bots)
		Ok &= B.Does < NumJobs && B.A >= -1 && B.A < Wide * High && B.B >= -1 && B.B < Wide * High && B.What < NumItems && B.Load < NumItems
			&& Fine(B.X) && Fine(B.Y) && Fine(B.T) && Fine(B.Skill);
	Ok &= Inside(Q.Home) && Q.Head >= 0 && Q.Head < Wide && Q.HitAt < Wide * High && Fine(Q.Time);
	for (float V : Q.Splits) Ok &= Fine(V) && V >= 0;
	for (const Spot& X : Q.Spots) Ok &= Inside(X.I) && X.What < NumSites && X.State < 3;
	for (const Probe& X : Q.Probes) Ok &= Inside(X.I) && X.To < Q.Spots.size() && Fine(X.Yaw);
	for (int X : Q.Marks) Ok &= Inside(X);
	for (const Plan& X : Q.Plans) Ok &= Inside(X.I) && X.K > Empty && X.K < NumKinds && Cost[X.K] > 0 && X.Dir < 4;
	for (int I = 0; I < Wide * High && Ok; ++I)
	{
		const Tile& T = Q.Tiles[I];
		const bool bMaker = T.K == Furnace || T.K == Assembler;
		Ok = T.K < NumKinds && Q.Ore[I] <= Crystal && Q.Left[I] >= 0 && T.Load < NumItems && T.Turn < 3 && T.State < NumWhys
			&& T.Set <= (bMaker ? NumRecipes : NumItems - 1) && (!bMaker || !T.Set || Recipes[T.Set - 1].Machine == T.K)
			&& (T.K != Extractor || Q.Ore[I]);
	}
	if (!Ok) return false;
	Q.Explore();
	Q.News = std::move(News);
	Q.Prize = Prize; Q.PrizeN = PrizeN;
	Q.Made = Made;
	Q.Sales = Sales;
	Q.Fed = Fed;
	*this = std::move(Q);
	return true;
}

// ---------------------------------------------------------------- trading

std::array<float, NumItems> Plant::Needs(int Layers, bool bStore) const
{
	std::array<float, NumItems> Have{}, Out{};
	if (bStore) for (int I = 1; I < NumItems; ++I) Have[I] = float(Store[I]);
	auto Add = [&](auto& Self, Item I, float N) -> void
	{
		const float Use = std::min(Have[I], N);
		Have[I] -= Use;
		N -= Use;
		if (N <= 0) return;
		Out[I] += N;
		for (const Recipe& R : Recipes)
			if (R.Out == I) { Self(Self, R.A, N * R.NA / Yield(R)); if (R.B) Self(Self, R.B, N * R.NB / Yield(R)); }
	};
	for (int L = Phase; L < std::min(Phases, Phase + Layers); ++L)
		for (int i = 0; i < 3; ++i)
			if (Asks(L)[i].What) Add(Add, Asks(L)[i].What, float(Asks(L)[i].N - (L == Phase ? Given[i] : 0)));
	return Out;
}

bool Plant::OnlySold(int I) const
{
	for (int N = 0; N < Wide * High; ++N)
	{
		const Tile& T = Tiles[I];
		int J = Next(I, T.Dir);
		if (T.K == Tunnel) for (int D = 0, K = J; K >= 0 && D < 5; ++D, K = Next(K, T.Dir)) if (Tiles[K].K == Tunnel && Tiles[K].Dir == T.Dir) { J = K; break; }
		if (J < 0) return false;
		const Kind K = Tiles[J].K;
		if (K == Seller) return true;
		// A splitter sends a part elsewhere. A machine on the way passes its own goods on.
		if (K != Belt && K != Tunnel && K != Furnace && K != Assembler) return false;
		I = J;
	}
	return false;
}

int Plant::FirstMachine(int I) const
{
	for (int G = 0; G < 200; ++G)
	{
		int J = Next(I, Tiles[I].Dir);
		if (J >= 0 && Tiles[I].K == Tunnel && Tiles[J].K != Tunnel) // under the ground to the other end
			for (int S = 0; S < 7 && J >= 0 && Tiles[J].K != Tunnel; ++S) J = Next(J, Tiles[I].Dir);
		if (J < 0) return 0;
		const Kind K = Tiles[J].K;
		if (K == Furnace || K == Assembler) return Tiles[J].Set;
		if (K != Belt && K != Tunnel) return 0;
		I = J;
	}
	return 0;
}

bool Plant::Link(Item What, Advice& A, int For) const
{
	const Recipe* R = nullptr;
	int Set = 0;
	for (int I = 0; I < NumRecipes; ++I) if (Recipes[I].Out == What) { R = &Recipes[I]; Set = I + 1; }
	if (!R)
	{
		bool bFree = false, bRock = false, bSold = false;
		for (int I = 0; I < Wide * High; ++I)
		{
			if (Ore[I] != What) continue;
			if (Left[I] <= 0) continue; // an empty deposit helps nobody
			if (Tiles[I].K == Extractor && !Tiles[I].Set)
			{
				// Stone that all turns into bricks is no stone for the charges.
				const int Into = FirstMachine(I);
				if (Into && Into != For) continue;
				if (!OnlySold(I)) return false;
				bSold = true;
			}
			bFree |= Tiles[I].K == Empty && !Hidden[I];
			bRock |= !Known(I);
		}
		if (bFree) { A = { HintDrill, What }; return true; }
		if (bSold) { A = { HintTurn, What }; return true; }
		if (!bRock) return false;
		A = { HintSeek, What };
		return true;
	}
	if (Store[R->A] < R->NA && Link(R->A, A, Set)) return true;
	if (R->B && Store[R->B] < R->NB && Link(R->B, A, Set)) return true;
	bool bAny = false;
	Item With = None;
	for (int I = 0; I < Wide * High; ++I)
	{
		const Tile& T = Tiles[I];
		if ((T.K != Furnace && T.K != Assembler) || T.Set != Set || OnlySold(I)) continue;
		bAny = true;
		if (T.State != NoInput) return false;
		if (T.A < R->NA && Store[R->A] >= R->NA) With = R->A;
		else if (R->B && T.B < R->NB && Store[R->B] >= R->NB) With = R->B;
	}
	if (!bAny) { A = { HintMake, What }; return true; }
	if (!With) return false;
	A = { HintFeed, What, With };
	return true;
}

Advice Plant::Advise() const
{
	Advice A;
	if (Out()) return A;
	bool bFixer = false, bChest = false, bEmpty = false, bSet = false, bBroken = false;
	for (const Bot& B : Bots) bFixer |= B.Does == Fix;
	for (const Tile& T : Tiles)
	{
		bBroken |= T.State == Broken;
		bChest |= T.K == Chest;
		bEmpty |= T.K == Generator && T.State == NoInput;
		bSet |= (T.K == Furnace || T.K == Assembler) && !T.Set;
	}
	if (bBroken && !bFixer) return { HintFix };
	if (Power < .8f)
	{
		// Without coal no generator helps: what lies ready goes first, then coal has to be found.
		for (int i = 0; i < 3; ++i)
			if (const Need& D = Asks(Phase)[i]; D.What && Given[i] < D.N && Store[D.What] >= std::min(D.N - Given[i], 20)) return { HintCarry, D.What };
		if (Store[Coal] < 5 && bChest && Link(Coal, A)) return A;
		return { bEmpty ? HintCoal : HintPower };
	}
	if (bSet) return { HintSet };
	if (!bChest) return { HintChest };
	// The item the shield is furthest from having comes first.
	std::array<std::pair<float, Item>, 3> List{};
	int N = 0;
	for (int i = 0; i < 3; ++i)
	{
		const Need& D = Asks(Phase)[i];
		const int Miss = D.N - Given[i];
		if (!D.What || Miss <= 0) continue;
		if (Store[D.What] >= std::min(Miss, 20)) return { HintCarry, D.What };
		List[N++] = { float(Given[i] + Store[D.What]) / D.N, D.What };
	}
	std::sort(List.begin(), List.begin() + N, [](const auto& X, const auto& Y) { return X.first < Y.first; });
	for (int i = 0; i < N; ++i) if (Link(List[i].second, A)) return A;
	if (Bots.empty() && Cash >= BotCost()) return { HintRobot };
	for (int K = 0; K < NumTechs; ++K)
		if (const int L = Techs[K]; L < MaxTech && Cash >= TechCash[L] && Store[TechGoods[L].What] >= TechGoods[L].N) return { HintTech };
	if (N) return { HintMore, List[0].second };
	return A;
}

std::vector<Offer> Market::Tips(Pair P, int Who)
{
	std::vector<Offer> All;
	if (Who < 0 || Who > 1 || P[0].Out() || P[1].Out()) return All;
	for (const bool bBuy : { true, false })
	{
		const Plant& Buyer = P[bBuy ? Who : 1 - Who];
		const Plant& Other = P[bBuy ? 1 - Who : Who];
		// Only what the shield itself wants: finished goods save the most work.
		std::array<int, NumItems> Miss{};
		for (int i = 0; i < 3; ++i) if (const Need& D = Buyer.Asks(Buyer.Phase)[i]; D.What) Miss[D.What] = std::max(0, D.N - Buyer.Given[i] - Buyer.Store[D.What]);
		std::vector<Offer> Some;
		for (int I = 1; I < NumItems; ++I)
		{
			// Between the buying price and what the goods are worth to someone in a hurry. Never more than a third of the money.
			const int64_t Third = Buyer.Cash / 3;
			const int N = int(std::min({ int64_t(Miss[I]), int64_t(Other.Spare(Item(I))), int64_t(100), Third * 4 / (Price[I] * 5) }));
			if (N < 5) continue;
			Offer O;
			O.From = Who;
			const int64_t Cash = (Price[I] * N * 5 + 3) / 4;
			if (bBuy) { O.GiveCash = Cash; O.Want = Item(I); O.WantN = N; }
			else { O.Give = Item(I); O.GiveN = N; O.WantCash = Cash; }
			Some.push_back(O);
		}
		std::sort(Some.begin(), Some.end(), [](const Offer& A, const Offer& B) { return A.GiveCash + A.WantCash > B.GiveCash + B.WantCash; });
		if (Some.size() > 2) Some.resize(2);
		All.insert(All.end(), Some.begin(), Some.end());
	}
	return All;
}

int Market::Post(Pair P, Offer O)
{
	if (O.From < 0 || O.From > 1 || O.Give >= NumItems || O.Want >= NumItems || O.GiveN < 0 || O.WantN < 0 || O.GiveCash < 0 || O.WantCash < 0) return 0;
	if (O.GiveN > 999 || O.WantN > 999 || O.GiveCash > 1000000 || O.WantCash > 1000000 || O.Minutes < 0 || O.Minutes > 30) return 0;
	if ((O.GiveN > 0) != (O.Give != None) || (O.WantN > 0) != (O.Want != None)) return 0;
	if ((!O.GiveN && !O.GiveCash) || (!O.WantN && !O.WantCash)) return 0;
	Plant& Me = P[O.From];
	if (!O.Minutes && (Me.Store[O.Give] < O.GiveN || Me.Cash < O.GiveCash)) return 0;
	if (std::count_if(Offers.begin(), Offers.end(), [&](const Offer& X) { return X.From == O.From; }) >= 5) return 0;
	if (!O.Minutes) { Me.Store[O.Give] -= O.GiveN; Me.Cash -= O.GiveCash; }
	O.Id = ++LastId;
	Offers.push_back(O);
	return O.Id;
}

bool Market::Accept(Pair P, int Id, int Who)
{
	for (size_t i = 0; i < Offers.size(); ++i)
	{
		const Offer O = Offers[i];
		if (O.Id != Id) continue;
		if (Who != 1 - O.From) return false;
		if (O.Minutes)
		{
			if (Deals.size() >= 6) return false;
			Deals.push_back({ O, O.Minutes });
		}
		else
		{
			if (P[Who].Store[O.Want] < O.WantN || P[Who].Cash < O.WantCash) return false;
			P[Who].Store[O.Want] -= O.WantN;
			P[Who].Cash += O.GiveCash - O.WantCash;
			P[Who].Store[O.Give] += O.GiveN;
			P[O.From].Store[O.Want] += O.WantN;
			P[O.From].Cash += O.WantCash;
		}
		Offers.erase(Offers.begin() + i);
		return true;
	}
	return false;
}

bool Market::Cancel(Pair P, int Id, int Who)
{
	for (size_t i = 0; i < Offers.size(); ++i)
	{
		const Offer O = Offers[i];
		if (O.Id != Id || Who < 0 || Who > 1) continue; // the other player may refuse it as well
		if (!O.Minutes) { P[O.From].Store[O.Give] += O.GiveN; P[O.From].Cash += O.GiveCash; }
		Offers.erase(Offers.begin() + i);
		return true;
	}
	return false;
}

int Market::Counter(Pair P, int Id, int Who, Offer O)
{
	const auto Old = std::find_if(Offers.begin(), Offers.end(), [&](const Offer& X) { return X.Id == Id; });
	if (Old == Offers.end() || Old->From == Who) return 0;
	O.From = Who;
	const int New = Post(P, O);
	if (New) Cancel(P, Id, Who);
	return New;
}

bool Market::End(int Id)
{
	const auto D = std::find_if(Deals.begin(), Deals.end(), [&](const Deal& X) { return X.O.Id == Id; });
	if (D == Deals.end()) return false;
	Deals.erase(D);
	return true;
}

int Market::Donate(Pair P, int Who)
{
	if (Who < 0 || Who > 1 || !Help.What) return 0;
	const int N = std::min(P[Who].Store[Help.What], Help.N - Help.Have[0] - Help.Have[1]);
	P[Who].Store[Help.What] -= N;
	Help.Have[Who] += N;
	if (Help.Have[0] + Help.Have[1] >= Help.N)
	{
		for (int i = 0; i < 2; ++i) P[i].Cash += Help.Pay * Help.Have[i] / Help.N;
		Help = Joint();
		HelpIn = 480;
	}
	return N;
}

void Market::Tick(Pair P)
{
	for (size_t i = 0; i < Deals.size();)
	{
		Deal& D = Deals[i];
		if ((D.T -= Step) > 0) { ++i; continue; }
		D.T = 60;
		const Offer& O = D.O;
		Plant& A = P[O.From];
		Plant& B = P[1 - O.From];
		const bool bA = A.Store[O.Give] >= O.GiveN && A.Cash >= O.GiveCash;
		const bool bB = B.Store[O.Want] >= O.WantN && B.Cash >= O.WantCash;
		if (bA && bB)
		{
			A.Store[O.Give] -= O.GiveN; B.Store[O.Give] += O.GiveN;
			B.Store[O.Want] -= O.WantN; A.Store[O.Want] += O.WantN;
			A.Cash += O.WantCash - O.GiveCash;
			B.Cash += O.GiveCash - O.WantCash;
		}
		else
		{
			++D.Missed;
			if (bA != bB)
			{
				Plant& Late = bA ? B : A;
				Plant& Hurt = bA ? A : B;
				const int64_t Worth = bA ? O.WantCash + Price[O.Want] * O.WantN : O.GiveCash + Price[O.Give] * O.GiveN;
				const int64_t Fine = std::min(Late.Cash, std::max<int64_t>(10, Worth / 4));
				Late.Cash -= Fine;
				Hurt.Cash += Fine;
			}
		}
		if (--D.Left <= 0 || D.Missed >= 3) Deals.erase(Deals.begin() + i); else ++i;
	}
	const int Low = std::min(P[0].Phase, P[1].Phase);
	if (Help.What)
	{
		if ((Help.Left -= Step) > 0) return;
		for (int i = 0; i < 2; ++i) P[i].Store[Help.What] += Help.Have[i]; // not enough in time: the goods come back
		Help = Joint();
		HelpIn = 480;
	}
	else if (Low > 0 && Low < Phases && (HelpIn -= Step) <= 0)
	{
		Seed = Seed * 1664525u + 1013904223u;
		const Need& Q = P[0].Asks(Low - 1)[(Seed >> 8) % 2];
		Help.What = Q.What;
		Help.N = Q.N * 2;
		Help.Left = 420;
		Help.Pay = Price[Q.What] * Help.N * 3;
	}
}

template<class S> void Market::Visit(S& Ar)
{
	auto One = [&](Offer& O)
	{
		Ar(O.Id); As<uint8_t>(Ar, O.From); As<uint8_t>(Ar, O.Minutes);
		Ar(O.Give); As<uint16_t>(Ar, O.GiveN); Ar(O.GiveCash);
		Ar(O.Want); As<uint16_t>(Ar, O.WantN); Ar(O.WantCash);
	};
	uint8_t Version = 1, N = uint8_t(Offers.size()), M = uint8_t(Deals.size());
	Ar(Version); Ar(LastId); Ar(HelpIn); Ar(Seed); Ar(N); Ar(M);
	if (Version != 1 || N > 10 || M > 6) { Ar.Ok = false; return; }
	Offers.resize(N);
	Deals.resize(M);
	for (Offer& O : Offers) One(O);
	for (Deal& D : Deals) { One(D.O); As<uint8_t>(Ar, D.Left); As<uint8_t>(Ar, D.Missed); Ar(D.T); }
	Ar(Help.What); As<uint16_t>(Ar, Help.N); Ar(Help.Left); Ar(Help.Pay);
	for (int& V : Help.Have) As<uint16_t>(Ar, V);
}

std::vector<uint8_t> Market::Save() const
{
	std::vector<uint8_t> Bytes;
	Writer Ar{ Bytes };
	Market Copy = *this;
	Copy.Visit(Ar);
	return Bytes;
}

bool Market::Load(const uint8_t* Data, size_t Size)
{
	Market Q;
	Reader Ar{ Data, Size };
	Q.Visit(Ar);
	bool Ok = Ar.Ok && !Ar.Left && std::isfinite(Q.HelpIn) && std::isfinite(Q.Help.Left) && Q.Help.What < NumItems;
	auto Good = [](const Offer& O) { return O.From >= 0 && O.From < 2 && O.Give < NumItems && O.Want < NumItems && O.GiveCash >= 0 && O.WantCash >= 0; };
	for (const Offer& O : Q.Offers) Ok &= Good(O);
	for (const Deal& D : Q.Deals) Ok &= Good(D.O) && std::isfinite(D.T);
	if (Ok) *this = std::move(Q);
	return Ok;
}
}
