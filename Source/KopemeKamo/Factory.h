// Factory rules without any engine code, so they can be tested in seconds (Tools/test_factory.cpp).
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>

namespace Factory
{
constexpr int Wide = 64, High = 48, Phases = 7;
constexpr int MidY = High / 2;            // the row the cutting shield keeps
constexpr int OldWide = 28, OldHigh = 18; // halls of saves up to version 3
constexpr float Step = .1f;

enum Item : uint8_t
{
	None, Stone, IronOre, Coal, CopperOre, Crystal,      // from the ground
	Iron, Copper, Steel, Brick,                          // furnace
	Wire, Gear, Circuit, Motor, Brace, DrillBit, Charge, // assembler
	NumItems
};
enum Kind : uint8_t { Empty, Belt, Splitter, Sorter, Extractor, Furnace, Assembler, Chest, Seller, Shield, Generator, Rock, Tunnel, Relic, NumKinds }; // Relic = something old found in the mountain
enum Why : uint8_t { Working, NoInput, OutputFull, NoPower, NoRecipe, Depleted, Broken, Off, Plenty, NumWhys }; // Plenty = the store has enough of it
enum Tech : uint8_t { Hands, Belts, Drills, Machines, Energy, Drones, NumTechs };
enum Path : uint8_t { NoPath, Smelter, Engineer, Merchant };
enum Job : uint8_t { Idle, Dig, Carry, Fix, Haul, Make, Bore, NumJobs }; // Haul = cart: slow, but carries three times as much; Make = builder; Bore = digs marked rock
enum Note : uint8_t { Broke, Fixed, VeinRich, OrderNew, OrderDone, OrderLost, LayerDone, CaveEmpty, CaveOre, CaveCash, FoundCache, FoundGoblin, FoundGate, FoundCavern, GasOut, CacheOpen, Barter, GateOpen };
// Places hidden in the rock. Both players race in the same mountain, so both have them at the same spots.
enum Site : uint8_t { Cache, Goblin, Gate, Cavern, Gas, NumSites };
struct Spot { uint8_t What = Cache; int I = 0; uint8_t State = 0; };  // 0 hidden, 1 found, 2 used up
struct Probe { int I = 0; uint8_t To = 0; float Yaw = 0; };           // flew from I towards the spot number To
// Moments that are timed, like the splits of a speedrun.
enum Moment : uint8_t { MDrill, MFurnace, MSteel, MCrystal, MSite, MGate, MLayer1, NumMoments = MLayer1 + Phases };

inline bool IsLine(Kind K) { return (K >= Belt && K <= Sorter) || K == Tunnel; }

struct Recipe { Kind Machine; Item A; int NA; Item B; int NB; Item Out; int N; float Time; };
constexpr Recipe Recipes[] =
{
	{ Furnace, IronOre, 1, None, 0, Iron, 1, 2 },
	{ Furnace, CopperOre, 1, None, 0, Copper, 1, 2 },
	{ Furnace, Stone, 2, None, 0, Brick, 1, 2 },
	{ Furnace, Iron, 2, Coal, 1, Steel, 1, 4 },
	{ Assembler, Copper, 1, None, 0, Wire, 2, 1 },
	{ Assembler, Iron, 2, None, 0, Gear, 1, 2 },
	{ Assembler, Wire, 3, Crystal, 1, Circuit, 1, 4 },
	{ Assembler, Gear, 2, Wire, 2, Motor, 1, 5 },
	{ Assembler, Steel, 1, Brick, 2, Brace, 1, 3 },
	{ Assembler, Steel, 2, Crystal, 1, DrillBit, 1, 5 },
	{ Assembler, Coal, 2, Stone, 1, Charge, 1, 3 },
};
constexpr int NumRecipes = int(sizeof(Recipes) / sizeof(Recipes[0]));

constexpr int64_t Price[NumItems] = { 0, 1, 3, 3, 3, 12, 8, 8, 28, 5, 5, 20, 40, 62, 50, 90, 10 };
constexpr int64_t Cost[NumKinds] = { 0, 4, 20, 30, 90, 80, 160, 40, 0, 0, 120, 0, 15, 0 };
constexpr float Watts[NumKinds] = { 0, 0, 0, 0, 2, 2, 3, 0, 0, 0, 0, 0, 0, 0 };
constexpr float FreePower = 6, PlantPower = 14, CoalBurn = 8; // seconds per piece of coal

// Research: money, and from the second level also goods, so a stocked chest or a trade is needed.
constexpr int MaxTech = 5, MaxBots = 12, MaxPlans = 80, MaxMarks = 240, MaxProbes = 12, GraniteTool = 2;
constexpr int StoreMax = 999;
constexpr int Limits[] = { 0, 50, 100, 200, 500 }; // 0 = no limit
constexpr int MaxOutlets = 2; // chests share their stock; with more outlets nobody would need belts
constexpr int64_t TechCash[MaxTech] = { 150, 500, 1500, 4000, 9000 };
struct Need { Item What; int N; };
constexpr Need TechGoods[MaxTech] = { { None, 0 }, { Gear, 10 }, { Wire, 40 }, { Motor, 10 }, { Circuit, 20 } };

// The old gate lets its finder skip one layer, once.
constexpr Need GateNeed[3] = { { Crystal, 24 }, { Charge, 15 }, { Gear, 20 } };
constexpr Need GoblinWants = { Iron, 10 };

// Every layer asks for something else, so the factory never stays finished.
// Every layer has a few versions. The mountain decides which ones a race gets, the same for both players.
constexpr int Versions = 4;
constexpr Need LayerSets[Phases][Versions][3] =
{
	{ { { Stone, 60 }, { Iron, 40 } }, { { Stone, 80 }, { Iron, 30 } }, { { Iron, 55 }, { Stone, 40 } }, { { Iron, 35 }, { Copper, 25 } } },
	{ { { Brick, 70 }, { Gear, 40 } }, { { Gear, 35 }, { Wire, 70 } }, { { Copper, 75 }, { Brick, 75 } }, { { Steel, 28 }, { Brick, 45 } } },
	{ { { Brace, 40 }, { Charge, 50 } }, { { Charge, 60 }, { Wire, 90 } }, { { Steel, 60 }, { Gear, 45 } }, { { Motor, 25 }, { Charge, 50 } } },
	{ { { Motor, 32 }, { Brace, 45 } }, { { Circuit, 50 }, { Gear, 85 } }, { { Brace, 60 }, { Wire, 140 } }, { { Motor, 35 }, { Charge, 90 } } },
	{ { { DrillBit, 30 }, { Charge, 90 }, { Brick, 100 } }, { { Circuit, 45 }, { Brace, 45 }, { Copper, 80 } }, { { Motor, 45 }, { Steel, 60 }, { Brick, 100 } }, { { DrillBit, 30 }, { Wire, 150 }, { Gear, 60 } } },
	{ { { DrillBit, 45 }, { Circuit, 50 }, { Brace, 50 } }, { { Motor, 60 }, { Circuit, 50 }, { Charge, 90 } }, { { DrillBit, 50 }, { Motor, 45 }, { Brick, 120 } }, { { Circuit, 65 }, { Brace, 70 }, { Gear, 80 } } },
	{ { { DrillBit, 70 }, { Motor, 60 }, { Circuit, 70 } }, { { DrillBit, 80 }, { Brace, 90 }, { Circuit, 60 } }, { { Motor, 80 }, { Circuit, 80 }, { Steel, 80 } }, { { DrillBit, 65 }, { Motor, 58 }, { Charge, 120 } } },
};
// What saves up to version 4 were started with.
constexpr Need OldLayers[Phases][3] =
{
	{ { Stone, 60 }, { Iron, 40 }, { None, 0 } },
	{ { Brick, 70 }, { Gear, 50 }, { None, 0 } },
	{ { Brace, 50 }, { Charge, 70 }, { None, 0 } },
	{ { Motor, 50 }, { Brace, 70 }, { None, 0 } },
	{ { DrillBit, 50 }, { Charge, 120 }, { Brick, 120 } },
	{ { DrillBit, 70 }, { Circuit, 80 }, { Brace, 80 } },
	{ { DrillBit, 110 }, { Motor, 90 }, { Circuit, 110 } },
};

// Two of these make every mountain different. They hold for both players.
enum Trait : uint8_t { Soft, Rich, Crystals, Gassy, Frost, Magnet, River, Fever, Goblins, Cheap, Volcano, NumTraits };
// After every layer both players choose one of the same three cards.
enum Perk : uint8_t { CFurnace, CAssembler, CDrill, CGear, CWire, CCharge, CBrace, CSteel, CBrick, CBots, CMerchant, CHands, CTough, CPower, CBlast, CCash, CEase, CSwift, NumCards };
constexpr int Draws = Phases - 1; // how many times cards are offered
static_assert(NumCards == Draws * 3, "every card is offered exactly once in a race");

// Only in saves up to version 4: each side was born to a craft. A race has the same rules for both.
enum Trade : uint8_t { NoCraft, Mason, Mechanic, NumCrafts };
constexpr Trade CraftOf[NumItems] = { NoCraft, NoCraft, NoCraft, NoCraft, NoCraft, NoCraft, NoCraft, NoCraft, NoCraft, Mason, NoCraft, Mechanic, Mason, Mechanic, Mason, Mechanic, Mechanic };

struct Tile
{
	Kind K = Empty;
	uint8_t Dir = 0;      // 0 +x, 1 +y, 2 -x, 3 -y
	uint8_t Set = 0;      // recipe + 1, or the item a sorter sends forward
	Item Load = None;     // what lies on a belt
	uint8_t From = 0;     // direction the load travelled when it came
	uint8_t Turn = 0;     // splitter memory; in a tunnel 1 = came from underground
	int A = 0, B = 0;     // inputs, or coal in a generator
	int Ready = 0;        // finished pieces
	float T = 0;
	int Wear = 0;         // pieces made since the last repair
	Why State = Working;
	bool Fresh = false;   // moved in this step already
};

// A small flying robot. It goes straight over the machines, so it never gets stuck.
struct Bot
{
	uint8_t Does = Idle;
	int A = -1, B = -1;   // from, to
	Item What = None;     // carrier: only this item
	Item Load = None;
	int N = 0;
	float X = 2, Y = 7, T = 0, Skill = 0;
	bool Busy = false;    // working right now, for the picture and the menu
	int Via = -1, Goal = -1; // not saved: where it flies next on the way around the rock
};

// Something to be built later, when there is money and a builder.
struct Plan { int I = 0; Kind K = Empty; uint8_t Dir = 0; };

struct Order { Item What = None; int N = 0, Have = 0; float Left = 0; int64_t Pay = 0; };

// The one thing worth doing next. I = what it is about, With = the material a machine waits for.
enum Hint : uint8_t { HintNone, HintFix, HintCoal, HintPower, HintSet, HintChest, HintCarry, HintDrill, HintBlast, HintMake, HintFeed, HintRobot, HintTech, HintMore, HintTurn, HintSeek, NumHints };
struct Advice { Hint What = HintNone; Item I = None, With = None; };

struct Plant
{
	std::array<Tile, Wide * High> Tiles{};
	std::array<Item, Wide * High> Ore{};
	std::array<int, Wide * High> Left{};
	std::array<int, NumItems> Store{};
	std::array<int, 3> Given{};
	int64_t Cash = 0;
	int Phase = 0;
	float Power = 1;     // share of the wanted electricity that is available
	float Supply = 0, Demand = 0;
	std::array<int, NumItems> Bag{};      // what the player carries
	std::array<float, NumItems> Press{};  // how flooded the market is, 0..1
	std::array<int, NumTechs> Techs{};
	uint8_t Way = NoPath;
	uint8_t Craft = NoCraft;              // halls saved before the crafts have none
	std::array<int, NumItems> Limit = Usual(); // machines beside a chest and robots stop making it at this stock
	std::vector<Bot> Bots;
	std::vector<Plan> Plans;
	Order Want;
	float OrderIn = 60, VeinIn = 150, Change = 0;
	int Hits = 0;
	uint32_t Seed = 1;
	uint8_t Lay = 0;                      // 0 = a race from before the varied mountains
	uint32_t Perks = 0;                   // chosen cards, one bit each
	uint8_t Picks = 0;                    // how many cards were chosen
	uint16_t Called = 0, Grown = 0;       // orders and rich veins so far: the next ones are the same for both players
	uint32_t Map = 1;                     // the mountain, the same for both players
	int Home = 0, Head = 0;               // the starting tile and the column of the shield, 0 = the shield stays
	int HitAt = -1, Pulls = 0;
	float Time = 0;                       // seconds raced
	std::array<float, NumMoments> Splits{};
	std::vector<Spot> Spots;
	std::vector<Probe> Probes;
	std::vector<int> Marks;               // rock the robots should dig
	std::array<uint8_t, Wide * High> Hidden{}; // not saved: a hollow nobody has broken into yet
	Item Prize = None; int PrizeN = 0;        // not saved: what the last crate or barter gave
	std::vector<uint8_t> News;            // not saved, the screen empties it
	int Sales = 0, Fed = 0;               // not saved, pieces that came to the seller and to the shield
	std::array<int, NumItems> Made{};     // not saved, the screen turns it into pieces per minute

	static std::array<int, NumItems> Usual() { std::array<int, NumItems> L{}; for (int I = Iron; I < NumItems; ++I) L[I] = 200; return L; }
	const Need (&Asks(int L) const)[3] { return Lay ? LayerSets[L][Hash(820 + uint32_t(L)) % Versions] : OldLayers[L]; }
	int TraitAt(int N) const { const int A = int(Hash(800) % NumTraits); return N ? (A + 1 + int(Hash(801) % (NumTraits - 1))) % NumTraits : A; }
	bool Has(Trait T) const { return Lay && (TraitAt(0) == T || TraitAt(1) == T); }
	Item Favourite() const { constexpr Item All[] = { Iron, Copper, Brick, Wire, Gear, Steel }; return All[Hash(803) % 6]; } // what the fever is about
	bool Got(Perk C) const { return Perks >> C & 1; }
	Perk CardAt(int N, int K) const;      // the K-th card of the offer after layer N + 1
	bool Owed() const { return Picks < std::min(Phase, Draws); }
	bool PickCard(int K);
	bool Masters(Item I) const            // makes two pieces instead of one
	{
		constexpr int8_t Of[NumItems] = { -1, -1, -1, -1, -1, -1, -1, -1, CSteel, CBrick, CWire, CGear, -1, -1, CBrace, -1, CCharge };
		return (Craft != NoCraft && CraftOf[I] == Craft) || (Of[I] >= 0 && Got(Perk(Of[I])));
	}
	int GoblinPrice() const { return Has(Goblins) ? GoblinWants.N / 2 : GoblinWants.N; }
	float BurnTime() const { return CoalBurn * (Has(Volcano) ? 1.5f : 1.f); }
	int Yield(const Recipe& R) const { return R.N * (Masters(R.Out) ? 2 : 1); }
	bool Enough(Item I) const { return Limit[I] && Store[I] >= Limit[I]; }
	bool SetLimit(int I, int N);
	bool Rests(const Bot& R) const;         // it has nothing to carry, because there is enough of the product
	static bool In(int X, int Y) { return X >= 0 && Y >= 0 && X < Wide && Y < High; }
	static int At(int X, int Y) { return Y * Wide + X; }
	static bool Inside(int I) { return I >= 0 && I < Wide * High; }
	static int Next(int I, int Dir)
	{
		constexpr int DX[] = { 1, 0, -1, 0 }, DY[] = { 0, 1, 0, -1 };
		const int X = I % Wide + DX[Dir & 3], Y = I / Wide + DY[Dir & 3];
		return In(X, Y) ? At(X, Y) : -1;
	}
	void Layout(uint32_t NewSeed); // a tiny cave in a mountain full of rock
	void Mountain(int X0, int Y0, int X1, int Y1); // fills everything outside the given rectangle
	void Explore();                         // finds out again what can be reached
	uint32_t Hash(uint32_t N) const { uint32_t H = (Map * 2654435761u) ^ (N * 2246822519u); H ^= H >> 15; H *= 3266489917u; return H ^ H >> 13; }
	int Hard(int I) const;                  // 0 earth, 1 stone, 2 hard rock, 3 granite
	bool CanDig(int I) const { return Hard(I) < 3 || Techs[Hands] >= GraniteTool; }
	int RockHits(int I) const { return std::max(1, int((4 + 3 * Hard(I)) * HitsNeeded() / 3.f * (Has(Soft) ? .6f : 1.f) * (Got(CHands) ? .5f : 1.f))); }
	bool Known(int I) const { return Tiles[I].K != Rock && !Hidden[I]; }
	bool Exposed(int I) const { if (Tiles[I].K != Rock) return false; for (int D = 0; D < 4; ++D) if (const int N = Next(I, D); N >= 0 && Known(N)) return true; return false; }
	bool Hisses(int I) const;               // gas is close behind this rock
	bool Marked(int I) const { return std::find(Marks.begin(), Marks.end(), I) != Marks.end(); }
	bool Mark(int I);                       // one tile, again = not any more
	bool MarkBlock(int I);                  // four by four tiles and a passage to them
	int64_t ProbeCost() const { return 60 + 40 * int64_t(Probes.size()); }
	bool Seek(int From);                    // a probe flies towards the nearest hidden place
	const Spot* SpotAt(int I) const { for (const Spot& S : Spots) if (S.I == I) return &S; return nullptr; }
	bool Touch(int I);                      // open a crate, barter with the goblin, repair the gate
	int Toward(Item What) const;            // 0..7 from +x clockwise, where the nearest hidden deposit lies; -1 none
	// The shield will stop here after one of the next layers, so nothing can be built in its way.
	bool ShieldSpot(int I) const { const int X = I % Wide - Head; return Lay && X > 0 && X % 6 == 0 && X <= 6 * (Phases - Phase) && std::abs(I / Wide - MidY) < 2; }
	int Find(Kind K) const { for (int I = 0; I < Wide * High; ++I) if (Tiles[I].K == K) return I; return -1; }
	bool Out() const { return Phase >= Phases; }
	float Progress() const;                 // 0..1 of the way out
	bool Build(int I, Kind K, int Dir, int Set = 0);
	bool Remove(int I);                     // returns the full price, rebuilding must not hurt
	bool SetRecipe(int I, int Set);         // for an extractor 1 = switched off
	bool Fits(int I, Kind K) const;         // apart from money
	bool AddPlan(int I, Kind K, int Dir);
	int Outlets() const { int N = 0; for (const Tile& T : Tiles) N += T.K == Chest && T.Set; return N; }
	// Everything the next layers take, down to the raw material. With bStore only what is still missing.
	std::array<float, NumItems> Needs(int Layers, bool bStore) const;
	int Spare(Item I) const { return std::max(0, Store[I] - int(Needs(2, false)[I] + .99f)); } // safe to sell
	Advice Advise() const;
	static Kind MakerOf(Item I) { for (const Recipe& R : Recipes) if (R.Out == I) return R.Machine; return Empty; }
	static bool Carries(int Does) { return Does == Carry || Does == Haul; }
	int Capacity(const Bot& R) const { return (6 + 2 * Techs[Drones]) * (R.Does == Haul ? 3 : 1); }
	bool Accept(int I, Item What, int Dir);
	void Tick();

	int BagMax() const { return 10 + 6 * Techs[Hands] + (Got(CHands) ? 20 : 0); }
	int Bagged() const { int N = 0; for (int V : Bag) N += V; return N; }
	int HitsNeeded() const { return Techs[Hands] >= 4 ? 1 : Techs[Hands] >= 2 ? 2 : 3; }
	float BeltRate() const { return 4 * (1 + .2f * Techs[Belts]) * (Has(Magnet) ? 1.5f : 1.f); } // tiles per second
	float WorkRate(Kind K) const;
	float SellPrice(Item I) const { return Price[I] * (1 - .5f * Press[I]) * (Way == Merchant ? 1.25f : 1.f) * (Got(CMerchant) ? 1.4f : 1.f) * (Has(Fever) && I == Favourite() ? 2.f : 1.f); }
	int64_t BotCost() const { return (Has(Cheap) ? 90 : 150) * int64_t(Bots.size() + 1); }

	bool Mine(int I);                     // one swing at a deposit
	int Drop(int I);                      // bag into a machine, returns how many pieces went in
	bool Take(int I, Item& What);         // one piece out of a machine, a chest or a belt
	bool Give(int I, Item What);
	bool Blast(int I);
	bool Repair(int I);
	bool Research(int T);
	bool Choose(int P);
	bool BuyBot();
	bool Assign(int N, int Does, int A, int B, Item What);
	std::vector<uint8_t> Save() const;    // the same bytes for saving and for the network
	bool Load(const uint8_t* Data, size_t Size);

private:
	bool Push(int I, int Dir, Item What)
	{
		const int N = Next(I, Dir);
		if (N < 0 || !MyTurn(I, N, Dir)) return false;
		// What the shield does not want any more goes to the store, so a shared belt never jams.
		if (!Accept(N, What, Dir)) { if (Tiles[N].K != Shield || Out()) return false; Keep(What); }
		LastPush = N;
		return true;
	}
	bool MyTurn(int I, int To, int Dir) const;
	bool OnlySold(int I) const;            // the line from this machine ends at the seller
	bool Link(Item What, Advice& A, int For = 0) const; // the first broken link in the chain that leads to this item
	int FirstMachine(int I) const;          // the recipe a drill feeds directly, 0 = its goods stay raw
	void MoveBelt(int I);
	void Work(int I);
	void Work(Bot& R);
	bool Go(Bot& R, int I);
	bool Clear(float X, float Y, int To) const; // nothing but air between a robot and a tile
	int Around(const Bot& R, int To) const;
	void Open(int I);
	void Crack(int I);                    // dug, not blasted: leaves a stone and sometimes money
	void Reveal(int I);
	void Discover(Spot& S);
	void Break();                         // the layer is through
	void Stamp(int M) { if (!Splits[M]) Splits[M] = std::max(.1f, Time); }
	void Events();
	void Sell(Item What);
	void Keep(Item What);                 // into the store; what does not fit is sold cheaply, so belts never jam
	void Refund(int I);
	template<class S> void Visit(S& Ar);
	int LastPush = -1;
};

struct Pair { Plant* Side[2]; Plant& operator[](int I) const { return *Side[I]; } };

// Goods and money are set aside when an offer is made, so nobody can promise what they do not have.
// With Minutes it is a contract instead: both sides deliver every minute.
struct Offer { int Id = 0, From = 0; Item Give = None; int GiveN = 0; int64_t GiveCash = 0; Item Want = None; int WantN = 0; int64_t WantCash = 0; int Minutes = 0; };
struct Deal { Offer O; int Left = 0, Missed = 0; float T = 60; };
// A rock fall that needs goods from both halls. The reward is split by what each gave.
struct Joint { Item What = None; int N = 0; int Have[2] = {}; float Left = 0; int64_t Pay = 0; };

struct Market
{
	std::vector<Offer> Offers;
	std::vector<Deal> Deals;
	Joint Help;
	float HelpIn = 420;
	uint32_t Seed = 7;
	int LastId = 0;
	int Post(Pair P, Offer O);       // id, or 0 when it is not possible
	bool Accept(Pair P, int Id, int Who);
	bool Cancel(Pair P, int Id, int Who);
	int Counter(Pair P, int Id, int Who, Offer O); // refuse and answer with another offer
	static std::vector<Offer> Tips(Pair P, int Who); // good trades right now: first what to buy, then what to sell
	bool End(int Id);                       // either side may end a contract
	int Donate(Pair P, int Who);     // everything useful from the store goes to the rock fall
	void Tick(Pair P);
	std::vector<uint8_t> Save() const;
	bool Load(const uint8_t* Data, size_t Size);
private:
	template<class S> void Visit(S& Ar);
};
}
