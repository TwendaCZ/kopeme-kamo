#include "Kop.h"
#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "ProceduralMeshComponent.h"
#include "Async/ParallelFor.h"

AWorldGen::AWorldGen()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);

	for (int32 i = 0; i < CX * CY * CZ; ++i)
	{
		// vychozi podobjekty maji na serveru i klientovi stejne jmeno, takze na nich muze postava stat i po siti
		UProceduralMeshComponent* P = CreateDefaultSubobject<UProceduralMeshComponent>(*FString::Printf(TEXT("Chunk%d"), i));
		P->SetupAttachment(RootComponent);
		P->SetMobility(EComponentMobility::Static);
		P->bUseComplexAsSimpleCollision = true;
		P->SetCollisionProfileName(TEXT("BlockAll"));
		Chunks.Add(P);
	}
	const FVector WP[4] = { {2450, 0, 0}, {-2150, 0, 0}, {0, 2150, 0}, {0, -2150, 0} };
	for (int32 i = 0; i < 4; ++i)
	{
		UBoxComponent* B = CreateDefaultSubobject<UBoxComponent>(*FString::Printf(TEXT("Wall%d"), i));
		B->SetupAttachment(RootComponent);
		B->SetRelativeLocation(WP[i] + FVector(0, 0, 1000));
		B->SetBoxExtent(i < 2 ? FVector(20, 2500, 1300) : FVector(2500, 20, 1300));
		B->SetCollisionProfileName(TEXT("InvisibleWall"));
		Walls.Add(B);
	}

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetRelativeRotation(FRotator(-24, 38, 0));
	Sun->SetLightColor(FLinearColor(1.f, .74f, .46f));
	Sun->SetIntensity(7);
	Sun->DynamicShadowDistanceMovableLight = 9000;
	Sun->DynamicShadowCascades = 3;
	Sun->SetAtmosphereSunLight(true);
	Sun->LightSourceAngle = 1.2f;
	Sun->ForwardShadingPriority = 1;
	Sun->LightingChannels.bChannel1 = true;

	Fill = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Fill")); // slabe protisvetlo, at stiny nejsou cerne
	Fill->SetupAttachment(RootComponent);
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->SetRelativeRotation(FRotator(-50, -140, 0));
	Fill->SetLightColor(FLinearColor(.45f, .6f, 1.f));
	Fill->SetIntensity(.5f);
	Fill->SetCastShadows(false);
	Fill->SetAtmosphereSunLight(false);
	Fill->LightingChannels.bChannel1 = true;

	Sky = CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky"));
	Sky->SetupAttachment(RootComponent);
	Sky->SetMobility(EComponentMobility::Movable);
	Sky->bRealTimeCapture = true;

	Atmo = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmo"));
	Atmo->SetupAttachment(RootComponent);
	Atmo->SkyLuminanceFactor = FLinearColor(2.3f, 2.5f, 3.1f);

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(RootComponent);
	Fog->SetRelativeLocation(FVector(0, 0, 200));
	Fog->FogDensity = .012f;
	Fog->FogHeightFalloff = .12f;
	Fog->SecondFogData.FogDensity = 0;
	Fog->bEnableVolumetricFog = true;
	Fog->VolumetricFogScatteringDistribution = .35f;
	Fog->VolumetricFogExtinctionScale = 1.4f;
	Fog->VolumetricFogDistance = 5000;

	Post = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Post"));
	Post->SetupAttachment(RootComponent);
	Post->bUnbound = true;
	FPostProcessSettings& S2 = Post->Settings;
	S2.bOverride_BloomIntensity = true; S2.BloomIntensity = .55f;
	S2.bOverride_VignetteIntensity = true; S2.VignetteIntensity = .45f;
	S2.bOverride_AmbientOcclusionIntensity = true; S2.AmbientOcclusionIntensity = .8f;
	S2.bOverride_AmbientOcclusionRadius = true; S2.AmbientOcclusionRadius = 120;
	S2.bOverride_ColorSaturation = true; S2.ColorSaturation = FVector4(1.12, 1.12, 1.12, 1);
	S2.bOverride_ColorContrast = true; S2.ColorContrast = FVector4(1.06, 1.06, 1.06, 1);
	S2.bOverride_MotionBlurAmount = true; S2.MotionBlurAmount = 0;
	S2.bOverride_AutoExposureMethod = true; S2.AutoExposureMethod = AEM_Manual;
	S2.bOverride_AutoExposureApplyPhysicalCameraExposure = true; S2.AutoExposureApplyPhysicalCameraExposure = false;
	S2.bOverride_AutoExposureBias = true; S2.AutoExposureBias = 0;
}

void AWorldGen::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWorldGen, Seed);
	DOREPLIFETIME(AWorldGen, Dead);
}

AWorldGen* AWorldGen::Get(const UObject* C)
{
	if (UWorld* W = C ? C->GetWorld() : nullptr) for (TActorIterator<AWorldGen> It(W); It; ++It) return *It;
	return nullptr;
}

void AWorldGen::OnRep_Seed() { if (Seed && !bGenerated) Generate(Seed); }

static float RoomBox(FVector P, FVector C, FVector H, float R)
{
	const FVector Q = (P - C).GetAbs() - (H - FVector(R));
	const FVector M(FMath::Max(Q.X, 0.), FMath::Max(Q.Y, 0.), FMath::Max(Q.Z, 0.));
	return M.Size() + FMath::Min(Q.GetMax(), 0.) - R;
}

static float Capsule(FVector P, FVector A, FVector B, float R)
{
	return FMath::PointDistToSegment(P, A, B) - R;
}

float AWorldGen::BaseDens(FVector P) const
{
	const float n1 = Kop::Noise(P / 330, Seed), n2 = Kop::Noise(P / 130, Seed + 5);
	// povrch: rovny dvorek, na +X skala, po obvodu mirne kopecky
	const float Edge = FMath::Max(FMath::Abs(P.Y) - 1750, -1750 - P.X);
	const float Cliff = FMath::SmoothStep(1180.f, 1750.f, float(P.X + n1 * 120 + FMath::Abs(P.Y) * .05f));
	const float Hgt = Cliff * (620 + 260 * Kop::Noise(FVector(P.X / 420, P.Y / 420, 2), Seed + 1))
		+ FMath::SmoothStep(0.f, 500.f, Edge) * (90 + 90 * Kop::Noise(FVector(P.X / 260, P.Y / 260, 7), Seed + 2));
	float d = Hgt - P.Z;
	if (Cliff > .02f) d += (n2 * 45 + n1 * 60) * Cliff;

	// patro 1: startovni jeskyne kolem sachty; patro 2 pod nim
	const float rough = n2 * 38 + n1 * 30;
	const float r1 = RoomBox(P, FVector(660, 60, -710), FVector(620, 520, 190), 130) + rough * float(P.Z > -850);
	const float r2 = RoomBox(P, FVector(620, -80, -1795), FVector(660, 560, 205), 130) + rough * float(P.Z > -1950);
	// zaval: napul prokopana chodba z patra 1 dolu
	const float x1 = Capsule(P, FVector(-60, 260, -800), FVector(-560, 520, -830), 125) + n2 * 25;
	const float x2 = Capsule(P, FVector(-560, 520, -850), FVector(-620, 420, -1290), 125) + n2 * 25;
	const float x3 = Capsule(P, FVector(-560, 330, -1690), FVector(60, -60, -1850), 135) + n2 * 25;
	d = FMath::Min(d, FMath::Min(FMath::Min3(r1, r2, x1), FMath::Min(x2, x3)));

	// sachta
	if (P.Z > Kop::Floor2 - 5)
	{
		const float sh = FMath::Max(FMath::Abs(P.X - Kop::Shaft.X), FMath::Abs(P.Y - Kop::Shaft.Y)) - Kop::ShaftHalf;
		d = FMath::Min(d, sh);
	}
	// rovne podlahy u sachty
	return FMath::Clamp(d, -160.f, 160.f);
}

void AWorldGen::Generate(int32 InSeed)
{
	const double T0 = FPlatformTime::Seconds();
	Seed = InSeed;
	bGenerated = true;
	D.SetNumUninitialized(NX * NY * NZ);
	ParallelFor(NZ, [&](int32 z)
	{
		for (int32 y = 0; y < NY; ++y) for (int32 x = 0; x < NX; ++x) D[Ix(x, y, z)] = BaseDens(Org + FVector(x, y, z) * S);
	});
	BuildNodes();
	for (int32 c = 0; c < Chunks.Num(); ++c) BuildChunk(c, false);
	if (GetNetMode() != NM_DedicatedServer) BuildDecor();
	bReady = HasAuthority();
	OnRep_Dead();
	UE_LOG(LogTemp, Display, TEXT("KOP world seed %d nodes %d in %.2fs"), Seed, Nodes.Num(), FPlatformTime::Seconds() - T0);
}

float AWorldGen::Dens(FVector P) const
{
	if (!bGenerated) return -100;
	const FVector Q = (P - Org) / S;
	const int32 x = FMath::Clamp(FMath::FloorToInt32(Q.X), 0, NX - 2), y = FMath::Clamp(FMath::FloorToInt32(Q.Y), 0, NY - 2), z = FMath::Clamp(FMath::FloorToInt32(Q.Z), 0, NZ - 2);
	const float a = FMath::Clamp(Q.X - x, 0., 1.), b = FMath::Clamp(Q.Y - y, 0., 1.), c = FMath::Clamp(Q.Z - z, 0., 1.);
	auto L = [](float p, float q, float t) { return p + (q - p) * t; };
	auto R = [&](int32 yy, int32 zz) { return L(D[Ix(x, yy, zz)], D[Ix(x + 1, yy, zz)], a); };
	return L(L(R(y, z), R(y + 1, z), b), L(R(y, z + 1), R(y + 1, z + 1), b), c);
}

bool AWorldGen::CanDig(FVector P) const
{
	if (P.Z > -360 || P.Z < -2350 || P.X < -2150 || P.X > 2150 || FMath::Abs(P.Y) > 1950) return false;
	// okoli sachty drzi vydreva
	return FMath::Max(FMath::Abs(P.X - Kop::Shaft.X), FMath::Abs(P.Y - Kop::Shaft.Y)) > Kop::ShaftHalf + 90;
}

void AWorldGen::ApplyOp(const FDigOp& Op)
{
	const FVector P = Op.Pos();
	const float R = Op.Rad();
	const FVector Lo = (P - FVector(R + 160) - Org) / S, Hi = (P + FVector(R + 160) - Org) / S;
	const int32 x0 = FMath::Max(1, FMath::FloorToInt32(Lo.X)), x1 = FMath::Min(NX - 2, FMath::CeilToInt32(Hi.X));
	const int32 y0 = FMath::Max(1, FMath::FloorToInt32(Lo.Y)), y1 = FMath::Min(NY - 2, FMath::CeilToInt32(Hi.Y));
	const int32 z0 = FMath::Max(1, FMath::FloorToInt32(Lo.Z)), z1 = FMath::Min(NZ - 2, FMath::CeilToInt32(Hi.Z));
	int32 a[3] = { NX, NY, NZ }, b[3] = { -1, -1, -1 };
	for (int32 z = z0; z <= z1; ++z) for (int32 y = y0; y <= y1; ++y) for (int32 x = x0; x <= x1; ++x)
	{
		const FVector Q = Org + FVector(x, y, z) * S;
		if (Q.Z > -260) continue;
		const float d = FMath::Clamp(float(FVector::Dist(Q, P)) - R, -160.f, 160.f);
		float& Cur = D[Ix(x, y, z)];
		if (d < Cur)
		{
			Cur = d;
			a[0] = FMath::Min(a[0], x); a[1] = FMath::Min(a[1], y); a[2] = FMath::Min(a[2], z);
			b[0] = FMath::Max(b[0], x); b[1] = FMath::Max(b[1], y); b[2] = FMath::Max(b[2], z);
		}
	}
	if (b[0] < 0) return;
	const int32 M[3] = { CX, CY, CZ };
	int32 u[3], v[3];
	for (int32 i = 0; i < 3; ++i) { u[i] = FMath::Clamp((a[i] - 2) / CS, 0, M[i] - 1); v[i] = FMath::Clamp((b[i] + 2) / CS, 0, M[i] - 1); }
	for (int32 z = u[2]; z <= v[2]; ++z) for (int32 y = u[1]; y <= v[1]; ++y) for (int32 x = u[0]; x <= v[0]; ++x) Dirty.Add(x + CX * (y + CY * z));
}

void AWorldGen::ApplyOps(const TArray<FDigOp>& In) { for (const FDigOp& O : In) ApplyOp(O); }

void AWorldGen::ServerDig(FVector P, float R)
{
	FDigOp Op;
	Op.X = FMath::RoundToInt32(P.X); Op.Y = FMath::RoundToInt32(P.Y); Op.Z = FMath::RoundToInt32(P.Z);
	Op.R = uint8(FMath::Clamp(R / 2, 1.f, 255.f));
	Ops.Add(Op);
	MultiDig(Op);
	for (int32 i = 0; i < Nodes.Num(); ++i) // podkopana ruda vypadne sama
		if (Alive(i) && !Nodes[i].bVein && FVector::Dist(Nodes[i].Pos, P) < R + 60 && Dens(Nodes[i].Pos) < -70)
		{
			KillNode(i);
			AItem::Spawn(GetWorld(), Kop::Code(Nodes[i].Ore, 0), Nodes[i].Pos, FVector::ZeroVector);
		}
}

void AWorldGen::MultiDig_Implementation(FDigOp Op) { if (bGenerated) ApplyOp(Op); }

void AWorldGen::KillNode(int32 i)
{
	if (Dead.Num() < Nodes.Num()) Dead.SetNumZeroed(Nodes.Num());
	Dead[i] = 1;
	OnRep_Dead();
}

void AWorldGen::OnRep_Dead()
{
	for (int32 i = 0; i < NodeMesh.Num(); ++i) if (NodeMesh[i]) NodeMesh[i]->SetVisibility(Alive(i));
}

int32 AWorldGen::NodeAt(FVector O, FVector Dir, float MaxDist, float& OutDist) const
{
	int32 Best = -1;
	OutDist = MaxDist;
	for (int32 i = 0; i < Nodes.Num(); ++i)
	{
		if (!Alive(i)) continue;
		const float R = Nodes[i].bVein ? 95 : (Nodes[i].bBig ? 80 : 55);
		const FVector M = Nodes[i].Pos - O;
		const float t = FVector::DotProduct(M, Dir), h = M.SizeSquared() - t * t;
		if (t < 0 || h > R * R) continue;
		const float e = t - FMath::Sqrt(R * R - h);
		if (e < OutDist) { OutDist = FMath::Max(e, 0.f); Best = i; }
	}
	return Best;
}

FLinearColor AWorldGen::RockColor(FVector P, float Nz)
{
	const float n = Kop::Noise(P / 260, 77), m = Kop::Noise(P / 90, 78);
	const FLinearColor Grass(.10f, .235f, .035f), GrassB(.21f, .30f, .05f), Dirt(.23f, .125f, .06f), Path(.33f, .215f, .115f);
	const FLinearColor Cliff(.30f, .25f, .215f), A1(.27f, .165f, .10f), A2(.34f, .225f, .13f), B1(.10f, .135f, .19f), B2(.16f, .20f, .27f);
	if (P.Z > -60)
	{
		if (Nz > .72f)
		{
			// vychozene cesticky na dvorku
			const float Yard = FMath::Max(FMath::Abs(P.X + 100) - 750, FMath::Abs(P.Y) - 560);
			const float t = FMath::Clamp((Yard + n * 160) / 120.f, 0.f, 1.f);
			return FMath::Lerp(Path, FMath::Lerp(Grass, GrassB, FMath::Clamp(.5f + n + m * .4f, 0.f, 1.f)), t);
		}
		return FMath::Lerp(Dirt, Cliff, FMath::Clamp(float(P.Z / 160) + m, 0.f, 1.f)) * (1 + m * .15f);
	}
	const float Band = FMath::Clamp(.5f + .5f * FMath::Sin(P.Z / 46 + n * 3.2f), 0.f, 1.f);
	const FLinearColor F1 = FMath::Lerp(A1, A2, Band), F2 = FMath::Lerp(B1, B2, Band);
	const FLinearColor C = FMath::Lerp(F1, F2, 1 - FMath::SmoothStep(-1480.f, -1250.f, float(P.Z + n * 70)));
	return FMath::Lerp(Dirt, C, FMath::Clamp(float(-P.Z - 60) / 200, 0.f, 1.f)) * (1 + m * .18f);
}

void AWorldGen::BuildChunk(int32 c, bool bAsync)
{
	const int32 bx = (c % CX) * CS, by = ((c / CX) % CY) * CS, bz = (c / (CX * CY)) * CS;
	constexpr int32 G = CS + 1; // bunky od -1
	static TArray<FVector> CV;
	static TArray<uint8> Has;
	CV.SetNum(G * G * G); Has.Init(0, G * G * G);
	auto Vtx = [&](int32 x, int32 y, int32 z) -> const FVector& // vrchol bunky (surface nets)
	{
		const int32 k = (x - bx + 1) + G * ((y - by + 1) + G * (z - bz + 1));
		if (Has[k]) return CV[k];
		Has[k] = 1;
		float v[8];
		for (int32 i = 0; i < 8; ++i) v[i] = D[Ix(x + (i & 1), y + ((i >> 1) & 1), z + (i >> 2))];
		FVector Sum(0);
		int32 Cnt = 0;
		for (int32 i = 0; i < 8; ++i) for (int32 ax = 0; ax < 3; ++ax)
		{
			const int32 j = i | (1 << ax);
			if (j == i || (v[i] > 0) == (v[j] > 0)) continue;
			FVector P(i & 1, (i >> 1) & 1, i >> 2);
			P[ax] += v[i] / (v[i] - v[j]);
			Sum += P;
			++Cnt;
		}
		CV[k] = Org + (FVector(x, y, z) + (Cnt ? Sum / Cnt : FVector(.5))) * S;
		return CV[k];
	};

	TArray<FVector> V, N; TArray<int32> T; TArray<FVector2D> UV0, UV1, E; TArray<FColor> C;
	auto Tri = [&](const FVector& P0, const FVector& P1, const FVector& P2)
	{
		const FVector Nm = -FVector::CrossProduct(P1 - P0, P2 - P0).GetSafeNormal();
		if (Nm.IsNearlyZero()) return;
		const FVector Mid = (P0 + P1 + P2) / 3;
		const FLinearColor Col = RockColor(Mid, Nm.Z).GetClamped();
		for (const FVector& P : { P0, P1, P2 })
		{
			const float Open = FMath::Clamp((-Dens(P + Nm * 110) + 15) / 110.f, 0.f, 1.f);
			FColor K = Col.ToFColor(false);
			K.A = uint8(255 * (.35f + .65f * Open));
			T.Add(V.Num()); V.Add(P); N.Add(Nm); C.Add(K);
			UV0.Add(FVector2D(P.X, P.Y) / 100); UV1.Add(FVector2D(P.Z / 100, Mid.Z > -60 && Nm.Z > .7f ? .3f : 1.f));
		}
	};
	for (int32 z = bz; z < FMath::Min(bz + CS, NZ - 1); ++z) for (int32 y = by; y < FMath::Min(by + CS, NY - 1); ++y) for (int32 x = bx; x < FMath::Min(bx + CS, NX - 1); ++x)
	{
		const int32 P[3] = { x, y, z };
		const bool S0 = D[Ix(x, y, z)] > 0;
		for (int32 ax = 0; ax < 3; ++ax)
		{
			const int32 u = (ax + 1) % 3, w = (ax + 2) % 3;
			if (P[u] < 1 || P[w] < 1) continue;
			int32 Q[3] = { x, y, z };
			Q[ax]++;
			const bool S1 = D[Ix(Q[0], Q[1], Q[2])] > 0;
			if (S0 == S1) continue;
			auto Cell = [&](int32 du, int32 dw) { int32 R[3] = { x, y, z }; R[u] -= du; R[w] -= dw; return Vtx(R[0], R[1], R[2]); };
			const FVector A = Cell(1, 1), B = Cell(0, 1), F = Cell(0, 0), H = Cell(1, 0); // proti smeru hodin kolem +ax
			if (S0) { Tri(A, F, B); Tri(A, H, F); }
			else { Tri(A, B, F); Tri(A, F, H); }
		}
	}
	UProceduralMeshComponent* M = Chunks[c];
	M->bUseAsyncCooking = bAsync;
	if (V.Num() == 0) { M->ClearAllMeshSections(); return; }
	M->CreateMeshSection(0, V, T, N, UV0, UV1, E, E, C, TArray<FProcMeshTangent>(), true);
	M->SetMaterial(0, Kop::Mat(TEXT("M_Terrain")));
}

void AWorldGen::BuildNodes()
{
	FRandomStream R(Seed + 99);
	auto Put = [&](EOre O, int32 Floor, bool bVein, bool bBig, bool bNear)
	{
		const float Fz = Kop::FloorZ(Floor);
		for (int32 Try = 0; Try < 4000; ++Try)
		{
			const FVector P(R.FRandRange(-1700.f, 1900.f), R.FRandRange(-1650.f, 1650.f), Fz + R.FRandRange(-20.f, bVein ? 130.f : 300.f));
			const float d = BaseDens(P);
			if (bNear ? (d < 8 || d > 38) : d < 120) continue;
			if (!CanDig(P)) continue;
			if (!bNear && FVector::Dist2D(P, Kop::Shaft) > 1900) continue;
			bool bBad = false;
			for (const FNode& N : Nodes) if (FVector::Dist(N.Pos, P) < (bVein || N.bVein ? 260 : 150)) { bBad = true; break; }
			if (bBad) continue;
			Nodes.Add({ P, O, bVein, bBig });
			return;
		}
	};
	Put(EOre::Coal, 1, true, false, true); Put(EOre::Copper, 1, true, false, true);
	Put(EOre::Coal, 1, true, false, false); Put(EOre::Copper, 1, true, false, false); Put(EOre::Copper, 1, true, false, false);
	Put(EOre::Iron, 2, true, false, true); Put(EOre::Iron, 2, true, false, false); Put(EOre::Iron, 2, true, false, false); Put(EOre::Coal, 2, true, false, false);
	for (int32 i = 0; i < 9; ++i) { Put(EOre::Coal, 1, false, false, true); Put(EOre::Copper, 1, false, false, true); }
	for (int32 i = 0; i < 12; ++i) Put(EOre::Iron, 2, false, false, true);
	for (int32 i = 0; i < 4; ++i) { Put(EOre::Copper, 1, false, true, i == 0); Put(EOre::Iron, 2, false, true, i == 0); }
	for (int32 i = 0; i < 22; ++i) { Put(EOre::Coal, 1, false, false, false); Put(EOre::Copper, 1, false, false, false); Put(EOre::Iron, 2, false, false, false); }
	for (int32 i = 0; i < 8; ++i) Put(EOre::Coal, 2, false, false, false);

	if (GetNetMode() == NM_DedicatedServer) return;
	for (int32 i = 0; i < Nodes.Num(); ++i)
	{
		const FNode& N = Nodes[i];
		const FLinearColor Col = Kop::OreColor(N.Ore);
		const float Sz = N.bVein ? 62 : (N.bBig ? 58 : 30);
		FKit K;
		const float Gl = N.bVein ? (N.Ore == EOre::Coal ? .04f : .22f) : (N.Ore == EOre::Coal ? .0f : .035f);
		for (int32 j = 0; j < (N.bVein ? 11 : 7); ++j)
		{
			const FVector Dr = R.VRand();
			K.Paint(Col * R.FRandRange(.75f, 1.25f), .7f, Gl * R.FRandRange(.6f, 1.3f));
			if (N.bVein) K.Cyl(Dr * Sz * .3f, Sz * .3f, 3, Sz * R.FRandRange(1.f, 1.6f), 6, false, Dr); // krystalove hroty
			else K.Rock(Dr * Sz * .9f, FVector(Sz * R.FRandRange(.55f, .9f)), R.RandHelper(9999));
		}
		UProceduralMeshComponent* M = Kop::Make(this, RootComponent, K, N.Pos);
		M->SetCullDistance(3500);
		NodeMesh.Add(M);
	}
}

void AWorldGen::BuildDecor()
{
	FRandomStream R(Seed + 4);
	auto Ground = [&](float X, float Y)
	{
		for (float z = 950; z > -100; z -= 20) if (Dens(FVector(X, Y, z)) > 0) return z + 8;
		return 0.f;
	};
	auto Free = [&](float X, float Y) { return X < -1000 || FMath::Abs(Y) > 800 || X > 1450; };

	// louka a kopce za hranici mapy
	{
		FKit K;
		const FLinearColor G(.10f, .235f, .05f);
		K.Paint(G);
		const float I = 2350, O = 24000, Z = 40;
		const FVector Dn(0, 0, -9999);
		auto Quad = [&](float x0, float y0, float x1, float y1) { K.Tri({ x0, y0, Z }, { x1, y0, Z }, { x1, y1, Z }, Dn); K.Tri({ x0, y0, Z }, { x1, y1, Z }, { x0, y1, Z }, Dn); };
		Quad(-O, -O, O, -I); Quad(-O, I, O, O); Quad(-O, -I, -I, I); Quad(I, -I, O, I);
		for (int32 i = 0; i < 46; ++i)
		{
			const float A = 2 * PI * i / 46 + R.FRandRange(-.06f, .06f), Di = R.FRandRange(6500.f, 17000.f), H = Di * R.FRandRange(.10f, .24f);
			K.Paint(FMath::Lerp(G * R.FRandRange(.6f, .95f), FLinearColor(.17f, .27f, .42f), FMath::Clamp((Di - 6500) / 12000, 0.f, .8f)));
			K.Rock(FVector(FMath::Cos(A) * Di, FMath::Sin(A) * Di, -100), FVector(H * 2.1f, H * 2.1f, H), i * 17 + Seed);
		}
		Kop::Make(this, RootComponent, K)->SetCastShadow(false);
	}
	// stromy
	{
		FKit K;
		for (int32 i = 0; i < 130; ++i)
		{
			const float X = R.FRandRange(-4200.f, 4200.f), Y = R.FRandRange(-4200.f, 4200.f);
			const bool bIn = FMath::Abs(X) < 2350 && FMath::Abs(Y) < 2350;
			if (bIn && (!Free(X, Y) || FMath::Max(-X, FMath::Abs(Y)) < 1500)) continue;
			const float Z = bIn ? Ground(X, Y) - 15 : 35, H = R.FRandRange(.8f, 1.5f);
			K.At(FVector(X, Y, Z), FRotator(R.FRandRange(-3.f, 3.f), R.FRandRange(0.f, 360.f), 0));
			K.Paint(Kop::WoodDark).Cyl(FVector::ZeroVector, 17 * H, 11 * H, 130 * H, 7, false);
			if (R.FRand() < .68f)
			{
				const FLinearColor C(.035f * R.FRandRange(.8f, 1.6f), .16f * R.FRandRange(.75f, 1.2f), .07f);
				for (int32 j = 0; j < 4; ++j) K.Paint(C * (1 + j * .13f)).Cyl(FVector(0, 0, (80 + j * 78) * H), (118 - j * 25) * H, 4, 135 * H, 8, false);
			}
			else
			{
				const FLinearColor C = FMath::Lerp(FLinearColor(.42f, .19f, .03f), FLinearColor(.24f, .30f, .04f), R.FRand());
				K.Paint(C).Rock(FVector(0, 0, 215 * H), FVector(105, 105, 90) * H, i);
				K.Paint(C * 1.15f).Rock(FVector(50, 30, 270 * H), FVector(66, 66, 58) * H, i + 1);
				K.Paint(C * .85f).Rock(FVector(-48, -28, 175 * H), FVector(62, 62, 52) * H, i + 2);
			}
		}
		K.At();
		Kop::Make(this, RootComponent, K);
	}
	// trava, kyticky, kameny
	{
		FKit K, St;
		for (int32 i = 0; i < 2600; ++i)
		{
			const float X = R.FRandRange(-2200.f, 2200.f), Y = R.FRandRange(-2100.f, 2100.f);
			if (FMath::Max(FMath::Abs(X + 100) - 800, FMath::Abs(Y) - 600) < 0 && R.FRand() < .93f) continue;
			if (FMath::Abs(X - Kop::Shaft.X) < 330 && FMath::Abs(Y) < 330) continue;
			const float Z = Ground(X, Y) - 6;
			if (Z > 300 && R.FRand() < .7f) continue;
			K.Paint(FLinearColor(.15f, .31f, .045f) * R.FRandRange(.7f, 1.3f));
			for (int32 j = 0; j < 5; ++j) K.Blade(FVector(X + R.FRandRange(-14.f, 14.f), Y + R.FRandRange(-14.f, 14.f), Z), 2.6f, R.FRandRange(16.f, 38.f), R.FRandRange(0.f, 360.f), R.FRandRange(-9.f, 9.f));
			if (i % 9 == 0)
			{
				const FLinearColor Fl[4] = { {.9f, .75f, .1f}, {.85f, .85f, .8f}, {.7f, .12f, .25f}, {.35f, .2f, .75f} };
				K.Paint(Fl[R.RandHelper(4)]).Ball(FVector(X, Y, Z + 34), FVector(5.5f, 5.5f, 4), 6, false);
			}
			if (i % 21 == 0) St.Paint(FLinearColor(.30f, .27f, .24f) * R.FRandRange(.8f, 1.2f)).Rock(FVector(X, Y, Z), FVector(R.FRandRange(14.f, 44.f)), i);
		}
		UProceduralMeshComponent* G = Kop::Make(this, RootComponent, K, FVector::ZeroVector, TEXT("M_Foliage"));
		G->SetCastShadow(false);
		Kop::Make(this, RootComponent, St);
	}
	// plot, chaloupka a retez zarovek
	{
		FKit K;
		for (int32 s = -1; s <= 1; s += 2) for (int32 i = 0; i < 17; ++i)
		{
			const FVector P(-1500 + i * 160, s * 1480, 0);
			if (P.X > 1150) continue;
			K.At(FVector(P.X, P.Y, 0), FRotator(0, R.FRandRange(-4.f, 4.f), R.FRandRange(-4.f, 4.f)));
			K.Paint(Kop::Wood * R.FRandRange(.8f, 1.2f)).Box(FVector(0, 0, 45), FVector(14, 14, 100), 3);
			K.Box(FVector(80, 0, 72), FVector(165, 7, 13), 2).Box(FVector(80, 0, 36), FVector(165, 7, 13), 2);
		}
		for (int32 i = 0; i < 18; ++i)
		{
			K.At(FVector(-1560, -1450 + i * 162, 0), FRotator(0, 90 + R.FRandRange(-3.f, 3.f), 0));
			K.Paint(Kop::Wood * R.FRandRange(.8f, 1.2f)).Box(FVector(0, 0, 45), FVector(14, 14, 100), 3);
			K.Box(FVector(80, 0, 72), FVector(165, 7, 13), 2).Box(FVector(80, 0, 36), FVector(165, 7, 13), 2);
		}
		// chaloupka
		K.At(FVector(-1120, 1010, 0), FRotator(0, -28, 0));
		for (int32 i = 0; i < 9; ++i) K.Paint(Kop::Wood * (i & 1 ? 1.08f : .88f)).Box(FVector(0, 0, 18 + i * 27), FVector(330, 270, 27), 5);
		for (int32 s = -1; s <= 1; s += 2)
		{
			K.Paint(FLinearColor(.40f, .075f, .04f));
			const FTransform Keep = K.X;
			for (int32 j = 0; j < 5; ++j)
			{
				K.X = FTransform(FRotator(0, 0, s * 38), FVector(0, s * (165 - j * 35), 246 + j * 28)) * Keep;
				K.Paint(FLinearColor(.40f, .075f, .04f) * R.FRandRange(.85f, 1.15f)).Box(FVector::ZeroVector, FVector(392, 54, 9), 2);
			}
			K.X = Keep;
		}
		K.Paint(Kop::Wood * .8f);
		for (int32 s = -1; s <= 1; s += 2) for (int32 j = 0; j < 5; ++j) K.Box(FVector(s * 160, 0, 262 + j * 24), FVector(9, 230 - j * 50, 24), 1);
		K.Paint(Kop::WoodDark).Box(FVector(168, 40, 95), FVector(8, 86, 170), 3);
		K.Paint(Kop::Warm, 0, .55f).Box(FVector(168, -70, 135), FVector(5, 62, 62), 1);
		K.Paint(Kop::WoodDark).Box(FVector(171, -70, 135), FVector(6, 6, 70), 1).Box(FVector(171, -70, 135), FVector(6, 70, 6), 1);
		K.Paint(FLinearColor(.28f, .25f, .23f)).Box(FVector(-90, 60, 350), FVector(52, 52, 150), 4);
		// lavicka a sudy
		K.At(FVector(-860, 760, 0), FRotator(0, -40, 0)).Paint(Kop::Wood).Box(FVector(0, 0, 44), FVector(170, 44, 9), 3).Box(FVector(-62, 0, 20), FVector(12, 38, 40), 2).Box(FVector(62, 0, 20), FVector(12, 38, 40), 2);
		for (int32 i = 0; i < 3; ++i)
		{
			K.At(FVector(-1330 + i * 72, 760 - (i & 1) * 34, 0)).Paint(Kop::Wood * 1.1f).Cyl(FVector::ZeroVector, 28, 33, 44, 12).Cyl(FVector(0, 0, 44), 33, 28, 44, 12);
			K.Paint(Kop::Steel, 1).Cyl(FVector(0, 0, 16), 32, 33, 7, 12).Cyl(FVector(0, 0, 64), 33, 32, 7, 12);
		}
		// zarovky
		const FVector PL[6] = { {-1000, -760, 330}, {-420, -760, 330}, {160, -760, 330}, {-1000, 640, 330}, {-420, 700, 330}, {160, 700, 330} };
		K.At();
		for (const FVector& P : PL) K.Paint(Kop::WoodDark).Cyl(FVector(P.X, P.Y, 0), 9, 7, P.Z, 8);
		auto Wire = [&](FVector A, FVector B)
		{
			FVector Last = A;
			for (int32 i = 1; i <= 10; ++i)
			{
				const float t = i / 10.f;
				const FVector P = FMath::Lerp(A, B, t) - FVector(0, 0, 75 * 4 * t * (1 - t));
				K.Paint(Kop::Dark).Cyl(Last, 1.3f, 1.3f, FVector::Dist(Last, P), 4, false, P - Last);
				if (i < 10) K.Paint(Kop::Warm, 0, .9f).Ball(P - FVector(0, 0, 10), FVector(6.5f, 6.5f, 8.5f), 8);
				Last = P;
			}
		};
		Wire(PL[0], PL[1]); Wire(PL[1], PL[2]); Wire(PL[3], PL[4]); Wire(PL[4], PL[5]); Wire(PL[1], PL[4]);
		Kop::Make(this, RootComponent, K);
		for (const FVector& P : { FVector(-420, -350, 245), FVector(-420, 300, 245), FVector(-960, 900, 160) })
		{
			UPointLightComponent* L = NewObject<UPointLightComponent>(this);
			L->SetupAttachment(RootComponent);
			L->SetRelativeLocation(P);
			L->SetIntensityUnits(ELightUnits::Candelas);
			L->SetIntensity(9);
			L->SetAttenuationRadius(900);
			L->SetLightColor(Kop::Warm);
			L->SetCastShadows(false);
			L->RegisterComponent();
		}
	}
	// mracky
	for (int32 i = 0; i < 9; ++i)
	{
		FKit K;
		K.Paint(FLinearColor(1.f, .86f, .78f), 0, .028f);
		for (int32 j = 0; j < 6; ++j) K.Ball(FVector((j - 2.5f) * 330, R.FRandRange(-160.f, 160.f), R.FRandRange(-60.f, 60.f)), FVector(1, 1, .55f) * R.FRandRange(260.f, 480.f), 10, false);
		UProceduralMeshComponent* M = Kop::Make(this, RootComponent, K, FVector(R.FRandRange(-13000.f, 13000.f), R.FRandRange(-13000.f, 13000.f), R.FRandRange(4200.f, 6200.f)));
		M->SetCastShadow(false);
		Clouds.Add(M);
	}
	// vydreva sachty a svetla na patrech
	{
		FKit K;
		const float H = Kop::ShaftHalf - 6;
		for (float z = Kop::Floor2 + 60; z < -40; z += 185)
		{
			if (z < Kop::Floor1 + 330 && z > Kop::Floor1 + 20) continue;   // vchod patro 1
			if (z < Kop::Floor2 + 330) continue;                            // vchod patro 2
			K.Paint(Kop::Wood * R.FRandRange(.7f, 1.f));
			for (int32 s = -1; s <= 1; s += 2) K.Box(Kop::Shaft + FVector(s * H, 0, z), FVector(16, H * 2, 20), 3).Box(Kop::Shaft + FVector(0, s * H, z), FVector(H * 2, 16, 20), 3);
		}
		for (int32 a = -1; a <= 1; a += 2) for (int32 b = -1; b <= 1; b += 2)
			K.Paint(Kop::Steel * .5f, 1).Box(Kop::Shaft + FVector(a * H, b * H, Kop::Floor2 / 2), FVector(13, 13, -Kop::Floor2), 2);
		for (int32 f = 1; f <= 2; ++f)
		{
			const FVector P(Kop::Shaft.X - 330, 0, Kop::FloorZ(f) + 255);
			for (int32 s = -1; s <= 1; s += 2)
				K.Paint(Kop::Wood).Box(FVector(Kop::Shaft.X - 215, s * 175, P.Z - 120), FVector(24, 24, 275), 4);
			K.Box(FVector(Kop::Shaft.X - 215, 0, P.Z + 24), FVector(28, 400, 28), 4);
			K.Paint(Kop::Yellow).Box(FVector(Kop::Shaft.X - 232, 0, P.Z + 24), FVector(5, 110, 24), 1);
			K.Paint(Kop::Warm, 0, 1.f).Ball(P - FVector(-90, 0, 22), FVector(9, 9, 12), 10);
			UPointLightComponent* L = NewObject<UPointLightComponent>(this);
			L->SetupAttachment(RootComponent);
			L->SetRelativeLocation(P - FVector(0, 0, 40));
			L->SetIntensityUnits(ELightUnits::Candelas);
			L->SetIntensity(26);
			L->SetAttenuationRadius(1150);
			L->SetLightColor(f == 1 ? FLinearColor(1, .74f, .46f) : FLinearColor(.75f, .8f, 1));
			L->SetCastShadows(true);
			L->SetVolumetricScatteringIntensity(1.5f);
			L->RegisterComponent();
		}
		Kop::Make(this, RootComponent, K);
	}
}

void AWorldGen::Tick(float Dt)
{
	Super::Tick(Dt);
	if (Dirty.Num())
	{
		const TArray<int32> L = Dirty.Array();
		Dirty.Reset();
		for (int32 c : L) BuildChunk(c, true);
	}
	if (GetNetMode() == NM_DedicatedServer) return;
	for (USceneComponent* C : Clouds)
	{
		C->AddRelativeLocation(FVector(38 * Dt, 14 * Dt, 0));
		if (C->GetRelativeLocation().X > 15000) C->AddRelativeLocation(FVector(-30000, 0, 0));
	}
	// pod zemi pohasne denni svetlo
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		FVector L; FRotator Rt;
		PC->GetPlayerViewPoint(L, Rt);
		const float Want = FMath::Clamp((float(L.Z) + 330) / 330.f, 0.f, 1.f);
		Outdoor = FMath::FInterpTo(Outdoor, Want, Dt, 4);
		Sun->SetIntensity(7 * Outdoor);
		Fill->SetIntensity(.5f * Outdoor);
		Sky->SetIntensity(FMath::Lerp(.30f, .75f, Outdoor));
		Fog->SetFogDensity(FMath::Lerp(.02f, .012f, Outdoor));
		const FLinearColor Deep = L.Z < -1400 ? FLinearColor(.010f, .016f, .028f) : FLinearColor(.026f, .017f, .011f);
		Fog->SetFogInscatteringColor(FMath::Lerp(Deep, FLinearColor(.42f, .36f, .34f), Outdoor));
	}
}
