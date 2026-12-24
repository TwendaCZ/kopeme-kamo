// A player who plays the whole race by the real rules: Tools\sim_race.ps1
// Every action costs time. It shows how long the layers take, what holds them up and how much of the time there is nothing to do.
#include "../Source/KopemeKamo/Factory.h"
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
using namespace Factory;

static const char* Name[NumItems] = { "-", "stone", "iron ore", "coal", "copper ore", "crystal", "iron", "copper", "steel", "brick", "wire", "gear", "circuit", "motor", "brace", "drill bit", "charge" };

struct Player
{
	struct Piece { int I, D; Kind K; };
	using Line = std::vector<Piece>;
	Plant P;
	float Slow, T = 0, Free = 0, X = 8, Y = 24, Idle = 0, Digging = 0, LastJobs = -99, FirstDrill = 0, FirstLine = 0;
	int Fixes = 0, Built = 0, Hand = 0, Sold = 0;
	std::array<float, NumItems> Need{};
	bool Log, Waiting = false;
	float LayerT = 0, LayerIdle = 0;
	std::array<bool, Wide * High> ToSale{}; // belts that end at the seller, kept apart from those to the chests
	bool Selling = false;                   // the line being planned now goes to the seller

	Player(uint32_t Seed, float S, bool L) : Slow(S), Log(L) { P.Layout(Seed); }
	static int At(int A, int B) { return Plant::At(A, B); }
	void Spend(float S) { Free += S * Slow; }
	void Walk(int I)
	{
		const float DX = I % Wide - X, DY = I / Wide - Y, D = std::sqrt(DX * DX + DY * DY);
		if (D < 2.5f) return;
		Spend((D - 2) * 150 / 640);
		X = float(I % Wide); Y = float(I / Wide);
	}

	// ---- places: a row of chests with machines on both sides, power above
	static constexpr int Row = MidY - 1, X0 = 9, X1 = 14, Pw = Row - 5;
	bool Reserved(int I) const
	{
		const int A = I % Wide, B = I / Wide;
		return (A >= X0 && A <= X1 && B >= Row - 1 && B <= Row + 1) || (A >= 9 && A <= 12 && B >= Pw - 1 && B <= Pw + 2) || I == P.Home;
	}
	bool FreeAt(int I) const { return Plant::Inside(I) && (!P.Tiles[I].K || (P.Tiles[I].K == Rock && P.CanDig(I))) && !Reserved(I) && !P.Hidden[I] && !P.ShieldSpot(I) && !(Selling && I % Wide >= 6 && I % Wide <= 8 && I / Wide == Row); }
	bool Joins(int J, int D) const { return P.Tiles[J].K == Belt && P.Tiles[J].Dir != ((D + 2) & 3) && ToSale[J] == Selling; }
	bool Ends(int J) const { return P.Tiles[J].K == (Selling ? Seller : Chest); }

	static bool Twice(const Line& L) { for (size_t A = 0; A < L.size(); ++A) for (size_t B = 0; B < A; ++B) if (L[A].I == L[B].I) return true; return false; }
	// ---- the mountain
	float Dug = 0, Seeking = 0;
	void Clear(int I)
	{
		int N = 0;
		while (P.Tiles[I].K == Rock && P.Mine(I)) ++N;
		Spend(N * .42f); Dug += N > 0;
		if (P.Tiles[I].K == Relic && P.SpotAt(I)) { P.Touch(I); Spend(1); }
	}
	bool Seen(int I) const { return P.Known(I) || (P.Exposed(I) && P.CanDig(I)); }
	// Digs a tunnel towards the closest ore nobody has seen yet, eight tiles at a time.
	bool Explore(Item What)
	{
		std::vector<float> D(Wide * High, 1e9f);
		std::vector<int> Prev(Wide * High, -1);
		std::priority_queue<std::pair<float, int>> Q;
		for (int I = 0; I < Wide * High; ++I) if (P.Known(I)) { D[I] = 0; Q.push({ 0.f, I }); }
		int End = -1;
		while (!Q.empty())
		{
			const auto [V, I] = Q.top(); Q.pop();
			if (-V > D[I]) continue;
			if (P.Ore[I] == What && P.Left[I] >= 40 && !Seen(I)) { End = I; break; }
			for (int K = 0; K < 4; ++K)
			{
				const int J = Plant::Next(I, K);
				if (J < 0) continue;
				const float C = D[I] + (P.Tiles[J].K != Rock ? 1.f : P.CanDig(J) ? float(P.RockHits(J)) : P.Store[Charge] ? 25.f : 1e6f);
				if (C < D[J]) { D[J] = C; Prev[J] = I; Q.push({ -C, J }); }
			}
		}
		if (End < 0) return false;
		std::vector<int> Way;
		for (int I = End; I >= 0 && !P.Known(I); I = Prev[I]) Way.push_back(I);
		std::reverse(Way.begin(), Way.end());
		const float Was = Free;
		int N = 0;
		for (int I : Way)
		{
			if (N >= 8) break;
			if (P.Tiles[I].K == Rock && !P.CanDig(I))
			{
				if (!P.Store[Charge]) break;
				Walk(I); P.Blast(I); Spend(3); ++N; continue;
			}
			Walk(I); Clear(I); ++N;
		}
		if (!N && P.Techs[Hands] < GraniteTool)
		{
			if (P.Research(Hands)) { Spend(3); return true; }
			Waiting = true; return false;
		}
		Seeking += Free - Was;
		return N > 0;
	}
	// Every dug tile is a stone, so nobody has to wait for a deposit.
	bool Quarry()
	{
		int N = 0;
		for (; N < 6; ++N)
		{
			int Best = -1; float D = 1e9f;
			for (int I = 0; I < Wide * High; ++I)
			{
				if (!P.Exposed(I) || !P.CanDig(I)) continue;
				const float DX = I % Wide - X, DY = I / Wide - Y, V = std::sqrt(DX * DX + DY * DY) + P.RockHits(I);
				if (V < D) { D = V; Best = I; }
			}
			if (Best < 0) break;
			Walk(Best); Clear(Best);
		}
		return N > 0;
	}
	// Forgotten crates are worth a walk.
	bool Crates()
	{
		for (const Spot& S : P.Spots) if (S.What == Cache && S.State == 1) { const int I = S.I; Walk(I); Spend(1); P.Touch(I); return true; }
		return false;
	}
	// Cheapest belt from a tile to its end or into a belt that is already there. Goes under what is in the way.
	Line Path(int From, int Avoid, int Avoid2 = -1) const
	{
		struct Node { float Dist = 1e9f; int Prev = -1, Dir = 0, In = -1, Out = -1; bool Done = false; };
		std::vector<Node> N(Wide * High);
		Line Out;
		auto Open = [&](int I) { return I >= 0 && I != Avoid && I != Avoid2 && FreeAt(I); };
		if (!Open(From)) return Out;
		auto Price1 = [&](int I) { return (P.Ore[I] ? 3.f : 1.f) + (P.Tiles[I].K == Rock ? float(P.RockHits(I)) : 0.f); };
		N[From].Dist = Price1(From);
		std::priority_queue<std::pair<float, int>> Q;
		Q.push({ -N[From].Dist, From });
		auto Back = [&](int I)
		{
			for (;;)
			{
				const Node& Q = N[I];
				if (Q.Prev < 0) return;
				if (Q.In >= 0) { Out.push_back({ Q.Out, Q.Dir, Tunnel }); Out.push_back({ Q.In, Q.Dir, Tunnel }); }
				Out.push_back({ Q.Prev, Q.Dir, Belt });
				I = Q.Prev;
			}
		};
		for (;;)
		{
			if (Q.empty()) return Out;
			const int I = Q.top().second; Q.pop();
			if (N[I].Done) continue;
			N[I].Done = true;
			for (int D = 0; D < 4; ++D)
			{
				const int J = Plant::Next(I, D);
				if (J < 0 || J == Avoid || J == Avoid2) continue;
				if (Ends(J) || Joins(J, D)) { Out.push_back({ I, D, Belt }); Back(I); return Twice(Out) ? Line() : Out; }
				if (!Open(J)) continue;
				const float V = N[I].Dist + Price1(J);
				if (V < N[J].Dist) { N[J] = { V, I, D, -1, -1, false }; Q.push({ -V, J }); }
				int K = Plant::Next(J, D);
				for (int S = 0; S < 5 && K >= 0; ++S, K = Plant::Next(K, D))
				{
					if (P.Tiles[K].K == Tunnel && P.Tiles[K].Dir == D) break;
					const int L = Plant::Next(K, D);
					if (!Open(K) || !Open(L) || !Seen(K)) continue; // nobody can dig out the far end from inside the rock
					const float W = N[I].Dist + 9 + S + Price1(J) + Price1(K) + Price1(L) - 3;
					if (W < N[L].Dist && !N[L].Done) { N[L] = { W, I, D, J, K, false }; Q.push({ -W, L }); }
				}
			}
		}
	}
	// A drill, with a furnace right behind it when Set is given. False = not possible or no money.
	bool Dig(Item What, int Set)
	{
		if (P.Cash < Cost[Extractor] + (Set ? Cost[Furnace] : 0)) { Waiting = true; return false; }
		// The same question about the same hall has the same answer; searching for a way is slow.
		uint32_t Look = 17 + P.Techs[Hands];
		for (const Tile& Q : P.Tiles) Look = Look * 31 + Q.K * 4 + Q.Dir;
		auto& Known = Asked[(What * 64 + Set) * 2 + Selling];
		if (Known.first == Look) { if (Known.second < 0) return false; if (P.Cash < Known.second) { Waiting = true; return false; } }
		int Best = -1, BestD = 0, BestE = 0;
		float Len = 1e9f;
		Line Belts;
		for (int I = 0; I < Wide * High; ++I)
		{
			if (P.Ore[I] != What || !Seen(I) || !FreeAt(I) || P.Left[I] < 40) continue;
			for (int D = 0; D < 4; ++D)
			{
				const int F = Set ? Plant::Next(I, D) : I;
				if (F < 0 || (Set && !FreeAt(F))) continue;
				for (int E = 0; E < 4; ++E)
				{
					if (!Set && E != D) continue;
					const int J = Plant::Next(F, E);
					if (J < 0 || J == I) continue;
					Line L;
					if (!Ends(J) && !Joins(J, E)) { L = Path(J, I, F); if (L.empty()) continue; }
					float V = float(L.size());
					for (const Piece& Z : L) if (P.Tiles[Z.I].K == Rock) V += P.RockHits(Z.I);
					if (V < Len) { Len = V; Best = I; BestD = D; BestE = E; Belts = L; }
				}
			}
		}
		Known = { Look, Best < 0 ? -1 : Cost[Extractor] + (Set ? Cost[Furnace] : 0) + Worth(Belts) };
		if (Best < 0) return false;
		if (P.Cash < Cost[Extractor] + (Set ? Cost[Furnace] : 0) + Worth(Belts)) { Waiting = true; return false; }
		Walk(Best);
		Clear(Best);
		if (Set) Clear(Plant::Next(Best, BestD));
		for (const Piece& Z : Belts) Clear(Z.I);
		P.Build(Best, Extractor, BestD);
		if (Set) P.Build(Plant::Next(Best, BestD), Furnace, BestE, Set);
		for (auto& [I, D, K] : Belts) { P.Build(I, K, D); ToSale[I] = Selling; }
		if (Selling) { ToSale[Best] = true; ++Lines; }
		Spend(3 + (Set ? 3.f : 0.f) + .4f * Belts.size());
		Built += 1 + (Set != 0);
		if (FirstDrill == 0) FirstDrill = T;
		return true;
	}

	static bool Mach(const Tile& M) { return (M.K == Furnace || M.K == Assembler) && M.Set; }
	static int Maker(Item I) { for (int R = 0; R < NumRecipes; ++R) if (Recipes[R].Out == I) return R; return -1; }
	static bool Inline(Item I) { return I == Iron || I == Copper || I == Brick; } // smelted right behind the drill
	// Adds what is missing to Need, down to the raw material.
	void Add(std::array<int, NumItems>& Left, Item I, float N)
	{
		const float Have = std::min(float(std::max(0, Left[I])), N);
		Left[I] -= int(Have + .5f);
		N = std::ceil(N - Have - .01f); // whole pieces, half a steel would never be made
		if (N <= 0) return;
		Need[I] += N;
		const int R = Maker(I);
		if (R < 0) return;
		Add(Left, Recipes[R].A, N * Recipes[R].NA / P.Yield(Recipes[R]));
		if (Recipes[R].B) Add(Left, Recipes[R].B, N * Recipes[R].NB / P.Yield(Recipes[R]));
	}
	// What is still missing for this layer and a share of the next one, minus what lies in the store.
	void Count(bool bStore, float Ahead)
	{
		std::array<int, NumItems> Left{};
		if (bStore) Left = P.Store;
		Need = {};
		// With a partner everyone makes what he is good at, also for the other one. After ten minutes he stops waiting.
		const bool bTeam = Friend && !Friend->P.Out();
		auto Mine = [&](Item I) { return I && !(bTeam && T - LayerT < Patience && Friend->P.Masters(I)); };
		if (bTeam) for (int L = 0; L < 2 && Friend->P.Phase + L < Phases; ++L) for (int i = 0; i < 3; ++i)
			if (const auto& D = Friend->P.Asks(Friend->P.Phase + L)[i]; D.What && P.Masters(D.What)) Add(Left, D.What, L ? D.N * Ahead : float(std::max(0, D.N - Friend->P.Given[i] - Friend->P.Store[D.What])));
		for (int i = 0; i < 3; ++i) if (Mine(P.Asks(P.Phase)[i].What)) Add(Left, P.Asks(P.Phase)[i].What, float(P.Asks(P.Phase)[i].N - P.Given[i]));
		if (P.Phase + 1 < Phases) for (int i = 0; i < 3; ++i) if (Mine(P.Asks(P.Phase + 1)[i].What)) Add(Left, P.Asks(P.Phase + 1)[i].What, P.Asks(P.Phase + 1)[i].N * Ahead);
		if (P.Phase >= 2) Add(Left, Charge, 4); // for the caves
	}
	static int Worth(const Line& L) { int V = 0; for (const Piece& Q : L) V += int(Cost[Q.K]); return V; }
	int Lines = 0;
	const Player* Friend = nullptr; // trades with this one
	float Patience = 600;
	std::map<int, std::pair<uint32_t, int64_t>> Asked;
	// Drill, furnace and a belt straight to the seller: money without any walking.
	bool Income()
	{
		const int Goal = P.Phase < 1 ? 1 : P.Phase < 3 ? 2 : 3;
		if (Lines >= Goal || (Lines && P.Tiles[At(X0, Row)].K != Chest)) return false;
		int Ores[2] = {};
		for (int I = 0; I < Wide * High; ++I) if (FreeAt(I) && Seen(I)) { Ores[0] += P.Ore[I] == IronOre ? P.Left[I] : 0; Ores[1] += P.Ore[I] == CopperOre ? P.Left[I] : 0; }
		Selling = true;
		const bool bIron = Ores[0] > Ores[1];
		const bool bOk = Dig(bIron ? IronOre : CopperOre, Maker(bIron ? Iron : Copper) + 1);
		Selling = false;
		return bOk;
	}
	int DrillsOn(Item Raw, Item Out) const
	{
		int N = 0;
		for (int I = 0; I < Wide * High; ++I)
			if (P.Tiles[I].K == Extractor && P.Ore[I] == Raw && P.Left[I] > 0 && !ToSale[I])
			{
				const int J = Plant::Next(I, P.Tiles[I].Dir);
				N += (J >= 0 && P.Tiles[J].K == Furnace && P.Tiles[J].Set ? Recipes[P.Tiles[J].Set - 1].Out : Raw) == Out;
			}
		return N;
	}

	// The slowest stage gets the next investment.
	bool Invest(float Goal)
	{
		constexpr Item Raws[][2] = { { Stone, Stone }, { Coal, Coal }, { Crystal, Crystal }, { IronOre, Iron }, { CopperOre, Copper }, { Stone, Brick } };
		std::vector<std::pair<float, int>> List;
		for (int i = 0; i < 6; ++i)
		{
			const Item Raw = Raws[i][0], Out = Raws[i][1];
			float N = Need[Out];
			if (Out == Stone) N -= Need[Brick] * 2;
			if (Out == Coal && P.Demand > FreePower) N += Goal / CoalBurn;
			if (N <= 0) continue;
			const float V = N * 2 * (Out == Brick ? 2 : 1) / P.WorkRate(Extractor) / (DrillsOn(Raw, Out) + .01f);
			if (V > Goal) List.push_back({ V, i });
		}
		for (int R = 0; R < NumRecipes; ++R)
		{
			if (Inline(Recipes[R].Out) || Need[Recipes[R].Out] < 1) continue;
			int N = 0;
			for (int A = X0; A <= X1; ++A) for (int B : { Row - 1, Row + 1 }) N += P.Tiles[At(A, B)].K && P.Tiles[At(A, B)].Set == R + 1;
			const float V = Need[Recipes[R].Out] * Recipes[R].Time / P.Yield(Recipes[R]) / P.WorkRate(Recipes[R].Machine) / (N + .01f);
			if (V > Goal || !N) List.push_back({ V, 10 + R });
		}
		std::sort(List.rbegin(), List.rend());
		for (auto& [V, Pick] : List)
		{
			if (Pick < 10 && Raws[Pick][0] == Stone && Need[Stone] < 200 && P.Phase < 1 && DrillsOn(IronOre, Iron)) { if (Explore(Stone)) return true; } // digging itself brings stone
			if (Pick < 10 ? Dig(Raws[Pick][0], Inline(Raws[Pick][1]) ? Maker(Raws[Pick][1]) + 1 : 0) : Machine(Pick - 10)) return true;
			if (Waiting) return false; // saves for it
			if (Pick < 10 && Explore(Raws[Pick][0])) return true;
			if (Pick < 10 && Raws[Pick][0] == Stone && !P.Store[Stone] + (P.Phase < 1) && Quarry()) return true;
			if (Waiting) return false;
		}
		return false;
	}
	bool Machine(int R)
	{
		const Kind K = Recipes[R].Machine;
		int Place = -1, Old = -1;
		for (int A = X0; A <= X1; ++A) for (int B : { Row - 1, Row + 1 })
		{
			const Tile& M = P.Tiles[At(A, B)];
			if (!M.K || (M.K == Rock && P.CanDig(At(A, B)))) { if (Place < 0 && P.Tiles[At(A, Row)].K == Chest) Place = At(A, B); }
			else if (Mach(M) && Need[Recipes[M.Set - 1].Out] < 1 && (Old < 0 || M.K == K)) Old = At(A, B);
		}
		if (Old >= 0)
		{
			if (P.Tiles[Old].K == K) P.SetRecipe(Old, R + 1);
			else
			{
				if (P.Cash + Cost[P.Tiles[Old].K] < Cost[K]) { Waiting = true; return false; }
				P.Remove(Old);
				P.Build(Old, K, Old / Wide < Row ? 1 : 3, R + 1);
			}
			Walk(Old); Spend(4);
			return true;
		}
		if (Place < 0) return false;
		if (P.Cash < Cost[K]) { Waiting = true; return false; }
		Walk(Place);
		Clear(Place);
		P.Build(Place, K, Place / Wide < Row ? 1 : 3, R + 1);
		Spend(4); ++Built;
		return true;
	}
	bool Electricity()
	{
		if (P.Demand + 3 < P.Supply) return false;
		if (P.Tiles[At(9, Pw)].K != Chest)
		{
			if (P.Cash < Cost[Chest] + Cost[Splitter] + Cost[Generator] || (!DrillsOn(Coal, Coal) && P.Store[Coal] < 10)) return false;
			Walk(At(10, Pw));
			for (int I : { At(10, Pw + 3), At(10, Pw + 2), At(10, Pw + 1), At(10, Pw), At(9, Pw), At(11, Pw) }) Clear(I);
			P.Build(At(9, Pw), Chest, 0, Coal); P.Build(At(10, Pw), Splitter, 0); P.Build(At(11, Pw), Generator, 0); Spend(8); Built += 3;
			return true;
		}
		for (int I : { At(10, Pw - 1), At(10, Pw + 1) })
			if ((!P.Tiles[I].K || P.Tiles[I].K == Rock) && P.Cash >= Cost[Generator]) { Clear(I); P.Build(I, Generator, 0); Walk(I); Spend(3); ++Built; return true; }
		return false;
	}
	bool Room()
	{
		int Chests = 0, Full = 0;
		for (int A = X0; A <= X1; ++A) { Chests += P.Tiles[At(A, Row)].K == Chest; Full += Mach(P.Tiles[At(A, Row - 1)]) && Mach(P.Tiles[At(A, Row + 1)]); }
		if (Chests > 5 || Chests > Full || P.Cash < Cost[Chest]) return false;
		if (!P.Build(At(X0 + Chests, Row), Chest, 0)) return false;
		Walk(At(X0 + Chests, Row)); Spend(2);
		return true;
	}
	// The player takes goods to the shield whenever it is worth the walk.
	bool Deliver(bool bAny = false)
	{
		int N = 0;
		bool bLast = true;
		for (int i = 0; i < 3; ++i)
		{
			const Item I = P.Asks(P.Phase)[i].What;
			if (!I) continue;
			const int Miss = P.Asks(P.Phase)[i].N - P.Given[i], Have = std::min(Miss, P.Store[I]);
			bLast &= Have >= Miss;
			N += Have;
		}
		int Place = P.BagMax() - P.Bagged();
		if (!N || (N < Place && !bLast && !bAny)) return false;
		for (int i = 0; i < 3; ++i)
		{
			const Item I = P.Asks(P.Phase)[i].What;
			for (int M = P.Asks(P.Phase)[i].N - P.Given[i]; I && Place && M > 0 && P.Store[I]; --M, --Place) { --P.Store[I]; ++P.Bag[I]; }
		}
		Walk(At(X1, Row)); Spend(2);
		Walk(At(P.Head, MidY)); Spend(.5f);
		const int Was = P.Phase;
		P.Drop(At(P.Head, MidY));
		if (P.Phase != Was) Layer(Was);
		return true;
	}
	bool Sell()
	{
		if (!Waiting) return false;
		// Surplus only, the dearest first.
		const auto Old = Need;
		Count(false, .3f);
		const auto Keep = P.Phase ? Need : std::array<float, NumItems>{};
		Need = Old;
		int Best = 0; float V = 0;
		for (int I = 1; I < NumItems; ++I)
		{
			const float N = std::min(float(P.BagMax()), float(P.Store[I]) - Keep[I]);
			if (N >= 4 && N * P.SellPrice(Item(I)) > V) { V = N * P.SellPrice(Item(I)); Best = I; }
		}
		if (!Best) return false;
		const int N = std::min({ P.BagMax() - P.Bagged(), P.Store[Best], int(P.Store[Best] - Keep[Best]) });
		P.Store[Best] -= N; P.Bag[Best] += N;
		Walk(At(X0, Row)); Spend(2); Walk(P.Find(Seller)); Spend(.5f);
		P.Drop(P.Find(Seller)); Sold += N;
		return true;
	}
	// Machines without a robot are fed by hand.
	bool Feed()
	{
		int Best = -1; float Low = .67f;
		for (int A = X0; A <= X1; ++A) for (int B : { Row - 1, Row + 1 })
		{
			const Tile& M = P.Tiles[At(A, B)];
			if (!Mach(M) || M.State == Broken || Need[Recipes[M.Set - 1].Out] < 1) continue;
			const Recipe& R = Recipes[M.Set - 1];
			if (M.A + P.Store[R.A] < R.NA || (R.B && M.B + P.Store[R.B] < R.NB)) continue;
			const bool bMore = (M.A < R.NA * 3 && P.Store[R.A]) || (R.B && M.B < R.NB * 3 && P.Store[R.B]);
			const float F = std::min(float(M.A) / (R.NA * 3), R.B ? float(M.B) / (R.NB * 3) : 1.f);
			if (F < Low && bMore) { Low = F; Best = At(A, B); }
		}
		if (Best < 0) return false;
		const Tile& M = P.Tiles[Best];
		const Recipe& R = Recipes[M.Set - 1];
		while (M.A < R.NA * 3 && P.Store[R.A]) { --P.Store[R.A]; P.Give(Best, R.A); }
		while (R.B && M.B < R.NB * 3 && P.Store[R.B]) { --P.Store[R.B]; P.Give(Best, R.B); }
		Walk(Best); Spend(R.B ? 3.2f : 1.8f); ++Hand;
		return true;
	}
	// Robots: one repairs, the others feed the busiest machines. New orders at most every half a minute.
	bool Jobs()
	{
		if (P.Bots.empty() || T - LastJobs < 30) return false;
		LastJobs = T;
		size_t N = 0;
		if (P.Phase >= 1 && P.Bots.size() > 1) { if (P.Bots[0].Does != Fix) { P.Assign(0, Fix, -1, -1, None); Spend(3); } N = 1; }
		struct Flow { int M; Item I; float V; };
		std::vector<Flow> All;
		for (int A = X0; A <= X1; ++A) for (int B : { Row - 1, Row + 1 })
		{
			const Tile& M = P.Tiles[At(A, B)];
			if (!Mach(M) || Need[Recipes[M.Set - 1].Out] < 1) continue;
			const Recipe& R = Recipes[M.Set - 1];
			const float V = Need[R.Out] * R.Time / P.Yield(R);
			All.push_back({ At(A, B), R.A, V });
			if (R.B) All.push_back({ At(A, B), R.B, V - 1 });
		}
		std::sort(All.begin(), All.end(), [](const Flow& A, const Flow& B) { return A.V > B.V; });
		if (All.size() > P.Bots.size() - N) All.resize(P.Bots.size() - N);
		auto Same = [](const Bot& B, const Flow& F) { return B.Does == Carry && B.B == F.M && B.What == F.I; };
		for (size_t B = N; B < P.Bots.size(); ++B)
		{
			const auto Mine = std::find_if(All.begin(), All.end(), [&](const Flow& F) { return Same(P.Bots[B], F); });
			if (Mine != All.end()) { All.erase(Mine); continue; }
			const auto Next = std::find_if(All.begin(), All.end(), [&](const Flow& F) { for (const Bot& O : P.Bots) if (Same(O, F)) return false; return true; });
			if (Next == All.end())
			{
				// Nobody needs this any more, so the robot must not eat the material.
				const Bot& O = P.Bots[B];
				if (O.Does == Carry && P.Tiles[O.B].Set && Need[Recipes[P.Tiles[O.B].Set - 1].Out] < 1) { P.Assign(int(B), Factory::Idle, -1, -1, None); Spend(3); }
				continue;
			}
			P.Assign(int(B), Carry, At(Next->M % Wide, Row), Next->M, Next->I);
			Spend(5);
			All.erase(Next);
		}
		return true;
	}
	bool Grow()
	{
		if (P.Bots.size() < MaxBots && P.Cash >= P.BotCost() && Built > 5) { P.BuyBot(); Spend(3); LastJobs = -99; return true; }
		for (int L = 0; L < MaxTech; ++L) for (int K : { Hands, Machines, Drills, Drones, Energy })
			if (P.Techs[K] == L && P.Cash >= TechCash[L] + 150 && P.Research(K)) { Spend(3); return true; }
		return false;
	}
	bool Mend()
	{
		for (int I = 0; I < Wide * High; ++I)
			if (P.Tiles[I].K && P.Tiles[I].State == Broken)
			{
				if (P.Bots.size() > 1 && P.Bots[0].Does == Fix) return false;
				Walk(I); Spend(1.5f); P.Repair(I); ++Fixes;
				return true;
			}
		return false;
	}
	void Rest() { Idle += .5f; Free += .5f; } // looks around
	void ByHand()
	{
		int Best = -1;
		for (int I = 0; I < Wide * High; ++I)
			if (P.Ore[I] && P.Known(I) && !P.Tiles[I].K && P.Left[I] > 0 && (Best < 0 || P.SellPrice(P.Ore[I]) > P.SellPrice(P.Ore[Best]))) Best = I;
		if (Best < 0) return;
		const float Was = Free;
		Walk(Best);
		int N = 0;
		while (P.Mine(Best)) ++N;
		Spend(N * .42f);
		Walk(P.Find(Seller)); Spend(.5f);
		P.Drop(P.Find(Seller));
		Digging += Free - Was;
	}

	void Layer(int L)
	{
		int M = 0, D = 0;
		for (const Tile& Q : P.Tiles) { M += Q.K == Furnace || Q.K == Assembler; D += Q.K == Extractor; }
		if (Log) std::printf("  layer %d  %5.1f min  (took %4.1f, nothing to do %3.0f %%)  drills %d machines %d robots %d upgrades %d cash %lld power %.0f/%.0f\n",
			L + 1, T / 60, (T - LayerT) / 60, 100 * (Idle - LayerIdle) / std::max(1.f, T - LayerT), D, M, int(P.Bots.size()), P.Techs[0] + P.Techs[1] + P.Techs[2] + P.Techs[3] + P.Techs[4] + P.Techs[5], (long long)P.Cash, P.Demand, P.Supply);
		LayerT = T; LayerIdle = Idle;
	}
	// Which card he takes: by chance, so the races show what every card is worth.
	uint32_t Taste = 1;
	bool Cards()
	{
		if (!P.Owed() || P.Out()) return false;
		Taste = Taste * 1664525u + 1013904223u;
		P.PickCard(int((Taste >> 9) % 3)); Spend(6);
		return true;
	}
	void Think()
	{
		Waiting = false;
		if (Cards()) return;
		if (P.Tiles[At(X0, Row)].K != Chest)
		{
			if (!Lines) { if (!Income()) ByHand(); return; }
			if (P.Cash < Cost[Chest] + Cost[Extractor] + 32) { ByHand(); return; }
			P.Build(At(X0, Row), Chest, 0); Spend(2);
			if (!Dig(IronOre, 0)) ByHand();
			return;
		}
		Count(true, .5f);
		if (Follow && P.Phase) { if (!Obey() && !Sell() && !Feed()) Rest(); return; }
		auto Did = [this](int W, bool bOk) { if (bOk) ++Acts[W]; return bOk; };
		if (Did(0, Mend()) || Did(1, Deliver()) || Did(2, Jobs()) || Did(3, Electricity()) || Did(4, Crates()) || Did(5, Room())) return;
		if (Did(6, Income())) return;
		if (Waiting) { if (!Feed() && !Sell()) Rest(); return; }
		// Two robots and the first upgrades come before the big machine park.
		if (P.Phase >= 1 && P.Bots.size() < size_t(P.Phase + 1) && P.Bots.size() < 5) { if (P.Cash >= P.BotCost()) { Grow(); return; } Waiting = true; }
		else if (Did(7, Invest(120))) { if (FirstLine == 0 && Built > 3) FirstLine = T; return; }
		if (!Waiting && Grow()) return;
		if (Feed() || Sell()) return;
		if (Waiting && P.Cash < 150 && Built < 5) { ByHand(); return; }
		Rest();
	}
	void Tick()
	{
		if (Free > 0) Free -= Step; else Think();
		P.Tick();
		P.News.clear();
		T += Step;
		if (int(T / 5) != int((T - Step) / 5)) ++Advised[P.Advise().What];
		if (Trace && int(T / 60) != int((T - Step) / 60)) Tell();
	}
	void Run(float Limit) { while (!P.Out() && T < Limit) Tick(); }
	// A beginner: from the second layer on he does only what the adviser says. Shows whether the advice is enough to get out.
	bool Follow = false;
	// The adviser means any machine that makes it, also a furnace behind a drill that ran dry.
	bool FeedAny(Item Out, Item With)
	{
		for (int I = 0; I < Wide * High; ++I)
		{
			if (!Mach(P.Tiles[I]) || Recipes[P.Tiles[I].Set - 1].Out != Out || P.Tiles[I].State != NoInput) continue;
			int N = 0;
			while (N < P.BagMax() && P.Store[With] && P.Give(I, With)) { --P.Store[With]; ++N; }
			if (N) { Walk(I); Spend(3); ++Hand; return true; }
		}
		return false;
	}
	bool Obey()
	{
		const Advice A = P.Advise();
		switch (A.What)
		{
		case HintFix: return Mend();
		case HintCoal:
			for (int I = 0; I < Wide * High; ++I)
				if (P.Tiles[I].K == Generator && P.Tiles[I].State == NoInput)
				{
					int N = 0;
					while (N < P.BagMax() && P.Store[Coal] && P.Give(I, Coal)) { --P.Store[Coal]; ++N; }
					if (N) { Walk(I); Spend(3); return true; }
				}
			return !DrillsOn(Coal, Coal) && Dig(Coal, 0);
		case HintPower: return Electricity();
		case HintCarry: return Deliver(true);
		case HintDrill: return Dig(A.I, 0) || (!Waiting && (Explore(A.I) || (A.I == Stone && Quarry())));
		case HintSeek: return Explore(A.I) || (A.I == Stone && Quarry());
		case HintMake: return Room() || Machine(Maker(A.I));
		case HintFeed: return Jobs() || Feed() || FeedAny(A.I, A.With);
		case HintRobot: P.BuyBot(); Spend(3); LastJobs = -99; return Jobs();
		case HintTech: return Grow();
		case HintMore: return Room() || Invest(60);
		default: return false;
		}
	}
	void Advices() const
	{
		int All = 1; for (int V : Advised) All += V;
		static const char* W[NumHints] = { "none", "fix", "coal", "power", "set", "chest", "carry", "drill", "blast", "make", "feed", "robot", "tech", "more", "turn", "seek" };
		std::printf("  ADVICE"); for (int I = 0; I < NumHints; ++I) if (Advised[I]) std::printf(" %s %d%%", W[I], 100 * Advised[I] / All); std::printf("\n");
	}
	std::array<int, NumHints> Advised{};
	bool Trace = false;
	void Tell() const
	{
		std::printf("%3.0f min  given %d %d %d  cash %lld %s store:", T / 60, P.Given[0], P.Given[1], P.Given[2], (long long)P.Cash, Waiting ? "saving" : "");
		for (int I = 1; I < NumItems; ++I) if (P.Store[I]) std::printf(" %s %d", Name[I], P.Store[I]);
		std::printf(" | bag:"); for (int I = 1; I < NumItems; ++I) if (P.Bag[I]) std::printf(" %s %d", Name[I], P.Bag[I]);
		std::printf(" | need:"); for (int I = 1; I < NumItems; ++I) if (Need[I] >= 1) std::printf(" %s %.0f", Name[I], Need[I]);
		std::printf(" | robots:"); for (const Bot& B : P.Bots) std::printf(" %d(%s>%d)", B.Does, Name[B.What], B.B);
		std::printf("\n");
	}
	std::array<int, 8> Acts{};
	void Stuck()
	{
		std::printf("  did: mend %d deliver %d jobs %d power %d crates %d room %d income %d invest %d, waiting %d\n", Acts[0], Acts[1], Acts[2], Acts[3], Acts[4], Acts[5], Acts[6], Acts[7], Waiting);
		std::printf("  STUCK in layer %d: ", P.Phase + 1);
		for (int i = 0; i < 3; ++i) if (P.Asks(P.Phase)[i].What) std::printf("%s %d/%d  ", Name[P.Asks(P.Phase)[i].What], P.Given[i], P.Asks(P.Phase)[i].N);
		std::printf("\n  missing:");
		for (int I = 1; I < NumItems; ++I) if (Need[I] >= 1) std::printf(" %s %.0f (store %d)", Name[I], Need[I], P.Store[I]);
		std::printf("\n  cash %lld power %.0f/%.0f  crystal tiles", (long long)P.Cash, P.Demand, P.Supply);
		for (int I = 0; I < Wide * High; ++I) if (P.Ore[I] == Crystal && P.Tiles[I].K != Rock) std::printf(" %d,%d:%d%s", I % Wide, I / Wide, P.Left[I], P.Tiles[I].K ? "x" : "");
		std::printf("\n");
	}
	void Map() const { for (int I = 0; I < Wide * High; ++I) std::printf("%c%s", ".=Yo^FACS#G@TR"[P.Tiles[I].K], I % Wide == Wide - 1 ? "\n" : ""); }
};

// Two halls at once. Whoever misses something buys it from the other one, when that one can do without it.
struct Race
{
	Player A, B;
	Market M;
	int Trades = 0, Pieces = 0; int64_t Paid = 0;
	std::array<int, NumItems> What{};
	Race(uint32_t Seed, float SA, float SB) : A(Seed, SA, false), B(Seed, SB, false) {}
	void Trade(int Who)
	{
		const Pair P{ { &A.P, &B.P } };
		const Plant& Me = P[Who]; const Plant& Other = P[1 - Who];
		Offer O; O.From = Who;
		for (int i = 0; i < 3; ++i)
		{
			const auto& D = Me.Asks(Me.Phase)[i];
			if (!D.What) continue;
			int Own = 0; // the seller first keeps what his own shield still wants
			for (int k = 0; k < 3; ++k) if (Other.Asks(Other.Phase)[k].What == D.What) Own = Other.Asks(Other.Phase)[k].N - Other.Given[k];
			const int N = int(std::min({ int64_t(D.N - Me.Given[i] - Me.Store[D.What]), int64_t(Other.Store[D.What] - Own), int64_t(100), (Me.Cash - 60) * 4 / (Price[D.What] * 5) }));
			if (N >= 5 && N * Price[D.What] * 5 / 4 > O.GiveCash) { O.GiveCash = N * Price[D.What] * 5 / 4; O.Want = D.What; O.WantN = N; }
		}
		if (!O.Want) return;
		const int Id = M.Post(P, O);
		if (!Id || !M.Accept(P, Id, 1 - Who)) { std::printf("trade refused\n"); return; }
		(Who ? B : A).Spend(6); (Who ? A : B).Spend(3);
		++Trades; Pieces += O.WantN; Paid += O.GiveCash; What[O.Want] += O.WantN;
	}
	void Run(float Rate)
	{
		int I = 0;
		if (Rate > 0) { A.Friend = &B; B.Friend = &A; A.Patience = B.Patience = Rate; }
		while ((!A.P.Out() || !B.P.Out()) && A.T < 2.5f * 3600 && B.T < 2.5f * 3600)
		{
			if (!A.P.Out()) A.Tick();
			if (!B.P.Out()) B.Tick();
			if (Rate > 0 && ++I % 300 == 0 && !A.P.Out() && !B.P.Out()) { Trade(0); Trade(1); }
		}
	}
};
// Share = how much of the usual amount of its scarce ore each side has.
static int Trading()
{
	struct Set { float SA, SB, Rate, Share; };
	std::vector<Set> All;
	for (float Share : { 1.f }) for (auto [SA, SB] : { std::pair{ 1.f, 1.f }, std::pair{ 1.8f, 1.8f }, std::pair{ 1.f, 1.8f } }) for (float Rate : { 0.f, 1.f, 120.f, 300.f, 600.f }) All.push_back({ SA, SB, Rate, Share });
	constexpr int Seeds = 16;
	std::vector<std::unique_ptr<Race>> Runs(All.size() * Seeds);
	std::atomic<size_t> Next = 0;
	std::vector<std::thread> Team;
	for (unsigned C = 0; C < std::max(2u, std::thread::hardware_concurrency() * 2 / 3); ++C) Team.emplace_back([&]
	{
		for (size_t J; (J = Next++) < Runs.size();)
		{
			const Set& S = All[J / Seeds];
			auto R = std::make_unique<Race>(uint32_t(J % Seeds) * 2016u + 11u, S.SA, S.SB);
			for (int I = 0; I < Wide * High; ++I) for (auto [P, O] : { std::pair{ &R->A.P, Coal }, std::pair{ &R->B.P, IronOre } })
				if (I % Wide < 15 && P->Ore[I] == O) P->Left[I] = int(P->Left[I] * S.Share);
			R->Run(S.Rate);
			Runs[J] = std::move(R);
		}
	});
	for (auto& W : Team) W.join();
	for (size_t K = 0; K < All.size(); ++K)
	{
		float TA = 0, TB = 0, Top = 0; int N = 0, Pieces = 0; int64_t Paid = 0; std::array<int, NumItems> What{};
		for (size_t J = K * Seeds; J < (K + 1) * Seeds; ++J)
		{
			Race& R = *Runs[J];
			for (Player* Q : { &R.A, &R.B }) if (!Q->P.Out()) { std::printf("%s side, seed %u", Q == &R.A ? "iron" : "coal", unsigned(J % Seeds) * 2016u + 11u); Q->Stuck(); Q->Tell(); Q->Map(); for (int I = 0; I < Wide * High; ++I) if (const Tile& M = Q->P.Tiles[I]; M.K == Extractor || M.K == Furnace || M.K == Assembler) std::printf("  %d,%d kind %d set %d state %d a %d b %d ready %d ore %s left %d\n", I % Wide, I / Wide, M.K, M.Set, M.State, M.A, M.B, M.Ready, Name[Q->P.Ore[I]], Q->P.Left[I]); }
			TA += R.A.T / 60 / Seeds; TB += R.B.T / 60 / Seeds; Top = std::max({ Top, R.A.T / 60, R.B.T / 60 }); N += R.Trades; Pieces += R.Pieces; Paid += R.Paid;
			for (int I = 1; I < NumItems; ++I) What[I] += R.What[I];
		}
		std::printf("TRADE scarce x%.2f speed %.1f/%.1f patience %.0f s: iron %.0f, coal %.0f, longest %.0f min, trades %d, pieces %d, paid %lld:", All[K].Share, All[K].SA, All[K].SB, All[K].Rate, TA, TB, Top, N / Seeds, Pieces / Seeds, (long long)Paid / Seeds);
		for (int I = 1; I < NumItems; ++I) if (What[I] >= Seeds) std::printf(" %s %d", Name[I], What[I] / Seeds);
		std::printf("\n");
	}
	return 0;
}
int main(int N, char** V)
{
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	const bool bMap = N > 1 && std::string(V[1]) == "map";
	int Bad = 0;
	if (N > 1 && std::string(V[1]) == "trade") return Trading();
	if (N > 1 && std::string(V[1]) == "one")
	{
		auto A = std::make_unique<Player>(uint32_t(std::atoi(V[2])), std::atoi(V[3]) ? 1.8f : 1.f, true); A->Taste = uint32_t(std::atoi(V[2])) * 7 + std::atoi(V[3]); A->Follow = std::atoi(V[3]) == 2;
		A->Run(3 * 3600);
		for (int Y = 0; Y < High; ++Y) { std::printf("%2d ", Y); for (int X = 0; X < Wide; ++X) { const Tile& M = A->P.Tiles[Plant::At(X, Y)]; const Item O = A->P.Ore[Plant::At(X, Y)]; std::printf("%c", M.K == Belt ? ">v<^"[M.Dir] : M.K == Rock ? (O ? "-sicok"[O] : '#') : M.K == Empty ? (O ? "-SICOK"[O] : A->P.Hidden[Plant::At(X, Y)] ? 'h' : '.') : ".=YoDFACSXG@TR"[M.K]); } std::printf("\n"); }
		for (int I = 0; I < Wide * High; ++I) if (const Tile& M = A->P.Tiles[I]; M.K == Extractor || M.K == Assembler || M.K == Furnace) std::printf("%d,%d kind %d dir %d set %d state %d a %d b %d ready %d ore %s\n", I % Wide, I / Wide, M.K, M.Dir, M.Set, M.State, M.A, M.B, M.Ready, Name[A->P.Ore[I]]);
		return 0;
	}
	if (N > 1 && std::string(V[1]) == "trace") { auto A = std::make_unique<Player>(11u, 1.f, true); A->Trace = true; A->Run(25 * 60); A->Map(); return 0; }
	// Many different mountains. "calm" players take 1.8 times as long for everything, a beginner only does what the adviser says.
	const int Seeds = N > 1 && std::isdigit(V[1][0]) ? std::atoi(V[1]) : 24;
	struct Result { float T = 0; bool bOut = false; uint32_t Perks = 0; std::array<float, Phases> Took{}; int Traits[2] = {}, Asked[Phases] = {}; };
	std::vector<Result> All(Seeds * 3);
	std::atomic<int> Next = 0;
	std::vector<std::thread> Team;
	for (unsigned C = 0; C < std::max(2u, std::thread::hardware_concurrency() * 2 / 3); ++C) Team.emplace_back([&]
	{
		for (int J; (J = Next++) < Seeds * 3;)
		{
			const int Who = J % 3;
			const uint32_t Seed = uint32_t(J / 3) * 4014u + 11u;
			auto A = std::make_unique<Player>(Seed, Who ? 1.8f : 1.f, false);
			A->Follow = Who == 2;
			A->Taste = Seed * 7 + Who;
			A->Run(3.f * 3600);
			Result& R = All[J];
			R.T = A->T / 60; R.bOut = A->P.Out(); R.Perks = A->P.Perks;
			for (int L = 0; L < Phases; ++L) { R.Took[L] = (A->P.Splits[MLayer1 + L] - (L ? A->P.Splits[MLayer1 + L - 1] : 0)) / 60; R.Asked[L] = int(&A->P.Asks(L) - &LayerSets[L][0]); }
			for (int K : { 0, 1 }) R.Traits[K] = A->P.TraitAt(K);
			if (!R.bOut) { static std::mutex One; const std::lock_guard<std::mutex> G(One); std::printf("player %d seed %u traits %d %d perks %x\n", Who, Seed, R.Traits[0], R.Traits[1], R.Perks); A->Stuck(); A->Tell(); if (bMap) A->Map(); }
		}
	});
	for (auto& W : Team) W.join();
	static const char* Trait[] = { "soft", "rich", "crystals", "gassy", "frost", "magnet", "river", "fever", "goblins", "cheap", "volcano" };
	static const char* Cards[] = { "furnace", "assembler", "drill", "gear2", "wire2", "charge2", "brace2", "steel2", "brick2", "bots", "merchant", "hands", "tough", "power", "blast", "cash", "ease", "swift" };
	float Mean[3] = {};
	for (int Who = 0; Who < 3; ++Who)
	{
		std::vector<float> T;
		for (int J = Who; J < Seeds * 3; J += 3) { Bad += !All[J].bOut; Mean[Who] += All[J].T / Seeds; T.push_back(All[J].T); }
		std::sort(T.begin(), T.end());
		std::printf("RACE %s: %.0f min (%.0f to %.0f, middle half %.0f to %.0f)  layers", Who == 2 ? "beginner" : Who ? "calm" : "quick", Mean[Who], T.front(), T.back(), T[T.size() / 4], T[T.size() * 3 / 4]);
		for (int L = 0; L < Phases; ++L) { float S = 0; for (int J = Who; J < Seeds * 3; J += 3) S += All[J].Took[L] / Seeds; std::printf(" %.1f", S); }
		std::printf("\n");
	}
	// How much a trait, a card or a version of a layer changes the time, in percent of the usual one.
	auto Tell = [&](const char* Name2, auto Is, bool bLayer = false, int L = 0)
	{
		float S = 0; int K = 0;
		float Usual[3] = {};
		if (bLayer) for (int J = 0; J < Seeds * 3; ++J) Usual[J % 3] += All[J].Took[L] / Seeds;
		for (int J = 0; J < Seeds * 3; ++J) if (Is(All[J])) { S += bLayer ? All[J].Took[L] / Usual[J % 3] : All[J].T / Mean[J % 3]; ++K; }
		if (K) std::printf("  %s %+.0f%%(%d)", Name2, 100 * (S / K - 1), K);
	};
	std::printf("TRAITS"); for (int I = 0; I < NumTraits; ++I) Tell(Trait[I], [I](const Result& R) { return R.Traits[0] == I || R.Traits[1] == I; });
	std::printf("\nCARDS"); for (int I = 0; I < NumCards; ++I) Tell(Cards[I], [I](const Result& R) { return R.Perks >> I & 1; });
	for (int L = 0; L < Phases; ++L) { std::printf("\nLAYER %d", L + 1); for (int I = 0; I < Versions; ++I) Tell("", [I, L](const Result& R) { return R.Asked[L] == I; }, true, L); }
	std::printf("\n");
	std::printf("SUMMARY stuck=%d\n", Bad);
	return Bad;
}
