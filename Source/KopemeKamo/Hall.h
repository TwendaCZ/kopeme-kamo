// The factory hall of one player: the world around Factory::Plant.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Factory.h"
#include "Hall.generated.h"

class UBoxComponent; class UProceduralMeshComponent; class USceneComponent; class UPointLightComponent; class USpotLightComponent;
struct FKit;

namespace Hall
{
	constexpr double Cell = 150, Top = 460;  // size of a tile, height of the cave
	inline FVector Origin(int Team) { return FVector(0, 20000 + Team*9000, 0); }
	inline FVector Center(int I) { return FVector((I%Factory::Wide+.5)*Cell, (I/Factory::Wide+.5)*Cell, 0); }
	extern const TCHAR* ItemName[Factory::NumItems];
	extern const TCHAR* KindName[Factory::NumKinds];
	extern const TCHAR* LayerName[Factory::Phases];
	FLinearColor ItemColor(int Item);
	void ItemModel(FKit& K, int Item);
	void Model(FKit& K, const Factory::Tile& T, bool bBit = true);
	void BotModel(FKit& K, int Job);
	void BitModel(FKit& K);
	// Everything a player can do to a hall. The same call runs on the host and, ahead of it, on the guest's screen.
	enum Op : uint8 { Build, Remove, Recipe, Mine, Drop, Pick, Repair, Blast, Research, Choose, BuyBot, Assign, Later, Limit, Seek, Touch, Mark, MarkBlock };
	// Snapshots travel as whole words, a replicated array of bytes would be too long.
	TArray<uint32> Words(const std::vector<uint8_t>& Bytes);
	TArray<uint32> Pack(const std::vector<uint8_t>& Bytes);  // the same squeezed, for the network
	bool Unpack(Factory::Plant& Into, const TArray<uint32>& In);
	template<class T> bool Read(T& Into, const TArray<uint32>& In)
	{
		return In.Num() > 1 && In[0] <= uint32(In.Num()-1)*4 && Into.Load(reinterpret_cast<const uint8*>(In.GetData()+1),In[0]);
	}
}

UCLASS() class AKopHall : public AActor
{
	GENERATED_BODY()
public:
	AKopHall();
	UPROPERTY(Replicated) int32 Team = 0;
	UPROPERTY(Replicated) bool bRun = false;
	// Both machines run the same rules. The host's whole state arrives regularly and settles any difference.
	UPROPERTY(ReplicatedUsing=OnSnap) TArray<uint32> Snap;
	TUniquePtr<Factory::Plant> Own = MakeUnique<Factory::Plant>(); // the engine refuses objects over 64 KB
	Factory::Plant& P = *Own;
	float Rate[Factory::NumItems] = {};     // made per minute
	double LastEdit = -9;

	void NewGame(uint32 Seed);             // both halls get the same mountain
	bool Edit(uint8 Op, int32 I, int32 A = 0, int32 B = 0, int32 C = 0);
	void Send() { Sync = 9; }
	int CellAt(FVector World) const;       // -1 outside
	int Aimed(FVector Eye, FVector Look, double Reach) const;
	void Ghost(int I, int Kind, int Dir, bool bOk); // local preview, -1 hides it
	int32 Heard[8] = {};                   // how often each sound of the hall played, for the test
	int32 Stones() const { return Rubble; }
	bool Ready() const { return bRoom; }
	bool OreShown() const { return OreMesh != nullptr; }
	uint32 OreLook() const { return OreKey; }
	UFUNCTION() void OnSnap();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

private:
	void BuildRoom();
	void ShowRock();                       // walls, floor and ceiling of what has been dug out
	void BuildChunk(int32 C);
	void ShowLamps();
	FVector HeadAt() const { return FVector((P.Head+1)*Hall::Cell-20,(Factory::MidY+.5)*Hall::Cell,230); }
	void ShowTiles();
	void ShowLoads();
	void ShowWork(float Dt);               // drills turn, fires glow, chimneys smoke
	void ShowBots(float Dt);
	void ShowPlans();
	void ShowOre();
	void Listen(float Dt);                 // the nearest machine of each kind, robots, goods sold and delivered
	float Next[8] = {};
	int32 Sold = 0, Fed = 0;
	void ShowTrouble(float Dt);            // smoking broken machines and the rock fall
	TArray<uint8> Seen;                    // what each tile looks like as a part of the mountain
	TSet<int32> Dirty;                     // pieces of the mountain to be drawn again
	TMap<int32,int32> LampAt;
	float LampT = 0;
	UPROPERTY() TArray<UProceduralMeshComponent*> Faces;
	UPROPERTY() TArray<UProceduralMeshComponent*> Decor;
	UPROPERTY() TMap<int32,UProceduralMeshComponent*> Bulbs;
	UPROPERTY() TMap<int32,UPointLightComponent*> Fills;
	UPROPERTY() TMap<int32,USpotLightComponent*> Beams;
	UPROPERTY() USceneComponent* HeadRoot = nullptr;
	float Clock = 0, Sync = 0, Minute = 0;
	double LastSnap = -99;
	bool bRoom = false;
	int32 GhostKey = -1;
	uint32 PlanKey = 0;
	bool bOpen = false;
	uint32 OreKey = 0, AlarmKey = 0;
	int32 Rubble = 0;                      // how many stones of the rock fall still lie on the cutter
	float Smoke = 0;
	UPROPERTY() UProceduralMeshComponent* OreMesh = nullptr;
	UPROPERTY() UProceduralMeshComponent* Alarm = nullptr;
	UPROPERTY() UProceduralMeshComponent* Fallen = nullptr;
	UPROPERTY() UProceduralMeshComponent* Planned = nullptr;
	UPROPERTY() UProceduralMeshComponent* Daylight = nullptr;
	UPROPERTY() UPointLightComponent* Sun = nullptr;
	UPROPERTY() USceneComponent* Root = nullptr;
	UPROPERTY() TArray<UProceduralMeshComponent*> Tiles;
	UPROPERTY() TArray<UBoxComponent*> Solid;
	UPROPERTY() TMap<int32,UProceduralMeshComponent*> Bits;    // turning parts of drills
	UPROPERTY() TMap<int32,UPointLightComponent*> Fires;       // glow of furnaces and generators
	UPROPERTY() UProceduralMeshComponent* Preview = nullptr;
	UPROPERTY() UProceduralMeshComponent* Cutter = nullptr;
	UPROPERTY() TArray<UProceduralMeshComponent*> Loads;
	UPROPERTY() TArray<UProceduralMeshComponent*> Robots;
	UPROPERTY() TArray<UProceduralMeshComponent*> Cargo;
	TArray<uint8> LoadItem, CargoItem, BotLook;
	uint32 Shown[Factory::Wide*Factory::High] = {};
};
