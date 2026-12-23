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
#include "Kop.generated.h"

class UBoxComponent; class USphereComponent; class UProceduralMeshComponent; class UCameraComponent;
class USpotLightComponent; class UPointLightComponent; class UDirectionalLightComponent; class USkyLightComponent;
class USkyAtmosphereComponent; class UExponentialHeightFogComponent; class UPostProcessComponent; class UMaterialInstanceDynamic;
class UStaticMeshComponent; class USoundAttenuation; class SWidget;
class AKopChar; class AMachine; class AWorldGen; class AItem; class ALift;

// ---------------------------------------------------------------- data

UENUM() enum class EOre : uint8 { Coal, Copper, Iron, COUNT };

// Prvnich 7 jsou veci, ktere se kupuji a stavi; cislo = index v GameState::Items
UENUM() enum class EKind : uint8 { Belt, Crusher, Furnace, Drill, Support, Lamp, Tnt, Seller, Outlet, Hopper, Shop, LiftCall };
constexpr int32 NumItems = 7;
UENUM() enum class ELvl : uint8 { Pick, Bag, Scan, Drill, Boots, COUNT };
constexpr int32 NumLvls = 5;

struct FShopRow { const TCHAR* Name; const TCHAR* Info; int32 Item; int32 Count; int32 Lvl; TArray<int32> Price; };

namespace Kop
{
	constexpr float Cell = 120.f;           // policko dvorku
	constexpr float Floor1 = -900.f, Floor2 = -2000.f;
	const FVector Shaft(900, 0, 0);         // stred sachty
	constexpr float ShaftHalf = 190.f;

	// kod kousku: ruda | stupen<<4 (0 surova, 1 drcena, 2 ingot, 3 cisty ingot)
	inline EOre OreOf(uint8 C) { return EOre(C & 15); }
	inline int32 StageOf(uint8 C) { return C >> 4; }
	inline uint8 Code(EOre O, int32 Stage) { return uint8(O) | uint8(Stage << 4); }
	int32 Value(uint8 Code);
	FLinearColor OreColor(EOre O);
	FString ItemName(uint8 Code);
	const TArray<FShopRow>& Shop();
	const TCHAR* PickName(int32 L);
	const TCHAR* HeldName(int32 H);
	inline int32 BagCap(int32 L) { return 4 + L * 3; }
	inline int32 FloorOf(float Z) { return Z > -420 ? 0 : (Z > -1420 ? 1 : 2); }
	float FloorZ(int32 F);
	FVector CellPos(FIntPoint C);
	FIntPoint CellAt(FVector P);
	bool YardCell(FIntPoint C);
}

USTRUCT() struct FDigOp
{
	GENERATED_BODY()
	UPROPERTY() int16 X = 0;
	UPROPERTY() int16 Y = 0;
	UPROPERTY() int16 Z = 0;
	UPROPERTY() uint8 R = 0; // po 2 cm
	FVector Pos() const { return FVector(X, Y, Z); }
	float Rad() const { return R * 2.f; }
};

struct FNode { FVector Pos; EOre Ore; bool bVein; bool bBig; };

USTRUCT() struct FRide
{
	GENERATED_BODY()
	UPROPERTY() bool bOn = false;
	UPROPERTY() FVector From = FVector::ZeroVector;
	UPROPERTY() FVector To = FVector::ZeroVector;
	UPROPERTY() float Start = 0;
	UPROPERTY() float Dur = 1;
};

USTRUCT() struct FSavedMachine
{
	GENERATED_BODY()
	UPROPERTY() uint8 Kind = 0;
	UPROPERTY() uint8 Dir = 0;
	UPROPERTY() FVector Loc = FVector::ZeroVector;
	UPROPERTY() FRotator Rot = FRotator::ZeroRotator;
	UPROPERTY() int32 Node = -1;
	UPROPERTY() float Height = 0;
};

UCLASS() class UKopSave : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() int32 Seed = 0;
	UPROPERTY() TArray<FDigOp> Digs;
	UPROPERTY() TArray<uint8> Dead;
	UPROPERTY() int32 Money = 0;
	UPROPERTY() int32 Earned = 0;
	UPROPERTY() TArray<int32> Items;
	UPROPERTY() TArray<int32> Lvls;
	UPROPERTY() TArray<FSavedMachine> Machines;
	UPROPERTY() bool bFloor2 = false;
	UPROPERTY() bool bWon = false;
	UPROPERTY() FVector Cart = FVector::ZeroVector;
};

UCLASS() class UKopGameInstance : public UGameInstance
{
	GENERATED_BODY()
public:
	virtual void Init() override;
	UPROPERTY() USoundAttenuation* Atten = nullptr;
	FString NetError, PlayerName, LastIP;
	bool bLoad = false; // hostitel pokracuje v ulozene hre
	bool bLan = false;    // hostovat bez Steamu, jen pro stejnou sit
	virtual void Shutdown() override;
	bool SteamReady() const;
	FString MyCode() const;                        // staly kod hrace, z cisla jeho Steam uctu
	static bool ReadCode(const FString& In, uint64& SteamId);
	static FString MakeCode(uint64 SteamId);
	void UseSteamDriver(bool bSteam);
	void Host(bool bContinue);
	void Join(const FString& IP);
	void SavePrefs();
	static bool HasSave();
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

// ---------------------------------------------------------------- teren

UCLASS() class AWorldGen : public AActor
{
	GENERATED_BODY()
public:
	AWorldGen();
	static constexpr int32 NX = 97, NY = 97, NZ = 73, CS = 16, CX = 6, CY = 6, CZ = 5;
	static constexpr float S = 50.f;
	const FVector Org = FVector(-2400, -2400, -2600);

	UPROPERTY(ReplicatedUsing = OnRep_Seed) int32 Seed = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Dead) TArray<uint8> Dead; // vykopane rudy
	bool bGenerated = false, bReady = false;
	TArray<float> D;          // kladne = skala
	TArray<FNode> Nodes;
	TArray<FDigOp> Ops;       // jen server

	void Generate(int32 InSeed);
	float Dens(FVector P) const;
	bool IsGround(FVector P) const { return Dens(P) > 0; }
	bool CanDig(FVector P) const;
	void ServerDig(FVector P, float R);
	void ApplyOps(const TArray<FDigOp>& In);
	int32 NodeAt(FVector O, FVector Dir, float MaxDist, float& OutDist) const;
	bool Alive(int32 i) const { return Nodes.IsValidIndex(i) && !(Dead.IsValidIndex(i) && Dead[i]); }
	void KillNode(int32 i);
	static AWorldGen* Get(const UObject* C);
	static FLinearColor RockColor(FVector P, float Nz);

	UFUNCTION(NetMulticast, Reliable) void MultiDig(FDigOp Op);
	UFUNCTION() void OnRep_Seed();
	UFUNCTION() void OnRep_Dead();
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

private:
	int32 Ix(int32 x, int32 y, int32 z) const { return x + NX * (y + NY * z); }
	float BaseDens(FVector P) const;
	void ApplyOp(const FDigOp& Op);
	void BuildChunk(int32 c, bool bAsync);
	void BuildDecor();
	void BuildNodes();
	TSet<int32> Dirty;
	UPROPERTY() TArray<UProceduralMeshComponent*> Chunks;
	UPROPERTY() TArray<UProceduralMeshComponent*> NodeMesh;
	UPROPERTY() TArray<USceneComponent*> Clouds;
	UPROPERTY() UDirectionalLightComponent* Sun;
	UPROPERTY() UDirectionalLightComponent* Fill;
	UPROPERTY() USkyLightComponent* Sky;
	UPROPERTY() USkyAtmosphereComponent* Atmo;
	UPROPERTY() UExponentialHeightFogComponent* Fog;
	UPROPERTY() UPostProcessComponent* Post;
	UPROPERTY() TArray<UBoxComponent*> Walls;
	float Outdoor = 1;
};

// ---------------------------------------------------------------- veci

UCLASS() class AItem : public AActor
{
	GENERATED_BODY()
public:
	AItem();
	UPROPERTY(ReplicatedUsing = OnRep_Code) uint8 Code = 255;
	UPROPERTY(ReplicatedUsing = OnRep_Ride) FRide Ride;
	UPROPERTY() USphereComponent* Body;
	UPROPERTY() UProceduralMeshComponent* Vis = nullptr;
	float Loose = 0;
	void StartRide(FVector From, FVector To, float Dur);
	void SetFree(FVector Vel);
	bool RideDone() const;
	static void Model(FKit& K, uint8 Code, float Scale = 1);
	static AItem* Spawn(UWorld* W, uint8 Code, FVector Loc, FVector Vel);
	UFUNCTION() void OnRep_Code();
	UFUNCTION() void OnRep_Ride();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

// Velky kus rudy: jeden ho sotva odtahne, ve dvou to jde.
UCLASS() class ABigOre : public AActor
{
	GENERATED_BODY()
public:
	ABigOre();
	UPROPERTY(ReplicatedUsing = OnRep_Ore) EOre Ore = EOre::Coal;
	UPROPERTY(Replicated) TArray<AKopChar*> Holders;
	UPROPERTY() USphereComponent* Body;
	bool bVis = false;
	float Fall = 0;
	UFUNCTION() void OnRep_Ore();
	void Toggle(AKopChar* C);
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

UCLASS() class ACart : public AActor
{
	GENERATED_BODY()
public:
	ACart();
	static constexpr int32 Cap = 24;
	UPROPERTY(ReplicatedUsing = OnRep_Load) TArray<uint8> Load;
	UPROPERTY(Replicated) AKopChar* Holder = nullptr;
	UPROPERTY() UBoxComponent* Body;
	UPROPERTY() TArray<UProceduralMeshComponent*> LoadVis;
	UPROPERTY() TArray<UProceduralMeshComponent*> Wheels;
	FVector Vel = FVector::ZeroVector, LastLoc = FVector::ZeroVector;
	float Unload = 0;
	void Spill();
	UFUNCTION() void OnRep_Load();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

UCLASS() class ATnt : public AActor
{
	GENERATED_BODY()
public:
	ATnt();
	UPROPERTY() USphereComponent* Body;
	float Fuse = 3;
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
};

UCLASS() class ALift : public AActor
{
	GENERATED_BODY()
public:
	ALift();
	UPROPERTY(Replicated) int32 Target = 0;
	UPROPERTY(Replicated) float FromZ = 0;
	UPROPERTY(Replicated) float StartT = -100;
	UPROPERTY() UBoxComponent* Plate;
	UPROPERTY() UProceduralMeshComponent* Wheel = nullptr;
	float ZNow() const;
	bool Moving() const;
	void Go(int32 Floor); // server
	bool Has(const AActor* A) const;
	static ALift* Get(const UObject* C);
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

UCLASS() class AMachine : public AActor
{
	GENERATED_BODY()
public:
	AMachine();
	UPROPERTY(Replicated) EKind Kind = EKind::Belt;
	UPROPERTY(Replicated) uint8 Dir = 0;
	UPROPERTY(Replicated) int32 Node = -1;
	UPROPERTY(Replicated) float Height = 330;
	UPROPERTY(ReplicatedUsing = OnRep_Rubble) uint8 Rubble = 0; // zasypany vrtak
	UPROPERTY(Replicated) uint8 Hp = 3;
	UPROPERTY(Replicated) uint8 Fuel = 0;
	UPROPERTY(Replicated) bool bWorking = false;
	UPROPERTY() UBoxComponent* Box;
	UPROPERTY() USceneComponent* Vis;
	UPROPERTY() TArray<UProceduralMeshComponent*> Mov;
	UPROPERTY() UProceduralMeshComponent* RubbleVis = nullptr;
	UPROPERTY() UPointLightComponent* Light = nullptr;
	UPROPERTY() UMaterialInstanceDynamic* GlowMid = nullptr;
	UPROPERTY() TArray<AItem*> In;
	TArray<uint8> Out;
	float Work = 0, Anim = 0, FxT = 0;
	bool bBuilt = false, bFixed = false;

	FIntPoint CellXY() const { return Kop::CellAt(GetActorLocation()); }
	FIntPoint Front() const;
	bool Accepts(const AMachine* From) const;
	void Take(AItem* I);
	bool Push(uint8 Code);              // vyhodit hotovy kousek pred sebe
	bool OnGrid() const;
	static void Model(FKit& K, EKind Kind, float Height);
	static bool Part(FKit& M, EKind Kind, int32 I, FVector& At); // pohyblive casti
	static void Full(FKit& K, EKind Kind, float Height);         // model i s nimi
	static AMachine* Spawn(UWorld* W, EKind Kind, FVector Loc, FRotator Rot, uint8 Dir, int32 Node = -1, float Height = 330);
	FString Label() const;
	UFUNCTION() void OnRep_Rubble();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type R) override;
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
private:
	void ServerTick(float Dt);
	void Build();
};

// ---------------------------------------------------------------- hra

UCLASS() class AKopState : public AGameStateBase
{
	GENERATED_BODY()
public:
	AKopState();
	UPROPERTY(Replicated) int32 Money = 0;
	UPROPERTY(Replicated) int32 Earned = 0;
	UPROPERTY(Replicated) TArray<int32> Items;
	UPROPERTY(Replicated) TArray<int32> Lvls;
	UPROPERTY(Replicated) bool bFloor2 = false;
	UPROPERTY(Replicated) bool bWon = false;
	UPROPERTY(Replicated) FString Alarm;
	int32 Lvl(ELvl L) const { return Lvls.IsValidIndex(int32(L)) ? Lvls[int32(L)] : 0; }
	static AKopState* Get(const UObject* C);
	UFUNCTION(NetMulticast, Reliable) void MultiToast(const FString& Msg, uint8 Tone);
	UFUNCTION(NetMulticast, Unreliable) void MultiSfx(FName Snd, FVector_NetQuantize Loc, float Vol, float Pitch);
	UFUNCTION(NetMulticast, Unreliable) void MultiDebris(FVector_NetQuantize Loc, FLinearColor Col, uint8 Count, float Size);
	UFUNCTION(NetMulticast, Reliable) void MultiBoom(FVector_NetQuantize Loc);
	UFUNCTION(NetMulticast, Reliable) void MultiCave(FVector_NetQuantize Loc, uint8 Phase);
	UFUNCTION(NetMulticast, Unreliable) void MultiPop(FVector_NetQuantize Loc, const FString& Msg, FLinearColor Col);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

struct FHoist { uint8 Code; float Ready; };

UCLASS() class AKopGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AKopGameMode();
	UPROPERTY() AWorldGen* World = nullptr;
	UPROPERTY() AMachine* Outlet = nullptr;
	TMap<FIntPoint, TWeakObjectPtr<AMachine>> Grid;
	TArray<FHoist> Hoist;
	float HoistT = 0, CaveT = 45, SaveT = 0, StepT = 0;
	bool bMenu = false;
	FVector CaveAt = FVector::ZeroVector;
	float CaveFall = 0;
	int32 NextColor = 0;

	static AKopGameMode* Get(const UObject* C);
	AMachine* At(FIntPoint C) const;
	void SendUp(uint8 Code, float Delay);
	void Earn(int32 V, FVector Loc);
	bool Buy(int32 Row, class AKopPC* PC);
	bool Place(AKopChar* C, EKind Kind, FVector O, FVector Dir, uint8 Rot);
	void Explode(FVector P, AKopChar* By);
	void StartCave(FVector P);
	void DropCave();
	void Save();
	virtual void InitGameState() override;
	virtual void StartPlay() override;
	virtual void RestartPlayer(AController* C) override;
	virtual FString InitNewPlayer(APlayerController* PC, const FUniqueNetIdRepl& Id, const FString& Options, const FString& Portal) override;
	virtual void Logout(AController* C) override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& Id, FString& Error) override;
	virtual void Tick(float Dt) override;
private:
	UPROPERTY() UKopSave* Loaded = nullptr;
};

// Misto, kam by se vec postavila; stejny vypocet pro ducha u klienta i overeni na serveru.
struct FSpot { bool bOk = false; bool bShow = false; FVector Loc = FVector::ZeroVector; FRotator Rot = FRotator::ZeroRotator; int32 Node = -1; float Height = 330; FString Why; };
FSpot FindSpot(const AKopChar* C, EKind Kind, FVector O, FVector Dir, uint8 Rot);

UCLASS() class AKopChar : public ACharacter
{
	GENERATED_BODY()
public:
	AKopChar();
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
	UPROPERTY() TArray<UProceduralMeshComponent*> BagVis;
	UPROPERTY() UStaticMeshComponent* GhostArrow;
	UPROPERTY() UProceduralMeshComponent* GhostVis = nullptr;
	UPROPERTY() UMaterialInstanceDynamic* GhostMid = nullptr;
	UPROPERTY() UMaterialInstanceDynamic* ArrowMid = nullptr;
	int32 GhostKind = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Bag) TArray<uint8> Bag;
	UPROPERTY(Replicated) float Hp = 100;
	UPROPERTY(ReplicatedUsing = OnRep_Color) int32 ColorIx = -1;
	UPROPERTY(Replicated) float Slow = 1;

	int32 Held = 0;                       // 0 krumpac, 1..7 vec
	uint8 PlaceDir = 0;
	bool bFire = false;
	float SwingT = 9, LastSwing = -9, ScanT = -99, StepDist = 0, SrvSwing = -9, NopeT = -9, Close = 1, BubbleT = -99, Shake = 0;
	int32 SwingN = 0, PickBuilt = -1;
	TMap<int32, int32> NodeHits;
	FString Bubble;
	FString Hint;
	FSpot Spot;
	bool bBuilt = false;

	AKopState* GS() const { return AKopState::Get(this); }
	void Fire(bool bDown);
	void Interact();
	void Select(int32 Dlt);
	void Rotate() { PlaceDir = (PlaceDir + 1) & 3; }
	void Scan();
	AActor* Look(float Dist = 330) const;
	void Hurt(float Dmg, const FString& Why);
	void Knock(FVector V);
	bool AddBag(uint8 Code);
	void DropAll();

	UFUNCTION(Server, Reliable) void ServerSwing(FVector_NetQuantize O, FVector_NetQuantizeNormal Dir);
	UFUNCTION(Server, Reliable) void ServerPlace(EKind Kind, FVector_NetQuantize O, FVector_NetQuantizeNormal Dir, uint8 Rot);
	UFUNCTION(Server, Reliable) void ServerInteract(AActor* A);
	UFUNCTION(Server, Reliable) void ServerThrow(FVector_NetQuantizeNormal Dir);
	UFUNCTION(Server, Reliable) void ServerRemove(AMachine* M);
	UFUNCTION(Server, Reliable) void ServerShout();
	UFUNCTION(Server, Reliable) void ServerLift(int32 Dlt);
	UFUNCTION(NetMulticast, Unreliable) void MultiSwing();
	UFUNCTION(NetMulticast, Reliable) void MultiShout(uint8 Line);
	UFUNCTION() void OnRep_Bag();
	UFUNCTION() void OnRep_Color();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
private:
	void BuildBody();
	void BuildPick();
	void LocalTick(float Dt);
};

UCLASS() class AKopPC : public APlayerController
{
	GENERATED_BODY()
public:
	AKopPC();
	int32 SnapSent = -1, SnapGot = 0;
	bool bAsked = false;
	TSharedPtr<SWidget> Menu;
	int32 MenuKind = 0; // 1 obchod, 2 pauza, 3 hlavni menu
	AKopChar* Ch() const { return Cast<AKopChar>(GetPawn()); }

	void OpenMenu(int32 Kind);
	void CloseMenu();
	void Leave();
	UFUNCTION(Server, Reliable) void ServerAskWorld();
	UFUNCTION(Client, Reliable) void ClientOps(const TArray<FDigOp>& Ops, bool bLast);
	UFUNCTION(Client, Reliable) void ClientToast(const FString& Msg, uint8 Tone);
	UFUNCTION(Client, Reliable) void ClientOpenShop();
	UFUNCTION(Server, Reliable) void ServerBuy(int32 Row);
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type R) override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float Dt) override;
private:
	void KSel(int32 i);
	TSharedRef<SWidget> MainMenu();
	TSharedRef<SWidget> ShopMenu();
	TSharedRef<SWidget> PauseMenu();
	void BotTick(float Dt);
	float BotT = 0, BotShotT = 0;
	int32 BotStep = 0;
};

struct FToast { FString Msg; uint8 Tone; float T; };
struct FPop { FString Msg; FVector Loc; FLinearColor Col; float T; };

UCLASS() class AKopHUD : public AHUD
{
	GENERATED_BODY()
public:
	TArray<FToast> Toasts;
	TArray<FPop> Pops;
	virtual void DrawHUD() override;
	static AKopHUD* Get(const UObject* C);
	void Toast(const FString& M, uint8 Tone);
private:
	float U = 1;
	FVector2D Text(const FString& S, float X, float Y, int32 Size, FLinearColor Col, float Align = 0, bool bBold = true);
	void Icon(int32 Key, float X, float Y, float Size, float Bright);
	struct FIcon { TArray<FVector2D> P; TArray<FLinearColor> C; };
	TMap<int32, FIcon> Icons;
	void Panel(float X, float Y, float W, float H, FLinearColor Col);
	bool Project3(FVector P, FVector2D& O) const;
	FString Goal(const AKopState* G) const;
};
