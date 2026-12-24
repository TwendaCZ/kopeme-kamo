#include "Hall.h"
#include "Fac.h"
#include "Kit.h"
#include "Misc/Compression.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Net/UnrealNetwork.h"
#include "ProceduralMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SpotLightComponent.h"

using namespace Factory;

// Everything in the hall is made of worn painted metal.
static UProceduralMeshComponent* Put(AActor* Owner, USceneComponent* Parent, const FKit& K, FVector At = FVector::ZeroVector) { return Kop::Make(Owner,Parent,K,At,TEXT("M_Machine")); }

namespace Hall
{
const TCHAR* ItemName[NumItems] = { TEXT(""), TEXT("Kámen"), TEXT("Železná ruda"), TEXT("Uhlí"), TEXT("Měděná ruda"), TEXT("Krystal"), TEXT("Železo"), TEXT("Měď"), TEXT("Ocel"), TEXT("Cihla"),
	TEXT("Drát"), TEXT("Ozubené kolo"), TEXT("Obvod"), TEXT("Motor"), TEXT("Výztuž"), TEXT("Vrtná hlava"), TEXT("Nálož") };
const TCHAR* KindName[NumKinds] = { TEXT(""), TEXT("Dopravník"), TEXT("Rozdělovač"), TEXT("Třídič"), TEXT("Vrták"), TEXT("Pec"), TEXT("Montážní stroj"), TEXT("Sklad"), TEXT("Výkup"), TEXT("Razicí štít"), TEXT("Generátor"), TEXT("Skála"), TEXT("Podzemní pás"), TEXT("Nález") };
const TCHAR* LayerName[Phases] = { TEXT("Hlína a kamení"), TEXT("Měděná žíla"), TEXT("Drolivá skála"), TEXT("Ametystová dutina"), TEXT("Ledový křemen"), TEXT("Rudý granát"), TEXT("Horský křišťál") };

TArray<uint32> Words(const std::vector<uint8_t>& Bytes)
{
	TArray<uint32> Out;
	Out.SetNumZeroed(1+(int32(Bytes.size())+3)/4);
	Out[0] = uint32(Bytes.size());
	FMemory::Memcpy(Out.GetData()+1,Bytes.data(),Bytes.size());
	return Out;
}

TArray<uint32> Pack(const std::vector<uint8_t>& Bytes)
{
	int32 Size = FCompression::CompressMemoryBound(NAME_Zlib,int32(Bytes.size()));
	TArray<uint32> Out;
	Out.SetNumZeroed(2+(Size+3)/4);
	if (!FCompression::CompressMemory(NAME_Zlib,Out.GetData()+2,Size,Bytes.data(),int32(Bytes.size()))) return {};
	Out[0] = uint32(Bytes.size());
	Out[1] = uint32(Size);
	Out.SetNum(2+(Size+3)/4);
	return Out;
}

bool Unpack(Plant& Into, const TArray<uint32>& In)
{
	if (In.Num() < 3 || In[0] < 1 || In[0] > 200000 || In[1] > uint32(In.Num()-2)*4) return false;
	std::vector<uint8_t> Bytes(In[0]);
	return FCompression::UncompressMemory(NAME_Zlib,Bytes.data(),int32(Bytes.size()),In.GetData()+2,int32(In[1])) && Into.Load(Bytes.data(),Bytes.size());
}

FLinearColor ItemColor(int I)
{
	static const FLinearColor C[NumItems] = { {0,0,0}, {.34f,.31f,.28f}, {.38f,.13f,.07f}, {.03f,.033f,.04f}, {.12f,.5f,.3f}, {.25f,.62f,1.f}, {.44f,.46f,.48f}, {.72f,.25f,.07f}, {.13f,.22f,.38f}, {.55f,.13f,.06f},
		{1.f,.5f,.15f}, {.7f,.68f,.55f}, {.05f,.55f,.2f}, {.95f,.5f,.03f}, {.2f,.3f,.42f}, {.2f,.85f,.95f}, {.8f,.05f,.03f} };
	return C[FMath::Clamp(I,0,NumItems-1)];
}

void ItemModel(FKit& K, int I)
{
	const FLinearColor C = ItemColor(I);
	switch (I)
	{
	case Crystal:
		for (int J=0; J<5; ++J) { const double A = J*72*PI/180, R = J ? .55 : 0; K.Paint(C*(.75f+.12f*J),.1f,.28f); const FVector Way = FVector(FMath::Cos(A)*R,FMath::Sin(A)*R,1).GetSafeNormal(); const float L = J ? 17 : 26; K.Cyl({0,0,0},7,8,L,6,false,Way).Cyl(Way*L,8,0,10,6,false,Way); }
		break;
	case Iron: case Copper: case Steel: // a stack of three ingots
		for (int J=0; J<3; ++J) for (int Q=0; Q<3; ++Q) K.At(FVector(0,J == 2 ? 0 : J*19-9.5,J == 2 ? 11 : 0)).Paint(C*(1-.08f*Q),.85f).Box({0,0,2.+Q*3.},{38.-Q*3,17.-Q*3,3.4},.6f);
		K.At();
		break;
	case Brick:
		for (int J=0; J<3; ++J) K.At(FVector(J == 2 ? 3 : 0,J == 2 ? 0 : J*17-8.5,J == 2 ? 12 : 0),FRotator(0,J == 2 ? 14 : 0,0)).Paint(C*(.85f+.15f*J)).Box({0,0,6},{34,15,11},1.5f).Paint(C*.45f).Box({0,0,11.6},{20,6,.8},0);
		K.At();
		break;
	case Wire:
		K.Paint(Kop::WoodDark*1.6f).Cyl({0,0,0},18,18,4,18).Cyl({0,0,20},18,18,4,18).Paint(Kop::Dark).Cyl({0,0,24},5,5,1,10);
		for (int J=0; J<5; ++J) K.Paint(C*(J%2 ? .8f : 1.f),.7f).Cyl({0,0,4.+J*3.2},14.5f,14.5f,3.2f,18);
		break;
	case Gear:
		K.Paint(C,.8f).Cyl({0,0,2},15,15,9,20).Paint(C*.6f,.8f).Cyl({0,0,10.5},10,10,1.5f,18).Paint(Kop::Dark).Cyl({0,0,11.5},4.5f,4.5f,1.5f,12);
		for (int J=0; J<10; ++J) K.At({0,0,6.5},FRotator(0,J*36,0)).Paint(C,.8f).Box({16.5,0,0},{7,5.5,9},1);
		K.At();
		break;
	case Circuit:
		K.Paint(C).Box({0,0,4},{38,30,3.5},.8f).Paint(Kop::Dark*1.6f).Box({-3,0,8},{14,14,5},1).Paint(Kop::Steel,.8f);
		for (int S : {-1,1}) for (int J=0; J<4; ++J) K.Box(FVector(-9+J*4,S*9,6.5),{1.6,5,1.5},0);
		K.Paint({.9f,.6f,.12f},.8f); for (int J=0; J<5; ++J) K.Box({17,J*5.-10,6},{5,2.6,.8},0);
		K.Paint(Kop::Red).Cyl({11,9,5},2.6f,2.6f,7,10).Paint({.1f,.3f,.8f}).Cyl({11,-9,5},3.2f,3.2f,9,10);
		break;
	case Motor:
		K.Paint(C,.4f).Cyl({-17,0,15},13,13,27,18,true,{1,0,0}).Paint(C*.55f,.4f);
		for (int J=0; J<8; ++J) K.At({-4,0,15},FRotator(0,0,J*45)).Box({0,13,0},{20,3,2.4},0);
		K.At().Paint(Kop::Dark*2,.5f).Cyl({10,0,15},10,8,4,16,true,{1,0,0}).Cyl({-20,0,15},11,13,4,16,true,{1,0,0}).Paint(Kop::Steel,.9f).Cyl({14,0,15},3.6f,3.6f,13,10,true,{1,0,0}).Paint(Kop::Dark*2,.5f).Box({-4,0,1.5},{24,22,3},.8f);
		break;
	case Brace:
		K.Paint(C,.8f).Box({0,0,3},{46,18,4},.8f).Box({0,0,23},{46,18,4},.8f).Box({0,0,13},{46,4,17},.4f).Paint(Kop::Yellow*.8f,.3f);
		for (int S : {-1,1}) K.Box(FVector(S*15,0,13),{6,17,16},.6f);
		break;
	case DrillBit:
		K.Paint(Kop::Steel*.8f,.85f).Cyl({-22,0,14},7,7,10,12,true,{1,0,0}).Cyl({-12,0,14},14,14,8,16,true,{1,0,0});
		for (int J=0; J<4; ++J) K.Paint(J%2 ? C : Kop::Steel,.6f,J%2 ? .12f : 0).Cyl(FVector(-4+J*7,0,14),13.5f-J*3.2f,11.f-J*3.2f,7,10,false,{1,0,0});
		break;
	case Charge:
		for (int J=0; J<3; ++J) K.Paint(C).Cyl(FVector(-16,J == 2 ? 0 : J*11-5.5,J == 2 ? 15.5 : 6),5.6f,5.6f,32,12,true,{1,0,0});
		K.Paint(Kop::Dark*1.8f).Box({-7,0,10},{4,25,21},1).Box({8,0,10},{4,25,21},1).Paint(Kop::Cream).Cyl({16,0,15.5},1,1,12,6,true,FVector(1,.2,.8).GetSafeNormal()).Paint({1.f,.5f,.05f},0,.9f).Ball({24.5,1.7,22},{2.4,2.4,2.4},8);
		break;
	default: // a heap of raw ore, with metal showing through
		for (int J=0; J<3; ++J) K.Paint((I == Stone || I == Coal ? C : FLinearColor(.2f,.17f,.15f))*(.85f+.18f*J),.05f).Rock(FVector(J == 2 ? 0 : J*17-9,J == 2 ? 3 : J*6-5,J == 2 ? 17 : 8),J == 2 ? FVector(12,11,10) : FVector(15,13,11),I*31+J*7+1);
		if (I == IronOre || I == CopperOre) for (int J=0; J<7; ++J) { const double A = J*.9; K.Paint(I == IronOre ? FLinearColor(.75f,.27f,.12f) : FLinearColor(.14f,.62f,.4f),.35f).Rock(FVector(FMath::Cos(A)*15,FMath::Sin(A)*11-2,9+(J%3)*7),{6,6,5},J*13+I); }
		break;
	}
}

// One flying robot. The colour of its coat says what it does.
void BotModel(FKit& K, int Does)
{
	const FLinearColor Coat = Does == Fix ? Kop::Red*.85f : Does == Make ? FLinearColor(.07f,.2f,.5f) : Does == Haul ? FLinearColor(.1f,.32f,.12f) : Does == Carry ? FLinearColor(.05f,.3f,.3f) : Does == Dig ? Kop::Yellow*.85f : Does == Bore ? FLinearColor(.5f,.13f,.02f) : FLinearColor(.35f,.36f,.36f);
	if (Does == Haul) K.Paint(Kop::Steel*.7f,.6f).Box({-6,0,-52},{70,60,5},1).Box({-6,31,-40},{70,4,26},1).Box({-6,-31,-40},{70,4,26},1).Box({-40,0,-40},{4,60,26},1);
	// Body: a coat over a steel belly, a face with two eyes.
	K.Paint(Coat,.35f).Box({-3,0,4},{56,46,26},8).Box({-6,0,19},{36,30,8},3).Paint(Kop::Steel*.55f,.7f).Box({-3,0,-11},{48,40,8},3).Paint(Kop::Cream*.8f,.1f).Box({-3,0,4},{57,8,27},1);
	K.Paint(Kop::Dark,.5f).Box({24,0,3},{10,36,18},4).Paint({.55f,.95f,.75f},0,1.1f).Ball({29,8,4},{3,4.5,5.5},10).Ball({29,-8,4},{3,4.5,5.5},10);
	K.Paint(Kop::Steel,.7f).Cyl({-16,10,22},1.2f,1.2f,18,6).Paint(Kop::Red,0,.7f).Ball({-16,10,41},{3,3,3},8);
	for (int A : {-1,1}) for (int S : {-1,1})
		K.At(FVector(A*20-3,S*24,14),FRotator(0,A*S*38,0)).Paint(Kop::Dark*2.2f,.5f).Box(FVector(0,S*12,0),{7,28,5},1).At().Paint(Kop::Steel*.7f,.7f).Cyl(FVector(A*27-3,S*46,10),4,4,12,10).Paint(Kop::Dark*1.5f,.3f).Cyl(FVector(A*27-3,S*46,21),19,19,1.5f,20).Paint(Coat,.35f).Cyl(FVector(A*27-3,S*46,17),21,21,2.5f,20);
	for (int S : {-1,1}) K.Paint(Kop::Dark*2,.5f).Box(FVector(6,S*13,-24),{5,5,22},1).Box(FVector(10,S*11,-35),{12,4,4},1);
	if (Does == Fix) K.Paint(Kop::Steel,.9f).Box({34,18,-18},{26,4,4},1).Cyl({47,18,-20},6,6,5,6,false);
	if (Does == Bore) for (int S : {-1,1}) K.Paint(Kop::Dark*2,.5f).Cyl(FVector(14,S*17,-14),9,9,16,10,true,{1,0,0}).Paint(Kop::Steel,.9f).Cyl(FVector(30,S*17,-14),12,0,30,8,false,{1,0,0});
	if (Does == Make) K.Paint(Kop::Yellow,.2f).Ball({-4,0,24},{20,18,10},14).Box({14,0,22},{12,26,2.5},1);
	if (Does == Dig) K.Paint(Kop::Steel,.9f).Cyl({30,0,-16},8,0,24,8,false,{1,0,0}).Paint(Kop::Dark*2,.5f).Cyl({16,0,-16},9,9,14,10,true,{1,0,0});
}

// The turning part of a drill has a mesh of its own.
void BitModel(FKit& K)
{
	K.Paint(Kop::Steel,.85f).Cyl({0,0,44},8,8,66,12);
	for (int J=0; J<9; ++J) K.At(FVector(0,0,82-J*9),FRotator(0,J*40,0)).Paint(J%2 ? Kop::Steel*.8f : Kop::Dark*3,.8f).Box({0,0,0},{46.-J*3.4,12,5},1);
	K.At().Paint(Kop::Steel*.9f,.9f).Cyl({0,0,12},12,1,16,8,false,{0,0,-1});
}
// Every machine faces +X, so its exit and direction are visible at first sight.
void Model(FKit& K, const Tile& T, bool bBit)
{
	using namespace Kop;
	const FLinearColor Enamel(.035f,.15f,.15f), Sun(.78f,.38f,.025f), Frame(.05f,.055f,.06f);
	auto Bolts = [&](double X, double Y, double Z, double Dx, double Dy) { for (int A : {-1,1}) for (int B : {-1,1}) K.Paint(Kop::Steel*.6f,.8f).Cyl(FVector(X+A*Dx,Y+B*Dy,Z),3.4f,3.4f,3,6,false); };
	auto Warn = [&](double Y, double Z, double Span) { for (int J=0; J<6; ++J) K.Paint(J%2 ? Frame : Sun,.2f).Box(FVector((J-2.5)*Span/6,Y,Z),{Span/6,3,8},0); };
	const FLinearColor Mint(.22f,1.f,.82f);
	auto Arrow = [&](double Z) { for (int S : {-1,1}) K.At(FVector(0,S*12,Z),FRotator(0,40*S,0)).Paint(Sun,0,.35f).Box({0,0,0},{8,32,2},0); K.At(); };
	auto Exit = [&] { K.Paint(Sun,.2f).Box({66,0,30},{16,54,10},2).Paint(Dark).Box({68,0,20},{14,44,12},1); };
	const bool bMade = (T.K == Furnace || T.K == Assembler) && T.Set;
	switch (T.K)
	{
	case Belt:
		K.Paint(Dark*1.3f).Box({0,0,25},{150,58,4},0);
		for (int J=0; J<5; ++J) K.Paint(Dark*2.2f).Box({J*30.-60,0,27.4},{3,56,.8},0);
		for (int S : {-1,1})
		{
			K.Paint(Enamel,.4f).Box(FVector(0,S*34,24),{150,7,15},1).Paint(Kop::Steel*.75f,.8f).Box(FVector(0,S*34,32.5),{150,8,2.5},0);
			for (int A : {-1,1}) K.Paint(Frame,.5f).Box(FVector(A*52,S*32,8),{9,8,18},1).Box(FVector(A*52,S*34,1.5),{18,16,3},.5f).Paint(Kop::Steel*.7f,.8f).Cyl(FVector(A*52,S*37.5,24),3.2f,3.2f,2.5f,8,true,FVector(0,S,0));
		}
		K.Paint(Kop::Steel*.4f,.7f).Cyl({-52,-31,18},6,6,62,10,true,{0,1,0}).Cyl({52,-31,18},6,6,62,10,true,{0,1,0});
		Arrow(27.8);
		break;
	case Splitter: case Sorter:
	{
		const FLinearColor Coat = T.K == Sorter ? FLinearColor(.3f,.06f,.03f) : Enamel;
		K.Paint(Frame,.5f).Box({0,0,5},{124,124,10},2).Paint(Coat,.4f).Box({0,0,17},{116,116,16},3).Paint(Dark*1.3f).Box({0,0,26},{100,100,3},0);
		for (int A : {-1,1}) for (int B : {-1,1}) K.Paint(Frame,.5f).Box(FVector(A*51,B*51,48),{11,11,48},1.5f).Paint(Kop::Steel*.7f,.8f).Box(FVector(A*51,B*51,30),{13,13,5},.5f);
		K.Paint(Coat,.4f).Box({0,0,73},{120,120,9},3).Paint(Kop::Steel*.5f,.7f).Box({0,0,78.5},{88,88,3},1);
		Bolts(0,0,77.5,53,53);
		if (T.K == Sorter && T.Set) { K.At({0,0,80}); ItemModel(K,T.Set); K.At(); }
		if (T.K == Splitter) for (int J=0; J<4; ++J) K.At({0,0,81},FRotator(0,J*90,0)).Paint(Sun,.1f,.12f).Cyl({22,0,0},11,0,20,3,false,{1,0,0});
		K.At();
		break;
	}
	case Extractor:
		// A derrick: four legs, cross bars, a motor on top.
		for (int A : {-1,1}) for (int B : {-1,1}) K.Paint(Sun,.3f).Cyl(FVector(A*56,B*56,0),6,5,136,4,false,FVector(-A*.24,-B*.24,1).GetSafeNormal()).Paint(Frame,.5f).Box(FVector(A*56,B*56,2.5),{22,22,5},1);
		for (int Z : {42,84}) { const double W = 56-Z*.24; for (int S : {-1,1}) K.Paint(Frame*1.4f,.5f).Box(FVector(0,S*W,Z),{W*2,4,5},.5f).Box(FVector(S*W,0,Z),{4,W*2,5},.5f); }
		K.Paint(Frame*1.3f,.5f).Box({0,0,124},{66,66,8},2).Paint(Enamel,.4f).Box({0,0,143},{54,48,32},5).Paint(Frame,.5f);
		for (int J=0; J<5; ++J) K.Box({J*8.-16,0,143},{3,51,24},0);
		K.Paint(Sun,.3f).Cyl({0,0,158},15,13,9,14).Paint(Kop::Steel*.7f,.8f).Cyl({0,0,106},13,13,18,12);
		K.Paint(Mint,0,.55f).Box({27.5,0,150},{2,18,5},0);
		if (bBit) BitModel(K);
		K.Paint(Frame,.5f).Box({54,0,26},{44,46,6},1).Paint(Sun,.3f);
		for (int S : {-1,1}) K.Box(FVector(54,S*24,31),{44,4,14},1);
		break;
	case Furnace:
		K.Paint(Frame,.5f).Box({0,0,6},{128,128,12},2);
		// Courses of brick, each a little different.
		for (int Z=0; Z<6; ++Z) K.Paint(FLinearColor(.24f,.075f,.035f)*(.8f+.25f*Hash(Z,1,2,5))).Box(FVector(0,0,20+Z*15.5),{114.-Z,114.-Z,15},1.6f);
		for (int Z=0; Z<6; ++Z) for (int J=-1; J<2; ++J) for (int S : {-1,1}) K.Paint(FLinearColor(.3f,.1f,.045f)*(.65f+.7f*Hash(Z,J,S,9))).Box(FVector(J*36+(Z%2)*12-6,S*57.5,20+Z*15.5),{33,3,12.5},1);
		for (int Z : {28,90}) K.Paint(Frame*1.2f,.6f).Box(FVector(0,0,Z),{120,121,7},1);
		K.Paint(Frame*1.4f,.6f).Box({0,0,114},{120,120,8},3);
		Bolts(0,0,117,50,50);
		K.Paint(Frame,.6f).Box({-59,0,44},{8,66,54},3).Paint({1.f,.2f,.02f},0,.22f).Box({-63,0,42},{3,46,36},2).Paint(Frame*1.5f,.6f);
		for (int J=-1; J<2; ++J) K.Box(FVector(-65.5,J*15,42),{3,3,38},0);
		K.Paint(Kop::Steel*.45f,.7f).Cyl({-26,28,117},19,16,84,16).Paint(Frame*1.6f,.6f).Cyl({-26,28,140},19.5f,19.5f,5,16).Cyl({-26,28,172},18.5f,18.5f,5,16).Cyl({-26,28,199},21,21,8,16);
		Exit();
		break;
	case Assembler:
		K.Paint(Frame,.5f).Box({0,0,6},{130,130,12},2).Paint(Enamel,.4f).Box({0,0,38},{122,122,54},5).Paint(Kop::Steel*.55f,.8f).Box({0,0,68},{112,112,7},1.5f);
		for (int S : {-1,1}) { K.Paint(Frame*1.3f,.5f).Box(FVector(0,S*61.5,40),{74,3,30},1.5f).Paint(Kop::Steel*.6f,.8f); for (int J=0; J<5; ++J) K.Box(FVector(J*13-26,S*63.4,40),{4,1.5,22},0); }
		for (int S : {-1,1}) Warn(S*62.5,61,112);
		// The press: two columns, a beam and a ram.
		for (int S : {-1,1}) K.Paint(Kop::Steel*.8f,.9f).Cyl(FVector(-36,S*38,70),6,6,74,12).Paint(Frame*1.4f,.5f).Cyl(FVector(-36,S*38,70),10,10,8,12);
		K.Paint(Sun,.3f).Box({-22,0,150},{58,102,20},4).Paint(Frame*1.3f,.5f).Box({-22,0,163},{34,40,10},2).Paint(Kop::Steel*.9f,.9f).Cyl({-8,0,141},9,9,26,14,true,{0,0,-1}).Paint(Frame*1.6f,.6f).Cyl({-8,0,115},17,17,7,14,true,{0,0,-1});
		K.Paint(Frame*1.4f,.5f).Box({-10,0,76},{44,44,9},2);
		K.Paint(Frame,.4f).Box({44,-46,86},{16,22,32},2).Paint(Mint,0,.4f).Box({52.5,-46,92},{1.5,16,12},0).Paint(Red,.1f,.35f).Cyl({52,-46,79},3,3,2,8,true,{1,0,0});
		Exit();
		break;
	case Chest:
		// A steel container with ribs and a painted lid.
		K.Paint(Frame,.5f).Box({0,0,5},{126,126,10},2).Paint(FLinearColor(.1f,.13f,.1f),.35f).Box({0,0,45},{114,114,72},3);
		for (int J=-3; J<4; ++J) for (int S : {-1,1}) K.Paint(FLinearColor(.085f,.11f,.085f),.35f).Box(FVector(J*15,S*58,45),{7,4,66},1).Box(FVector(S*58,J*15,45),{4,7,66},1);
		for (int A : {-1,1}) for (int B : {-1,1}) K.Paint(Kop::Steel*.5f,.7f).Box(FVector(A*57,B*57,45),{10,10,80},1.5f);
		K.Paint(Sun,.3f).Box({0,0,86},{124,124,8},2.5f).Paint(Frame*1.2f,.5f).Box({0,0,91},{92,92,3},1);
		if (T.Set) { K.At({0,0,93}); ItemModel(K,T.Set); K.At(); Exit(); }
		break;
	case Seller:
		// A weighing counter with a coin sign.
		K.Paint(Frame,.5f).Box({0,0,5},{140,140,10},2).Paint(Wood*.8f).Box({0,0,42},{130,130,66},3);
		for (int J=-2; J<3; ++J) for (int S : {-1,1}) K.Paint(WoodDark).Box(FVector(J*26,S*65.5,42),{2,1.5,62},0);
		K.Paint(Kop::Steel*.6f,.8f).Box({0,0,78},{136,136,7},2).Paint(Dark*1.4f).Box({0,0,83},{92,92,4},1).Paint(Kop::Steel*.8f,.9f).Cyl({0,0,85},36,36,5,24);
		for (int S : {-1,1}) K.Paint(Frame*1.4f,.5f).Box(FVector(46,S*50,128),{7,7,96},1);
		K.Paint(Enamel,.4f).Box({46,0,182},{10,130,46},3).Paint({.9f,.5f,.05f},.6f,.16f).Cyl({40,0,182},18,18,5,24,true,{-1,0,0});
		break;
	case Shield:
		K.Paint(Frame*1.3f,.5f).Box({0,0,8},{148,144,16},2).Paint(Kop::Steel*.4f,.7f).Box({4,0,74},{136,140,120},5).Paint(Dark).Box({-66,0,42},{10,92,60},2);
		for (int J=0; J<6; ++J) K.Paint(J%2 ? Frame : Sun,.2f).Box(FVector(-67,J*20-50,84),{6,20,12},0);
		for (int S : {-1,1}) K.Paint(Sun,.3f).Box(FVector(-60,S*62,70),{16,12,118},2).Paint(Kop::Steel*.8f,.9f).Cyl(FVector(-20,S*50,134),9,9,60,12,true,{1,0,.35});
		break;
	case Generator:
		K.Paint(Frame,.5f).Box({0,0,8},{132,122,16},3).Paint(Enamel,.4f).Cyl({-52,0,66},44,44,100,22,true,{1,0,0});
		for (int J=0; J<4; ++J) K.Paint(Kop::Steel*.5f,.8f).Cyl(FVector(-50+J*31,0,66),46,46,5,22,true,{1,0,0});
		K.Paint(Frame*1.5f,.6f).Cyl({48,0,66},38,30,8,20,true,{1,0,0}).Cyl({-60,0,66},30,38,8,20,true,{1,0,0}).Paint({1.f,.2f,.02f},0,.2f).Box({-61.5,0,62},{2,30,20},3);
		K.Paint(Kop::Steel*.45f,.7f).Cyl({22,0,106},11,10,62,14).Paint(Frame*1.6f,.6f).Cyl({22,0,160},14,14,7,14);
		K.Paint(Sun,.3f).Box({6,-54,38},{70,14,44},3).Paint(Mint,0,.45f).Box({6,-61.5,46},{36,1.5,8},0);
		break;
	case Tunnel:
		K.Paint(Dark*1.3f).Box({0,0,25},{150,58,4},0);
		for (int S : {-1,1}) K.Paint(Enamel,.4f).Box(FVector(0,S*39,34),{150,13,64},3).Paint(Frame*1.3f,.5f).Box(FVector(0,S*46,20),{130,3,24},1);
		K.Paint(Enamel,.4f).Box({0,0,72},{104,92,12},4).Paint(Frame,.5f).Box({0,0,47},{66,64,38},0);
		for (int S : {-1,1}) for (int J=0; J<5; ++J) K.Paint(J%2 ? Frame : Sun,.2f).Box(FVector(S*53,J*17-34,72),{3,17,10},0);
		Arrow(79);
		break;
	case Relic:
		if (T.Set == Cache)
		{
			// A forgotten crate, light leaks out of it.
			K.Paint(Wood*.75f).Box({0,0,36},{112,80,68},3).Paint(WoodDark).Box({0,0,74},{120,88,12},3);
			for (int S : {-1,1}) K.Paint(Kop::Steel*.5f,.7f).Box(FVector(S*42,0,40),{9,84,80},1).Box(FVector(S*42,0,82),{10,92,5},1);
			K.Paint({1.f,.72f,.2f},0,.9f).Box({0,-41,64},{100,3,4},0).Box({0,41,64},{100,3,4},0).Paint(Yellow,.6f).Box({0,-43,56},{20,6,24},2);
		}
		else if (T.Set == Goblin)
		{
			// A small trader behind his board, with a lantern.
			const FLinearColor Hide(.12f,.36f,.07f);
			K.Paint(Wood*.7f).Box({38,0,44},{34,130,8},2).Paint(WoodDark);
			for (int S : {-1,1}) K.Box(FVector(38,S*54,20),{12,12,42},1);
			K.Paint(FLinearColor(.28f,.08f,.04f)).Cyl({-14,0,0},34,20,62,12).Paint(Hide).Ball({-10,0,86},{26,25,24},16);
			for (int S : {-1,1}) K.Paint(Hide*.9f).Cyl(FVector(-12,S*20,90),10,0,46,6,false,FVector(-.2,S,.35).GetSafeNormal()).Paint({1.f,.85f,.1f},0,1.2f).Ball(FVector(13,S*9,91),{3,5,5},10).Paint(Hide).Ball(FVector(26,S*30,52),{12,8,7},10);
			K.Paint(Hide*.8f).Cyl({12,0,82},6,1,22,6,false,FVector(1,0,-.2).GetSafeNormal()).Paint(FLinearColor(.3f,.2f,.06f)).Cyl({-12,0,104},30,3,34,12);
			K.At({40,-42,48}); ItemModel(K,Charge); K.At({40,38,48}); ItemModel(K,Crystal); K.At();
			K.Paint(Kop::Steel*.5f,.7f).Cyl({38,64,48},2,2,70,6).Paint({1.f,.6f,.15f},0,1.3f).Ball({38,64,122},{9,9,11},10);
		}
		else
		{
			// The old gate: two pillars, a lintel and signs that glow.
			const FLinearColor Old(.16f,.17f,.18f);
			for (int S : {-1,1})
			{
				for (int Z=0; Z<5; ++Z) K.Paint(Old*(.8f+.4f*Hash(Z,S,3,7))).Box(FVector(0,S*52,22+Z*42),{52.-Z*2,38,41},4);
				for (int Z=0; Z<4; ++Z) K.Paint({.25f,.7f,1.f},0,.9f).Box(FVector(-25+Z,S*52,44+Z*42),{4,12,16},0);
			}
			K.Paint(Old).Box({0,0,232},{58,150,34},5).Paint({.25f,.7f,1.f},0,1.f).Cyl({-28,0,232},14,14,4,6,false,{-1,0,0}).Paint(FLinearColor(.02f,.05f,.09f),.2f,.12f).Box({8,0,108},{12,70,212},0);
		}
		break;
	case Rock:
		// One big boulder with smaller ones around it.
		for (int J=0; J<6; ++J)
		{
			const double A = J*1.26+T.Dir, R = J ? 40 : 0, Big = J ? 44+10*((J*3+T.Dir)%3) : 82;
			K.Paint(FLinearColor(.12f,.1f,.088f)*(.8f+.16f*((J+T.Dir)%4))).Rock(FVector(FMath::Cos(A)*R,FMath::Sin(A)*R,Big*(J ? .55 : .8)),{Big,Big*.92,Big*(J ? .8 : 1.15)},J*17+T.Dir*5+3);
		}
		break;
	default: break;
	}
	if (bMade) { K.At({30,-34,T.K == Furnace ? 119. : 78.}); ItemModel(K,Recipes[T.Set-1].Out); K.At(); }
}
}

AKopHall::AKopHall()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = bAlwaysRelevant = true;
	SetNetUpdateFrequency(10);
	SetRootComponent(Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AKopHall::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKopHall,Team);
	DOREPLIFETIME(AKopHall,bRun);
	DOREPLIFETIME(AKopHall,Snap);
}

void AKopHall::NewGame(uint32 Seed)
{
	P.Layout(Seed);
	Send();
}

void AKopHall::OnSnap()
{
	if (HasAuthority()) return;
	// The guest already sees their own work. A snapshot sent before it arrived would take it back for a moment.
	const double Now = FPlatformTime::Seconds();
	if (Now-LastEdit < .6 && Now-LastSnap < 5) return;
	if (Hall::Unpack(P,Snap)) LastSnap = Now;
}

bool AKopHall::Edit(uint8 Op, int32 I, int32 A, int32 B, int32 C)
{
	bool bOk = false;
	Item Got = None;
	switch (Op)
	{
	case Hall::Build: bOk = A > 0 && A < NumKinds && A != Seller && A != Shield && A != Relic && P.Build(I,Kind(A),B,C); break;
	case Hall::Later: bOk = P.AddPlan(I,Kind(FMath::Clamp(A,0,NumKinds-1)),B); break;
	case Hall::Limit: bOk = P.SetLimit(I,A); break;
	case Hall::Remove: bOk = P.Remove(I); break;
	case Hall::Recipe: bOk = P.SetRecipe(I,A); break;
	case Hall::Mine: bOk = P.Mine(I); break;
	case Hall::Drop: bOk = P.Drop(I) > 0; break;
	case Hall::Pick:
		Got = Item(FMath::Clamp(A,0,NumItems-1));
		while (P.Bagged() < P.BagMax() && P.Take(I,Got)) { ++P.Bag[Got]; bOk = true; }
		break;
	case Hall::Repair: bOk = P.Repair(I); break;
	case Hall::Blast: bOk = P.Blast(I); break;
	case Hall::Seek: bOk = P.Seek(I); break;
	case Hall::Touch: bOk = P.Touch(I); break;
	case Hall::Mark: bOk = P.Mark(I); break;
	case Hall::MarkBlock: bOk = P.MarkBlock(I); break;
	case Hall::Research: bOk = P.Research(A); break;
	case Hall::Choose: bOk = P.PickCard(A); break;
	case Hall::BuyBot: bOk = P.BuyBot(); break;
	case Hall::Assign: bOk = C >= 0 && C < NumItems*NumJobs && P.Assign(I,C%NumJobs,A,B,Item(C/NumJobs)); break;
	}
	LastEdit = FPlatformTime::Seconds();
	if (HasAuthority()) Sync = FMath::Max(Sync,bOk ? 2.3f : 9.f); // a refused edit is put right at once
	return bOk;
}
int AKopHall::CellAt(FVector World) const
{
	const FVector L = World - Hall::Origin(Team);
	const int X = FMath::FloorToInt(L.X/Hall::Cell), Y = FMath::FloorToInt(L.Y/Hall::Cell);
	return Plant::In(X,Y) ? Plant::At(X,Y) : -1;
}

// Walks along the view ray until it enters a machine or the floor.
int AKopHall::Aimed(FVector Eye, FVector Look, double Reach) const
{
	for (double D=30; D<Reach; D+=12)
	{
		const FVector At = Eye+Look*D;
		const int I = CellAt(At);
		if (I < 0) continue;
		const Kind K = P.Tiles[I].K;
		if (At.Z <= (K == Empty ? 2 : Factory::IsLine(K) ? 45 : K == Rock ? 999 : K == Relic ? 170 : 130)) return I;
	}
	return -1;
}

void AKopHall::BeginPlay()
{
	Super::BeginPlay();
	Tiles.SetNumZeroed(Wide*High);
	Solid.SetNumZeroed(Wide*High);
}

// A surface of rock from a function: position for (u,v), colour with the shade of the hollows in alpha.
static void Sheet(FKit& K, int Nu, int Nv, TFunctionRef<FVector(double,double)> At, TFunctionRef<FLinearColor(FVector,double,double)> Tint, FVector In)
{
	const int First = K.V.Num();
	for (int V=0; V<=Nv; ++V) for (int Uu=0; Uu<=Nu; ++Uu)
	{
		const double A = double(Uu)/Nu, B = double(V)/Nv, E = .002;
		const FVector P0 = At(A,B);
		FVector Nm = FVector::CrossProduct(At(A+E,B)-At(A-E,B),At(A,B+E)-At(A,B-E)).GetSafeNormal();
		if (FVector::DotProduct(Nm,In) < 0) Nm = -Nm;
		const FLinearColor C = Tint(P0,A,B);
		FColor Px = C.GetClamped().ToFColor(false);
		Px.A = uint8(FMath::Clamp(C.A,0.f,1.f)*255);
		K.V.Add(P0); K.N.Add(Nm); K.UV.Add(FVector2D(P0.X,P0.Y)/100); K.UV1.Add(FVector2D(P0.Z/100,1)); K.C.Add(Px);
	}
	for (int V=0; V<Nv; ++V) for (int Uu=0; Uu<Nu; ++Uu)
	{
		const int A = First+V*(Nu+1)+Uu, B = A+1, C = A+Nu+1, D = C+1;
		const int Q[2][3] = { { A, B, D }, { A, D, C } };
		for (const auto& F : Q)
		{
			const bool bFlip = FVector::DotProduct(FVector::CrossProduct(K.V[F[1]]-K.V[F[0]],K.V[F[2]]-K.V[F[0]]),In) > 0;
			K.T.Add(F[0]); K.T.Add(F[bFlip ? 2 : 1]); K.T.Add(F[bFlip ? 1 : 2]);
		}
	}
}

void AKopHall::BuildRoom()
{
	bRoom = true;
	using namespace Kop;
	SetActorLocation(Hall::Origin(Team));
	const double L = Wide*Hall::Cell, D = High*Hall::Cell, Top = Hall::Top;
	int Ix = 0;
	auto Block = [&](FVector At, FVector Size)
	{
		UBoxComponent* B = NewObject<UBoxComponent>(this,*FString::Printf(TEXT("Room%d"),Ix++));
		B->SetNetAddressable();
		B->SetupAttachment(Root);
		B->SetRelativeLocation(At);
		B->InitBoxExtent(Size*.5);
		B->SetCollisionProfileName(TEXT("BlockAll"));
		B->RegisterComponent();
	};
	Block({L/2,D/2,-25},{L+400,D+400,50});
	Block({L/2,D/2,Top+30},{L+400,D+400,60});
	for (int S : {0,1}) { Block({L/2,S*D+(S ? 30 : -30),Top/2},{L+200,60,Top}); Block({S*L+(S ? 30 : -30),D/2,Top/2},{60,D+200,Top}); }
	Seen.SetNumZeroed(Wide*High);
	Faces.SetNumZeroed(Wide/8*(High/8));
	Decor.SetNumZeroed(Faces.Num());
	if (GetNetMode() == NM_DedicatedServer) return;
	if (!Team)
	{
		// Fixed exposure and one look for both halls.
		UPostProcessComponent* Post = NewObject<UPostProcessComponent>(this);
		Post->SetupAttachment(Root);
		Post->bUnbound = true;
		Kop::ApplyPretty();
		FPostProcessSettings& S = Post->Settings;
		S.bOverride_AutoExposureMethod = true; S.AutoExposureMethod = AEM_Manual;
		S.bOverride_AutoExposureApplyPhysicalCameraExposure = true; S.AutoExposureApplyPhysicalCameraExposure = false;
		S.bOverride_AutoExposureBias = true; S.AutoExposureBias = -.75f;
		// Light bounces between things, so nothing looks cut out of paper.
		S.bOverride_DynamicGlobalIlluminationMethod = true; S.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::ScreenSpace;
		S.bOverride_ReflectionMethod = true; S.ReflectionMethod = EReflectionMethod::ScreenSpace;
		S.bOverride_AmbientOcclusionRadius = true; S.AmbientOcclusionRadius = 90;
		S.bOverride_BloomIntensity = true; S.BloomIntensity = .55f;
		S.bOverride_VignetteIntensity = true; S.VignetteIntensity = .5f;
		S.bOverride_AmbientOcclusionIntensity = true; S.AmbientOcclusionIntensity = .8f;
		S.bOverride_ColorSaturation = true; S.ColorSaturation = FVector4(1.03,1.03,1.03,1);
		S.bOverride_ColorContrast = true; S.ColorContrast = FVector4(1.1,1.1,1.1,1);
		S.bOverride_MotionBlurAmount = true; S.MotionBlurAmount = 0;
		Post->RegisterComponent();
		// Dust in the air, the lamps draw cones in it.
		UExponentialHeightFogComponent* Air = NewObject<UExponentialHeightFogComponent>(this);
		Air->SetupAttachment(Root);
		Air->RegisterComponent();
		Air->SetFogDensity(.012f);
		Air->SetFogHeightFalloff(.05f);
		Air->SetFogInscatteringColor(FLinearColor(.02f,.022f,.025f));
		Air->SetVolumetricFog(true);
		Air->SetVolumetricFogScatteringDistribution(.35f);
		Air->SetVolumetricFogExtinctionScale(1.f);
	}
	// The cutting head travels with the shield, so everything on it hangs on one joint.
	HeadRoot = NewObject<USceneComponent>(this);
	HeadRoot->SetupAttachment(Root);
	HeadRoot->SetRelativeLocation(HeadAt());
	HeadRoot->SetRelativeScale3D(FVector(.76));
	HeadRoot->RegisterComponent();
	const FLinearColor Iron2(.05f,.055f,.06f);
	FKit Ring;
	Ring.Paint(Iron2,.5f).Cyl({-20,0,0},272,272,70,40,true,{1,0,0}).Paint(Yellow*.62f,.35f).Cyl({-26,0,0},286,286,26,40,true,{1,0,0}).Paint(Iron2*1.4f,.6f).Cyl({-32,0,0},236,236,10,40,true,{1,0,0});
	for (int J=0; J<16; ++J) { const double A = J*PI/8; Ring.Paint(Kop::Steel*.6f,.8f).Cyl(FVector(-32,FMath::Cos(A)*262,FMath::Sin(A)*262),9,9,8,6,false,{1,0,0}); }
	Put(this,HeadRoot,Ring);
	FKit Blades;
	for (int J=0; J<8; ++J)
	{
		Blades.At(FVector::ZeroVector,FRotator(0,0,J*45)).Paint(Kop::Steel*.55f,.8f).Box({0,138,0},{24,206,30},4);
		for (int Q=0; Q<5; ++Q) Blades.Paint(Q%2 ? Kop::Steel : Yellow*.7f,.7f).Cyl(FVector(-10,72+Q*38,(Q%2 ? 7 : -7)),13,2,24,6,false,{-1,0,0});
	}
	Blades.At().Paint(Kop::Steel*.5f,.8f).Ball({-8,0,0},{34,58,58},20).Paint(Yellow*.7f,.4f).Cyl({-30,0,0},26,18,18,8,false,{-1,0,0});
	Cutter = Put(this,HeadRoot,Blades,{-34,0,0});
	// Two flood lamps on the cutter, it is what everybody works for.
	for (int S : {-1,1})
	{
		USpotLightComponent* Show = NewObject<USpotLightComponent>(this);
		Show->SetupAttachment(HeadRoot);
		const FVector From(-520,S*250,230);
		Show->SetRelativeLocation(From);
		Show->SetRelativeRotation((-From).Rotation());
		Show->SetIntensityUnits(ELightUnits::Candelas);
		Show->SetIntensity(120);
		Show->SetInnerConeAngle(18);
		Show->SetOuterConeAngle(34);
		Show->SetAttenuationRadius(1000);
		Show->SetLightColor(FLinearColor(1.f,.86f,.66f));
		Show->SetCastShadows(false);
		Show->RegisterComponent();
	}
	// Behind it is the way out. Shown only after the last layer.
	FKit Sky;
	Sky.Paint({.75f,.9f,1.f},0,6).Cyl({-62,0,0},262,262,4,32,true,{1,0,0});
	Daylight = Put(this,HeadRoot,Sky);
	Daylight->SetVisibility(false);
	Sun = NewObject<UPointLightComponent>(this);
	Sun->SetupAttachment(HeadRoot);
	Sun->SetRelativeLocation({-320,0,0});
	Sun->SetIntensityUnits(ELightUnits::Candelas);
	Sun->SetIntensity(1200);
	Sun->SetAttenuationRadius(3500);
	Sun->SetLightColor(FLinearColor(.8f,.92f,1.f));
	Sun->SetCastShadows(false);
	Sun->SetVisibility(false);
	Sun->RegisterComponent();
}

// ------------------------------------------------------------------ the mountain

void AKopHall::ShowRock()
{
	// 0 = nobody can see it, 1 = floor, others = a rock face with what shows in it.
	TArray<uint8> Now;
	Now.SetNumZeroed(Wide*High);
	for (int I=0; I<Wide*High; ++I)
	{
		if (P.Known(I)) { Now[I] = 1; continue; }
		if (P.Tiles[I].K != Rock) continue;
		const int X = I%Wide, Y = I/Wide;
		bool bNear = false;
		for (int B=-1; B<2 && !bNear; ++B) for (int A=-1; A<2 && !bNear; ++A) bNear = Plant::In(X+A,Y+B) && P.Known(Plant::At(X+A,Y+B));
		if (bNear) Now[I] = 2|P.Ore[I]<<2;
	}
	for (int I : P.Marks) if (Now[I] > 1) Now[I] |= 128;
	const bool bFirst = !Faces[0] && !Dirty.Num();
	for (int I=0; I<Wide*High; ++I)
	{
		if (Now[I] == Seen[I]) continue;
		Seen[I] = Now[I];
		const int X = I%Wide, Y = I/Wide;
		for (int B=-1; B<2; ++B) for (int A=-1; A<2; ++A) if (Plant::In(X+A,Y+B)) Dirty.Add((Y+B)/8*(Wide/8)+(X+A)/8);
	}
	if (GetNetMode() == NM_DedicatedServer) { Dirty.Reset(); return; }
	int Left = bFirst ? 999 : 3; // a few pieces in one frame, so digging does not stutter
	for (auto It = Dirty.CreateIterator(); It && Left > 0; ++It, --Left) { BuildChunk(*It); It.RemoveCurrent(); }
}

void AKopHall::BuildChunk(int32 C)
{
	using namespace Kop;
	if (Faces[C]) Faces[C]->DestroyComponent();
	if (Decor[C]) Decor[C]->DestroyComponent();
	Faces[C] = Decor[C] = nullptr;
	FKit Ground, Things;
	constexpr int Salt = 11;
	const double Top = Hall::Top;
	auto Is = [&](int X, int Y) { return Plant::In(X,Y) ? Seen[Plant::At(X,Y)] : uint8(0); };
	// Earth, stone, hard rock, granite: the colour tells how long it takes to dig.
	static const FLinearColor Tones[] = { {.27f,.155f,.085f}, {.215f,.19f,.165f}, {.15f,.18f,.215f}, {.25f,.175f,.185f} };
	// Where a corner of the tiles moves to. All faces that meet there use the same value, so the rock has no cracks.
	struct Corner { FVector Push; FLinearColor Tone; };
	auto At4 = [&](int X, int Y)
	{
		Corner Q{ FVector::ZeroVector, FLinearColor(0,0,0,0) };
		int N = 0;
		for (int A : {-1,0}) for (int B : {-1,0})
		{
			if (Is(X+A,Y+B) == 1) continue;
			++N;
			Q.Push += FVector(A ? -1 : 1,B ? -1 : 1,0);
			Q.Tone += Tones[Plant::In(X+A,Y+B) ? P.Hard(Plant::At(X+A,Y+B)) : 3];
		}
		if (N) Q.Tone *= 1.f/N;
		Q.Push = Q.Push.GetSafeNormal()*(N == 1 ? 1.5 : N == 3 ? .15 : 1);
		return Q;
	};
	auto Ledge = [&](const FVector& B)
	{
		return 27*(1+.75*Noise(FVector(B.X/260,B.Y/260,B.Z/190),Salt)+.5*FMath::Abs(FMath::Frac((B.Z+Noise(FVector(B.X/500,B.Y/500,2),Salt)*60)/118)-.5)+.35*Noise(FVector(B.X/70,B.Y/70,B.Z/55),Salt+1));
	};
	for (int Y=C/(Wide/8)*8; Y<C/(Wide/8)*8+8; ++Y) for (int X=C%(Wide/8)*8; X<C%(Wide/8)*8+8; ++X)
	{
		const uint8 Me = Is(X,Y);
		if (!Me) continue;
		const FVector Low(X*Hall::Cell,Y*Hall::Cell,0);
		int Walls = 0;
		for (int B=-1; B<2; ++B) for (int A=-1; A<2; ++A) Walls += Is(X+A,Y+B) != 1;
		const FLinearColor Earth = Tones[P.Hard(Plant::At(X,Y))];
		Sheet(Ground,3,3,[&](double A, double B) { return Low+FVector(A*Hall::Cell,B*Hall::Cell,-.5); },[&](FVector Q, double, double)
		{
			const double Dusty = FMath::Clamp(.35+Noise(FVector(Q.X/170,Q.Y/170,2),Salt)*.7,0.,1.);
			FLinearColor T = FMath::Lerp(FLinearColor(.06f,.06f,.062f),Earth*.42f,float(Dusty))*(1+.2f*Noise(FVector(Q.X/300,Q.Y/300,7),Salt));
			T.A = Walls ? .8f : 1.f;
			return T;
		},FVector(0,0,1));
		Sheet(Ground,3,3,[&](double A, double B) { const FVector Q = Low+FVector(A*Hall::Cell,B*Hall::Cell,0); return Q+FVector(0,0,Top+18+Noise(FVector(Q.X/280,Q.Y/280,9),Salt)*34+Noise(FVector(Q.X/90,Q.Y/90,4),Salt)*14); },
			[&](FVector Q, double, double) { FLinearColor T = Earth*(.6f+.25f*Noise(FVector(Q.X/200,Q.Y/200,1),Salt)); T.A = .7f; return T; },FVector(0,0,-1));
		if (Me != 1) continue;
		if (Is(X-1,Y) == 1 && Is(X,Y-1) == 1 && Is(X-1,Y-1) == 1) Things.At().Paint(FLinearColor(.16f,.15f,.12f)).Box(Low+FVector(0,0,.2),{17,2.4,.8},0).Box(Low+FVector(0,0,.2),{2.4,17,.8},0);
		static const int DX[] = { 1,0,-1,0 }, DY[] = { 0,1,0,-1 };
		for (int S=0; S<4; ++S)
		{
			const uint8 Face = Is(X+DX[S],Y+DY[S]);
			if (Face == 1) continue;
			const FVector O(DX[S],DY[S],0);
			const int AX = X+(S == 0), AY = Y+(S == 1), BX = AX+(S&1), BY = AY+!(S&1);
			const Corner Q0 = At4(AX,AY), Q1 = At4(BX,BY);
			const FVector From(AX*Hall::Cell,AY*Hall::Cell,0), Along((BX-AX)*Hall::Cell,(BY-AY)*Hall::Cell,0);
			auto Place = [&](double A, double Z)
			{
				const FVector B = From+Along*A+FVector(0,0,Z);
				const double W0 = FMath::SmoothStep(0.,1.,1-2*A), W1 = FMath::SmoothStep(0.,1.,2*A-1);
				return B+(Q0.Push*W0+Q1.Push*W1+O*(1-W0-W1))*Ledge(B);
			};
			Sheet(Ground,4,9,[&](double A, double B) { return Place(A,-12+B*(Top+75)); },[&](FVector Q, double A, double)
			{
				const double Band = Q.Z+Noise(FVector(Q.X/500,Q.Y/500,2),Salt)*60;
				FLinearColor T = FMath::Lerp(Q0.Tone,Q1.Tone,float(A))*(.72f+.5f*Hash(FMath::FloorToInt32(Band/59),3,1,Salt))*(1+.22f*Noise(Q/160,Salt+3));
				T.A = FMath::Clamp(.45+Q.Z/170,.45,1.);
				return T;
			},-O);
			FRandomStream R(Plant::At(X,Y)*4+S);
			// Ore shines through the face, so a good eye finds more.
			const int What = Face > 1 ? (Face&127)>>2 : 0;
			if (What) for (int J=0; J<11; ++J)
			{
				const FVector Lump = Place(R.FRandRange(.1f,.9f),R.FRandRange(25,330));
				const FLinearColor Col = What == IronOre ? FLinearColor(.42f,.12f,.045f) : What == CopperOre ? FLinearColor(.1f,.45f,.28f) : What == Coal ? FLinearColor(.015f,.016f,.02f) : Hall::ItemColor(What);
				if (What == Crystal) Things.At().Paint(Col*R.FRandRange(.7f,1.1f),.1f,.3f).Cyl(Lump,8,0,R.FRandRange(26,48),6,false,(-O+FVector(R.FRandRange(-.5,.5),R.FRandRange(-.5,.5),R.FRandRange(-.2,.7))).GetSafeNormal());
				else Things.At().Paint(Col*R.FRandRange(.8f,1.3f),What == Stone ? 0 : .12f).Rock(Lump,{R.FRandRange(13,24),R.FRandRange(13,24),R.FRandRange(12,22)},J+Plant::At(X,Y));
			}
			// Chosen for the digger robots.
			if (Face&128) for (int K : {-1,1}) Things.At(From+Along*.5-O*4+FVector(0,0,165),FRotationMatrix::MakeFromXZ(O,FVector::UpVector).Rotator()+FRotator(0,0,45*K)).Paint({.12f,.45f,1.f},0,1.2f).Box({0,0,0},{5,96,11},0);
			Things.At();
			if (R.FRand() < .16f)
			{
				const FVector Post = From+Along*R.FRandRange(.25f,.75f)+O*12;
				Things.Paint(Wood*.6f).Box(Post+FVector(0,0,Top/2),{28,28,Top+30},4).Paint(FLinearColor(.05f,.055f,.06f),.6f).Box(Post+FVector(0,0,14),{38,38,28},3);
			}
			if (R.FRand() < .55f) { const float Big = R.FRandRange(9,26); Things.Paint(Earth*R.FRandRange(.8f,1.4f)).Rock(From+Along*R.FRand()+O*16+FVector(0,0,Big*.2),{Big,Big*.9,Big*.7},Plant::At(X,Y)*5+S); }
		}
	}
	if (Ground.V.Num()) Faces[C] = Kop::Make(this,Root,Ground,FVector::ZeroVector,TEXT("M_Terrain"));
	if (Things.V.Num()) Decor[C] = Put(this,Root,Things);
}

// A lamp hangs wherever enough has been dug out. Only the closest ones throw shadows, the far ones sleep.
void AKopHall::ShowLamps()
{
	const FLinearColor Glow = Team ? FLinearColor(1.f,.42f,.16f) : FLinearColor(.42f,.74f,1.f);
	constexpr int Part = 5;
	for (int BY=0; BY*Part<High; ++BY) for (int BX=0; BX*Part<Wide; ++BX)
	{
		const int Key = BY*100+BX;
		int Best = -1, Room = 0; double Near = 1e9;
		for (int Y=BY*Part; Y<FMath::Min(High,(BY+1)*Part); ++Y) for (int X=BX*Part; X<FMath::Min(Wide,(BX+1)*Part); ++X)
		{
			if (Seen[Plant::At(X,Y)] != 1 || P.Tiles[Plant::At(X,Y)].K == Shield) continue;
			++Room;
			const double D = FMath::Square(X-BX*Part-2)+FMath::Square(Y-BY*Part-2);
			if (D < Near) { Near = D; Best = Plant::At(X,Y); }
		}
		const int32 Want = Room >= 3 ? Best : -1;
		int32& Old = LampAt.FindOrAdd(Key,-1);
		if (Old == Want) continue;
		Old = Want;
		if (UProceduralMeshComponent** B = Bulbs.Find(Key)) if (*B) (*B)->DestroyComponent();
		if (UPointLightComponent** B = Fills.Find(Key)) if (*B) (*B)->DestroyComponent();
		if (USpotLightComponent** B = Beams.Find(Key)) if (*B) (*B)->DestroyComponent();
		Bulbs.Remove(Key); Fills.Remove(Key); Beams.Remove(Key);
		if (Want < 0) continue;
		const FVector At = Hall::Center(Want);
		FKit K;
		K.Paint({.05f,.055f,.06f},.6f).Cyl({0,0,352},2.5f,2.5f,150,6).Cyl({0,0,338},46,12,24,20).Paint({1.f,.8f,.52f},0,.9f).Ball({0,0,338},{18,18,11},14);
		Bulbs.Add(Key,Put(this,Root,K,At));
		USpotLightComponent* Lamp = NewObject<USpotLightComponent>(this);
		Lamp->SetupAttachment(Root);
		Lamp->SetRelativeLocation(At+FVector(0,0,322));
		Lamp->SetRelativeRotation(FRotator(-90,0,0));
		Lamp->SetIntensityUnits(ELightUnits::Candelas);
		Lamp->SetIntensity(210);
		Lamp->SetInnerConeAngle(40);
		Lamp->SetOuterConeAngle(78);
		Lamp->SetAttenuationRadius(1300);
		Lamp->SetSourceRadius(16);
		Lamp->SetLightColor(FLinearColor(1.f,.8f,.56f));
		Lamp->SetCastShadows(false);
		Lamp->SetVolumetricScatteringIntensity(1.4f);
		Lamp->RegisterComponent();
		Beams.Add(Key,Lamp);
		UPointLightComponent* Fill = NewObject<UPointLightComponent>(this);
		Fill->SetupAttachment(Root);
		Fill->SetRelativeLocation(At+FVector(0,0,230));
		Fill->SetIntensityUnits(ELightUnits::Candelas);
		Fill->SetIntensity(46);
		Fill->SetAttenuationRadius(1150);
		Fill->SetLightColor(FMath::Lerp(FLinearColor(.8f,.86f,1.f),Glow,.3f));
		Fill->SetCastShadows(false);
		Fill->SetSpecularScale(.1f);
		Fill->RegisterComponent();
		Fills.Add(Key,Fill);
	}
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const FVector Eye = PC && PC->GetPawn() ? PC->GetPawn()->GetActorLocation()-GetActorLocation() : FVector(1e9);
	TArray<TPair<double,int32>> Close;
	for (const auto& B : Beams) if (B.Value) Close.Add({ FVector::Dist2D(B.Value->GetRelativeLocation(),Eye), B.Key });
	Close.Sort([](const TPair<double,int32>& A, const TPair<double,int32>& B) { return A.Key < B.Key; });
	for (int I=0; I<Close.Num(); ++I)
	{
		USpotLightComponent* B = Beams[Close[I].Value];
		const bool bOn = Close[I].Key < 4300;
		if (B->IsVisible() != bOn) { B->SetVisibility(bOn); Fills[Close[I].Value]->SetVisibility(bOn); }
		if (bool(B->CastShadows) != (I < 5)) B->SetCastShadows(I < 5);
	}
}
// Deposits. Redrawn when blasting uncovers a new one or when one runs out.
void AKopHall::ShowOre()
{
	uint32 Key = 1;
	for (int I=0; I<Wide*High; ++I) if (P.Ore[I] && P.Known(I)) Key = HashCombine(Key,(I*8+P.Ore[I])*2+(P.Left[I] > 0));
	if (Key == OreKey) return;
	OreKey = Key;
	if (OreMesh) OreMesh->DestroyComponent();
	FKit K;
	for (int I=0; I<Wide*High; ++I)
	{
		if (!P.Ore[I] || !P.Known(I)) continue;
		FRandomStream R(I*31+5);
		for (int J=0; J<(P.Left[I] > 0 ? 6 : 2); ++J)
		{
			// Flat enough to walk over; the colour of the ore shows in lumps set in darker rock.
			const FVector At = Hall::Center(I)+FVector(R.FRandRange(-50,50),R.FRandRange(-50,50),0);
			const FLinearColor C = P.Ore[I] == IronOre ? FLinearColor(.3f,.085f,.035f) : P.Ore[I] == CopperOre ? FLinearColor(.1f,.45f,.28f) : P.Ore[I] == Coal ? FLinearColor(.018f,.02f,.025f) : Hall::ItemColor(P.Ore[I]);
			K.Paint(P.Ore[I] == Coal ? FLinearColor(.045f,.045f,.05f) : FLinearColor(.085f,.075f,.066f)*R.FRandRange(.8f,1.2f)).Rock(At,{R.FRandRange(24,36),R.FRandRange(22,34),R.FRandRange(6,10)},I*9+J);
			for (int Q=0; Q<3; ++Q)
			{
				const FVector Lump = At+FVector(R.FRandRange(-20,20),R.FRandRange(-20,20),R.FRandRange(4,7));
				if (P.Ore[I] == Crystal) K.Paint(C*R.FRandRange(.7f,1.1f),.1f,.22f).Cyl(Lump,5,0,R.FRandRange(12,24),6,false,FVector(R.FRandRange(-.5,.5),R.FRandRange(-.5,.5),1).GetSafeNormal());
				else K.Paint(C*R.FRandRange(.75f,1.3f),P.Ore[I] == Stone ? 0 : .08f).Rock(Lump,{R.FRandRange(8,14),R.FRandRange(8,14),R.FRandRange(5,9)},I*31+J*5+Q);
			}
		}
	}
	OreMesh = Put(this,Root,K);
}

void AKopHall::ShowTrouble(float Dt)
{
	const float Now = GetWorld()->GetTimeSeconds();
	uint32 Key = 0;
	TArray<int32> Bad;
	for (int I=0; I<Wide*High; ++I) if (P.Tiles[I].K && P.Tiles[I].State == Broken) { Bad.Add(I); Key = HashCombine(Key,I+1); }
	if (Key != AlarmKey)
	{
		AlarmKey = Key;
		if (Alarm) Alarm->DestroyComponent();
		Alarm = nullptr;
		if (Bad.Num())
		{
			FKit K;
			for (int I : Bad)
			{
				K.At(Hall::Center(I)).Paint({1.f,.06f,.02f},0,5).Ball({0,0,262},{16,16,16},10);
				for (int S : {-1,1}) K.Box(FVector(0,S*72,4),{150,8,6},0).Box(FVector(S*72,0,4),{8,150,6},0);
			}
			Alarm = Put(this,Root,K);
			Alarm->SetCastShadow(false);
		}
	}
	if (Alarm) Alarm->SetVisibility(FMath::Fmod(Now,.8f) < .62f);
	if (Bad.Num() && (Smoke += Dt) > FMath::Max(.12f,.45f/Bad.Num()))
	{
		Smoke = 0;
		const FVector At = GetActorLocation()+Hall::Center(Bad[FMath::RandHelper(Bad.Num())])+FVector(0,0,215);
		Kop::Puff(GetWorld(),At,FLinearColor(.3f,.29f,.28f),3,1.1f,2.2f);
		if (FMath::RandHelper(3) == 0) Kop::Debris(GetWorld(),At,FLinearColor(1.f,.55f,.1f),4,2.5f,260);
	}

	// The rock fall buries the cutting head. It shrinks as both players send goods.
	const AFacState* G = AFacState::Get(this);
	const Joint* H = G && G->M.Help.What ? &G->M.Help : nullptr;
	const int32 Want = H ? FMath::Clamp(FMath::CeilToInt(26.f*(H->N-H->Have[0]-H->Have[1])/FMath::Max(1,H->N)),1,26) : 0;
	if (Want == Rubble) return;
	const FVector Head((P.Head+1)*Hall::Cell-110,(MidY+.5)*Hall::Cell,225);
	const FVector Center = GetActorLocation()+Head;
	const FLinearColor Dust(.24f,.21f,.18f);
	const bool bNew = Want > Rubble;
	Rubble = Want;
	if (Fallen) Fallen->DestroyComponent();
	Fallen = nullptr;
	Kop::Debris(GetWorld(),Center,Dust,bNew ? 30 : 14,bNew ? 24 : 15,bNew ? 520 : 380);
	Kop::Puff(GetWorld(),Center,Dust,bNew ? 12 : 5,bNew ? 3.f : 1.8f,2.2f);
	if (bNew) Kop::Sfx(this,TEXT("S_Rumble"),Center,1); else Kop::Sfx(this,TEXT("S_Dig2"),Center,1);
	if (!Rubble) return;
	FKit K;
	FRandomStream R(19);
	for (int J=0; J<Rubble; ++J)
	{
		// From the bottom up, so the top disappears first.
		const double Row = J/26., Side = 200*(1-.55*Row);
		const FVector At = Head+FVector(R.FRandRange(-50,20),R.FRandRange(-Side,Side),-120+Row*250);
		const float Big = R.FRandRange(45,75), Shade = R.FRandRange(.7f,1.3f);
		K.Paint(FLinearColor(.2f,.17f,.145f)*Shade).Rock(At,{Big,Big*1.1,Big*.85},J*13+3);
	}
	Fallen = Put(this,Root,K);
}

void AKopHall::ShowTiles()
{
	int Fell = 0;
	for (int I=0; I<Wide*High; ++I) Fell += (Shown[I]&255) == Rock && P.Tiles[I].K != Rock;
	for (int I=0; I<Wide*High; ++I)
	{
		const Tile& T = P.Tiles[I];
		const uint32 Key = T.K == Rock ? uint32(Rock)|uint32(Seen[I] > 1)<<24 : P.Hidden[I] ? 0 : T.K | T.Dir<<8 | T.Set<<16;
		if (Shown[I] == Key) continue;
		if ((Shown[I]&255) == Rock && T.K != Rock && GetNetMode() != NM_DedicatedServer)
		{
			// One tile was dug, more at once is a blast.
			const FVector At = GetActorLocation()+Hall::Center(I)+FVector(0,0,110);
			const bool bBlast = Fell > 3;
			Kop::Debris(GetWorld(),At,FLinearColor(.2f,.17f,.15f),bBlast ? 4 : 9,bBlast ? 18 : 11,bBlast ? 620 : 260);
			Kop::Puff(GetWorld(),At,FLinearColor(.26f,.23f,.2f),bBlast ? 1 : 2,bBlast ? 2.2f : 1.2f,1.7f);
			if (!bBlast) Kop::Sfx(this,TEXT("S_Dig2"),At,.55f);
		}
		Shown[I] = Key;
		const bool bSolid = T.K == Rock ? Seen[I] > 1 : T.K && !P.Hidden[I] && !Factory::IsLine(T.K);
		if (bSolid && !Solid[I])
		{
			UBoxComponent* B = Solid[I] = NewObject<UBoxComponent>(this,*FString::Printf(TEXT("Cell%d"),I));
			B->SetNetAddressable();
			B->SetupAttachment(Root);
			B->SetCollisionProfileName(TEXT("BlockAll"));
			B->RegisterComponent();
		}
		if (Solid[I] && bSolid)
		{
			// A machine standing where a rock was must not keep the size of the rock.
			const double Half = T.K == Rock ? 72 : 64, Tall = T.K == Rock ? Hall::Top/2 : 75;
			Solid[I]->SetBoxExtent({Half,Half,Tall});
			Solid[I]->SetRelativeLocation(Hall::Center(I)+FVector(0,0,Tall));
		}
		if (Solid[I]) Solid[I]->SetCollisionEnabled(bSolid ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		if (Tiles[I]) Tiles[I]->DestroyComponent();
		Tiles[I] = nullptr;
		if (!T.K || T.K == Rock || P.Hidden[I] || GetNetMode() == NM_DedicatedServer) continue;
		FKit K;
		Hall::Model(K,T,false);
		Tiles[I] = Put(this,Root,K,Hall::Center(I));
		Tiles[I]->SetRelativeRotation(FRotator(0,T.Dir*90,0));
	}
}

void AKopHall::ShowLoads()
{
	int N = 0;
	for (int I=0; I<Wide*High; ++I)
	{
		const Tile& T = P.Tiles[I];
		if (!T.Load || !Factory::IsLine(T.K)) continue;
		// Find a free model of this item behind the ones already used in this frame.
		int J = N;
		while (J < Loads.Num() && LoadItem[J] != T.Load) ++J;
		if (J == Loads.Num())
		{
			FKit K;
			Hall::ItemModel(K,T.Load);
			Loads.Add(Put(this,Root,K));
			LoadItem.Add(T.Load);
		}
		Loads.Swap(N,J);
		LoadItem.Swap(N,J);
		const FVector In = FRotator(0,T.From*90,0).Vector(), Out = T.K == Belt ? FRotator(0,T.Dir*90,0).Vector() : In;
		const double U = FMath::Min(1.,T.T+(T.T < 1 && bRun ? Clock*P.BeltRate() : 0));
		// Enter over the edge, turn in the middle, leave towards the next tile.
		const FVector At = Hall::Center(I) + (U < .5 ? In*(U-.5) : Out*(U-.5))*Hall::Cell + FVector(0,0,28);
		Loads[N]->SetRelativeLocation(At);
		Loads[N]->SetVisibility(true);
		++N;
	}
	for (; N<Loads.Num(); ++N) Loads[N]->SetVisibility(false);
}

void AKopHall::ShowWork(float Dt)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const FVector Eye = PC && PC->GetPawn() ? PC->GetPawn()->GetActorLocation()-GetActorLocation() : FVector(1e9);
	for (int I=0; I<Wide*High; ++I)
	{
		const Tile& T = P.Tiles[I];
		const bool bGoes = bRun && (T.State == Working || T.State == Depleted);
		if (T.K == Extractor)
		{
			UProceduralMeshComponent*& Bit = Bits.FindOrAdd(I);
			if (!Bit) { FKit K; Hall::BitModel(K); Bit = Put(this,Root,K,Hall::Center(I)); }
			// It turns and pecks into the ground.
			if (bGoes) { Bit->AddRelativeRotation(FRotator(0,Dt*260,0)); Bit->SetRelativeLocation(Hall::Center(I)+FVector(0,0,4*FMath::Sin(GetWorld()->GetTimeSeconds()*5+I))); }
		}
		else if (UProceduralMeshComponent** Bit = Bits.Find(I)) { if (*Bit) (*Bit)->DestroyComponent(); Bits.Remove(I); }
		if (T.K == Furnace || T.K == Generator)
		{
			UPointLightComponent*& F = Fires.FindOrAdd(I);
			const FVector Out = FRotator(0,T.Dir*90,0).RotateVector(FVector(-88,0,52));
			if (!F)
			{
				F = NewObject<UPointLightComponent>(this);
				F->SetupAttachment(Root);
				F->SetIntensityUnits(ELightUnits::Candelas);
				F->SetAttenuationRadius(420);
				F->SetLightColor(FLinearColor(1.f,.36f,.08f));
				F->SetCastShadows(false);
				F->RegisterComponent();
			}
			F->SetRelativeLocation(Hall::Center(I)+Out);
			F->SetVisibility(bGoes);
			if (bGoes) F->SetIntensity(9+2.5f*FMath::Sin(GetWorld()->GetTimeSeconds()*11+I)+1.5f*FMath::Sin(GetWorld()->GetTimeSeconds()*23+I*3));
			// A little smoke from the chimneys around the player.
			if (bGoes && FVector::Dist2D(Eye,Hall::Center(I)) < 1600 && FMath::FRand() < Dt*.9f)
				Kop::Puff(GetWorld(),GetActorLocation()+Hall::Center(I)+FRotator(0,T.Dir*90,0).RotateVector(T.K == Furnace ? FVector(-26,28,212) : FVector(22,0,178)),FLinearColor(.2f,.19f,.18f),1,.55f,2.4f);
		}
		else if (UPointLightComponent** F = Fires.Find(I)) { if (*F) (*F)->DestroyComponent(); Fires.Remove(I); }
	}
}

void AKopHall::ShowBots(float Dt)
{
	for (int I=0; I<int(P.Bots.size()); ++I)
	{
		const Bot& B = P.Bots[I];
		const float Now = GetWorld()->GetTimeSeconds()+I*1.7f;
		const FVector At((B.X+.5)*Hall::Cell,(B.Y+.5)*Hall::Cell,(B.Busy ? 175 : 235)+9*FMath::Sin(Now*2.6f));
		if (Robots.IsValidIndex(I) && BotLook[I] != B.Does)
		{
			if (Cargo[I]) Cargo[I]->DestroyComponent();
			Robots[I]->DestroyComponent();
			Robots[I] = nullptr; Cargo[I] = nullptr; CargoItem[I] = 0;
		}
		if (!Robots.IsValidIndex(I) || !Robots[I])
		{
			FKit K;
			Hall::BotModel(K,B.Does);
			if (!Robots.IsValidIndex(I)) { Robots.Add(nullptr); Cargo.Add(nullptr); CargoItem.Add(0); BotLook.Add(0); }
			Robots[I] = Put(this,Root,K,At);
			BotLook[I] = B.Does;
		}
		const FVector Was = Robots[I]->GetRelativeLocation(), Now3 = FMath::VInterpTo(Was,At,Dt,7);
		Robots[I]->SetRelativeLocation(Now3);
		const FVector Move = (At-Was)*FVector(1,1,0);
		if (Move.SizeSquared() > 60) Robots[I]->SetRelativeRotation(FMath::RInterpTo(Robots[I]->GetRelativeRotation(),FRotator(-8,Move.Rotation().Yaw,0),Dt,6));
		if (CargoItem[I] == B.Load) continue;
		CargoItem[I] = B.Load;
		if (Cargo[I]) Cargo[I]->DestroyComponent();
		Cargo[I] = nullptr;
		if (!B.Load) continue;
		FKit K;
		Hall::ItemModel(K,B.Load);
		Cargo[I] = Put(this,Robots[I],K,{8,0,-62});
	}
	for (int I=int(P.Bots.size()); I<Robots.Num(); ++I) { Robots[I]->DestroyComponent(); if (Cargo[I]) Cargo[I]->DestroyComponent(); }
	Robots.SetNum(FMath::Min(Robots.Num(),int(P.Bots.size())));
	Cargo.SetNum(Robots.Num());
	CargoItem.SetNum(Robots.Num());
	BotLook.SetNum(Robots.Num());
}

// What the builder is going to build: small blue models in a frame.
void AKopHall::ShowPlans()
{
	uint32 Key = uint32(P.Plans.size());
	for (const Plan& X : P.Plans) Key = HashCombine(Key,X.I*64+X.K*4+X.Dir);
	if (Key == PlanKey) return;
	PlanKey = Key;
	if (Planned) Planned->DestroyComponent();
	Planned = nullptr;
	if (P.Plans.empty()) return;
	FKit K;
	for (const Plan& X : P.Plans)
	{
		K.At(Hall::Center(X.I),FRotator(0,X.Dir*90,0)).Paint({.12f,.45f,1.f},0,1.2f);
		for (int S : {-1,1}) K.Box(FVector(0,S*66,3),{136,5,5},0).Box(FVector(S*66,0,3),{5,136,5},0);
		if (!Factory::IsLine(X.K)) K.Box({0,0,40},{50,50,70},4);
		for (int S : {-1,1}) K.Box(FVector(48-S*0.,S*10,4),{8,26,4},0);
	}
	Planned = Put(this,Root,K);
	Planned->SetCastShadow(false);
}

void AKopHall::Ghost(int I, int K, int Dir, bool bOk)
{
	const int32 Key = I < 0 || K <= 0 ? -1 : (K*4+Dir)*2+bOk;
	if (Key != GhostKey)
	{
		GhostKey = Key;
		if (Preview) Preview->DestroyComponent();
		Preview = nullptr;
		if (Key < 0) return;
		Tile T;
		T.K = Kind(K);
		FKit M;
		Hall::Model(M,T);
		// Bright frame of the tile, readable even over other machines.
		for (int S : {-1,1}) M.Paint(bOk ? FLinearColor(.22f,1.f,.82f) : FLinearColor(1.f,.08f,.04f),0,2).Box(FVector(0,S*73,3),{150,5,5},0).Box(FVector(S*73,0,3),{5,150,5},0);
		Preview = Put(this,Root,M);
		Preview->SetRelativeRotation(FRotator(0,Dir*90,0));
		Preview->SetRelativeScale3D(FVector(.96));
		Preview->SetCastShadow(false);
	}
	if (Preview) Preview->SetRelativeLocation(Hall::Center(I)+FVector(0,0,4+3*FMath::Sin(GetWorld()->GetTimeSeconds()*6)));
}

// Only the nearest one of each kind sounds, a hall full of machines would be just a roar.
void AKopHall::Listen(float Dt)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Ear = PC ? PC->GetPawn() : nullptr;
	if (!Ear || CellAt(Ear->GetActorLocation()) < 0) return; // the other hall
	const FVector At = Ear->GetActorLocation()-GetActorLocation();
	struct Voice { const TCHAR* Name; float Every, Vol, Z; };
	static const Voice Voices[] = { { TEXT("S_FDrill"),.8f,.2f,60 }, { TEXT("S_FFire"),1.3f,.3f,70 }, { TEXT("S_FPress"),1.7f,.26f,80 }, { TEXT("S_FHum"),.8f,.2f,60 }, { TEXT("S_FFly"),.8f,.07f,200 }, { TEXT("S_Coin"),1.4f,.14f,120 }, { TEXT("S_Clink"),1.4f,.16f,120 } };
	constexpr int Num = UE_ARRAY_COUNT(Voices);
	double Best[Num]; FVector Where[Num];
	for (double& B : Best) B = 1500;
	auto Try = [&](int V, FVector P) { const double D = FVector::Dist2D(P,At); if (D < Best[V]) { Best[V] = D; Where[V] = P; } };
	if (bRun)
	{
		for (int I=0; I<Wide*High; ++I)
		{
			const Tile& T = P.Tiles[I];
			const int V = T.K == Extractor ? 0 : T.K == Furnace ? 1 : T.K == Assembler ? 2 : T.K == Generator ? 3 : -1;
			if (V >= 0 && (T.State == Working || T.State == Depleted)) Try(V,Hall::Center(I));
		}
		for (const Bot& B : P.Bots) if (B.Does != Idle) Try(4,FVector((B.X+.5)*Hall::Cell,(B.Y+.5)*Hall::Cell,0));
	}
	if (P.Sales != Sold) if (const int Shop = P.Find(Seller); Shop >= 0) Try(5,Hall::Center(Shop));
	if (P.Fed != Fed) Try(6,Hall::Center(Plant::At(P.Head,MidY)));
	for (int V=0; V<Num; ++V)
	{
		if ((Next[V] -= Dt) > 0 || Best[V] >= 1500) continue;
		Next[V] = Voices[V].Every;
		if (V == 5) Sold = P.Sales;
		if (V == 6) Fed = P.Fed;
		const float Far = 1-float(Best[V])/1500;
		if (Kop::Sfx(this,Voices[V].Name,GetActorLocation()+Where[V]+FVector(0,0,Voices[V].Z),Voices[V].Vol*Far,FMath::FRandRange(.96f,1.04f))) ++Heard[V];
	}
	if (Best[5] >= 1500) Sold = P.Sales; // too far to hear, nothing to catch up on
	if (Best[6] >= 1500) Fed = P.Fed;
}

void AKopHall::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bRoom && (HasAuthority() || Snap.Num())) BuildRoom();
	if (!bRoom) return;
	if (bRun)
	{
		Clock = FMath::Min(.5f,Clock+Dt);
		while (Clock >= Step) { Clock -= Step; P.Tick(); }
		if ((Minute += Dt) >= 6)
		{
			Minute = 0;
			for (int I=0; I<NumItems; ++I) { Rate[I] = FMath::Lerp(Rate[I],P.Made[I]*10.f,.4f); P.Made[I] = 0; }
		}
	}
	if (HasAuthority() && (Sync += Dt) > 2.5f) { Sync = 0; Snap = Hall::Pack(P.Save()); }
	ShowRock();
	ShowTiles();
	if (GetNetMode() == NM_DedicatedServer) return;
	ShowLoads();
	ShowWork(Dt);
	ShowBots(Dt);
	ShowPlans();
	ShowOre();
	ShowTrouble(Dt);
	Listen(Dt);
	if ((LampT -= Dt) <= 0) { LampT = .4f; ShowLamps(); }
	// After a layer the whole head slowly drives on into its new place.
	if (!HeadRoot->GetRelativeLocation().Equals(HeadAt(),1)) HeadRoot->SetRelativeLocation(FMath::VInterpConstantTo(HeadRoot->GetRelativeLocation(),HeadAt(),Dt,260));
	if (Daylight && bOpen != P.Out())
	{
		bOpen = P.Out();
		Daylight->SetVisibility(bOpen);
		Sun->SetVisibility(bOpen);
		Cutter->SetVisibility(!bOpen);
		if (bOpen) Kop::Debris(GetWorld(),Hall::Origin(Team)+HeadAt()-FVector(100,0,0),FLinearColor(.25f,.22f,.2f),40,26,800);
	}
	if (Cutter) Cutter->AddRelativeRotation(FRotator(0,0,Dt*(bRun && !Rubble ? 12+60*P.Progress() : 0)));
}