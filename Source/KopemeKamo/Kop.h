#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "GameFramework/SaveGame.h"
#include "Engine/GameInstance.h"
#include "Kit.h"
#include "Mountain.h"
#include "Fleet.h"
#include "Kop.generated.h"

class UBoxComponent; class USphereComponent; class UProceduralMeshComponent; class UCameraComponent;
class USpotLightComponent; class UPointLightComponent; class UDirectionalLightComponent; class USkyLightComponent;
class USkyAtmosphereComponent; class UExponentialHeightFogComponent; class UPostProcessComponent; class UMaterialInstanceDynamic;
class UStaticMeshComponent; class USoundAttenuation; class SWidget;
class AKopChar;

struct FMountainSeam
{
	int64 Threshold;
	int32 Bonus;
	const TCHAR* Name;
	FLinearColor Tint;
};
namespace Mountain
{
	// The same transform maps world to local and local to world for the west lane.
	inline FVector WorldPoint(FVector P, int Side)
	{
		return Side ? FVector(2*Pivot-P.X,-P.Y,P.Z) : P;
	}
	inline const FLinearColor FleetColors[] = { {1.f,.57f,.035f}, {.035f,.88f,.63f}, {.56f,.29f,1.f}, {1.f,.37f,.12f}, {.10f,.70f,1.f}, {.58f,.96f,.12f}, {1.f,.25f,.58f}, {1.f,.085f,.06f} };
	inline const FMountainSeam Seams[] = {
		{100, 20, TEXT("Měděná žíla"), {.94f,.31f,.09f}},
		{10000, 100, TEXT("Malachit"), {.07f,.88f,.48f}},
		{1000000, 400, TEXT("Ametystová dutina"), {.64f,.18f,.96f}},
		{100000000, 900, TEXT("Ledový křemen"), {.36f,.81f,1.f}},
		{1000000000, 1500, TEXT("Zlatá žíla"), {1.f,.72f,.09f}},
		{25000000000LL, 3000, TEXT("Rudý granát"), {.93f,.08f,.18f}},
		{80000000000LL, 5000, TEXT("Horský křišťál"), {.91f,1.f,.91f}}
	};
}

namespace Kop
{
	// 1 sale counter, 2 furnace, 3 workshop, 4 robot garage, 5 building table
	inline const FVector Stations[] = { {-420,-215,0}, {-420,215,0}, {-740,-215,0}, {-740,215,0}, {-1060,-215,0} };
	inline const FVector CartHome(-420,-95,0);
	inline const TCHAR* LaneName(int Lane) { return Lane == 0 ? TEXT("rovně k východu") : Lane == 1 ? TEXT("vlevo, železo") : TEXT("vpravo, uhlí"); }
	// 1 234 567, then 12,34 mil. and 5,67 mld. Always rounded down, so a shown price is never cheaper than it looks.
	inline FString Num(int64 V)
	{
		if (V >= 10000000)
		{
			const bool bBig = V >= 1000000000;
			const int64 Cents = V / (bBig ? 10000000 : 10000);
			return FString::Printf(TEXT("%lld,%02lld %s"),Cents/100,Cents%100,bBig ? TEXT("mld.") : TEXT("mil."));
		}
		FString Out = FString::Printf(TEXT("%lld"),V);
		for (int i=Out.Len()-3; i>0; i-=3) Out.InsertAt(i,TEXT(' '));
		return Out;
	}
	constexpr int NumBuilds = 6; // generator, belts, ventilation, sorter, charger, survey
	inline FVector Site(int I) { return FVector(-1285 - 200*(I/2), I%2 ? 205 : -205, 0); }
}

USTRUCT()
struct FMountainClod
{
	GENERATED_BODY()
	UPROPERTY() FVector Pos = FVector::ZeroVector;
	UPROPERTY() int64 Value = 0;
	UPROPERTY() int32 Carrier = -1;
	UPROPERTY() bool bGold = false;
	UPROPERTY() uint8 Kind = 0; // 0 dirt, 1 iron ore, 2 coal, 3 crystal
};

USTRUCT()
struct FMountainRun
{
	GENERATED_BODY()
	UPROPERTY() TArray<FVector> Cuts;
	UPROPERTY() int64 Dug = 0;
	UPROPERTY() int64 Cash = 0;
	UPROPERTY() int32 Escapes = 0;
	UPROPERTY() TArray<int32> Levels;
	UPROPERTY() TArray<FMountainClod> Dirt;

	UPROPERTY() FRobotFleet Fleet;
	UPROPERTY() int32 Drill = 0;
	UPROPERTY() int32 Cart = 0;
	UPROPERTY() bool bDrillPaused = false;
	UPROPERTY() bool bCartParked = false;
	UPROPERTY() int64 Sold = 0;
	UPROPERTY() int64 VeinSequence = 0;
	UPROPERTY() int32 OrderIndex = 0;
	UPROPERTY() int32 OrderProgress = 0;
	UPROPERTY() int64 OrderRate = 0;
	UPROPERTY() int32 Rank = 1;
	UPROPERTY() int32 XP = 0;
	UPROPERTY() int32 Points = 0;
	UPROPERTY() TArray<int32> Talents;

	// Three galleries: 0 straight out, 1 left (iron), 2 right (coal, deeper also crystals).
	UPROPERTY() TArray<int64> Side;        // depth of galleries 1 and 2
	UPROPERTY() TArray<int32> Braces;      // steel braces built in each gallery
	UPROPERTY() TArray<int32> Stock;       // ore, coal, crystal, steel, parts
	UPROPERTY() TArray<int64> StockValue;  // what the whole pile would sell for
	UPROPERTY() int32 SideDigs = 0;
	UPROPERTY() int32 CoalDigs = 0;
	UPROPERTY() uint8 FleetLane = 0;       // where the robot army digs
	UPROPERTY() uint8 DrillLane = 0;
	UPROPERTY() uint8 CartLane = 0;
	UPROPERTY() uint8 Mode = 0;            // furnace: 0 off, 1 steel, 2 parts
	UPROPERTY() uint8 Job = 0;             // what is in the furnace right now
	UPROPERTY() int64 JobValue = 0;
	UPROPERTY() int32 Furnace = 0;
	UPROPERTY() TArray<int32> Builds;

	int EnergyMax() const { return 2 + 3*Builds[0]; }
	int EnergyUsed() const { return 2*Builds[1] + Builds[2] + Builds[3] + Builds[4] + Builds[5]; }
	static int EnergyFor(int B) { return B == 0 ? 0 : B == 1 ? 2 : 1; }
	int64 BuildCash(int B) const { return Builds[B] < 3 ? (B == 1 ? 900LL : 600LL) << (7*Builds[B]) : 0; }
	int BuildSteel(int B) const { return 3 + 5*Builds[B]; }
	int BuildParts(int B) const { return 3*Builds[B]; }
	static double FaceFor(int Lane, int64 Deep) { return Lane ? 380. + 70.*std::log1p(Deep/16.) : Mountain::Face(Deep); }

	FMountainRun() { Builds.SetNumZeroed(Kop::NumBuilds); Levels.SetNumZeroed(4); Talents.SetNumZeroed(6); Side.SetNumZeroed(2); Braces.SetNumZeroed(3); Stock.SetNumZeroed(5); StockValue.SetNumZeroed(5); }
	static FTransform LaneX(int Lane);
	static int LaneOf(FVector P);          // -1 = the crossing
	static FVector Path(FVector From, FVector To); // next waypoint, robots turn at the crossing
	static int64 Gate(int Lane, int Index);
	int64 Depth(int Lane) const { return Lane ? Side[Lane-1] : Dug; }
	double FaceAt(int Lane) const;
	bool AtGate(int Lane) const;
	bool Blocked(int Lane) const { return !Lane && AtGate(0); }
	int BraceCost(int Lane) const { return (Lane ? 3 : 2) * (Braces[Lane] + 1); }
	int SteelFor(int Level) const { return Level >= 5 && Level % 5 == 0 ? 1 + Level/5 : 0; }
	int PartsFor(int Bot) const { return ((Bot ? Cart : Drill) + 1) / 2; }
	int64 FurnacePrice() const { return Furnace < 5 ? 80LL << (4*Furnace) : 0; }
	float JobLength() const { return (Job == 2 || (!Job && Mode == 2) ? 12.f : 6.f) / (1.f + .6f*Furnace); }
	bool CanMake(int Recipe) const;
	int64 Take(int Item, int Count);
	void Put(int Item, int Count, int64 Value) { Stock[Item] += Count; StockValue[Item] += Value; }
	bool HasVein() const { return Sold > 0 && !Outside(); }
	FVector VeinCenter() const;
	bool HitsVein(FVector Hit) const;
	bool HasOrder() const { return OrderRate > 0; }
	FString OrderName() const;
	int OrderGoal() const;
	int OrderXP() const;
	int64 OrderPay() const;
	int NeedXP() const;
	int CartCapacity() const;
	int64 PowerAt(int level) const;
	int64 BotPrice(int index) const;
	int64 DrillPower() const;
	float DrillDelay() const;
	float CartSpeed() const;
	float SwingDelay() const;
	float WalkSpeed() const;
	void GainXP(int Amount);
	bool Learn(int index);
	void NextMountain(bool bPrestige);
	bool Valid(int32 StableOwner = 0) const
	{
		if (!Fleet.Valid()) return false;
		if (Levels.Num() != 4 || Dug < 0 || Dug > Mountain::Goal || Escapes < 0 || Cash < 0 || Cash > MAX_int64 / 2) return false;
		if (Sold < 0 || VeinSequence < 0 || VeinSequence > Dug) return false;
		if (OrderIndex < 0 || OrderProgress < 0 || OrderProgress >= OrderGoal()) return false;
		if (OrderRate < 0 || OrderRate > Mountain::Goal) return false;
		for (int i=0; i<4; ++i) if (Levels[i]<0 || Levels[i]>Mountain::Limit(i)) return false;
		if (Drill < 0 || Drill > 10 || Cart < 0 || Cart > 10 || Talents.Num() != 6) return false;
		if (Rank < 1 || XP < 0 || Points < 0 || Points >= Rank) return false;
		for (int32 T : Talents) if (T < 0 || T > 10) return false;
		if (Dirt.Num() > Mountain::MaxLoose || Cuts.Num() > 24) return false;
		if (Side.Num() != 2 || Braces.Num() != 3 || Stock.Num() != 5 || StockValue.Num() != 5) return false;
		for (int64 S : Side) if (S < 0 || S > Mountain::Goal) return false;
		for (int i=0; i<3; ++i) if (Braces[i] < 0 || Braces[i] > (i ? 3 : 7)) return false;
		for (int i=0; i<5; ++i) if (Stock[i] < 0 || StockValue[i] < 0 || StockValue[i] > MAX_int64/16) return false;
		if (DrillLane > 2 || CartLane > 2 || FleetLane > 2 || CoalDigs < 0 || Mode > 2 || Job > 2 || JobValue < 0 || Furnace < 0 || Furnace > 5 || SideDigs < 0) return false;
		if (Builds.Num() != Kop::NumBuilds) return false;
		for (int32 B : Builds) if (B < 0 || B > 3) return false;
		if (EnergyUsed() > EnergyMax()) return false;
		for (const FMountainClod& D : Dirt)
		{
			if (D.Value <= 0 || D.Value > 16 * Mountain::Goal || D.Kind > 3 || D.Pos.ContainsNaN()) return false;
			if (D.Carrier != -1 && D.Carrier != StableOwner && D.Carrier != Mountain::HaulerId) return false;
		}
		return Bag(Mountain::HaulerId) <= CartCapacity() && Bag(StableOwner) <= Capacity();
	}
	int64 Power() const { return PowerAt(Levels[0]); }
	int Capacity() const;
	int Bag(int32 Id, int64* Value = nullptr) const;
	int Nearest(FVector P) const;
	bool Outside() const { return Dug == Mountain::Goal; }
};

UCLASS() class UKopSave : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() FMountainRun Run;
	UPROPERTY() FMountainRun WestRun;
	UPROPERTY() FVector EastSpawn = FVector(-95,0,100);
	UPROPERTY() FVector WestSpawn = FVector(-95,0,100);
	UPROPERTY() FVector WestCart = Kop::CartHome;
	UPROPERTY() bool bWestReturning = false;
	UPROPERTY() bool bRace = false;
	UPROPERTY() int32 Winner = -1;
	UPROPERTY() int32 EastWins = 0;
	UPROPERTY() int32 WestWins = 0;
	UPROPERTY() int32 RaceSeconds = 0;
	UPROPERTY() int32 BestSeconds = 0;
	UPROPERTY() int64 Revision = 0;
	UPROPERTY() FVector CartPos = Kop::CartHome;
	UPROPERTY() bool bReturning = false;
};

UCLASS() class UKopGameInstance : public UGameInstance
{
	GENERATED_BODY()
public:
	virtual void Init() override;
	UPROPERTY() USoundAttenuation* Atten = nullptr;
	FString NetError, PlayerName, LastIP;
	UPROPERTY() UKopSave* PendingSave = nullptr;
	int64 LastRevision = 0;
	int32 NextSlot = 0;
	bool bDuelSlot = false;
	bool bLan = false;    // hostovat bez Steamu, jen pro stejnou sit
	virtual void Shutdown() override;
	bool SteamReady() const;
	FString MyCode() const;                        // staly kod hrace, z cisla jeho Steam uctu
	static bool ReadCode(const FString& In, uint64& SteamId);
	static FString MakeCode(uint64 SteamId);
	void UseSteamDriver(bool bSteam);
	void Host(bool bContinue, bool bDuel = false);
	void Join(const FString& IP);
	void SavePrefs();
	static bool HasSave(bool bDuel = false);
	bool bSolo = false;
	UPROPERTY() class UFacSave* PendingFactory = nullptr;
	void HostFactory(bool bContinue, bool bAlone);
	static bool HasFactory(bool bAlone);
};

UCLASS() class AKopFx : public AActor
{
	GENERATED_BODY()
public:
	AKopFx();
	void InitDebris(FLinearColor Col, int32 Count, float Size, float Speed);
	void InitPuff(FLinearColor Col, int32 Count, float Size, float InLife);
	virtual void Tick(float Dt) override;
	UPROPERTY() TArray<USceneComponent*> Parts;
	UPROPERTY() UMaterialInstanceDynamic* Mid = nullptr;
	TArray<FVector> Vel;
	float Age = 0, Life = 1;
	bool bPuff = false;
};

struct FBeltLoad
{
	FVector From = FVector::ZeroVector; // in gallery space
	double Entry = 0, Hop = .4;
	float Age = -1;                     // below zero = free
	int32 Lane = 0;
	uint8 Kind = 0;
};

UCLASS() class AMountainSide : public AActor
{
	GENERATED_BODY()
public:
	AMountainSide();
	UPROPERTY(Replicated) int32 Team = 0;
	UPROPERTY() TArray<UProceduralMeshComponent*> FleetBodies;
	UPROPERTY() TArray<UProceduralMeshComponent*> FleetTools;
	int32 VisualEpoch = -1;
	void BuildFleet();
	void AnimateFleet(float Dt);
	void SimulateFleet(float Dt);
	void FleetCommand(int32 Action, class AKopPC* PC);
	int64 Settle(int32 Count, int32 Gold, int64 Total, bool bCart);
	void RestartShift(bool bPrestige);
	float FleetClock = 0;
	float FleetFx = 0;
	int32 NextMiner = 0;
	virtual void Tick(float Dt) override;
	UPROPERTY(Replicated) FVector CartPos = Kop::CartHome;
	UPROPERTY() UProceduralMeshComponent* Digger = nullptr;
	UPROPERTY() UProceduralMeshComponent* Hauler = nullptr;
	UPROPERTY() UProceduralMeshComponent* Auger = nullptr;
	UPROPERTY() UProceduralMeshComponent* Cargo = nullptr;
	void BuildBots();
	void AnimateBots(float Dt);
	void WorkBots(float Dt);
	void Excavate(FVector Hit, bool bRobot, int Lane, int64 Power = 0, bool bGoldCharge = false, bool bBlast = false);
	void WorkFurnace(float Dt);
	int Unload(int32 OwnerId);             // ores from a bag or the cart go to the furnace store
	void StoreRaw(int Item, int Count, int64 Value); // a full store sells the rest
	void RecordCraft();
	void FinishOrder();
	UPROPERTY(Replicated) float JobTime = 0;
	UPROPERTY() TArray<UProceduralMeshComponent*> Frames;
	UPROPERTY() TArray<UProceduralMeshComponent*> Ores;
	UPROPERTY() TArray<UProceduralMeshComponent*> Coals;
	UPROPERTY() TArray<UProceduralMeshComponent*> Gems;
	UPROPERTY() UPointLightComponent* Fire = nullptr;
	UPROPERTY() TArray<UProceduralMeshComponent*> Warn;
	UPROPERTY() TArray<UProceduralMeshComponent*> Belts;
	UPROPERTY() TArray<UProceduralMeshComponent*> Sites;
	UPROPERTY() TArray<UBoxComponent*> SiteBlocks;
	UPROPERTY() UBoxComponent* BackDoor = nullptr;
	TArray<int32> SiteLevel;
	float BeltTimer = 0;
	void WorkBelts(float Dt);
	// Conveyors: static frame, moving arrows and the loads that ride on them.
	UPROPERTY() TArray<UProceduralMeshComponent*> Treads;
	UPROPERTY() TArray<UProceduralMeshComponent*> Loads;
	TArray<FBeltLoad> Riding;
	int32 BeltParts[3] = { 0, 0, 0 };
	float BeltShift = 0;
	int BeltLength(int Lane) const;
	void BuildBelt(int Lane, int Parts);
	void AnimateBelts(float Dt);
	UFUNCTION(NetMulticast, Unreliable) void MultiBelt(uint8 Lane, uint8 Kind, FVector_NetQuantize From);
	void BuildSite(int B);
	int64 Sell(int32 OwnerId);
	void Award(int32 Amount);
	void RecordSale(int Count, int Gold, bool bCart);
	UPROPERTY() UProceduralMeshComponent* Vein = nullptr;
	UPROPERTY() TArray<UProceduralMeshComponent*> Nuggets;
	int32 RenderedLayer[3] = { -1, -1, -1 };
	int64 RenderedDug[3] = { -1, -1, -1 };
	bool bAugerRunning = false;
	UPROPERTY(Replicated) bool bReturning = false;
	float DrillTimer = 0;
	float GatherTimer = 0;
	float WaitTimer = 0;
	UPROPERTY(ReplicatedUsing=Refresh) FMountainRun Run;
	UPROPERTY() TArray<UBoxComponent*> Faces;
	UPROPERTY() TArray<UProceduralMeshComponent*> Pieces;
	UPROPERTY() TArray<UProceduralMeshComponent*> Stones;
	UPROPERTY() USceneComponent* Cave = nullptr;
	virtual void BeginPlay() override;
	UFUNCTION() void Refresh();
	void Changed();
	UFUNCTION(NetMulticast, Reliable) void MultiToast(const FString& Msg, uint8 Tone);
	UFUNCTION(NetMulticast, Unreliable) void MultiSfx(FName Snd, FVector_NetQuantize Loc, float Vol, float Pitch);
	UFUNCTION(NetMulticast, Unreliable) void MultiDebris(FVector_NetQuantize Loc, FLinearColor Col, uint8 Count, float Size);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

UCLASS() class AKopState : public AGameStateBase
{
	GENERATED_BODY()
public:
	static AKopState* Get(const UObject* C);
	UPROPERTY(Replicated) AMountainSide* East = nullptr;
	UPROPERTY(Replicated) AMountainSide* West = nullptr;
	UPROPERTY(Replicated) bool bRace = false;
	UPROPERTY(Replicated) int32 Winner = -1;
	UPROPERTY(Replicated) int32 Votes = 0;
	float VoteUntil = 0;
	UPROPERTY(Replicated) int32 StartIn = 0; // -1 waiting for both clients, 3..1 countdown
	float LaunchAt = 0;
	void UpdateStart();
	bool Locked() const { return StartIn != 0; }
	UPROPERTY(Replicated) int32 EastWins = 0;
	UPROPERTY(Replicated) int32 WestWins = 0;
	UPROPERTY(Replicated) int32 RaceSeconds = 0;
	UPROPERTY(Replicated) int32 BestSeconds = 0;
	float RaceFraction = 0;
	AMountainSide* LaneFor(int Team) const { return Team ? West : East; }
	const FMountainRun& ForSide(int Team) const;
	const FMountainRun& Other(int Team) const { return ForSide(1-Team); }
	bool Returning(int Team) const { return LaneFor(Team) && LaneFor(Team)->bReturning; }
	bool AugerRunning(int Team) const { return LaneFor(Team) && LaneFor(Team)->bAugerRunning; }
	void Vote(AKopChar* Player);
	void FinishRace();
	void RestartRace(bool bPrestige);
	UFUNCTION(NetMulticast,Reliable) void MultiToast(const FString& Msg,uint8 Tone);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

UCLASS() class AKopGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AKopGameMode();
	bool bMenu = false;
	float SaveT = 0;
	int32 NextColor = 1;
	FVector DuelSpawn[2] = { FVector(-95,0,100), FVector(-95,0,100) };
	void Remember(AKopChar* Player);
	static AKopGameMode* Get(const UObject* C);
	bool Save();
	virtual void InitGameState() override;
	virtual void RestartPlayer(AController* C) override;
	virtual void Logout(AController* C) override;
	virtual FString InitNewPlayer(APlayerController* PC, const FUniqueNetIdRepl& Id, const FString& Options, const FString& Portal) override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& Id, FString& Error) override;
	virtual void Tick(float Dt) override;
};

UCLASS() class AKopChar : public ACharacter
{
	GENERATED_BODY()
public:
	AKopChar();
	UPROPERTY(Replicated) int32 Side = 0;
	UPROPERTY() UCameraComponent* Cam;
	UPROPERTY() USceneComponent* Head;
	UPROPERTY() USceneComponent* Hand;     // ruka v prvni osobe
	UPROPERTY() USpotLightComponent* Lamp;
	UPROPERTY() UPointLightComponent* Near;
	UPROPERTY() USceneComponent* Body;
	UPROPERTY() USceneComponent* ArmR = nullptr;
	UPROPERTY() USceneComponent* ArmL = nullptr;
	UPROPERTY() USceneComponent* LegR = nullptr;
	UPROPERTY() USceneComponent* LegL = nullptr;
	UPROPERTY() TArray<UProceduralMeshComponent*> PickVis;
	UPROPERTY(ReplicatedUsing = OnRep_Color) int32 ColorIx = -1;
	bool bBuilt = false, bFire = false;
	float SwingT = 9, LastSwing = -9, StepDist = 0, SrvSwing = -9, Close = 1, Shake = 0;
	int32 PickBuilt = -1;
	int32 Tool = 0;                        // look of the tool where there is no mountain
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	void BuildBody();
	void BuildPick();
	void LocalTick(float Dt);
	int Station() const;                   // 0 = none, otherwise see Kop::Stations
	bool AtCounter() const { return Station() == 1; }
	bool CanDig(const FMountainRun& Run) const;
	bool AtFurnace() const { return Station() == 2; }
	bool AimFace(const FMountainRun& Run, FVector& Hit, int& Lane) const;
	bool DigTarget(const FMountainRun& Run, FVector& Hit, int& Lane) const;
	bool AimingAtVein(const FMountainRun& Run) const;
	float GatherHeld = 0;
	bool bSwingPending = false;
	UFUNCTION() void OnRep_Color();
	UFUNCTION(Server, Reliable) void ServerUse(int32 Action);
	UFUNCTION(NetMulticast, Unreliable) void MultiSwing();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

UCLASS() class AKopPC : public APlayerController
{
	GENERATED_BODY()
public:
	AKopPC();
	bool bFleet = false;
	int32 FleetRow = 0;
	bool bLeaving = false;
	bool bReadySent = false;
	bool bRaceReady = false;
	UFUNCTION(Server,Reliable) void ServerReadyForRace();
	TSharedPtr<SWidget> Menu;
	int32 MenuKind = 0; // 2 pauza, 3 hlavni menu, 4-8 mista v zakladne, 9 talenty
	AKopChar* Ch() const { return Cast<AKopChar>(GetPawn()); }

	void OpenMenu(int32 Kind);
	void CloseMenu();
	virtual void Leave();
	UFUNCTION(Client, Reliable) void ClientToast(const FString& Msg, uint8 Tone);
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type R) override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float Dt) override;
protected:
	void Walk(APawn* C);
	virtual TSharedRef<SWidget> BuildMenu(int32 Kind);
private:
	TSharedRef<SWidget> MainMenu();
	TSharedRef<SWidget> PauseMenu();
	TSharedRef<SWidget> StationMenu(int32 Kind);
	void PressRow(int32 Row);
	void PressUse();
	void BotTick(float Dt);
	void MechTick(float Dt);
	float BotT = 0;
	int32 BotStep = 0;
	double BotFrom = 0;
};

struct FToast { FString Msg; uint8 Tone; float T; };
UCLASS() class AKopHUD : public AHUD
{
	GENERATED_BODY()
public:
	TArray<FToast> Toasts;
	virtual void DrawHUD() override;
	void DrawFleet(const FMountainRun& R, AKopPC* PC);
	static AKopHUD* Get(const UObject* C);
	void Toast(const FString& M, uint8 Tone);
protected:
	float U = 1;
	FVector2D Text(const FString& S, float X, float Y, int32 Size, FLinearColor Col, float Align = 0, bool bBold = true);
	void Panel(float X, float Y, float W, float H, FLinearColor Col);
	void DrawToasts(float Y);
};
