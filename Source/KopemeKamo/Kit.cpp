#include "Kit.h"
#include "Kop.h"
#include "ProceduralMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void FKit::TriN(FVector A, FVector B, FVector D, FVector NA, FVector NB, FVector ND, const FVector& Inside)
{
	const FVector Nm = FVector::CrossProduct(B - A, D - A);
	if (Nm.SizeSquared() < 1e-8) return;
	// UE: predni strana ma opacny smer nez (B-A)x(D-A)
	if (FVector::DotProduct(Nm, (A + B + D) / 3 - Inside) > 0) { Swap(B, D); Swap(NB, ND); }
	const FVector P[3] = { A, B, D }, Q[3] = { NA, NB, ND };
	FColor K = Col.GetClamped().ToFColor(false);
	K.A = uint8(FMath::Clamp(Glow, 0.f, 1.f) * 255);
	for (int32 i = 0; i < 3; ++i)
	{
		T.Add(V.Num());
		const FVector W = X.TransformPosition(P[i]);
		V.Add(W);
		N.Add(X.TransformVectorNoScale(Q[i]).GetSafeNormal());
		UV.Add(FVector2D(W.X, W.Y) / 100);
		UV1.Add(FVector2D(Metal, Wind));
		C.Add(K);
	}
}

void FKit::Tri(FVector A, FVector B, FVector D, const FVector& Inside)
{
	FVector Nm = FVector::CrossProduct(B - A, D - A).GetSafeNormal();
	if (FVector::DotProduct(Nm, (A + B + D) / 3 - Inside) < 0) Nm = -Nm;
	TriN(A, B, D, Nm, Nm, Nm, Inside);
}

FKit& FKit::Box(FVector O, FVector S, float Bv)
{
	const FVector H = S / 2;
	Bv = FMath::Min(Bv, float(H.GetMin()) * .9f);
	// P(sx,sy,sz,osa): roh posunuty na stenu dane osy
	auto P = [&](int32 a, int32 b, int32 c, int32 Ax)
	{
		FVector R((H.X - (Ax == 0 ? 0 : Bv)) * a, (H.Y - (Ax == 1 ? 0 : Bv)) * b, (H.Z - (Ax == 2 ? 0 : Bv)) * c);
		return O + R;
	};
	for (int32 s = -1; s <= 1; s += 2)
	{
		Tri(P(s, -1, -1, 0), P(s, 1, -1, 0), P(s, 1, 1, 0), O); Tri(P(s, -1, -1, 0), P(s, 1, 1, 0), P(s, -1, 1, 0), O);
		Tri(P(-1, s, -1, 1), P(1, s, -1, 1), P(1, s, 1, 1), O); Tri(P(-1, s, -1, 1), P(1, s, 1, 1), P(-1, s, 1, 1), O);
		Tri(P(-1, -1, s, 2), P(1, -1, s, 2), P(1, 1, s, 2), O); Tri(P(-1, -1, s, 2), P(1, 1, s, 2), P(-1, 1, s, 2), O);
		for (int32 t = -1; t <= 1; t += 2)
		{
			Tri(P(s, t, -1, 0), P(s, t, 1, 0), P(s, t, 1, 1), O); Tri(P(s, t, -1, 0), P(s, t, 1, 1), P(s, t, -1, 1), O);
			Tri(P(s, -1, t, 0), P(s, 1, t, 0), P(s, 1, t, 2), O); Tri(P(s, -1, t, 0), P(s, 1, t, 2), P(s, -1, t, 2), O);
			Tri(P(-1, s, t, 1), P(1, s, t, 1), P(1, s, t, 2), O); Tri(P(-1, s, t, 1), P(1, s, t, 2), P(-1, s, t, 2), O);
			for (int32 u = -1; u <= 1; u += 2) Tri(P(s, t, u, 0), P(s, t, u, 1), P(s, t, u, 2), O);
		}
	}
	return *this;
}

FKit& FKit::Cyl(FVector B, float R0, float R1, float H, int32 S, bool bSmooth, FVector Axis)
{
	const FQuat Q = FQuat::FindBetweenNormals(FVector::UpVector, Axis.GetSafeNormal());
	const FVector Mid = B + Q.RotateVector(FVector(0, 0, H / 2)), Top = B + Q.RotateVector(FVector(0, 0, H));
	const float Sl = H != 0 ? (R0 - R1) / H : 0;
	for (int32 i = 0; i < S; ++i)
	{
		const float a = 2 * PI * i / S, b = 2 * PI * (i + 1) / S;
		const FVector Da = Q.RotateVector(FVector(FMath::Cos(a), FMath::Sin(a), 0)), Db = Q.RotateVector(FVector(FMath::Cos(b), FMath::Sin(b), 0));
		const FVector A0 = B + Da * R0, B0 = B + Db * R0, A1 = Top + Da * R1, B1 = Top + Db * R1;
		if (bSmooth)
		{
			const FVector Up = Q.RotateVector(FVector::UpVector) * Sl;
			const FVector Na = (Da + Up).GetSafeNormal(), Nb = (Db + Up).GetSafeNormal();
			TriN(A0, B0, B1, Na, Nb, Nb, Mid); TriN(A0, B1, A1, Na, Nb, Na, Mid);
		}
		else { Tri(A0, B0, B1, Mid); Tri(A0, B1, A1, Mid); }
		if (R0 > .1f) Tri(B, A0, B0, Mid);
		if (R1 > .1f) Tri(Top, A1, B1, Mid);
	}
	return *this;
}

FKit& FKit::Ball(FVector O, FVector R, int32 S, bool bSmooth)
{
	const int32 Rings = FMath::Max(3, S / 2);
	auto P = [&](int32 r, int32 s)
	{
		const float Ph = PI * r / Rings, Th = 2 * PI * (s % S) / S;
		return FVector(FMath::Sin(Ph) * FMath::Cos(Th), FMath::Sin(Ph) * FMath::Sin(Th), FMath::Cos(Ph));
	};
	for (int32 r = 0; r < Rings; ++r) for (int32 s = 0; s < S; ++s)
	{
		const FVector a = P(r, s), b = P(r, s + 1), c = P(r + 1, s + 1), d = P(r + 1, s);
		if (bSmooth)
		{
			TriN(O + a * R, O + b * R, O + c * R, a / R, b / R, c / R, O);
			TriN(O + a * R, O + c * R, O + d * R, a / R, c / R, d / R, O);
		}
		else { Tri(O + a * R, O + b * R, O + c * R, O); Tri(O + a * R, O + c * R, O + d * R, O); }
	}
	return *this;
}

FKit& FKit::Rock(FVector O, FVector R, int32 Seed)
{
	const int32 S = 7, Rings = 4;
	auto P = [&](int32 r, int32 s)
	{
		s %= S;
		const float J = .74f + .42f * Kop::Hash(r, (r == 0 || r == Rings) ? 0 : s, 3, Seed);
		const float Ph = PI * r / Rings, Th = 2 * PI * (s + .5f * (r & 1)) / S;
		return O + FVector(FMath::Sin(Ph) * FMath::Cos(Th), FMath::Sin(Ph) * FMath::Sin(Th), FMath::Cos(Ph)) * R * J;
	};
	for (int32 r = 0; r < Rings; ++r) for (int32 s = 0; s < S; ++s)
	{
		Tri(P(r, s), P(r, s + 1), P(r + 1, s + 1), O);
		Tri(P(r, s), P(r + 1, s + 1), P(r + 1, s), O);
	}
	return *this;
}

FKit& FKit::Blade(FVector B, float W, float H, float Yaw, float Lean)
{
	const FVector D = FRotator(0, Yaw, 0).Vector(), F = FRotator(0, Yaw + 90, 0).Vector();
	const int32 S = V.Num();
	const FVector Up(0, 0, 1);
	// dve jednostranne strany se svetlou normalou, jinak jsou zadni strany stebel cerne
	TriN(B - D * W, B + D * W, B + Up * H + F * Lean, Up, Up, Up, B - F * 40);
	TriN(B - D * W, B + D * W, B + Up * H + F * Lean, Up, Up, Up, B + F * 40);
	for (int32 i = S; i < V.Num(); ++i) UV1[i].Y = V[i].Z > X.TransformPosition(B).Z + H * .5f ? H * .09f : 0;
	return *this;
}

UMaterialInterface* Kop::Mat(const TCHAR* Name)
{
	return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Mat/%s.%s"), Name, Name));
}

UProceduralMeshComponent* Kop::Make(AActor* Owner, USceneComponent* Parent, const FKit& K, FVector Loc, const TCHAR* M)
{
	UProceduralMeshComponent* P = NewObject<UProceduralMeshComponent>(Owner);
	P->SetupAttachment(Parent ? Parent : Owner->GetRootComponent());
	P->SetRelativeLocation(Loc);
	P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	P->SetCanEverAffectNavigation(false);
	P->RegisterComponent();
	if (K.V.Num()) P->CreateMeshSection(0, K.V, K.T, K.N, K.UV, K.UV1, K.None, K.None, K.C, TArray<FProcMeshTangent>(), false);
	P->SetMaterial(0, Mat(M));
	return P;
}

static USoundBase* FindSfx(const TCHAR* Name)
{
	return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), Name, Name));
}

static float Loudness = -1;
float Kop::Loud()
{
	if (Loudness < 0)
	{
		Loudness = 1;
		GConfig->GetFloat(TEXT("KopemeKamo"),TEXT("Loud"),Loudness,GGameUserSettingsIni);
		Loudness = FMath::IsFinite(Loudness) ? FMath::Clamp(Loudness,0.f,1.f) : 1.f;
	}
	return Loudness;
}
void Kop::SetLoud(float V)
{
	Loudness = FMath::Clamp(V,0.f,1.f);
	GConfig->SetFloat(TEXT("KopemeKamo"),TEXT("Loud"),Loudness,GGameUserSettingsIni);
	GConfig->Flush(false,GGameUserSettingsIni);
}

static int32 Nice = -1;
bool Kop::Pretty()
{
	if (Nice < 0)
	{
		bool bOn = true;
		GConfig->GetBool(TEXT("KopemeKamo"),TEXT("Pretty"),bOn,GGameUserSettingsIni);
		Nice = bOn && !FParse::Param(FCommandLine::Get(),TEXT("KopFast"));
	}
	return Nice != 0;
}
void Kop::ApplyPretty()
{
	const bool bOn = Pretty();
	auto Set = [](const TCHAR* Name, float V) { if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(Name)) C->Set(V,ECVF_SetByGameSetting); };
	Set(TEXT("r.ShadowQuality"),bOn ? 5 : 0);
	Set(TEXT("r.VolumetricFog"),bOn);
	Set(TEXT("r.SSGI.Enable"),bOn);
	Set(TEXT("r.SSR.Quality"),bOn ? 2 : 0);
}
void Kop::SetPretty(bool bOn)
{
	Nice = bOn;
	GConfig->SetBool(TEXT("KopemeKamo"),TEXT("Pretty"),bOn,GGameUserSettingsIni);
	GConfig->Flush(false,GGameUserSettingsIni);
	ApplyPretty();
}

static int32 Adviser = -1;
bool Kop::Advise()
{
	if (Adviser < 0)
	{
		bool bOn = true;
		GConfig->GetBool(TEXT("KopemeKamo"),TEXT("Adviser"),bOn,GGameUserSettingsIni);
		Adviser = bOn;
	}
	return Adviser != 0;
}
void Kop::SetAdvise(bool bOn)
{
	Adviser = bOn;
	GConfig->SetBool(TEXT("KopemeKamo"),TEXT("Adviser"),bOn,GGameUserSettingsIni);
	GConfig->Flush(false,GGameUserSettingsIni);
}

bool Kop::Sfx(const UObject* Ctx, const TCHAR* Name, FVector Loc, float Vol, float Pitch)
{
	UKopGameInstance* GI = Ctx && Ctx->GetWorld() ? Ctx->GetWorld()->GetGameInstance<UKopGameInstance>() : nullptr;
	USoundBase* S = GI ? FindSfx(Name) : nullptr;
	if (S && Loud() > 0)
		UGameplayStatics::PlaySoundAtLocation(Ctx, S, Loc, Vol*Loud(), Pitch > 0 ? Pitch : FMath::FRandRange(.9f, 1.12f), 0, GI->Atten);
	return S != nullptr;
}

void Kop::Sfx2D(const UObject* Ctx, const TCHAR* Name, float Vol, float Pitch)
{
	if (USoundBase* S = Loud() > 0 ? FindSfx(Name) : nullptr) UGameplayStatics::PlaySound2D(Ctx, S, Vol*Loud(), Pitch);
}

static AKopFx* SpawnFx(UWorld* W, FVector Loc)
{
	if (!W || W->GetNetMode() == NM_DedicatedServer) return nullptr;
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return W->SpawnActor<AKopFx>(Loc, FRotator::ZeroRotator, P);
}

void Kop::Debris(UWorld* W, FVector Loc, FLinearColor Col, int32 Count, float Size, float Speed)
{
	if (AKopFx* F = SpawnFx(W, Loc)) F->InitDebris(Col, Count, Size, Speed);
}

void Kop::Puff(UWorld* W, FVector Loc, FLinearColor Col, int32 Count, float Size, float Life)
{
	if (AKopFx* F = SpawnFx(W, Loc)) F->InitPuff(Col, Count, Size, Life);
}

float Kop::Hash(int32 X, int32 Y, int32 Z, int32 Seed)
{
	uint32 H = uint32(X) * 374761393u + uint32(Y) * 668265263u + uint32(Z) * 2147483647u + uint32(Seed) * 1274126177u;
	H = (H ^ (H >> 13)) * 1274126177u;
	H ^= H >> 16;
	return float(H & 0xFFFFFF) / float(0xFFFFFF);
}

float Kop::Noise(FVector P, int32 Seed)
{
	const int32 X = FMath::FloorToInt32(P.X), Y = FMath::FloorToInt32(P.Y), Z = FMath::FloorToInt32(P.Z);
	auto S = [](float t) { return t * t * (3 - 2 * t); };
	const float a = S(P.X - X), b = S(P.Y - Y), c = S(P.Z - Z);
	auto L = [](float p, float q, float t) { return p + (q - p) * t; };
	auto Row = [&](int32 y, int32 z) { return L(Hash(X, y, z, Seed), Hash(X + 1, y, z, Seed), a); };
	return L(L(Row(Y, Z), Row(Y + 1, Z), b), L(Row(Y, Z + 1), Row(Y + 1, Z + 1), b), c) * 2 - 1;
}

// ------------------------------------------------------------------ jednorazove efekty

AKopFx::AKopFx()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AKopFx::InitDebris(FLinearColor Col, int32 Count, float Size, float Speed)
{
	Life = 1.1f;
	for (int32 i = 0; i < Count; ++i)
	{
		FKit K;
		K.Paint(Col * FMath::FRandRange(.7f, 1.25f)).Rock(FVector::ZeroVector, FVector(Size * FMath::FRandRange(.5f, 1.2f)), FMath::Rand());
		Parts.Add(Kop::Make(this, RootComponent, K));
		Vel.Add(FMath::VRand() * Speed * FMath::FRandRange(.4f, 1.f) + FVector(0, 0, Speed * .6f));
	}
}

void AKopFx::InitPuff(FLinearColor Col, int32 Count, float Size, float InLife)
{
	Life = InLife;
	bPuff = true;
	UStaticMesh* Sph = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Mid = UMaterialInstanceDynamic::Create(Kop::Mat(TEXT("M_Puff")), this);
	if (!Mid) return;
	Mid->SetVectorParameterValue(TEXT("Color"), Col);
	for (int32 i = 0; i < Count; ++i)
	{
		UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
		M->SetupAttachment(RootComponent);
		M->SetStaticMesh(Sph);
		M->SetMaterial(0, Mid);
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->SetCastShadow(false);
		M->SetRelativeLocation(FMath::VRand() * Size * 40);
		M->SetRelativeScale3D(FVector(Size * FMath::FRandRange(.4f, .8f)));
		M->RegisterComponent();
		Parts.Add(M);
		Vel.Add(FMath::VRand() * 45 + FVector(0, 0, 40));
	}
}

void AKopFx::Tick(float Dt)
{
	Super::Tick(Dt);
	Age += Dt;
	const float A = Age / Life;
	if (A >= 1) { Destroy(); return; }
	for (int32 i = 0; i < Parts.Num(); ++i)
	{
		if (!Parts[i]) continue;
		Parts[i]->AddRelativeLocation(Vel[i] * Dt);
		if (bPuff) Parts[i]->SetRelativeScale3D(Parts[i]->GetRelativeScale3D() * (1 + Dt * .9f));
		else
		{
			Vel[i].Z -= 1100 * Dt;
			Parts[i]->AddRelativeRotation(FRotator(400, 300, 200) * Dt);
			Parts[i]->SetRelativeScale3D(FVector(FMath::Min(1.f, (1 - A) * 3)));
		}
	}
	if (Mid) Mid->SetScalarParameterValue(TEXT("Opacity"), .5f * (1 - A));
}
