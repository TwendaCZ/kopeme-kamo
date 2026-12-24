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
		return Side ? FVector(2*Counter-P.X,-P.Y,P.Z) : P;
	}
	inline FString Number(int64 Value)
	{
		FString Out = FString::Printf(TEXT("%lld"),Value);
		for (int I=Out.Len()-3; I>0; I-=3) Out.InsertAt(I,TEXT(' '));
		return Out;
	}
	inline FString Money(int64 Value) { return Number(Value)+TEXT(" Kč"); }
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

USTRUCT()
struct FMountainClod
{
	GENERATED_BODY()
	UPROPERTY() FVector Pos = FVector::ZeroVector;
	UPROPERTY() int64 Value = 0;
	UPROPERTY() int32 Carrier = -1;
	UPROPERTY() bool bGold = false;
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
	UPROPERTY() FShiftCrew Crew;
	bool InTransit() const
	{
		for (const FFleetRoute& D : Fleet.Routes) if (D.Load) return true;
		for (const FFleetRoute& D : Crew.Porters) if (D.Load) return true;
		return false;
	}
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

	FMountainRun() { Levels.SetNumZeroed(4); Talents.SetNumZeroed(6); }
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
	int64 SaleValue(int Count, int64 Raw, int64* BonusHundredths = nullptr) const;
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
		if (!Fleet.Valid() || !Crew.Valid() || Crew.Cuts > Dug || Crew.Hauled > Sold) return false;
		if (Levels.Num() != 4 || Dug < 0 || Dug > Mountain::Goal || Escapes < 0 || Cash < 0 || Cash > MAX_int64 / 2) return false;
		if (Sold < 0 || Sold > Dug || VeinSequence < 0 || VeinSequence > Dug) return false;
		if (OrderIndex < 0 || OrderProgress < 0 || OrderProgress >= OrderGoal()) return false;
		if (OrderRate < 0 || OrderRate > Mountain::Goal) return false;
		for (int i=0; i<4; ++i) if (Levels[i]<0 || Levels[i]>Mountain::SavedLimit(i)) return false;
		if (Drill < 0 || Drill > 10 || Cart < 0 || Cart > 10 || Talents.Num() != 6) return false;
		if (Rank < 1 || XP < 0 || Points < 0 || Points >= Rank) return false;
		for (int32 T : Talents) if (T < 0 || T > 10) return false;
		if (Dirt.Num() > Mountain::MaxLoose || Cuts.Num() > 12) return false;
		for (const FMountainClod& D : Dirt)
		{
			if (D.Value <= 0 || D.Value > 3 * Mountain::Goal || D.Pos.ContainsNaN()) return false;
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
	UPROPERTY() FVector WestCart = FVector(-190,100,0);
	UPROPERTY() bool bWestReturning = false;
	UPROPERTY() bool bRace = false;
	UPROPERTY() int32 Winner = -1;
	UPROPERTY() int32 EastWins = 0;
	UPROPERTY() int32 WestWins = 0;
	UPROPERTY() int32 RaceSeconds = 0;
	UPROPERTY() int32 BestSeconds = 0;
	UPROPERTY() int64 Revision = 0;
	UPROPERTY() FVector CartPos = FVector(-190,100,0);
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

UCLASS() class AMountainSide : public AActor
{
	GENERATED_BODY()
public:
	AMountainSide();
	UPROPERTY(Replicated) int32 Lane = 0;
	UPROPERTY() TArray<UProceduralMeshComponent*> FleetBodies;
	UPROPERTY() TArray<UProceduralMeshComponent*> FleetTools;
	int32 VisualEpoch = -1;
	void BuildFleet();
	void AnimateFleet(float Dt);
	UPROPERTY() TArray<UProceduralMeshComponent*> Workers;
	UPROPERTY() TArray<UProceduralMeshComponent*> CrewTools;
	UPROPERTY() TArray<UProceduralMeshComponent*> LeftBoots;
	UPROPERTY() TArray<UProceduralMeshComponent*> RightBoots;
	void AnimateCrew(float Dt);
	bool DigCrew(float Dt);
	void CrewCommand(int32 Action, class AKopPC* PC);
	void SimulateFleet(float Dt);
	void FleetCommand(int32 Action, class AKopPC* PC);
	int64 Settle(int32 Count, int32 Gold, int64 Total, bool bCart);
	void RestartShift(bool bPrestige);
	float FleetClock = 0;
	float FleetFx = 0;
	int32 NextMiner = 0;
	virtual void Tick(float Dt) override;
	UPROPERTY(Replicated) FVector CartPos = FVector(-190,100,0);
	UPROPERTY() UProceduralMeshComponent* Digger = nullptr;
	UPROPERTY() UProceduralMeshComponent* Hauler = nullptr;
	UPROPERTY() UProceduralMeshComponent* Auger = nullptr;
	UPROPERTY() UProceduralMeshComponent* Cargo = nullptr;
	void BuildBots();
	void AnimateBots(float Dt);
	void WorkBots(float Dt);
	void Excavate(FVector Hit, bool bRobot, int64 Power = 0, bool bGoldCharge = false, bool bBlast = false);
	int64 Sell(int32 OwnerId);
	void Award(int32 Amount);
	void RecordSale(int Count, int Gold, bool bCart);
	UPROPERTY() UProceduralMeshComponent* Vein = nullptr;
	UPROPERTY() TArray<UProceduralMeshComponent*> Nuggets;
	int32 RenderedRadius = 0;
	int32 RenderedLayer = -1;
	int64 RenderedDug = -1;
	bool bAugerRunning = false;
	UPROPERTY(Replicated) bool bReturning = false;
	float DrillTimer = 0;
	float GatherTimer = 0;
	float WaitTimer = 0;
	UPROPERTY(ReplicatedUsing=Refresh) FMountainRun Run;
	UPROPERTY() UBoxComponent* Face = nullptr;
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
	// Only used by the server to resolve same-tick finishes.
	double PreviousExitX = 0.;
	bool bExitSample = false;
	float SwingT = 9, LastSwing = -9, StepDist = 0, SrvSwing = -9, Close = 1, Shake = 0;
	int32 PickBuilt = -1;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	void BuildBody();
	void BuildPick();
	void LocalTick(float Dt);
	bool AtCounter() const;
	bool CanDig(const FMountainRun& Run) const;
	bool DigTarget(const FMountainRun& Run, FVector& Hit) const;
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
	bool bCrew = false;
	int32 CrewRow = 0;
	int32 FleetRow = 0;
	bool bTalents = false;
	bool bLeaving = false;
	bool bReadySent = false;
	bool bRaceReady = false;
	UFUNCTION(Server,Reliable) void ServerReadyForRace();
	TSharedPtr<SWidget> Menu;
	int32 MenuKind = 0; // 2 pauza, 3 hlavni menu
	AKopChar* Ch() const { return Cast<AKopChar>(GetPawn()); }

	void OpenMenu(int32 Kind);
	void CloseMenu();
	void Leave();
	UFUNCTION(Client, Reliable) void ClientToast(const FString& Msg, uint8 Tone);
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type R) override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float Dt) override;
private:
	TSharedRef<SWidget> MainMenu();
	TSharedRef<SWidget> PauseMenu();
	void BotTick(float Dt);
	float BotT = 0;
	int32 BotStep = 0;
};

struct FToast { FString Msg; uint8 Tone; float T; };
UCLASS() class AKopHUD : public AHUD
{
	GENERATED_BODY()
public:
	TArray<FToast> Toasts;
	virtual void DrawHUD() override;
	void DrawCrew(const FMountainRun& R, AKopPC* PC);
	void DrawFleet(const FMountainRun& R, AKopPC* PC);
	static AKopHUD* Get(const UObject* C);
	void Toast(const FString& M, uint8 Tone);
private:
	float U = 1;
	FVector2D Text(const FString& S, float X, float Y, int32 Size, FLinearColor Col, float Align = 0, bool bBold = true);
	void Panel(float X, float Y, float W, float H, FLinearColor Col);
};
