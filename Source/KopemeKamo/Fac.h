// The factory race: two halls, one market, one way out each.
#pragma once
#include "Kop.h"
#include "Hall.h"
#include "Fac.generated.h"

class SBox; class SScrollBox;

UCLASS() class UFacSave : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() TArray<uint32> East;
	UPROPERTY() TArray<uint32> West;
	UPROPERTY() TArray<uint32> Trade;
	UPROPERTY() int32 Seconds = 0;
	UPROPERTY() int32 Winner = -1;
	UPROPERTY() int32 EastWins = 0;
	UPROPERTY() int32 WestWins = 0;
	UPROPERTY() int64 Revision = 0;
	bool Valid() const;
};

UCLASS() class AFacState : public AGameStateBase
{
	GENERATED_BODY()
public:
	static AFacState* Get(const UObject* C) { return C && C->GetWorld() ? C->GetWorld()->GetGameState<AFacState>() : nullptr; }
	UPROPERTY(Replicated) AKopHall* East = nullptr;
	UPROPERTY(Replicated) AKopHall* West = nullptr;
	UPROPERTY(Replicated) bool bSolo = false;
	UPROPERTY(Replicated) int32 Winner = -1;
	UPROPERTY(Replicated) int32 Seconds = 0;
	UPROPERTY(Replicated) int32 Votes = 0;
	UPROPERTY(Replicated) int32 EastWins = 0;
	UPROPERTY(Replicated) int32 WestWins = 0;
	UPROPERTY(ReplicatedUsing=OnTrade) TArray<uint32> Trade;
	Factory::Market M;
	AKopHall* Hall(int Team) const { return Team ? West : East; }
	Factory::Pair Both() const { return { { &East->P, &West->P } }; }
	void SendTrade();
	UFUNCTION() void OnTrade() { if (!HasAuthority()) Hall::Read(M,Trade); }
	UFUNCTION(NetMulticast, Reliable) void MultiToast(const FString& Msg, uint8 Tone);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

UCLASS() class AFacMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AFacMode();
	static AFacMode* Get(const UObject* C) { return C && C->GetWorld() ? C->GetWorld()->GetAuthGameMode<AFacMode>() : nullptr; }
	bool Save();
	void NewRace(bool bSame = false);        // bSame = the same mountain once more, to beat the own time
	virtual void InitGameState() override;
	virtual void RestartPlayer(AController* C) override;
	virtual FString InitNewPlayer(APlayerController* PC, const FUniqueNetIdRepl& Id, const FString& Options, const FString& Portal) override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& Id, FString& Error) override;
	virtual void Tick(float Dt) override;
private:
	void Place(APawn* P, int Team);
	float SaveT = 0, Second = 0, TradeT = 0, Clock = 0;
};

UCLASS() class AFacChar : public AKopChar
{
	GENERATED_BODY()
public:
	virtual void Tick(float Dt) override;
	FVector Eye() const { return GetActorLocation() + FVector(0,0,60); }
	int Aimed(double Reach) const;
};

UCLASS() class AFacPC : public AKopPC
{
	GENERATED_BODY()
public:
	AFacChar* Me() const { return Cast<AFacChar>(GetPawn()); }
	AKopHall* MyHall() const;
	int32 BuildKind = 0, Dir = 0;
	int32 PickBot = -1, PickStage = 0, PickFrom = -1; // choosing in the world where a robot works
	int32 Selected = -1;                              // machine whose window is open
	static constexpr int Hotbar[9] = { Factory::Belt, Factory::Extractor, Factory::Furnace, Factory::Assembler, Factory::Chest, Factory::Splitter, Factory::Sorter, Factory::Tunnel, Factory::Generator };
	void Do(uint8 Op, int32 I, int32 A = 0, int32 B = 0, int32 C = 0);
	bool CanBuild(int32 I) const;
	UFUNCTION(Server, Reliable) void ServerOp(uint8 Op, int32 I, int32 A, int32 B, int32 C);
	// 0 post, 1 accept, 2 cancel or refuse, 3 counter-offer, 4 end a contract, 5 help with the rock fall, 6 vote for a new race, 7 the same mountain again (alone only)
	UFUNCTION(Server, Reliable) void ServerTrade(uint8 What, int32 Id, const TArray<int32>& Offer);
	virtual void Leave() override;
	virtual void EndPlay(const EEndPlayReason::Type R) override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float Dt) override;
	void FacBot(float Dt);
	void Film(float Dt);                              // the trailer
	friend class FFacBook;                            // draws the windows
	static const TCHAR* const MomentName[Factory::NumMoments];
	static float* Best();                             // own record, moment by moment; 0 = none yet
	int32 Shown = Factory::Stone;                     // goods chosen in the store
protected:
	virtual TSharedRef<SWidget> BuildMenu(int32 Kind) override;
private:
	bool Near(int32 I, double Reach) const;
	void Drag();
	void Place(int32 I, int32 K, int32 Turn);
	void Use();
	void PickTile();
	void News();
	void Watch(float Dt);                             // tells when anybody reaches a milestone
	void SendProbe();
	bool Told[2][Factory::NumMoments] = {};
	float WatchT = -3;
	TSharedRef<SWidget> FacPause();
	Factory::Offer Draft;
	int32 DraftFor = 0;
	int32 Last = -1;
	bool bHeld = false;
	float SrvMine = 0, Look = 0;
	uint32 Seen = 0;
	TSharedPtr<SScrollBox> Content;
};

UCLASS() class AFacHUD : public AKopHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
	FString Advised;                       // the last advice
private:
	void Img(int32 Id, float X, float Y, float Size, float Alpha = 1);
	void Plate(float X, float Y, float W, float H, bool bOn = false);
	float AskAt = 0;
};
