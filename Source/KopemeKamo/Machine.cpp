#include "Kop.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "ProceduralMeshComponent.h"

static const FIntPoint DirV[4] = { {1, 0}, {0, 1}, {-1, 0}, {0, -1} };
constexpr float BeltTime = .7f;

AMachine::AMachine()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(10);
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	RootComponent = Box;
	Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Box->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Ignore);
	Vis = CreateDefaultSubobject<USceneComponent>(TEXT("Vis"));
	Vis->SetupAttachment(RootComponent);
}

void AMachine::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AMachine, Kind, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AMachine, Dir, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AMachine, Node, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AMachine, Height, COND_InitialOnly);
	DOREPLIFETIME(AMachine, Rubble);
	DOREPLIFETIME(AMachine, Hp);
	DOREPLIFETIME(AMachine, Fuel);
	DOREPLIFETIME(AMachine, bWorking);
}

AMachine* AMachine::Spawn(UWorld* W, EKind Kind, FVector Loc, FRotator Rot, uint8 Dir, int32 Node, float Height)
{
	AMachine* M = W->SpawnActorDeferred<AMachine>(AMachine::StaticClass(), FTransform(Rot, Loc), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	M->Kind = Kind; M->Dir = Dir; M->Node = Node; M->Height = Height;
	M->FinishSpawning(FTransform(Rot, Loc));
	if (AKopGameMode* GM = AKopGameMode::Get(M)) if (M->OnGrid()) GM->Grid.Add(M->CellXY(), M);
	return M;
}

bool AMachine::OnGrid() const { return Kind == EKind::Belt || Kind == EKind::Crusher || Kind == EKind::Furnace || Kind == EKind::Seller || Kind == EKind::Outlet; }
FIntPoint AMachine::Front() const { return CellXY() + DirV[Dir & 3]; }

FString AMachine::Label() const
{
	switch (Kind)
	{
	case EKind::Belt: return TEXT("Pás");
	case EKind::Crusher: return TEXT("Drtič");
	case EKind::Furnace: return Fuel ? FString::Printf(TEXT("Pec · palivo %d"), Fuel) : TEXT("Pec · chce uhlí!");
	case EKind::Drill: return Rubble ? TEXT("ZASYPANÝ VRTÁK · odkopej ho!") : TEXT("Vrták");
	case EKind::Support: return FString::Printf(TEXT("Podpěra · vydrží ještě %d×"), Hp);
	case EKind::Lamp: return TEXT("Lampa");
	case EKind::Seller: return TEXT("Výkupna");
	case EKind::Outlet: return TEXT("Skluz z dolu");
	case EKind::Hopper: return TEXT("Násypka · posílá rudu nahoru");
	case EKind::Shop: return TEXT("Krám strejdy Franty");
	case EKind::LiftCall: return TEXT("Přivolat výtah");
	default: return TEXT("");
	}
}

void AMachine::Model(FKit& K, EKind Kind, float Height)
{
	using namespace Kop;
	switch (Kind)
	{
	case EKind::Belt:
		K.Paint(Steel * .6f, 1);
		for (int32 s = -1; s <= 1; s += 2)
		{
			K.Box(FVector(0, s * 46, 42), FVector(120, 9, 20), 2.5f);
			K.Box(FVector(-38, s * 46, 16), FVector(9, 7, 36), 1.5f).Box(FVector(38, s * 46, 16), FVector(9, 7, 36), 1.5f);
		}
		K.Paint(Dark).Box(FVector(0, 0, 43), FVector(120, 84, 9), 1);
		break;
	case EKind::Crusher:
		K.Paint(Teal, .35f).Box(FVector(0, 0, 58), FVector(112, 108, 110), 7);
		K.Paint(Steel, 1).Box(FVector(0, 0, 8), FVector(118, 114, 16), 3).Box(FVector(0, 0, 114), FVector(118, 114, 9), 3);
		K.Paint(Dark, .4f).Box(FVector(-57, 0, 62), FVector(4, 72, 46), 1).Box(FVector(57, 0, 62), FVector(4, 72, 46), 1);
		K.Paint(Yellow);
		for (int32 s = -1; s <= 1; s += 2) K.Box(FVector(0, s * 55, 60), FVector(74, 3, 18), 1);
		for (int32 a = -1; a <= 1; a += 2) for (int32 b = -1; b <= 1; b += 2) K.Paint(Steel, 1).Cyl(FVector(a * 44, b * 44, 112), 6, 6, 62, 8);
		K.Paint(Steel * .8f, 1).Box(FVector(0, 0, 176), FVector(108, 104, 14), 4);
		break;
	case EKind::Furnace:
		for (int32 r = 0; r < 6; ++r) for (int32 i = 0; i < 10; ++i)
		{
			const float a = 2 * PI * (i + (r & 1) * .5f) / 10, R = 52 - r * 2.2f;
			K.At(FVector(FMath::Cos(a) * R, FMath::Sin(a) * R, 14 + r * 23), FRotator(0, FMath::RadiansToDegrees(a), 0));
			K.Paint(FLinearColor(.34f, .125f, .07f) * (.75f + .5f * Hash(r, i, 0, 3))).Box(FVector::ZeroVector, FVector(15, 31, 21), 3);
		}
		K.At().Paint(Dark).Cyl(FVector(0, 0, 0), 46, 38, 140, 12);
		K.Paint(Steel * .6f, 1).Cyl(FVector(0, 0, 138), 46, 42, 9, 14);
		K.Paint(FLinearColor(.28f, .11f, .06f)).Cyl(FVector(0, 0, 145), 21, 18, 95, 10, false).Paint(Steel * .5f, 1).Cyl(FVector(0, 0, 236), 24, 24, 8, 10);
		K.Paint(Dark, .5f).Box(FVector(-52, 0, 60), FVector(12, 64, 46), 3).Box(FVector(52, 0, 60), FVector(12, 64, 46), 3);
		break;
	case EKind::Drill: // osa +X miri do skaly
		K.Paint(Yellow, .2f).Box(FVector(-38, 0, 0), FVector(72, 58, 54), 7).Paint(Dark, .5f).Box(FVector(-40, 0, 29), FVector(48, 40, 7), 2);
		K.Paint(Steel, 1).Cyl(FVector(-6, 0, 0), 24, 21, 16, 12, true, FVector(1, 0, 0));
		for (int32 s = -1; s <= 1; s += 2) K.Paint(Steel * .6f, 1).Cyl(FVector(-46, s * 26, -18), 5, 5, 62, 7, true, FVector(-.3f, s * .5f, -1)).Paint(Dark).Box(FVector(-37, s * 29.5f, 4), FVector(40, 3, 10), 1);
		K.Paint(Rust, .7f).Cyl(FVector(-66, 14, 20), 5, 5, 32, 8);
		K.Paint(Dark, .2f).Cyl(FVector(-74, -8, 0), 11, 11, 12, 10, true, FVector(-1, 0, 0));
		break;
	case EKind::Support:
		for (int32 s = -1; s <= 1; s += 2)
		{
			K.Paint(Wood).Cyl(FVector(0, s * 88, 0), 13, 11.5f, Height - 16, 9, false).Paint(WoodDark).Box(FVector(0, s * 88, 3), FVector(44, 44, 9), 2);
			K.Paint(Wood * .85f).Cyl(FVector(0, s * 86, Height - 86), 7, 7, 82, 7, false, FVector(0, -s * 52, 62));
		}
		K.Paint(Wood * 1.1f).Box(FVector(0, 0, Height - 12), FVector(30, 236, 24), 5);
		K.Paint(Steel * .7f, 1).Box(FVector(0, 88, Height - 34), FVector(30, 30, 7), 1.5f).Box(FVector(0, -88, Height - 34), FVector(30, 30, 7), 1.5f);
		break;
	case EKind::Lamp:
		K.Paint(Dark, .7f).Cyl(FVector(0, 0, 0), 15, 13, 7, 12).Cyl(FVector(0, 0, 34), 14, 5, 9, 12);
		for (int32 i = 0; i < 4; ++i) K.Cyl(FVector(11 * FMath::Cos(i * PI / 2), 11 * FMath::Sin(i * PI / 2), 6), 1.3f, 1.3f, 29, 5);
		K.Paint(Warm, 0, 1).Cyl(FVector(0, 0, 8), 7, 5, 24, 10).Paint(Steel, 1).Cyl(FVector(-9, 0, 50), 1.4f, 1.4f, 18, 5, true, FVector(1, 0, 0));
		break;
	case EKind::Seller:
		for (int32 i = 0; i < 6; ++i) K.Paint(Wood * (i & 1 ? 1.1f : .85f)).Box(FVector(0, 0, 10 + i * 17), FVector(116, 116, 17), 3);
		K.Paint(Steel, 1);
		for (int32 a = -1; a <= 1; a += 2) for (int32 b = -1; b <= 1; b += 2) K.Box(FVector(a * 55, b * 55, 54), FVector(12, 12, 110), 2);
		K.Paint(FLinearColor(.02f, .02f, .02f)).Box(FVector(0, 0, 103), FVector(94, 94, 5), 1);
		K.Paint(Wood).Box(FVector(0, 58, 150), FVector(10, 10, 130), 2).Paint(Cream).Box(FVector(0, 58, 208), FVector(108, 9, 58), 4);
		K.Paint(Yellow, 1, .1f).Cyl(FVector(0, 52, 208), 21, 21, 5, 18, true, FVector(0, -1, 0)).Cyl(FVector(0, 66, 208), 21, 21, 3, 18, true, FVector(0, 1, 0));
		break;
	case EKind::Outlet:
		K.Paint(Rust, .5f).Box(FVector(-20, 0, 120), FVector(76, 88, 90), 6).Paint(Steel * .7f, 1).Box(FVector(-20, 0, 168), FVector(84, 96, 10), 3);
		for (int32 s = -1; s <= 1; s += 2) K.Paint(Steel * .6f, 1).Box(FVector(-20, s * 40, 40), FVector(12, 10, 82), 2);
		K.At(FVector(34, 0, 82), FRotator(-34, 0, 0)).Paint(Steel, 1).Box(FVector::ZeroVector, FVector(96, 70, 5), 1.5f).Box(FVector(0, 34, 9), FVector(96, 5, 20), 1.5f).Box(FVector(0, -34, 9), FVector(96, 5, 20), 1.5f);
		K.At().Paint(Dark, .5f).Cyl(FVector(-20, 0, 170), 12, 12, 70, 10).Cyl(FVector(-20, 0, 236), 12, 12, 330, 10, true, FVector(1, 0, .05f));
		break;
	case EKind::Hopper:
		K.Paint(Steel * .75f, 1).Cyl(FVector(0, 0, 40), 24, 62, 58, 8, false).Paint(Yellow).Cyl(FVector(0, 0, 96), 65, 65, 9, 8, false);
		K.Paint(FLinearColor(.015f, .015f, .015f)).Cyl(FVector(0, 0, 101), 54, 54, 5, 8, false);
		K.Paint(Dark, .6f).Cyl(FVector(0, 0, 0), 17, 17, 44, 10);
		for (int32 i = 0; i < 4; ++i) K.Paint(Rust, .5f).Cyl(FVector(44 * FMath::Cos(i * PI / 2 + .78f), 44 * FMath::Sin(i * PI / 2 + .78f), 0), 4.5f, 4.5f, 74, 6);
		K.Paint(Steel * .5f, 1).Cyl(FVector(0, 0, 18), 9, 9, 250, 8, true, FVector(1, 0, 0));
		break;
	case EKind::Shop: // pult smeruje na +X
		for (int32 i = 0; i < 9; ++i) K.Paint(Wood * (i & 1 ? 1.1f : .88f)).Box(FVector(52, -132 + i * 33, 48), FVector(12, 32, 94), 3);
		K.Paint(Wood * 1.25f).Box(FVector(46, 0, 98), FVector(66, 318, 10), 4);
		for (int32 s = -1; s <= 1; s += 2) K.Paint(WoodDark).Box(FVector(66, s * 150, 125), FVector(14, 14, 250), 3).Box(FVector(-96, s * 150, 135), FVector(14, 14, 270), 3).Paint(Wood * .8f).Box(FVector(-20, s * 152, 100), FVector(150, 8, 200), 2);
		K.Paint(Wood * .7f).Box(FVector(-98, 0, 118), FVector(8, 300, 236), 2);
		for (int32 i = 0; i < 9; ++i) { K.At(FVector(-6, -140 + i * 35, 266), FRotator(-9, 0, 0)).Paint(i & 1 ? FLinearColor(.75f, .68f, .55f) : FLinearColor(.55f, .06f, .035f)).Box(FVector::ZeroVector, FVector(228, 35, 8), 2); }
		K.At();
		for (int32 i = 0; i < 2; ++i) K.Paint(WoodDark).Box(FVector(-84, 0, 128 + i * 52), FVector(26, 270, 6), 1.5f);
		for (int32 i = 0; i < 6; ++i) K.Paint(i % 3 == 0 ? Red : (i % 3 == 1 ? Teal : Yellow)).Cyl(FVector(-84, -105 + i * 42, 131), 9, 9, 24, 8).Paint(i & 1 ? Cream : Rust).Box(FVector(-84, -100 + i * 40, 193), FVector(20, 26, 20), 2);
		// strejda Franta
		K.Paint(FLinearColor(.12f, .22f, .42f)).Ball(FVector(-28, 10, 92), FVector(34, 38, 52), 16);
		K.Paint(Skin).Ball(FVector(-24, 10, 158), FVector(25, 24, 26), 16).Ball(FVector(3, 10, 156), FVector(8), 10);
		K.Paint(FLinearColor(.55f, .52f, .48f)).Ball(FVector(-1, 19, 147), FVector(7, 11, 5), 10).Ball(FVector(-1, 1, 147), FVector(7, 11, 5), 10);
		K.Paint(FLinearColor::White).Ball(FVector(-3, 19, 165), FVector(5), 8).Ball(FVector(-3, 1, 165), FVector(5), 8).Paint(FLinearColor::Black).Ball(FVector(1.5f, 18, 165), FVector(2.2f), 6).Ball(FVector(1.5f, 2, 165), FVector(2.2f), 6);
		K.Paint(FLinearColor(.10f, .16f, .10f)).Cyl(FVector(-25, 10, 172), 27, 23, 14, 14).Cyl(FVector(-17, 10, 172), 32, 32, 3, 14);
		K.Paint(Warm, 0, 1).Ball(FVector(38, -110, 222), FVector(9, 9, 12), 8).Ball(FVector(38, 110, 222), FVector(9, 9, 12), 8);
		break;
	case EKind::LiftCall:
		K.Paint(Steel * .6f, 1).Cyl(FVector(0, 0, 0), 6, 6, 100, 8).Paint(Yellow).Box(FVector(0, 0, 112), FVector(18, 32, 42), 4).Paint(FLinearColor(.1f, .9f, .2f), 0, .9f).Ball(FVector(10, 0, 114), FVector(7), 10);
		break;
	default: break;
	}
}

bool AMachine::Part(FKit& M, EKind Kind, int32 I, FVector& At)
{
	if (Kind == EKind::Belt && I < 3)
	{
		M.Paint(Kop::Yellow * .8f);
		M.At(FVector(0, 17, 0), FRotator(0, 38, 0)).Box(FVector::ZeroVector, FVector(7, 44, 2), .5f).At(FVector(0, -17, 0), FRotator(0, -38, 0)).Box(FVector::ZeroVector, FVector(7, 44, 2), .5f);
		At = FVector(-40 + I * 40, 0, 48);
		return true;
	}
	if (I > 0) return false;
	At = FVector::ZeroVector;
	if (Kind == EKind::Crusher)
	{
		M.Paint(Kop::Steel, 1).Cyl(FVector(0, 0, 0), 17, 17, 66, 12).Box(FVector(0, 0, 0), FVector(84, 80, 20), 4).Paint(Kop::Rust, .6f).Box(FVector(0, 0, 12), FVector(56, 52, 12), 3);
		At.Z = 136;
		return true;
	}
	if (Kind == EKind::Furnace)
	{
		M.Paint(FLinearColor(1, .28f, .03f), 0, 1).Box(FVector(-56, 0, 58), FVector(6, 48, 30), 2).Box(FVector(56, 0, 58), FVector(6, 48, 30), 2);
		return true;
	}
	if (Kind == EKind::Drill)
	{
		M.Paint(Kop::Steel * 1.2f, 1).Cyl(FVector(0, 0, 0), 19, 1.5f, 62, 9, false, FVector(1, 0, 0));
		for (int32 i = 0; i < 12; ++i)
		{
			const float t = i / 12.f, a = i * .95f, R = 19 * (1 - t) + 2;
			M.At(FVector(5 + t * 50, FMath::Cos(a) * R, FMath::Sin(a) * R), FRotator(0, 0, FMath::RadiansToDegrees(a))).Paint(Kop::Dark, .8f).Box(FVector::ZeroVector, FVector(6, 9, 9), 1.5f);
		}
		At.X = 8;
		return true;
	}
	return false;
}

void AMachine::Full(FKit& K, EKind Kind, float Height)
{
	Model(K, Kind, Height);
	for (int32 i = 0;; ++i)
	{
		FKit M;
		FVector At;
		if (!Part(M, Kind, i, At)) break;
		const int32 B = K.V.Num();
		for (const FVector& V : M.V) K.V.Add(V + At);
		for (int32 T : M.T) K.T.Add(T + B);
		K.N.Append(M.N); K.UV.Append(M.UV); K.UV1.Append(M.UV1); K.C.Append(M.C);
	}
}

void AMachine::Build()
{
	bBuilt = true;
	FVector E(56, 54, 60), Off(0, 0, 60);
	switch (Kind)
	{
	case EKind::Belt: E = FVector(60, 50, 24); Off.Z = 24; break;
	case EKind::Crusher: E = FVector(58, 56, 90); Off.Z = 90; break;
	case EKind::Furnace: E = FVector(54, 54, 100); Off.Z = 100; break;
	case EKind::Drill: E = FVector(40, 32, 34); Off = FVector(-38, 0, 0); break;
	case EKind::Support: E = FVector(14, 14, Height / 2); Off = FVector(0, 88, Height / 2); break;
	case EKind::Lamp: E = FVector(14, 14, 26); Off.Z = 26; break;
	case EKind::Seller: E = FVector(58, 58, 55); Off.Z = 55; break;
	case EKind::Outlet: E = FVector(56, 48, 85); Off = FVector(-14, 0, 85); break;
	case EKind::Hopper: E = FVector(58, 58, 52); Off.Z = 52; break;
	case EKind::Shop: E = FVector(95, 155, 130); Off = FVector(-15, 0, 130); break;
	case EKind::LiftCall: E = FVector(16, 20, 68); Off.Z = 68; break;
	default: break;
	}
	// koren zustava v pocatku policka, kolize je zvlastni krabice (stejna na obou stranach)
	Box->SetBoxExtent(FVector(2));
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	auto Col = [&](FVector O, FVector Ex)
	{
		UBoxComponent* B = NewObject<UBoxComponent>(this, *FString::Printf(TEXT("Col%d"), int32(O.Y)));
		B->SetupAttachment(RootComponent);
		B->SetRelativeLocation(O);
		B->SetBoxExtent(Ex);
		B->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		B->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Ignore);
		B->SetNetAddressable();
		if (Kind == EKind::Lamp) B->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		B->RegisterComponent();
	};
	Col(Off, E);
	if (Kind == EKind::Support) Col(FVector(0, -88, Height / 2), E);
	if (GetNetMode() == NM_DedicatedServer) return;

	FKit K;
	Model(K, Kind, Height);
	UProceduralMeshComponent* Base = Kop::Make(this, Vis, K);
	auto Glow = [&](FVector P, FLinearColor C, float I, float Rad)
	{
		Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(Vis);
		Light->SetRelativeLocation(P);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(I);
		Light->SetAttenuationRadius(Rad);
		Light->SetLightColor(C);
		Light->SetCastShadows(false);
		Light->RegisterComponent();
	};
	for (int32 i = 0;; ++i)
	{
		FKit M;
		FVector At;
		if (!Part(M, Kind, i, At)) break;
		Mov.Add(Kop::Make(this, Vis, M, At));
		if (Kind == EKind::Belt) Mov.Last()->SetCastShadow(false);
	}
	if (Kind == EKind::Furnace)
	{
		GlowMid = Mov[0]->CreateDynamicMaterialInstance(0);
		Glow(FVector(0, 80, 90), FLinearColor(1, .4f, .1f), 0, 450);
	}
	else if (Kind == EKind::Drill)
	{
		// hadice k nasypce na patre
		const FVector A(-84, -8, 0);
		const FVector Hop = GetActorTransform().InverseTransformPosition(FVector(Kop::Shaft.X - 330, 330, Kop::FloorZ(Kop::FloorOf(GetActorLocation().Z)) + 40));
		FKit H;
		FVector Last = A;
		const FVector Dn = GetActorTransform().InverseTransformVector(FVector(0, 0, -1));
		for (int32 i = 1; i <= 18; ++i)
		{
			const float t = i / 18.f;
			const FVector P = FMath::Lerp(A, Hop, t) + Dn * 60 * FMath::Sin(t * PI);
			H.Paint(i & 1 ? FLinearColor(.06f, .06f, .07f) : FLinearColor(.12f, .10f, .05f), .2f).Cyl(Last, 7, 7, FVector::Dist(Last, P) + 2, 7, true, P - Last);
			Last = P;
		}
		Kop::Make(this, Vis, H);
		FKit S;
		S.Paint(Kop::Red, 0, 1).Ball(FVector(-38, 0, 40), FVector(9, 9, 11), 10);
		Mov.Add(Kop::Make(this, Vis, S));
		Mov[1]->SetVisibility(false);
	}
	else if (Kind == EKind::Outlet)
	{
		FKit S;
		S.Paint(Kop::Red, 0, 1).Ball(FVector(-20, 30, 186), FVector(12, 12, 15), 12);
		Mov.Add(Kop::Make(this, Vis, S));
		GlowMid = Mov[0]->CreateDynamicMaterialInstance(0);
		Glow(FVector(-20, 30, 215), FLinearColor(1, .06f, .02f), 0, 900);
	}
	else if (Kind == EKind::Lamp) { Glow(FVector(0, 0, 45), Kop::Warm, 11, 850); Base->SetCastShadow(false); }
	else if (Kind == EKind::Shop) Glow(FVector(40, 0, 205), Kop::Warm, 9, 520);
	OnRep_Rubble();
}

void AMachine::BeginPlay() { Super::BeginPlay(); if (!bBuilt) Build(); }

void AMachine::EndPlay(const EEndPlayReason::Type R)
{
	if (R == EEndPlayReason::Destroyed && HasAuthority())
	{
		for (AItem* I : In) if (IsValid(I)) I->SetFree(FVector(0, 0, 150));
		if (AKopGameMode* GM = AKopGameMode::Get(this)) if (OnGrid()) GM->Grid.Remove(CellXY());
	}
	Super::EndPlay(R);
}

void AMachine::OnRep_Rubble()
{
	if (!bBuilt || Kind != EKind::Drill) return;
	if (Rubble && !RubbleVis)
	{
		FKit K;
		const FVector Up = GetActorTransform().InverseTransformVector(FVector::UpVector);
		for (int32 i = 0; i < 9; ++i)
			K.Paint(FLinearColor(.15f, .19f, .25f) * FMath::FRandRange(.7f, 1.3f)).Rock(FVector(-35, 0, 0) + Up * FMath::FRandRange(-25.f, 45.f) + FMath::VRand() * 42, FVector(FMath::FRandRange(24.f, 42.f)), i);
		RubbleVis = Kop::Make(this, Vis, K);
	}
	if (RubbleVis) { RubbleVis->SetVisibility(Rubble > 0); RubbleVis->SetRelativeScale3D(FVector(.6f + .08f * Rubble)); }
	if (Mov.Num() > 1) Mov[1]->SetVisibility(Rubble > 0);
}

bool AMachine::Accepts(const AMachine* From) const
{
	if (From && From->CellXY() == Front() && Kind != EKind::Seller) return false; // proti proudu ne
	switch (Kind)
	{
	case EKind::Belt: return In.Num() == 0;
	case EKind::Crusher: case EKind::Furnace: return In.Num() + Out.Num() < 3;
	case EKind::Seller: return true;
	default: return false;
	}
}

void AMachine::Take(AItem* I)
{
	In.Add(I);
	const FVector C = GetActorLocation() + FVector(0, 0, 64);
	const float D = FVector::Dist(I->GetActorLocation(), C);
	I->StartRide(I->GetActorLocation(), C, FMath::Clamp(D / Kop::Cell * BeltTime, .15f, BeltTime * 1.2f));
}

bool AMachine::Push(uint8 Code)
{
	AKopGameMode* GM = AKopGameMode::Get(this);
	AMachine* N = GM->At(Front());
	const FVector P = GetActorLocation() + FVector(DirV[Dir].X, DirV[Dir].Y, 0) * 55 + FVector(0, 0, 64);
	if (N)
	{
		if (!N->Accepts(this)) return false;
		N->Take(AItem::Spawn(GetWorld(), Code, P, FVector::ZeroVector));
		return true;
	}
	// pred strojem nic neni -> pada na zem, ale jen rozumne mnozstvi
	int32 Near = 0;
	for (TActorIterator<AItem> It(GetWorld()); It; ++It) if (!It->Ride.bOn && FVector::Dist2D(It->GetActorLocation(), P) < 260) ++Near;
	if (Near > 20) return false;
	AItem::Spawn(GetWorld(), Code, P + FVector(DirV[Dir].X, DirV[Dir].Y, 0) * 14, FVector(DirV[Dir].X, DirV[Dir].Y, 0) * FMath::FRandRange(90.f, 170.f) + FVector(FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-40.f, 40.f), 60));
	return true;
}

void AMachine::ServerTick(float Dt)
{
	AKopGameMode* GM = AKopGameMode::Get(this);
	AKopState* G = AKopState::Get(this);
	if (!GM || !G) return;
	In.RemoveAll([](AItem* I) { return !IsValid(I); });

	if (Kind == EKind::Belt)
	{
		if (In.Num() && In[0]->RideDone())
		{
			AItem* I = In[0];
			AMachine* N = GM->At(Front());
			if (N && N->Accepts(this)) { In.RemoveAt(0); N->Take(I); }
			else if (!N)
			{
				int32 Near = 0;
				for (TActorIterator<AItem> It(GetWorld()); It; ++It) if (!It->Ride.bOn && FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) < 260) ++Near;
				if (Near < 20) { In.RemoveAt(0); I->SetActorLocation(GetActorLocation() + FVector(DirV[Dir].X * 70, DirV[Dir].Y * 70, 64)); I->SetFree(FVector(DirV[Dir].X, DirV[Dir].Y, 0) * 150); }
			}
		}
	}
	else if (Kind == EKind::Seller)
	{
		for (int32 i = In.Num() - 1; i >= 0; --i) if (In[i]->RideDone())
		{
			GM->Earn(Kop::Value(In[i]->Code), GetActorLocation() + FVector(0, 0, 170));
			In[i]->Destroy();
			In.RemoveAt(i);
		}
	}
	else if (Kind == EKind::Crusher || Kind == EKind::Furnace)
	{
		const bool bFur = Kind == EKind::Furnace;
		if (Out.Num() && Push(Out[0])) Out.RemoveAt(0);
		bWorking = Work > 0;
		if (Work > 0)
		{
			Work -= Dt;
			if (Work <= 0 && In.Num())
			{
				const uint8 C = In[0]->Code;
				In[0]->Destroy();
				In.RemoveAt(0);
				const int32 St = Kop::StageOf(C);
				Out.Add(Kop::Code(Kop::OreOf(C), bFur ? (St == 1 ? 3 : 2) : 1));
				if (bFur) Fuel--;
				G->MultiSfx(TEXT("S_Machine"), GetActorLocation(), .5f, bFur ? .8f : 1.1f);
			}
		}
		else if (In.Num() && In[0]->RideDone() && Out.Num() == 0)
		{
			const uint8 C = In[0]->Code;
			const bool bCoal = Kop::OreOf(C) == EOre::Coal;
			const int32 St = Kop::StageOf(C);
			auto Eat = [&] { In[0]->Destroy(); In.RemoveAt(0); };
			if (bFur && bCoal && Fuel <= 12) { Fuel += 4; Eat(); }
			else if (bCoal || (bFur ? (St >= 2 || Fuel == 0) : St != 0)) { Eat(); Out.Add(C); } // nema co delat, propusti
			else Work = bFur ? 1.6f : 1.1f;
		}
	}
	else if (Kind == EKind::Outlet)
	{
		GM->HoistT -= Dt;
		bWorking = !G->Alarm.IsEmpty();
		if (GM->HoistT <= 0 && GM->Hoist.Num() && !bWorking && GM->Hoist[0].Ready <= GetWorld()->GetTimeSeconds() && Push(GM->Hoist[0].Code))
		{
			GM->Hoist.RemoveAt(0);
			GM->HoistT = .75f;
		}
	}
	else if (Kind == EKind::Drill)
	{
		bWorking = Rubble == 0 && GM->Hoist.Num() < 40;
		if (bWorking)
		{
			Work += Dt * (1 + .6f * G->Lvl(ELvl::Drill));
			if (Work > 5 && GM->World->Nodes.IsValidIndex(Node)) { Work = 0; GM->SendUp(Kop::Code(GM->World->Nodes[Node].Ore, 0), 4); }
		}
	}
}

void AMachine::Tick(float Dt)
{
	Super::Tick(Dt);
	if (HasAuthority()) ServerTick(Dt);
	if (GetNetMode() == NM_DedicatedServer || !bBuilt) return;
	Anim += Dt;
	const float T = GetWorld()->GetTimeSeconds();
	switch (Kind)
	{
	case EKind::Belt:
		for (int32 i = 0; i < Mov.Num(); ++i) Mov[i]->SetRelativeLocation(FVector(-60 + FMath::Fmod(i * 40 + T * Kop::Cell / BeltTime, 120.f), 0, 48));
		break;
	case EKind::Crusher:
		if (Mov.Num()) Mov[0]->SetRelativeLocation(FVector(0, 0, bWorking ? 126 + 16 * FMath::Abs(FMath::Sin(Anim * 9)) : 142));
		if (bWorking && (FxT -= Dt) < 0) { FxT = .35f; Kop::Debris(GetWorld(), GetActorLocation() + FVector(0, 0, 122), FLinearColor(.3f, .24f, .18f), 4, 4, 170); }
		break;
	case EKind::Furnace:
	{
		const float On = Fuel || bWorking ? (bWorking ? 1.f : .35f) : .02f, F = On * (.85f + .15f * FMath::Sin(T * 17) * FMath::Sin(T * 7.3f));
		if (GlowMid) GlowMid->SetScalarParameterValue(TEXT("Glow"), F);
		if (Light) Light->SetIntensity(9 * F);
		if (bWorking && (FxT -= Dt) < 0) { FxT = .4f; Kop::Puff(GetWorld(), GetActorLocation() + FVector(0, 0, 262), FLinearColor(.32f, .29f, .27f), 1, .4f, 2.6f); }
		break;
	}
	case EKind::Drill:
		if (bWorking && Mov.Num())
		{
			Mov[0]->AddLocalRotation(FRotator(0, 0, 540 * Dt));
			Vis->SetRelativeLocation(FVector(FMath::Sin(Anim * 31) * 1.2f, FMath::Sin(Anim * 27) * .8f, 0));
			if ((FxT -= Dt) < 0) { FxT = FMath::FRandRange(.7f, 1.2f); Kop::Debris(GetWorld(), GetActorTransform().TransformPosition(FVector(40, 0, 0)), FLinearColor(.25f, .2f, .17f), 4, 5, 190); Kop::Sfx(this, TEXT("S_Machine"), GetActorLocation(), .22f, .7f); }
		}
		else if (Rubble && Mov.Num() > 1) Mov[1]->SetVisibility(FMath::Fmod(T, .7f) < .4f);
		break;
	case EKind::Outlet:
	{
		const float F = bWorking ? (.5f + .5f * FMath::Sin(T * 8)) : 0;
		if (GlowMid) GlowMid->SetScalarParameterValue(TEXT("Glow"), F);
		if (Light) Light->SetIntensity(45 * F);
		if (bWorking && (FxT -= Dt) < 0) { FxT = 4; Kop::Sfx(this, TEXT("S_Alarm"), GetActorLocation(), .6f, 1); }
		break;
	}
	default: break;
	}
}
