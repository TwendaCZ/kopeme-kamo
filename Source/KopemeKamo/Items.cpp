#include "Kop.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Components/PointLightComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "ProceduralMeshComponent.h"

// ------------------------------------------------------------------ kousek rudy

AItem::AItem()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(true);
	SetNetUpdateFrequency(20);
	SetNetCullDistanceSquared(FMath::Square(6000.f));
	Body = CreateDefaultSubobject<USphereComponent>(TEXT("Body"));
	RootComponent = Body;
	Body->InitSphereRadius(15);
	Body->SetCollisionProfileName(TEXT("PhysicsActor"));
	Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Body->SetAngularDamping(3);
	Body->SetLinearDamping(.25f);
}

void AItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AItem, Code);
	DOREPLIFETIME(AItem, Ride);
}

void AItem::Model(FKit& K, uint8 Code, float S)
{
	const FLinearColor Col = Kop::OreColor(Kop::OreOf(Code));
	const int32 St = Kop::StageOf(Code);
	const float Gl = Kop::OreOf(Code) == EOre::Coal ? 0.f : .02f;
	if (St == 0)
	{
		K.Paint(FLinearColor(.20f, .16f, .13f)).Rock(FVector::ZeroVector, FVector(17, 15, 13) * S, 3);
		K.Paint(Col, .6f, Gl).Rock(FVector(6, 4, 6) * S, FVector(11, 10, 9) * S, 5).Rock(FVector(-8, -5, 4) * S, FVector(8, 9, 8) * S, 8).Rock(FVector(2, -9, -4) * S, FVector(8, 7, 7) * S, 2);
	}
	else if (St == 1)
	{
		for (int32 i = 0; i < 7; ++i)
		{
			const float a = i * 2.4f, r = 4 + i * 1.3f;
			K.Paint(Col * (.8f + .07f * i), .5f, Gl).Rock(FVector(FMath::Cos(a) * r, FMath::Sin(a) * r, -5 + (i % 3) * 5) * S, FVector(7, 6, 6) * S, i);
		}
	}
	else
	{
		K.Paint(Col * 1.15f, 1.f, St == 3 ? .06f : .015f).Box(FVector(0, 0, -5) * S, FVector(34, 17, 9) * S, 3 * S).Box(FVector(0, 0, 1) * S, FVector(27, 12, 7) * S, 3 * S);
		if (St == 3) K.Paint(FLinearColor(1, .85f, .5f), 1, .15f).Box(FVector(0, 0, 5) * S, FVector(10, 6, 2) * S, .8f * S);
	}
}

AItem* AItem::Spawn(UWorld* W, uint8 Code, FVector Loc, FVector Vel)
{
	// at se volne kousky nehromadi donekonecna
	int32 Cnt = 0;
	AItem* Old = nullptr;
	for (TActorIterator<AItem> It(W); It; ++It) if (!It->Ride.bOn) { ++Cnt; if (!Old || It->Loose > Old->Loose) Old = *It; }
	if (Cnt > 110 && Old) Old->Destroy();
	AItem* I = W->SpawnActorDeferred<AItem>(AItem::StaticClass(), FTransform(Loc), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	I->Code = Code;
	I->FinishSpawning(FTransform(FRotator(0, FMath::FRandRange(0.f, 360.f), 0), Loc));
	I->SetFree(Vel);
	return I;
}

void AItem::BeginPlay() { Super::BeginPlay(); OnRep_Code(); OnRep_Ride(); }

void AItem::OnRep_Code()
{
	if (Code == 255 || GetNetMode() == NM_DedicatedServer) return;
	if (Vis) Vis->DestroyComponent();
	FKit K;
	Model(K, Code);
	Vis = Kop::Make(this, Body, K);
}

void AItem::OnRep_Ride()
{
	if (Ride.bOn)
	{
		Body->SetSimulatePhysics(false);
		Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	else
	{
		Body->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Body->SetSimulatePhysics(HasAuthority());
	}
}

void AItem::StartRide(FVector From, FVector To, float Dur)
{
	Ride.bOn = true;
	Ride.From = From; Ride.To = To; Ride.Dur = Dur;
	Ride.Start = GetWorld()->GetGameState()->GetServerWorldTimeSeconds();
	SetReplicatingMovement(false);
	OnRep_Ride();
	SetActorRotation(FRotator(0, (To - From).Rotation().Yaw, 0));
}

void AItem::SetFree(FVector Vel)
{
	Ride.bOn = false;
	SetReplicatingMovement(true);
	OnRep_Ride();
	Body->SetPhysicsLinearVelocity(Vel);
	Loose = 0;
}

bool AItem::RideDone() const
{
	return Ride.bOn && GetWorld()->GetGameState()->GetServerWorldTimeSeconds() >= Ride.Start + Ride.Dur;
}

void AItem::Tick(float Dt)
{
	Super::Tick(Dt);
	if (Ride.bOn)
	{
		if (AGameStateBase* G = GetWorld()->GetGameState())
			SetActorLocation(FMath::Lerp(Ride.From, Ride.To, FMath::Clamp((G->GetServerWorldTimeSeconds() - Ride.Start) / FMath::Max(.01f, Ride.Dur), 0.f, 1.f)));
		return;
	}
	if (!HasAuthority()) return;
	Loose += Dt;
	const FVector P = GetActorLocation();
	AWorldGen* W = AWorldGen::Get(this);
	if (P.Z < -2700 || (W && Loose > 1 && W->Dens(P) > 60)) { Destroy(); return; }
	// hozene na pas nebo do stroje -> chytne se
	AKopGameMode* GM = AKopGameMode::Get(this);
	if (!GM || Loose < .12f) return;
	if (P.Z > -20 && P.Z < 210)
	{
		AMachine* M = GM->At(Kop::CellAt(P));
		if (M && M->Kind != EKind::Outlet && P.Z < (M->Kind == EKind::Belt ? 85 : 210) && M->Accepts(nullptr)) { M->Take(this); return; }
	}
	for (TActorIterator<AMachine> It(GetWorld()); It; ++It)
		if (It->Kind == EKind::Hopper && FVector::Dist(It->GetActorLocation() + FVector(0, 0, 70), P) < 85)
		{
			GM->SendUp(Code, 2.5f);
			AKopState::Get(this)->MultiSfx(TEXT("S_Pop"), P, .8f, .8f);
			Destroy();
			return;
		}
}

// ------------------------------------------------------------------ velky kus

ABigOre::ABigOre()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(true);
	SetNetUpdateFrequency(40);
	Body = CreateDefaultSubobject<USphereComponent>(TEXT("Body"));
	RootComponent = Body;
	Body->InitSphereRadius(52);
	Body->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
}

void ABigOre::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ABigOre, Ore);
	DOREPLIFETIME(ABigOre, Holders);
}

void ABigOre::BeginPlay() { Super::BeginPlay(); if (HasAuthority() || Ore != EOre::Coal) OnRep_Ore(); }

void ABigOre::OnRep_Ore()
{
	if (bVis) return;
	bVis = true;
	const FLinearColor C = Kop::OreColor(Ore);
	FKit K;
	K.Paint(FLinearColor(.2f, .16f, .13f)).Rock(FVector::ZeroVector, FVector(58, 52, 48), 4);
	for (int32 i = 0; i < 9; ++i) K.Paint(C * FMath::FRandRange(.8f, 1.2f), .7f, .05f).Rock(FMath::VRand() * 42, FVector(FMath::FRandRange(16.f, 30.f)), i * 7);
	K.Paint(Kop::Cream).Cyl(FVector(-58, 0, 6), 4, 4, 116, 8, true, FVector(1, 0, 0)); // provaz
	Kop::Make(this, Body, K);
}

void ABigOre::Toggle(AKopChar* C)
{
	if (Holders.Remove(C) == 0) Holders.Add(C);
	else C->Slow = 1;
}

void ABigOre::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!HasAuthority()) return;
	for (int32 i = Holders.Num() - 1; i >= 0; --i)
		if (!IsValid(Holders[i]) || FVector::Dist(Holders[i]->GetActorLocation(), GetActorLocation()) > 420)
		{
			if (IsValid(Holders[i])) Holders[i]->Slow = 1;
			Holders.RemoveAt(i);
		}
	FVector L = GetActorLocation();
	if (Holders.Num())
	{
		FVector Want(0);
		for (AKopChar* C : Holders)
		{
			C->Slow = Holders.Num() > 1 ? .85f : .3f;
			Want += C->GetActorLocation() + FRotator(0, C->GetActorRotation().Yaw, 0).Vector() * 115 + FVector(0, 0, Holders.Num() > 1 ? 0 : -32);
		}
		Want /= Holders.Num();
		Fall = 0;
		SetActorLocation(FMath::VInterpTo(L, Want, Dt, 9));
	}
	else
	{
		FHitResult H;
		FCollisionQueryParams Q(NAME_None, false, this);
		Fall += 980 * Dt;
		const float Dz = Fall * Dt;
		if (GetWorld()->LineTraceSingleByChannel(H, L, L - FVector(0, 0, 46 + Dz), ECC_WorldStatic, Q)) { SetActorLocation(H.ImpactPoint + FVector(0, 0, 45)); Fall = 0; }
		else if (L.Z < -2600) Destroy();
		else SetActorLocation(L - FVector(0, 0, Dz));
	}
	// u nasypky nebo vykupny se rozbije na kousky
	L = GetActorLocation();
	AKopGameMode* GM = AKopGameMode::Get(this);
	for (TActorIterator<AMachine> It(GetWorld()); It && GM; ++It)
		if ((It->Kind == EKind::Hopper || It->Kind == EKind::Seller) && FVector::Dist2D(It->GetActorLocation(), L) < 170 && FMath::Abs(It->GetActorLocation().Z - L.Z) < 200)
		{
			for (AKopChar* C : Holders) if (C) C->Slow = 1;
			if (It->Kind == EKind::Seller) GM->Earn(Kop::Value(Kop::Code(Ore, 0)) * 12, L);
			else for (int32 i = 0; i < 12; ++i) GM->SendUp(Kop::Code(Ore, 0), 2 + i * .1f);
			AKopState* G = AKopState::Get(this);
			G->MultiDebris(L, Kop::OreColor(Ore), 14, 12);
			G->MultiSfx(TEXT("S_Ore"), L, 1, .7f);
			G->MultiToast(TEXT("Velký kus je tam! To byla dřina."), 1);
			Destroy();
			return;
		}
}

// ------------------------------------------------------------------ vozik

ACart::ACart()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(true);
	SetNetUpdateFrequency(60);
	bAlwaysRelevant = true;
	Body = CreateDefaultSubobject<UBoxComponent>(TEXT("Body"));
	RootComponent = Body;
	Body->SetBoxExtent(FVector(62, 42, 30));
	Body->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Body->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Ignore);
}

void ACart::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACart, Load);
	DOREPLIFETIME(ACart, Holder);
}

void ACart::BeginPlay()
{
	Super::BeginPlay();
	LastLoc = GetActorLocation();
	FKit K;
	const FLinearColor R(.50f, .10f, .05f);
	K.Paint(R, .3f).Box(FVector(0, 0, -8), FVector(118, 72, 6), 2).Box(FVector(58, 0, 14), FVector(7, 78, 46), 3).Box(FVector(-58, 0, 14), FVector(7, 78, 46), 3).Box(FVector(0, 37, 14), FVector(118, 7, 46), 3).Box(FVector(0, -37, 14), FVector(118, 7, 46), 3);
	K.Paint(Kop::Steel, 1).Box(FVector(0, 0, 37), FVector(130, 5, 5), 1.5f);
	for (int32 s = -1; s <= 1; s += 2) K.Box(FVector(0, s * 39, 36), FVector(128, 9, 7), 2).Box(FVector(s * 60, 0, 36), FVector(9, 82, 7), 2);
	K.Paint(Kop::Dark, .8f).Box(FVector(0, 0, -16), FVector(104, 34, 9), 2);
	K.Paint(Kop::Wood).Cyl(FVector(-98, -30, 46), 4.5f, 4.5f, 60, 8, true, FVector(0, 1, 0));
	K.Paint(Kop::Steel, 1).Cyl(FVector(-60, -24, 30), 3, 3, 42, 6, true, FVector(-38, 0, 16)).Cyl(FVector(-60, 24, 30), 3, 3, 42, 6, true, FVector(-38, 0, 16));
	Kop::Make(this, Body, K);
	for (int32 i = 0; i < 4; ++i)
	{
		FKit W;
		W.Paint(Kop::Dark, .8f).Cyl(FVector(0, -4, 0), 16, 16, 8, 14, true, FVector(0, 1, 0)).Paint(Kop::Steel, 1).Cyl(FVector(0, -5.5f, 0), 5, 5, 11, 8, true, FVector(0, 1, 0)).Box(FVector(0, 0, 0), FVector(27, 9.5f, 4), 1);
		Wheels.Add(Kop::Make(this, Body, W, FVector(i & 1 ? 38 : -38, i & 2 ? 36 : -36, -20)));
	}
	OnRep_Load();
}

void ACart::OnRep_Load()
{
	while (LoadVis.Num() > Load.Num()) LoadVis.Pop()->DestroyComponent();
	while (LoadVis.Num() < Load.Num())
	{
		const int32 i = LoadVis.Num();
		FKit K;
		K.At(FVector::ZeroVector, FRotator(0, i * 67, 0));
		AItem::Model(K, Load[i], .95f);
		LoadVis.Add(Kop::Make(this, Body, K, FVector(-38 + (i % 4) * 25, i % 8 < 4 ? -16 : 16, 4 + (i / 8) * 19)));
	}
}

void ACart::Spill()
{
	AKopState::Get(this)->MultiSfx(TEXT("S_Boom"), GetActorLocation(), .35f, 1.8f);
	if (Load.Num()) AKopState::Get(this)->MultiToast(TEXT("Vozík se vysypal! Kdo to řídil?"), 2);
	for (uint8 C : Load) AItem::Spawn(GetWorld(), C, GetActorLocation() + FVector(FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-30.f, 30.f), 60), Vel * .6f + FMath::VRand() * 160 + FVector(0, 0, 230));
	Load.Reset();
	OnRep_Load();
}

void ACart::Tick(float Dt)
{
	Super::Tick(Dt);
	const FVector Mv = GetActorLocation() - LastLoc;
	LastLoc = GetActorLocation();
	for (UProceduralMeshComponent* W : Wheels) W->AddLocalRotation(FRotator(-FMath::RadiansToDegrees(FVector::DotProduct(Mv, GetActorForwardVector()) / 16), 0, 0));
	if (!HasAuthority()) return;
	Dt = FMath::Min(Dt, .05f);

	FVector L = GetActorLocation();
	float Yaw = GetActorRotation().Yaw;
	FHitResult H;
	FCollisionQueryParams Q(NAME_None, false, this);
	if (Holder) Q.AddIgnoredActor(Holder);
	for (TActorIterator<AKopChar> It(GetWorld()); It; ++It) Q.AddIgnoredActor(*It);
	const bool bGround = GetWorld()->LineTraceSingleByChannel(H, L + FVector(0, 0, 30), L - FVector(0, 0, 95), ECC_WorldStatic, Q);

	if (Holder && (!IsValid(Holder) || FVector::Dist(Holder->GetActorLocation(), L) > 330)) { if (IsValid(Holder)) Holder->Slow = 1; Holder = nullptr; }
	if (Holder)
	{
		Holder->Slow = .85f;
		const FVector Want = Holder->GetActorLocation() + FRotator(0, Holder->GetActorRotation().Yaw, 0).Vector() * 135;
		const FVector To = (Want - L) * 8;
		Vel.X = FMath::Clamp(To.X, -900., 900.); Vel.Y = FMath::Clamp(To.Y, -900., 900.);
		Yaw = FMath::RInterpTo(FRotator(0, Yaw, 0), FRotator(0, Holder->GetActorRotation().Yaw, 0), Dt, 10).Yaw;
	}
	else if (bGround)
	{
		const FVector N = H.ImpactNormal;
		if (N.Z < .985f) { Vel.X += N.X * 1500 * Dt; Vel.Y += N.Y * 1500 * Dt; } // z kopce ujizdi
		const float F = FMath::Exp(-Dt * (N.Z < .985f ? .25f : 1.6f));
		Vel.X *= F; Vel.Y *= F;
	}
	if (bGround && Vel.Z <= 1)
	{
		if (Vel.Z < -750) Spill();
		Vel.Z = 0;
		L.Z = FMath::FInterpTo(L.Z, H.ImpactPoint.Z + 37, Dt, 22);
	}
	else Vel.Z -= 980 * Dt;

	SetActorLocation(L);
	FHitResult S;
	const FVector Step = Vel * Dt;
	if (!Step.IsNearlyZero(.01))
	{
		GetWorld()->SweepSingleByChannel(S, L + FVector(0, 0, 12), L + FVector(0, 0, 12) + Step, FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeSphere(34), Q);
		if (S.bBlockingHit && !S.bStartPenetrating && S.ImpactNormal.Z < .6f)
		{
			const float Hard = -FVector::DotProduct(Vel, S.ImpactNormal);
			if (Hard > 620 && !Holder) Spill();
			Vel -= S.ImpactNormal * FVector::DotProduct(Vel, S.ImpactNormal) * 1.35f;
			L += Step * FMath::Max(0.f, S.Time - .05f);
		}
		else L += Step;
	}
	// rozjety vozik nabira kamose
	const float Sp = Vel.Size2D();
	if (!Holder && Sp > 420)
		for (TActorIterator<AKopChar> It(GetWorld()); It; ++It)
			if (FVector::Dist2D(It->GetActorLocation(), L) < 95 && FMath::Abs(It->GetActorLocation().Z - L.Z - 40) < 70) It->Knock(Vel * 1.1f + FVector(0, 0, 420));
	FVector N = bGround ? H.ImpactNormal : FVector::UpVector;
	const FRotator Tilt = FRotationMatrix::MakeFromZX(N, FRotator(0, Yaw, 0).Vector()).Rotator();
	SetActorLocationAndRotation(L, FMath::RInterpTo(GetActorRotation(), Tilt, Dt, 14));
	if (L.Z < -2500) SetActorLocation(FVector(600, 260, 60));

	// u nasypky/vykupny se vyklada sam
	Unload -= Dt;
	AKopGameMode* GM = AKopGameMode::Get(this);
	if (Load.Num() && Unload <= 0 && GM)
		for (TActorIterator<AMachine> It(GetWorld()); It; ++It)
			if ((It->Kind == EKind::Hopper || It->Kind == EKind::Seller) && FVector::Dist2D(It->GetActorLocation(), L) < 230 && FMath::Abs(It->GetActorLocation().Z - L.Z) < 160)
			{
				Unload = .14f;
				const uint8 C = Load.Pop();
				OnRep_Load();
				if (It->Kind == EKind::Seller) GM->Earn(Kop::Value(C), It->GetActorLocation() + FVector(0, 0, 150));
				else { GM->SendUp(C, 2.5f); AKopState::Get(this)->MultiSfx(TEXT("S_Pop"), L, .6f, 1); }
				break;
			}
}

// ------------------------------------------------------------------ dynamit

ATnt::ATnt()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(true);
	Body = CreateDefaultSubobject<USphereComponent>(TEXT("Body"));
	RootComponent = Body;
	Body->InitSphereRadius(13);
	Body->SetCollisionProfileName(TEXT("PhysicsActor"));
	Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Body->SetAngularDamping(2);
}

void ATnt::BeginPlay()
{
	Super::BeginPlay();
	Body->SetSimulatePhysics(HasAuthority());
	FKit K;
	for (int32 i = 0; i < 3; ++i) K.Paint(Kop::Red).Cyl(FVector(-15, (i - 1) * 9, i == 1 ? 8 : 0), 5.5f, 5.5f, 30, 9, true, FVector(1, 0, 0));
	K.Paint(Kop::Dark).Box(FVector(0, 0, 2), FVector(6, 32, 22), 2).Paint(Kop::Cream).Cyl(FVector(15, 0, 8), 1, 1, 16, 5, true, FVector(1, 0, .7f)).Paint(Kop::Warm, 0, 1).Ball(FVector(29, 0, 18), FVector(3.5f), 6);
	Kop::Make(this, Body, K);
}

void ATnt::Tick(float Dt)
{
	Super::Tick(Dt);
	const float Was = Fuse;
	Fuse -= Dt;
	if (FMath::FloorToInt(Was * 4) != FMath::FloorToInt(Fuse * 4) && Fuse > 0) { Kop::Sfx(this, TEXT("S_Pop"), GetActorLocation(), .5f, 1.8f - Fuse * .3f); Kop::Puff(GetWorld(), GetActorLocation() + FVector(0, 0, 20), FLinearColor(.6f, .6f, .6f), 1, .15f, .7f); }
	if (HasAuthority() && Fuse <= 0)
	{
		if (AKopGameMode* GM = AKopGameMode::Get(this)) GM->Explode(GetActorLocation(), Cast<AKopChar>(GetOwner()));
		Destroy();
	}
}

// ------------------------------------------------------------------ vytah

constexpr float LiftSpeed = 330;

ALift::ALift()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	bReplicates = true;
	bAlwaysRelevant = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Plate = CreateDefaultSubobject<UBoxComponent>(TEXT("Plate"));
	Plate->SetupAttachment(RootComponent);
	Plate->SetBoxExtent(FVector(168, 168, 9));
	Plate->SetRelativeLocation(FVector(0, 0, -9));
	Plate->SetCollisionProfileName(TEXT("BlockAllDynamic"));
}

void ALift::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALift, Target);
	DOREPLIFETIME(ALift, FromZ);
	DOREPLIFETIME(ALift, StartT);
}

ALift* ALift::Get(const UObject* C)
{
	if (UWorld* W = C ? C->GetWorld() : nullptr) for (TActorIterator<ALift> It(W); It; ++It) return *It;
	return nullptr;
}

void ALift::BeginPlay()
{
	Super::BeginPlay();
	// plosina
	FKit K;
	for (int32 i = 0; i < 9; ++i) K.Paint(Kop::Wood * (i & 1 ? 1.1f : .85f)).Box(FVector(-150 + i * 37.5f, 0, -5), FVector(35, 336, 10), 2);
	K.Paint(Kop::Steel * .7f, 1);
	for (int32 s = -1; s <= 1; s += 2)
	{
		K.Box(FVector(s * 166, 0, -9), FVector(9, 340, 18), 2).Box(FVector(0, s * 166, -9), FVector(340, 9, 18), 2);
		K.Cyl(FVector(s * 160, 160, 0), 5, 5, 250, 8).Cyl(FVector(s * 160, -160, 0), 5, 5, 250, 8);
		K.Box(FVector(0, s * 160, 92), FVector(320, 6, 7), 1.5f).Box(FVector(0, s * 160, 48), FVector(320, 5, 5), 1.5f);
		K.Box(FVector(0, s * 160, 250), FVector(330, 11, 11), 2).Box(FVector(s * 160, 0, 250), FVector(11, 330, 11), 2);
	}
	K.Box(FVector(0, 0, 252), FVector(330, 14, 12), 2);
	K.Paint(Kop::Yellow).Box(FVector(120, 150, 115), FVector(34, 12, 48), 3).Paint(FLinearColor(.1f, .9f, .2f), 0, .8f).Ball(FVector(120, 142, 126), FVector(6), 8).Paint(Kop::Red, 0, .8f).Ball(FVector(120, 142, 106), FVector(6), 8);
	K.Paint(Kop::Dark, .6f).Cyl(FVector(0, 0, 226), 16, 7, 18, 10).Paint(Kop::Warm, 0, 1).Ball(FVector(0, 0, 222), FVector(9), 10);
	K.Paint(Kop::Dark, .5f).Cyl(FVector(0, 0, 255), 2.5f, 2.5f, 2900, 6);
	Kop::Make(this, Plate, K, FVector(0, 0, 9));
	UPointLightComponent* L = NewObject<UPointLightComponent>(this);
	L->SetupAttachment(Plate);
	L->SetRelativeLocation(FVector(0, 0, 205));
	L->SetIntensityUnits(ELightUnits::Candelas);
	L->SetIntensity(14);
	L->SetAttenuationRadius(700);
	L->SetLightColor(Kop::Warm);
	L->SetCastShadows(false);
	L->RegisterComponent();

	// tezni vez nad sachtou
	FKit T;
	for (int32 a = -1; a <= 1; a += 2) for (int32 b = -1; b <= 1; b += 2)
	{
		T.Paint(Kop::Wood).Cyl(FVector(a * 235, b * 235, -40), 15, 13, 690, 8, false, FVector(-a * 165, -b * 165, 660));
	}
	for (int32 i = 0; i < 3; ++i)
	{
		const float z = 270 + i * 165, h = 235 - (z + 40) / 690 * 165;
		T.Paint(Kop::Wood * .8f);
		for (int32 s = -1; s <= 1; s += 2) T.Box(FVector(s * h, 0, z), FVector(14, h * 2 + 20, 16), 3).Box(FVector(0, s * h, z), FVector(h * 2 + 20, 14, 16), 3);
	}
	T.Paint(FLinearColor(.40f, .075f, .04f));
	for (int32 s = -1; s <= 1; s += 2) { T.At(FVector(0, s * 62, 722), FRotator(0, 0, s * 34)).Box(FVector::ZeroVector, FVector(230, 155, 10), 3); }
	T.At();
	for (int32 s = -1; s <= 1; s += 2) // okraj jamy
		T.Paint(Kop::WoodDark).Box(FVector(s * 205, 0, 0), FVector(32, 442, 22), 4).Box(FVector(0, s * 205, 0), FVector(442, 32, 22), 4);
	T.Paint(Kop::Yellow).Box(FVector(-228, 0, 300), FVector(6, 210, 46), 3).Paint(Kop::Dark);
	for (int32 i = 0; i < 6; ++i) { T.At(FVector(-232, -85 + i * 34, 300), FRotator(0, 0, 35)).Box(FVector::ZeroVector, FVector(3, 12, 44), 1); }
	T.At();
	Kop::Make(this, RootComponent, T);
	FKit W;
	W.Paint(Kop::Rust, .7f);
	for (int32 i = 0; i < 16; ++i) { W.At(FVector::ZeroVector, FRotator(i * 22.5f, 0, 0)).Box(FVector(0, 0, 58), FVector(25, 12, 10), 2); }
	for (int32 i = 0; i < 4; ++i) { W.At(FVector::ZeroVector, FRotator(i * 45.f, 0, 0)).Box(FVector::ZeroVector, FVector(7, 7, 112), 1.5f); }
	W.At().Paint(Kop::Dark, .8f).Cyl(FVector(0, -16, 0), 10, 10, 32, 10, true, FVector(0, 1, 0));
	Wheel = Kop::Make(this, RootComponent, W, FVector(-58, 0, 640));
	Tick(0);
}

float ALift::ZNow() const
{
	const AGameStateBase* G = GetWorld()->GetGameState();
	const float To = Kop::FloorZ(Target) + 4, Di = To - FromZ;
	if (!G || FMath::Abs(Di) < 1) return To;
	const float Dur = FMath::Abs(Di) / LiftSpeed + .8f;
	const float t = FMath::Clamp((G->GetServerWorldTimeSeconds() - StartT) / Dur, 0.f, 1.f);
	const float e = .8f / Dur; // jemny rozjezd a dojezd
	const float s = t < e ? t * t / (2 * e) : (t > 1 - e ? 1 - e - (1 - t) * (1 - t) / (2 * e) : t - e / 2);
	return FromZ + Di * FMath::Clamp(s / (1 - e), 0.f, 1.f);
}

bool ALift::Moving() const { return FMath::Abs(ZNow() - Kop::FloorZ(Target) - 4) > 1; }

void ALift::Go(int32 F)
{
	const AKopState* G = AKopState::Get(this);
	F = FMath::Clamp(F, 0, G->bFloor2 ? 2 : 1);
	if (Moving() || F == Target) return;
	FromZ = ZNow();
	Target = F;
	StartT = G->GetServerWorldTimeSeconds();
	AKopState::Get(this)->MultiSfx(TEXT("S_Creak"), Plate->GetComponentLocation(), .8f, .8f);
	ForceNetUpdate();
}

bool ALift::Has(const AActor* A) const
{
	const FVector Q = A->GetActorLocation() - Plate->GetComponentLocation();
	return FMath::Abs(Q.X) < 185 && FMath::Abs(Q.Y) < 185 && Q.Z > 0 && Q.Z < 230;
}

void ALift::Tick(float Dt)
{
	Super::Tick(Dt);
	const float Z = ZNow(), Old = Plate->GetRelativeLocation().Z + 9;
	Plate->SetRelativeLocation(FVector(0, 0, Z - 9));
	if (Wheel) Wheel->AddLocalRotation(FRotator((Z - Old) * .9f, 0, 0));
}
