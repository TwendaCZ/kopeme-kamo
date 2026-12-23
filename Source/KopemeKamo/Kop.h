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
#include "Kop.generated.h"

class UBoxComponent; class USphereComponent; class UProceduralMeshComponent; class UCameraComponent;
class USpotLightComponent; class UPointLightComponent; class UDirectionalLightComponent; class USkyLightComponent;
class USkyAtmosphereComponent; class UExponentialHeightFogComponent; class UPostProcessComponent; class UMaterialInstanceDynamic;
class UStaticMeshComponent; class USoundAttenuation; class SWidget;
class AKopChar;

USTRUCT()
struct FMountainClod
{
	GENERATED_BODY()
	UPROPERTY() FVector Pos = FVector::ZeroVector;
	UPROPERTY() int64 Value = 0;
	UPROPERTY() int32 Carrier = -1;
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

	FMountainRun() { Levels.SetNumZeroed(4); }
	bool Valid() const
	{
		if (Levels.Num() != 4 || Dug < 0 || Dug > Mountain::Goal || Escapes < 0 || Cash < 0 || Cash > Dug) return false;
		for (int i=0; i<4; ++i) if (Levels[i]<0 || Levels[i]>Mountain::Limit(i)) return false;
		return Dirt.Num() <= Mountain::MaxLoose && Cuts.Num() <= 12;
	}
	int64 Power() const { return Mountain::Power(Levels[0], Escapes); }
	int Capacity() const { return Mountain::Capacity(Levels[1]); }
	int Bag(int32 Id, int64* Value = nullptr) const;
	int Nearest(FVector P) const;
	bool Outside() const { return Dug == Mountain::Goal; }
};

UCLASS() class UKopSave : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() FMountainRun Run;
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

UCLASS() class AKopState : public AGameStateBase
{
	GENERATED_BODY()
public:
	UPROPERTY(ReplicatedUsing=Refresh) FMountainRun Run;
	UPROPERTY() UBoxComponent* Face = nullptr;
	UPROPERTY() TArray<UProceduralMeshComponent*> Pieces;
	UPROPERTY() TArray<UProceduralMeshComponent*> Stones;
	UPROPERTY() USceneComponent* Cave = nullptr;
	virtual void BeginPlay() override;
	UFUNCTION() void Refresh();
	void Changed();
	static AKopState* Get(const UObject* C);
	UFUNCTION(NetMulticast, Reliable) void MultiToast(const FString& Msg, uint8 Tone);
	UFUNCTION(NetMulticast, Unreliable) void MultiSfx(FName Snd, FVector_NetQuantize Loc, float Vol, float Pitch);
	UFUNCTION(NetMulticast, Unreliable) void MultiDebris(FVector_NetQuantize Loc, FLinearColor Col, uint8 Count, float Size);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

UCLASS() class AKopGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AKopGameMode();
	bool bMenu = false;
	float SaveT = 0;
	int32 NextColor = 0;
	static AKopGameMode* Get(const UObject* C);
	void Save();
	virtual void InitGameState() override;
	virtual void RestartPlayer(AController* C) override;
	virtual FString InitNewPlayer(APlayerController* PC, const FUniqueNetIdRepl& Id, const FString& Options, const FString& Portal) override;
	virtual void Logout(AController* C) override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& Id, FString& Error) override;
	virtual void Tick(float Dt) override;
};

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
	UPROPERTY(ReplicatedUsing = OnRep_Color) int32 ColorIx = -1;
	bool bBuilt = false, bFire = false;
	float SwingT = 9, LastSwing = -9, StepDist = 0, SrvSwing = -9, Close = 1, Shake = 0;
	int32 PickBuilt = -1;
	void BuildBody();
	void BuildPick();
	void LocalTick(float Dt);
	bool AtCounter() const;
	bool CanDig(const FMountainRun& Run) const;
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
	static AKopHUD* Get(const UObject* C);
	void Toast(const FString& M, uint8 Tone);
private:
	float U = 1;
	FVector2D Text(const FString& S, float X, float Y, int32 Size, FLinearColor Col, float Align = 0, bool bBold = true);
	void Panel(float X, float Y, float W, float H, FLinearColor Col);
};
