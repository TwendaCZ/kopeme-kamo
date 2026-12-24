// Build and run: Tools\test_factory.ps1
#define _CRT_SECURE_NO_WARNINGS
#include "../Source/KopemeKamo/Factory.h"
#include <cmath>
#include <cstdio>
#include <memory>
#include <numeric>
using namespace Factory;

static int Bad = 0;
static void Check(bool Ok, const char* Name) { std::printf("%s %s\n", Ok ? "PASS" : "FAIL", Name); Bad += !Ok; }
static int At(int X, int Y) { return Plant::At(X, Y); }
static void Run(Plant& P, float Seconds) { for (int i = 0; i < int(Seconds / Step); ++i) P.Tick(); }
static void Line(Plant& P, int X0, int X1, int Y) { for (int X = X0; X <= X1; ++X) P.Build(At(X, Y), Belt, 0); }
static void Ore(Plant& P, int X, int Y, Item I, int N) { P.Ore[At(X, Y)] = I; P.Left[At(X, Y)] = N; }
static int Holding(const Plant& P, Item I)
{
	int N = P.Store[I];
	for (const Tile& T : P.Tiles) N += T.Load == I;
	return N;
}

// The hall of the first versions, for tests that count on its places.
static void Classic(Plant& P)
{
	P.Craft = Mason;
	auto Patch = [&](int X, int Y, Item What) { for (int D = -1; D < 4; ++D) Ore(P, X + (D == 0) - (D == 2), Y + (D == 1) - (D == 3), What, 300); };
	Patch(5, 3, Stone); Patch(4, 9, IronOre); Patch(5, 14, Coal); Patch(11, 14, CopperOre); Patch(18, 2, Crystal);
	for (int Y = 0; Y < 6; ++Y) for (int X = 15; X < 28; ++X) P.Tiles[At(X, Y)].K = Rock;
	P.Tiles[At(1, 6)].K = Seller;
	for (int Y = 8; Y < 11; ++Y) P.Tiles[At(27, Y)].K = Shield;
}

int main(int Args, char** Arg)
{
	{
		auto P = std::make_unique<Plant>(); P->Cash = 1000;
		Ore(*P, 1, 1, IronOre, 10);
		Check(!P->Build(At(5, 5), Extractor, 0), "extractor needs a deposit");
		Check(P->Build(At(1, 1), Extractor, 0), "extractor stands on ore");
		Line(*P, 2, 4, 1);
		P->Build(At(5, 1), Furnace, 0, 1);
		Line(*P, 6, 7, 1);
		P->Tiles[At(8, 1)].K = Seller;
		const int64_t Before = P->Cash;
		Run(*P, 31);
		Check(P->Cash > Before + 7 * Price[Iron] && P->Cash <= Before + 10 * Price[Iron], "ore becomes iron and is sold");
		Check(P->Tiles[At(1, 1)].State == Depleted, "empty deposit is reported");
	}
	{
		auto P = std::make_unique<Plant>(); P->Cash = 1000;
		Line(*P, 0, 5, 0);
		for (int i = 0; i < 40; ++i) { P->Accept(At(0, 0), Stone, 0); Run(*P, 1); }
		Check(Holding(*P, Stone) == 6, "a blocked belt fills up and loses nothing");
		const int64_t Cash = P->Cash;
		P->Remove(At(3, 0));
		Check(P->Store[Stone] == 1 && P->Cash == Cash + Cost[Belt], "removing returns the price and the load");
	}
	{
		auto P = std::make_unique<Plant>(); P->Cash = 1000;
		P->Build(At(5, 5), Sorter, 0, Coal);
		P->Build(At(6, 5), Chest, 0);
		P->Tiles[At(5, 6)].K = Seller;
		int Coals = 0;
		const int64_t Cash = P->Cash;
		for (int i = 0; i < 20; ++i) { Coals += P->Accept(At(5, 5), i % 2 ? Coal : Stone, 0) && i % 2; Run(*P, 1); }
		Check(Coals == 10 && P->Store[Coal] == 10 && P->Cash >= Cash + 9, "sorter splits coal from stone");
	}
	{
		auto P = std::make_unique<Plant>(); P->Cash = 1000;
		P->Build(At(5, 5), Splitter, 0);
		for (int D : { 0, 1, 3 }) P->Build(Plant::Next(At(5, 5), D), Belt, D);
		for (int i = 0; i < 3; ++i) { P->Accept(At(5, 5), Stone, 0); Run(*P, .5f); }
		int N = 0; for (int D : { 0, 1, 3 }) N += P->Tiles[Plant::Next(At(5, 5), D)].Load == Stone;
		Check(N == 3, "splitter shares between three belts");
	}
	{
		auto P = std::make_unique<Plant>(); P->Cash = 10000;
		for (int i = 0; i < 6; ++i) { Ore(*P, i, 0, Stone, 9999); P->Build(At(i, 0), Extractor, 1); P->Tiles[At(i, 1)].K = Seller; }
		Run(*P, 10);
		Check(P->Power > .45f && P->Power < .55f, "too many machines halve the speed");
		P->Build(At(10, 10), Generator, 0);
		for (int i = 0; i < 5; ++i) P->Accept(At(10, 10), Coal, 0);
		Run(*P, 5);
		Check(P->Power == 1, "a generator with coal fixes it");
		Run(*P, 60);
		Check(P->Power < 1, "without coal it stops");
	}
	{
		auto P = std::make_unique<Plant>();
		P->Tiles[0].K = Shield;
		Check(!P->Accept(0, Coal, 0), "shield refuses what the layer does not need");
		int Fed = 0; float Last = 0; bool bUp = true;
		for (int Guard = 0; !P->Out() && Guard < 9999; ++Guard)
			for (int i = 1; i < NumItems; ++i) { Fed += P->Accept(0, Item(i), 0); bUp &= P->Progress() >= Last; Last = P->Progress(); }
		int All = 0; for (int L = 0; L < Phases; ++L) for (const Need& N : P->Asks(L)) All += N.N;
		Check(P->Out() && Fed == All && bUp, "seven layers lead out and progress only grows");
	}
	{
		// The whole chain to steel braces from bare ground.
		auto P = std::make_unique<Plant>(); P->Cash = 100000;
		P->Store[Steel] = 5; P->Store[Brick] = 10;
		P->Build(At(3, 3), Chest, 0, Steel); P->Build(At(4, 3), Assembler, 0, 9);
		P->Build(At(4, 2), Chest, 1, Brick); P->Build(At(5, 3), Chest, 0);
		Run(*P, 60);
		Check(P->Store[Brace] == 5 && !P->Store[Steel] && !P->Store[Brick], "chests feed an assembler");
	}
	{
		auto P = std::make_unique<Plant>(); P->Cash = 1000;
		P->Build(0, Furnace, 0, 4);
		for (int i = 0; i < 2; ++i) P->Accept(0, Iron, 0);
		P->Accept(0, Coal, 0);
		Run(*P, 1);
		P->SetRecipe(0, 1);
		Check(P->Store[Iron] == 2 && P->Store[Coal] == 1, "changing a recipe mid-work returns the material");
	}
	{
		auto B = std::make_unique<Plant[]>(2);
		const Pair P{ { &B[0], &B[1] } };
		Market M;
		P[0].Store[Coal] = 50; P[1].Cash = 300;
		Offer O; O.From = 0; O.Give = Coal; O.GiveN = 40; O.WantCash = 400;
		const int Id = M.Post(P, O);
		Check(Id && P[0].Store[Coal] == 10, "offered goods are set aside");
		Check(!M.Accept(P, Id, 1) && !M.Accept(P, Id, 0), "no deal without money or with yourself");
		Offer C; C.GiveCash = 250; C.Want = Coal; C.WantN = 40;
		const int Id2 = M.Counter(P, Id, 1, C);
		Check(Id2 && P[0].Store[Coal] == 50 && P[1].Cash == 50, "counter-offer returns the first goods");
		Check(M.Accept(P, Id2, 0) && P[0].Cash == 250 && P[1].Store[Coal] == 40 && P[0].Store[Coal] == 10 && M.Offers.empty(), "deal moves goods and money once");
		Offer Bad1; Bad1.From = 0; Bad1.Give = Coal; Bad1.GiveN = 11; Bad1.WantCash = 1;
		Check(!M.Post(P, Bad1), "nobody can sell what they do not have");
	}
	{
		auto P = std::make_unique<Plant>();
		Ore(*P, 1, 1, IronOre, 50);
		P->Tiles[0].K = Seller;
		int Swings = 0;
		while (P->Bagged() < P->BagMax() && Swings < 999) { P->Mine(At(1, 1)); ++Swings; }
		Check(P->Bag[IronOre] == 10 && Swings == 30 && !P->Mine(At(1, 1)), "digging by hand fills the bag");
		Check(P->Drop(0) == 10 && !P->Bagged() && P->Cash >= 27 && P->Cash <= 30, "the bag is sold at the counter");
		const float First = P->SellPrice(IronOre);
		for (int i = 0; i < 100; ++i) P->Give(0, IronOre);
		const float Low = P->SellPrice(IronOre);
		Run(*P, 120);
		Check(Low < First * .8f && P->SellPrice(IronOre) > First * .95f, "a flooded market pays less and recovers");
	}
	{
		auto P = std::make_unique<Plant>(); P->Cash = 1000;
		P->Build(At(1, 1), Tunnel, 0); P->Build(At(5, 1), Tunnel, 0); P->Build(At(6, 1), Chest, 0);
		Line(*P, 3, 3, 1);
		for (int i = 0; i < 10; ++i) { P->Accept(At(1, 1), Coal, 0); Run(*P, 1); }
		Run(*P, 2);
		Check(P->Store[Coal] == 10 && !P->Tiles[At(3, 1)].Load, "a tunnel passes under another belt");
	}
	{
		auto P = std::make_unique<Plant>(); P->Cash = 5000;
		Ore(*P, 3, 3, Stone, 30);
		P->Build(At(8, 3), Chest, 0);
		Check(P->BuyBot() && P->Assign(0, Dig, At(3, 3), At(8, 3), None), "a robot can be hired to dig");
		Run(*P, 60);
		Check(P->Store[Stone] >= 12 && P->Store[Stone] + P->Bots[0].N + P->Left[At(3, 3)] == 30, "the digger brings stone and loses none");
		P->Build(At(12, 3), Furnace, 0, 3);
		P->BuyBot();
		P->Assign(1, Carry, At(8, 3), At(12, 3), Stone);
		Run(*P, 40);
		Check(P->Made[Brick] > 0, "the carrier feeds a furnace");
		P->Tiles[At(12, 3)].State = Broken;
		P->Assign(1, Fix, -1, -1, None);
		Run(*P, 20);
		Check(P->Tiles[At(12, 3)].State != Broken, "the mechanic repairs by itself");
	}
	{
		auto P = std::make_unique<Plant>(); P->Cash = 99999; P->Phase = 1;
		Ore(*P, 0, 0, Stone, 9999); P->Build(0, Extractor, 0); P->Tiles[1].K = Seller;
		Run(*P, 900);
		Check(P->Tiles[0].State == Broken && P->Repair(0), "machines wear out after the first layer");
		bool bOrder = false; for (uint8_t N : P->News) bOrder |= N == OrderNew;
		Check(bOrder, "orders come");
		Check(P->Research(Belts) && !P->Research(Belts), "second research level needs goods");
		Check(P->Choose(Merchant) && !P->Choose(Smelter), "the path is chosen once");
		P->Tiles[At(20, 5)].K = Rock; P->Tiles[At(21, 5)].K = Rock;
		Check(!P->Blast(At(20, 5)), "no blast without a charge");
		P->Store[Charge] = 1;
		Check(P->Blast(At(20, 5)) && P->Tiles[At(21, 5)].K == Empty, "a charge opens the rock");
		P->BuyBot(); P->Assign(0, Dig, At(1, 0), -1, None);
		const auto Bytes = P->Save();
		auto Q = std::make_unique<Plant>();
		Check(Q->Load(Bytes.data(), Bytes.size()) && Q->Save() == Bytes, "saving and loading gives the same hall");
		Check(!Q->Load(Bytes.data(), Bytes.size() - 3) && Q->Save() == Bytes, "a damaged save changes nothing");
	}
	{
		auto B = std::make_unique<Plant[]>(2);
		const Pair P{ { &B[0], &B[1] } };
		Market M;
		P[0].Store[Coal] = 50; P[1].Cash = 100;
		Offer O; O.From = 0; O.Give = Coal; O.GiveN = 20; O.WantCash = 40; O.Minutes = 6;
		const int Id = M.Post(P, O);
		Check(Id && P[0].Store[Coal] == 50 && M.Accept(P, Id, 1), "a contract takes nothing in advance");
		for (int i = 0; i < 1210; ++i) M.Tick(P);
		Check(P[1].Store[Coal] == 40 && P[0].Cash == 80 && P[0].Store[Coal] == 10, "a contract delivers every minute");
		for (int i = 0; i < 1820; ++i) M.Tick(P);
		Check(M.Deals.empty() && P[0].Cash + P[1].Cash == 100, "three misses end it and no money appears");
		P[0].Phase = P[1].Phase = 1; M.HelpIn = 0; M.Tick(P);
		const Item What = M.Help.What; const int N = M.Help.N;
		P[0].Store[What] = N / 2; P[1].Store[What] = N;
		const int64_t A = P[0].Cash, C = P[1].Cash;
		M.Donate(P, 0);
		const auto Bytes = M.Save();
		Market K;
		Check(K.Load(Bytes.data(), Bytes.size()) && K.Save() == Bytes, "the market survives saving");
		M.Donate(P, 1);
		Check(What && !M.Help.What && P[0].Cash > A && P[0].Cash - A == P[1].Cash - C, "a rock fall is cleared together and paid by share");
	}
	{
		auto P = std::make_unique<Plant>(); P->Cash = 5000;
		for (int i = 0; i < 3; ++i) P->Build(At(i, 0), Chest, 0);
		Check(P->SetRecipe(0, Coal) && P->SetRecipe(1, Iron) && !P->SetRecipe(2, Steel) && P->SetRecipe(1, Steel), "only two chests hand goods out");
		Ore(*P, 5, 5, Stone, 100);
		P->Build(At(5, 5), Extractor, 0);
		P->SetRecipe(At(5, 5), 1); Run(*P, 10);
		const int Still = P->Left[At(5, 5)];
		P->SetRecipe(At(5, 5), 0); Run(*P, 10);
		Check(Still == 100 && P->Left[At(5, 5)] < 100, "a drill can be switched off and on");
		P->BuyBot(); P->BuyBot();
		P->Assign(0, Make, -1, -1, None);
		P->Cash = 3;
		Check(P->AddPlan(At(8, 8), Belt, 1) && P->AddPlan(At(9, 8), Furnace, 0) && !P->AddPlan(At(5, 5), Belt, 0), "plans need no money, only free space");
		const auto Bytes = P->Save();
		Plant Q; Check(Q.Load(Bytes.data(), Bytes.size()) && Q.Plans.size() == 2, "plans are saved");
		Run(*P, 20);
		const bool bWaits = P->Tiles[At(8, 8)].K == Empty;
		P->Cash = 100; Run(*P, 30);
		Check(bWaits && P->Tiles[At(8, 8)].K == Belt && P->Tiles[At(8, 8)].Dir == 1 && P->Tiles[At(9, 8)].K == Furnace && P->Plans.empty() && P->Cash == 16, "the builder builds them once there is money");
		P->AddPlan(At(12, 12), Chest, 0);
		Check(P->Remove(At(12, 12)) && P->Plans.empty() && P->Cash == 16, "a plan can be taken back for free");
		Check(P->Capacity(P->Bots[1]) == 6 && P->Assign(1, Haul, 0, At(2, 0), None) && P->Capacity(P->Bots[1]) == 18, "a cart carries three times more");
	}
	{
		// How fast an ordinary start is: dig, sell, first drill with a belt, then a furnace, then feed the shield by hand and by belt.
		auto P = std::make_unique<Plant>();
		for (int i = 0; i < 4; ++i) { Ore(*P, 4 + i, 9, IronOre, 320); Ore(*P, 4 + i, 3, Stone, 400); }
		P->Tiles[At(1, 6)].K = Seller; P->Tiles[At(27, 9)].K = Shield;
		float T = 0;
		auto Pass = [&](float S) { Run(*P, S); T += S; };
		auto Trip = [&](int Tile_) { while (P->Mine(Tile_)) Pass(.42f); Pass(6); P->Drop(At(1, 6)); Pass(4); };
		while (P->Cash < Cost[Extractor] + 6 * Cost[Belt]) Trip(At(5, 9));
		const float First = T;
		P->Build(At(4, 9), Extractor, 3);
		for (int Y = 8; Y > 6; --Y) P->Build(At(4, Y), Belt, 3);
		for (int X = 4; X > 1; --X) P->Build(At(X, 6), Belt, 2);
		Pass(25);
		while (P->Cash < Cost[Furnace]) Trip(At(5, 9));
		P->Remove(At(3, 6)); P->Build(At(3, 6), Furnace, 2, 1);
		Pass(20);
		const float Second = T;
		while (P->Cash < 2 * Cost[Extractor] + 60 * Cost[Belt] + Cost[Furnace]) Trip(At(5, 9));
		std::printf("TIME first drill %.0f s, furnace %.0f s, money for two lines to the shield %.0f s\n", First, Second, T);
		Check(First > 90 && First < 240 && T < 720, "the start by hand takes a few minutes, not longer");
	}
	{
		auto P = std::make_unique<Plant>(); P->Cash = 100;
		P->Tiles[At(3, 0)].K = Shield;
		Line(*P, 0, 2, 0);
		P->Given[0] = P->Asks(0)[0].N; // enough stone already
		P->Accept(At(0, 0), Stone, 0); Run(*P, 1); P->Accept(At(0, 0), Iron, 0); Run(*P, 3);
		P->Bag[Stone] = 2;
		Check(P->Given[1] == 1 && P->Store[Stone] == 1 && !P->Drop(At(3, 0)) && P->Bag[Stone] == 2, "a shared belt to the shield never jams");
	}
	{
		auto P = std::make_unique<Plant>(); P->Cash = 100;
		Line(*P, 0, 2, 0); P->Build(At(3, 0), Chest, 0);
		P->Store[Stone] = StoreMax;
		const int64_t Cash = P->Cash;
		for (int i = 0; i < 20; ++i) { P->Accept(At(0, 0), i % 2 ? Stone : Iron, 0); Run(*P, 1); }
		Run(*P, 3);
		Check(P->Store[Iron] == 10 && P->Store[Stone] == StoreMax && P->Cash == Cash + 3, "a full store sells the rest cheaply and the belt goes on");
	}
	{
		// Three full lines meet on one belt.
		auto P = std::make_unique<Plant>(); P->Cash = 1000;
		Line(*P, 0, 7, 5); P->Build(At(8, 5), Chest, 0);
		for (int Y = 1; Y < 5; ++Y) P->Build(At(4, Y), Belt, 1);
		for (int Y = 9; Y > 5; --Y) P->Build(At(4, Y), Belt, 3);
		for (int i = 0; i < 1200; ++i) { P->Accept(At(0, 5), Stone, 0); P->Accept(At(4, 1), Iron, 1); P->Accept(At(4, 9), Coal, 3); P->Tick(); }
		const int A = P->Store[Stone], B = P->Store[Iron], C = P->Store[Coal];
		auto Q = std::make_unique<Plant>(); Q->Cash = 1000;
		Line(*Q, 0, 7, 5); Q->Build(At(8, 5), Chest, 0);
		for (int i = 0; i < 1200; ++i) { Q->Accept(At(0, 5), Stone, 0); Q->Tick(); }
		std::printf("MERGE %d %d %d, one full line %d\n", A, B, C, Q->Store[Stone]);
		Check(A + B + C > .9f * Q->Store[Stone] && std::min({ A, B, C }) > .8f * std::max({ A, B, C }), "lines that meet take turns");
	}
	{
		// A drill next to a full belt gets its turn too.
		auto P = std::make_unique<Plant>(); P->Cash = 1000;
		Line(*P, 0, 7, 5); P->Build(At(8, 5), Chest, 0);
		Ore(*P, 4, 4, Coal, 500); P->Build(At(4, 4), Extractor, 1);
		for (int i = 0; i < 1200; ++i) { P->Accept(At(0, 5), Stone, 0); P->Tick(); }
		Check(P->Store[Coal] > 50, "a drill beside a full belt is not blocked");
	}
	{
		// A robot and a machine beside a chest stop when there is enough, and go on when some is taken.
		auto P = std::make_unique<Plant>(); P->Cash = 5000;
		P->Build(At(5, 5), Chest, 0); P->Build(At(5, 6), Assembler, 3, 6);
		P->Store[Iron] = 900; P->BuyBot(); P->Assign(0, Carry, At(5, 5), At(5, 6), Iron);
		Check(P->SetLimit(Gear, 50) && !P->SetLimit(Gear, 51) && !P->SetLimit(None, 50), "only the offered limits");
		Run(*P, 400);
		const int Left = P->Store[Iron];
		const bool bStops = P->Store[Gear] >= 50 && P->Store[Gear] < 54 && Left > 780 && P->Tiles[At(5, 6)].State == Plenty;
		std::printf("LIMIT gear %d iron %d state %d robot holds %d\n", P->Store[Gear], Left, P->Tiles[At(5, 6)].State, P->Bots[0].N);
		P->Store[Gear] = 10; Run(*P, 30);
		Check(bStops && P->Store[Gear] > 15 && P->Store[Iron] < Left, "enough stock stops the work, taking some starts it again");
		P->SetLimit(Gear, 0); Run(*P, 200);
		Check(P->Store[Gear] > 60, "without a limit it goes on");
		const auto Bytes = P->Save();
		Plant Q; Check(Q.Load(Bytes.data(), Bytes.size()) && Q.Limit[Gear] == 0 && Q.Limit[Iron] == 200, "limits are saved");
	}
	{
		auto A = std::make_unique<Plant>(), B = std::make_unique<Plant>(); const Pair P{ { A.get(), B.get() } };
		const auto N = A->Needs(1, false);
		Check(N[Stone] == 60 && N[Iron] == 40 && N[IronOre] == 40 && !N[Coal], "needs go down to the raw material");
		A->Cash = 900; B->Store[Iron] = 100;
		Check(B->Spare(Iron) == 0 && Market::Tips(P, 0).empty(), "nobody is advised to sell what he will need");
		B->Store[Iron] = 200; // 40 now and 100 for the gears of the next layer
		const auto T = Market::Tips(P, 0), S = Market::Tips(P, 1);
		Check(B->Spare(Iron) == 60 && T.size() == 1 && T[0].Want == Iron && T[0].WantN == 30 && T[0].GiveCash == 300, "a tip to buy, at most a third of the money");
		Check(S.size() == 1 && S[0].Give == Iron && S[0].GiveN == 30 && S[0].WantCash == 300, "the other side gets the same tip to sell");
		Market M; const int Id = M.Post(P, T[0]);
		Check(Id && M.Accept(P, Id, 1) && A->Store[Iron] == 30 && B->Cash == 300, "the tip is a valid offer");
	}
	{
		// The same iron gives a mechanic twice as many gears; every later layer wants both crafts.
		int Got[2];
		for (int C = 0; C < 2; ++C)
		{
			auto P = std::make_unique<Plant>(); P->Cash = 1000; if (C) P->Perks = 1u << CGear;
			P->Build(At(5, 6), Assembler, 0, 6);
			P->Build(At(6, 6), Chest, 0); P->Limit[Gear] = 0;
			for (int i = 0; i < 20; ++i) for (int k = 0; k < 40; ++k) { P->Give(At(5, 6), Iron); P->Tick(); }
			Got[C] = P->Store[Gear];
			const auto Bytes = P->Save(); Plant Q; Check(Q.Load(Bytes.data(), Bytes.size()) && Q.Perks == P->Perks, "the cards are saved");
		}
		std::printf("CRAFT gears %d and %d\n", Got[0], Got[1]);
		Check(Got[0] > 20 && std::abs(Got[1] - 2 * Got[0]) <= 4, "a card doubles the goods");
	}
	{
		// The adviser goes through the chain from the ground up.
		auto P = std::make_unique<Plant>(); Classic(*P); P->Cash = 20000; P->Phase = 1; // bricks and gears
		auto Is = [&](Hint W, Item I = None, Item With = None) { const Advice A = P->Advise(); if (A.What != W || A.I != I || A.With != With) std::printf("ADVICE %d %d %d\n", A.What, A.I, A.With); return A.What == W && A.I == I && A.With == With; };
		bool bOk = Is(HintChest);
		P->Build(At(8, 8), Chest, 0);
		bOk &= Is(HintDrill, Stone);
		P->Build(At(5, 3), Extractor, 0);
		bOk &= Is(HintMake, Brick);
		P->Build(At(8, 9), Furnace, 3);
		bOk &= Is(HintSet);
		P->SetRecipe(At(8, 9), 3);
		P->Store[Stone] = 10; P->Tiles[At(8, 9)].State = NoInput;
		bOk &= Is(HintFeed, Brick, Stone);
		P->Tiles[At(8, 9)].State = Working;
		bOk &= Is(HintDrill, IronOre);
		P->Store[Brick] = 25;
		bOk &= Is(HintCarry, Brick);
		P->Tiles[At(5, 3)].State = Broken;
		bOk &= Is(HintFix);
		Check(bOk, "the adviser names the first broken link");
		P->Tiles[At(5, 3)].State = Working; P->Store = {}; P->Phase = 5; P->Given = { 0, 80, 80 }; // only drill bits
		for (int R : { 1, 4 }) P->Build(At(9 + R, 8), Furnace, 0, R);
		P->Build(At(4, 9), Extractor, 0); P->Build(At(5, 14), Extractor, 0); 
		bOk = Is(HintSeek, Crystal);
		P->Power = .5f; bOk &= Is(HintPower);
		// Copper that all goes to the seller does not count.
		P->Power = 1; P->Phase = 3; P->Given = { 0, 70, 0 }; P->Store = {}; P->Store[Gear] = 50;
		P->Remove(At(10, 8));
		P->Build(At(11, 14), Extractor, 2); P->Build(At(10, 14), Furnace, 3, 2);
		for (int Y = 13; Y > 6; --Y) P->Build(At(10, Y), Belt, 3);
		for (int X = 10; X > 1; --X) P->Build(At(X, 6), Belt, 2);
		bOk &= Is(HintDrill, CopperOre);
		P->Remove(At(6, 6)); bOk &= !Is(HintDrill, CopperOre);
		Check(bOk, "crystals in the rock have to be found");
	}
	{
		// The mountain: tiny start, the same for both, everything needed is close, nothing lies in the way of the shield.
		bool bSame = true, bSmall = true, bNear = true, bFree = true, bSites = true;
		for (uint32_t S = 1; S < 400; S += 2)
		{
			auto A = std::make_unique<Plant>(), B = std::make_unique<Plant>();
			A->Layout(S * 7919); B->Layout(S * 7919);
			bSame &= A->Ore == B->Ore && A->Left == B->Left && A->Spots.size() == B->Spots.size();
			int Room = 0, Seen[NumItems] = {}, Kinds[NumSites] = {};
			for (int I = 0; I < Wide * High; ++I)
			{
				Room += A->Known(I);
				const int X = I % Wide, Y = I / Wide;
				if (std::hypot(X - 8, Y - MidY) < 21) ++Seen[A->Ore[I]];
				if (X > A->Head && std::abs(Y - MidY) < 2) bFree &= A->Tiles[I].K == Rock && !A->Ore[I];
			}
			for (const Spot& Q : A->Spots) { ++Kinds[Q.What]; bSites &= !Q.State; }
			bSmall &= Room > 40 && Room < 62;
			for (int I = Stone; I <= Crystal; ++I) bNear &= Seen[I] >= 5;
			bSites &= Kinds[Cache] >= 3 && Kinds[Goblin] >= 1 && Kinds[Gate] == 1 && Kinds[Cavern] == 1;
		}
		Check(bSame, "both players race in the same mountain");
		Check(bSmall && bNear, "a tiny cave to start in and all ores within reach");
		Check(bFree && bSites, "the way of the shield is free and the places are hidden");
	}
	{
		auto P = std::make_unique<Plant>(); P->Layout(77);
		const int Wall = P->At(3, MidY);
		int N = 0; while (P->Tiles[Wall].K == Rock && N < 99) { P->Mine(Wall); ++N; }
		Check(N == P->RockHits(Wall) && P->Store[Stone] == 1 && P->Known(Wall), "rock is dug by hand");
		int Hardest = -1; for (int I = 0; I < Wide * High; ++I) if (P->Hard(I) == 3) Hardest = I;
		Check(!P->Mine(Hardest), "granite needs a better tool");
		P->Techs[Hands] = 2; Check(P->Mine(Hardest), "and with it it goes");
		// A robot digs to a marked block far away.
		P->Cash = 9000; P->BuyBot(); P->Assign(0, Bore, -1, -1, None);
		const int To = P->At(9, 36);
		Check(P->MarkBlock(To) && P->Marks.size() > 16, "a block is marked together with the way to it");
		Run(*P, 900);
		Check(P->Marks.empty() && P->Known(To), "the digger robot reaches it");
		const auto Bytes = P->Save(); Plant Q;
		Check(Q.Load(Bytes.data(), Bytes.size()) && Q.Save() == Bytes && Q.Hidden == P->Hidden, "the mountain is saved");
		std::printf("SAVE %zu bytes\n", Bytes.size());
		// Probes point to a hidden place, digging there finds it.
		const int Was = int(P->Cash);
		Check(P->Seek(P->Home) && P->Cash == Was - 60 && P->Probes.size() == 1, "a probe flies");
		const Probe F = P->Probes[0]; const Spot S = P->Spots[F.To];
		Check(std::abs(std::atan2(float(S.I / Wide - MidY), float(S.I % Wide - 8)) - F.Yaw) < .08f, "and shows the direction");
		for (Spot& X : P->Spots) { P->Marks.clear(); P->Marks.reserve(300); for (int G = 0; G < 3 && !X.State; ++G) { P->MarkBlock(X.I); while (!P->Marks.empty()) { const int J = P->Marks.back(); P->Store[Charge] = 1; if (!P->Blast(J)) P->Mark(J); } } }
		bool bAll = true; for (const Spot& X : P->Spots) bAll &= X.State != 0;
		Check(bAll && P->Probes.empty(), "all hidden places can be dug out");
		int Box = -1, Gob = -1, Old = -1; for (const Spot& X : P->Spots) (X.What == Cache ? Box : X.What == Goblin ? Gob : X.What == Gate ? Old : Box) = X.What < Cavern ? X.I : Box;
		Check(P->Touch(Box) && !P->Touch(Box) && P->PrizeN > 0, "a crate is opened once");
		P->Store[Iron] = 10; P->Bag[Iron] = 5;
		Check(P->Touch(Gob) && !P->Touch(Gob) && P->Store[Iron] + P->Bag[Iron] == 5, "the goblin barters for iron");
		for (const Need& D : GateNeed) P->Store[D.What] = D.N;
		Check(!P->Touch(Old), "the gate waits for the first layer");
		P->Phase = 1;
		const int Head = P->Head;
		Check(P->Touch(Old) && P->Phase == 2 && P->Head == Head + 6 && P->Splits[MGate] > 0 && !P->Touch(Old), "the gate skips one layer, once");
	}
	{
		// The same mountain is the same race: layers, traits, cards, orders. Different ones differ.
		auto A = std::make_unique<Plant>(), B = std::make_unique<Plant>();
		bool bSame = true, bDeck = true; int Traits = 0, Differ[Phases] = {}; uint32_t Pairs[NumTraits] = {};
		for (uint32_t S = 1; S < 400; S += 2)
		{
			A->Layout(S * 7919); B->Layout(S * 7919);
			bSame &= A->Save() == B->Save();
			uint32_t All = 0;
			for (int N = 0; N < Draws; ++N) for (int K = 0; K < 3; ++K) { All |= 1u << A->CardAt(N, K); bSame &= A->CardAt(N, K) == B->CardAt(N, K); }
			bDeck &= All == (1u << NumCards) - 1;
			Traits |= 1 << A->TraitAt(0) | 1 << A->TraitAt(1); ++Pairs[A->TraitAt(0)];
			bDeck &= A->TraitAt(0) != A->TraitAt(1);
			for (int L = 0; L < Phases; ++L) Differ[L] |= 1 << (&A->Asks(L) - &LayerSets[L][0]);
		}
		bool bAll = Traits == (1 << NumTraits) - 1; for (int V : Differ) bAll &= V == (1 << Versions) - 1;
		Check(bSame, "both players have the same start, cards and layers");
		Check(bDeck, "every card is offered once");
		Check(bAll, "mountains differ in all traits and layers");
	}
	{
		auto P = std::make_unique<Plant>(); P->Layout(31);
		Check(!P->Owed() && !P->PickCard(0), "no card before the first layer");
		P->Phase = 2; const Perk C = P->CardAt(0, 1), D = P->CardAt(1, 2);
		Check(P->PickCard(1) && P->Got(C) && P->PickCard(2) && P->Got(D) && !P->PickCard(0), "one card for each layer");
		// Two players who do different things still get the same orders.
		auto A = std::make_unique<Plant>(), B = std::make_unique<Plant>(); A->Layout(31); B->Layout(31);
		A->Phase = B->Phase = 1; A->MarkBlock(A->At(9, 34)); A->BuyBot();
		std::vector<int> Got[2]; int N = 0;
		for (Plant* Q : { A.get(), B.get() }) { for (int I = 0; I < 12000; ++I) { const Item Was = Q->Want.What; Q->Tick(); if (Q->Want.What && !Was) Got[N].push_back(Q->Want.What * 1000 + Q->Want.N); } ++N; }
		Check(Got[0].size() > 2 && Got[0] == Got[1], "both players get the same orders");
		for (int K = 0; K < NumCards; ++K)
		{
			auto Q = std::make_unique<Plant>(); Q->Layout(31); Q->Cash = 100;
			int L = 0, J = 0; for (int I = 0; I < NumCards; ++I) if (Q->CardAt(I / 3, I % 3) == K) { L = I / 3; J = I % 3; }
			Q->Phase = L + 1; Q->Picks = uint8_t(L);
			const auto Bots = Q->Bots.size(); const auto Cash = Q->Cash; const auto Given = Q->Given; const int Bag = Q->BagMax();
			const bool bOk = Q->PickCard(J);
			Check(bOk && (K != CBots || (Q->Bots.size() == Bots + 2 && Q->Cash == Cash)) && (K != CCash || Q->Cash > Cash) && (K != CEase || Q->Given[0] > Given[0]) && (K != CHands || Q->BagMax() > Bag), "the card works");
			const auto Bytes = Q->Save(); Plant R; Check(R.Load(Bytes.data(), Bytes.size()) && R.Save() == Bytes, "and is saved");
		}
	}
	{
		// The shield walks to the far end and leaves a passage.
		auto P = std::make_unique<Plant>(); P->Layout(5);
		P->BuyBot(); P->Bots.push_back(Bot()); P->Assign(0, Carry, P->Home, P->At(P->Head, MidY), Stone);
		while (!P->Out()) for (int i = 1; i < NumItems; ++i) P->Accept(P->At(P->Head, MidY), Item(i), 0);
		bool bWay = true; for (int X = 14; X < P->Head; ++X) bWay &= P->Known(P->At(X, MidY));
		auto Z = std::make_unique<Plant>(); Z->Layout(5); Z->Cash = 9999; bool bStop = true;
		while (Z->Phase < Phases - 1)
		{
			const int Next = Z->Head + 6; bStop &= Z->ShieldSpot(Z->At(Next, MidY)) && !Z->ShieldSpot(Z->At(Next - 1, MidY));
			const int Was = Z->Phase; while (Z->Phase == Was) for (int i = 1; i < NumItems; ++i) Z->Accept(Z->At(Z->Head, MidY), Item(i), 0);
			bStop &= Z->Head == Next;
		}
		Check(bStop, "it is known where the shield stops next");
		Check(bWay && P->Head == 56 && P->Bots[0].B == P->At(P->Head, MidY), "the shield moves on after every layer, robots follow it");
		int N = 0; for (const Tile& T : P->Tiles) N += T.K == Shield; Check(N == 3, "there is one shield only");
	}
	if (Args > 1)
	{
		std::vector<uint8_t> B(4096); FILE* F = std::fopen(Arg[1], "rb"); B.resize(F ? std::fread(B.data(), 1, B.size(), F) : 0); if (F) std::fclose(F);
		Plant P;
		const bool bOk = P.Load(B.data(), B.size());
		auto O = [](int X, int Y) { return Plant::At(X + 2, Y + MidY - 9); };
		Check(bOk && P.Cash == 4429 && P.Store[Steel] == 77 && P.Phase == 2 && P.Tiles[O(4, 8)].K == Extractor && P.Tiles[O(4, 6)].Set == 1 && P.Tiles[O(1, 6)].K == Seller && P.Tiles[O(9, 9)].Set == Coal, "a factory of the old size loads");
		Check(bOk && P.Bots.size() == 2 && P.Bots[0].A == O(5, 14) && P.Bots[1].B == P.At(P.Head, MidY) && P.Tiles[P.At(P.Head, MidY)].K == Shield && P.Plans.size() == 1 && P.Plans[0].I == O(12, 9) && P.Known(P.Home) && !P.Spots.empty(), "with its robots and plans, and a mountain around it");
		const auto Again = P.Save(); Plant Q; Check(Q.Load(Again.data(), Again.size()) && Q.Save() == Again, "and can be saved in the new way");
		// Even older ones: without crafts, and without limits.
		std::vector<uint8_t> Mid = B; Mid[0] = 2; Mid.erase(Mid.begin() + 1);
		std::vector<uint8_t> First = B; First[0] = 1; First.erase(First.begin() + 1, First.begin() + 2 + 2 * NumItems);
		Plant V; Check(V.Load(Mid.data(), Mid.size()) && V.Craft == NoCraft && !V.Lay && !V.Owed() && V.Store == P.Store, "saves without crafts still load");
		Plant R; Check(R.Load(First.data(), First.size()) && R.Limit[Gear] == 200 && R.Store == P.Store, "older saves still load");
		Run(P, 60); Check(P.Made[Iron] > 5, "and it works on");
	}
	bool bSense = true;
	for (const Recipe& R : Recipes) bSense &= Price[R.Out] * R.N > Price[R.A] * R.NA + Price[R.B] * R.NB;
	Check(bSense, "every recipe adds value");
	std::printf("SUMMARY fail=%d\n", Bad);
	return Bad;
}
