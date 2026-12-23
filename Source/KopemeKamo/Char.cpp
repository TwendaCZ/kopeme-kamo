#include "Kop.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "ProceduralMeshComponent.h"

AKopChar::AKopChar()
{
	PrimaryActorTick.bCanEverTick = true;
	bUseControllerRotationYaw = true;
	SetNetUpdateFrequency(60);
	GetCapsuleComponent()->InitCapsuleSize(32, 82);
	GetMesh()->SetComponentTickEnabled(false);
	UCharacterMovementComponent* M = GetCharacterMovement();
	M->MaxWalkSpeed = 480;
	M->JumpZVelocity = 480;
	M->AirControl = .5f;
	M->MaxStepHeight = 52;
	M->SetWalkableFloorAngle(56);
	M->MaxAcceleration = 3200;
	M->BrakingDecelerationWalking = 2600;

	Cam = CreateDefaultSubobject<UCameraComponent>(TEXT("Cam"));
	Cam->SetupAttachment(GetCapsuleComponent());
	Cam->SetRelativeLocation(FVector(0, 0, 60));
	Cam->bUsePawnControlRotation = true;
	Cam->SetFieldOfView(92);
	Hand = CreateDefaultSubobject<USceneComponent>(TEXT("Hand"));
	Hand->SetupAttachment(Cam);
	Head = CreateDefaultSubobject<USceneComponent>(TEXT("Head"));
	Head->SetupAttachment(GetCapsuleComponent());
	Head->SetRelativeLocation(FVector(0, 0, 60));
	Lamp = CreateDefaultSubobject<USpotLightComponent>(TEXT("Lamp"));
	Lamp->SetupAttachment(Head);
	Lamp->SetRelativeLocation(FVector(38, 0, 20)); // az pred helmou, jinak si ji hlava stini
	Lamp->SetIntensityUnits(ELightUnits::Candelas);
	Lamp->SetIntensity(45);
	Lamp->SetAttenuationRadius(2600);
	Lamp->SetInnerConeAngle(12);
	Lamp->SetOuterConeAngle(42);
	Lamp->SetLightColor(FLinearColor(1, .86f, .66f));
	Lamp->SetVolumetricScatteringIntensity(.8f);
	Near = CreateDefaultSubobject<UPointLightComponent>(TEXT("Near")); // jemne svetlo kolem me, at je videt na ruce a do dery
	Near->SetupAttachment(Cam);
	Near->SetIntensityUnits(ELightUnits::Candelas);
	Near->SetIntensity(0);
	Near->SetAttenuationRadius(650);
	Near->SetSourceRadius(20);
	Near->SetLightColor(FLinearColor(1, .88f, .72f));
	Near->SetCastShadows(false);
	Near->LightingChannels.bChannel1 = true;
	Body = CreateDefaultSubobject<USceneComponent>(TEXT("BodyVis"));
	Body->SetupAttachment(GetCapsuleComponent());
	Body->SetRelativeLocation(FVector(0, 0, -82));
}

void AKopChar::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKopChar, ColorIx);
}
void Kop::PickModel(FKit& K, int32 L)
{
	if (L == 0) // tupa lzicka
	{
		K.Paint(Steel * 1.3f, 1).Cyl(FVector(0, 0, -12), 2, 1.6f, 34, 8).Ball(FVector(1, 0, 31), FVector(3, 8, 12), 14);
		return;
	}
	if (L >= 18)
	{
		K.Paint(Dark).Cyl(FVector(0,0,-15), 3, 3, 40);
		K.Paint(L >= 48 ? Teal : Yellow, .45f).Box(FVector(0,0,23), FVector(18,16,24), 4);
		for (int i=0; i<6; ++i)
			K.Paint(i%2 ? Steel : Dark, .65f).Cyl(FVector(0,0,35+i*4), 10-i, 6-i, 5);
		return;
	}
	K.Paint(Wood).Cyl(FVector(0, 0, -16), 2.7f, 2.3f, 62, 8);
	const FLinearColor C = L == 1 ? Rust : Steel * 1.25f;
	K.Paint(C, L == 1 ? .5f : 1).Box(FVector(0, 0, 42), FVector(10, 8, 9), 2);
	for (int32 s = -1; s <= 1; s += 2)
		K.Cyl(FVector(s * 3, 0, 42), 4.2f, 3.2f, 16, 6, false, FVector(s, 0, .05f)).Cyl(FVector(s * 18, 0, 42.8f), 3.2f, .5f, 14, 6, false, FVector(s, 0, -.35f));
	if (L > 1) K.Paint(Yellow, .3f).Box(FVector(0, 0, 42), FVector(11.5f, 9.5f, 4), 1).Paint(Red).Cyl(FVector(0, 0, -16), 3.3f, 3.3f, 14, 8);
}

void AKopChar::BeginPlay()
{
	Super::BeginPlay();
	if (ColorIx >= 0) BuildBody();
}

void AKopChar::EndPlay(const EEndPlayReason::Type Reason)
{
	// On disconnect the controller can already be unpossessed at Logout.
	if (HasAuthority() && Reason == EEndPlayReason::Destroyed && ColorIx >= 0)
	{
		if (AKopState* G = AKopState::Get(this))
		{
			for (FMountainClod& D : G->Run.Dirt)
				if (D.Carrier == ColorIx) D.Carrier = -1;
			G->Changed();
		}
	}
	Super::EndPlay(Reason);
}

void AKopChar::OnRep_Color() { if (HasActorBegunPlay()) BuildBody(); }

void AKopChar::BuildBody()
{
	if (bBuilt || GetNetMode() == NM_DedicatedServer) return;
	bBuilt = true;
	using namespace Kop;
	const FLinearColor Suit[4] = { {.045f, .13f, .42f}, {.62f, .16f, .03f}, {.05f, .30f, .10f}, {.32f, .06f, .34f} };
	const FLinearColor Hat[4] = { Yellow, {.05f, .45f, .50f}, Red, Cream };
	const FLinearColor S = Suit[ColorIx & 3], H = Hat[ColorIx & 3];
	auto Hide = [&](UProceduralMeshComponent* P) { P->SetOwnerNoSee(true); P->bCastHiddenShadow = true; };
	{
		FKit K; // trup s laclem a krosna
		K.Paint(FLinearColor(.55f, .50f, .42f)).Ball(FVector(0, 0, 80), FVector(29, 33, 34), 18);
		K.Paint(S).Ball(FVector(0, 0, 66), FVector(31, 35, 31), 18).Box(FVector(24, 0, 84), FVector(12, 34, 28), 5);
		K.Paint(S * .8f).Box(FVector(2, 17, 104), FVector(46, 6, 7), 2).Box(FVector(2, -17, 104), FVector(46, 6, 7), 2).Box(FVector(31, 0, 74), FVector(4, 20, 14), 2);
		K.Paint(Yellow, 1).Ball(FVector(30, 14, 95), FVector(3), 8).Ball(FVector(30, -14, 95), FVector(3), 8);
		K.Paint(WoodDark).Cyl(FVector(0, 0, 47), 33, 34, 6, 16).Paint(Steel, 1).Box(FVector(33, 0, 50), FVector(4, 10, 8), 1.5f);
		K.Paint(Wood);
		for (int32 s = -1; s <= 1; s += 2) K.Box(FVector(-36, s * 17, 92), FVector(5, 5, 88), 1.5f);
		for (int32 i = 0; i < 4; ++i) K.Box(FVector(-36, 0, 58 + i * 22), FVector(4, 40, 5), 1.5f);
		K.Box(FVector(-49, 0, 55), FVector(30, 40, 4), 1.5f);
		Hide(Make(this, Body, K));
	}
	{
		FKit K; // hlava: helma, knir, vykulene oci
		K.Paint(Skin).Ball(FVector(0, 0, 0), FVector(22, 21, 22), 18).Ball(FVector(23, 0, -3), FVector(7.5f, 7, 6.5f), 12);
		K.Paint(FLinearColor::White).Ball(FVector(17, 8.5f, 6), FVector(6.5f), 12).Ball(FVector(17, -8.5f, 6), FVector(6.5f), 12);
		K.Paint(FLinearColor(.01f, .01f, .01f)).Ball(FVector(22.3f, 7.4f, 5.5f), FVector(2.6f), 8).Ball(FVector(22.3f, -9.4f, 6.8f), FVector(2.6f), 8);
		const FLinearColor Hair = ColorIx & 1 ? FLinearColor(.42f, .13f, .03f) : FLinearColor(.09f, .05f, .03f);
		K.Paint(Hair).Ball(FVector(20, 8, -10), FVector(6, 11, 4.5f), 10).Ball(FVector(20, -8, -10), FVector(6, 11, 4.5f), 10).Ball(FVector(10, 0, -18), FVector(13, 14, 9), 12);
		K.Paint(H, .1f).Ball(FVector(-1, 0, 10), FVector(26, 25, 21), 18).Cyl(FVector(1, 0, 8), 31, 29, 3.5f, 20).Box(FVector(-1, 0, 30), FVector(38, 6, 5), 2);
		K.Paint(Dark, .6f).Cyl(FVector(20, 0, 19), 7.5f, 9, 8, 14, true, FVector(1, 0, .1f)).Paint(FLinearColor(1, .88f, .6f), 0, .75f).Cyl(FVector(27.6f, 0, 19.8f), 7.4f, 7.4f, 1, 14, true, FVector(1, 0, .1f));
		Hide(Make(this, Head, K, FVector(0, 0, 0)));
	}
	auto Limb = [&](FVector At, const FKit& K) { USceneComponent* P = NewObject<USceneComponent>(this); P->SetupAttachment(Body); P->SetRelativeLocation(At); P->RegisterComponent(); Hide(Make(this, P, K)); return P; };
	for (int32 s = -1; s <= 1; s += 2)
	{
		FKit L;
		L.Paint(S * .85f).Cyl(FVector(0, 0, -34), 11, 13, 36, 12).Paint(FLinearColor(.10f, .055f, .03f)).Ball(FVector(6, 0, -39), FVector(17, 11, 9), 12).Cyl(FVector(0, 0, -40), 11.5f, 12, 13, 12);
		(s > 0 ? LegR : LegL) = Limb(FVector(0, s * 15, 47), L);
		FKit A;
		A.Paint(FLinearColor(.55f, .50f, .42f)).Cyl(FVector(0, 0, -34), 8, 10, 36, 12).Ball(FVector(0, 0, 2), FVector(10.5f), 12).Paint(FLinearColor(.50f, .30f, .10f)).Ball(FVector(0, 0, -39), FVector(9.5f), 12);
		(s > 0 ? ArmR : ArmL) = Limb(FVector(2, s * 36, 94), A);
	}
}

void AKopChar::BuildPick()
{
	const AKopState* G = AKopState::Get(this);
	const int32 L = G ? G->Run.Levels[0] : 0;
	const int32 Want = L;
	if (PickBuilt == Want || !ArmR) return;
	PickBuilt = Want;
	for (UProceduralMeshComponent* P : PickVis) if (P) P->DestroyComponent();
	PickVis.Reset();
	{
		FKit K;
		K.At(FVector(0, 0, -39), FRotator(-80, 0, 0));
		Kop::PickModel(K, L);
		PickVis.Add(Kop::Make(this, ArmR, K));
		PickVis.Last()->SetOwnerNoSee(true);
	}
	if (!IsLocallyControlled()) return;
	FKit K;
	K.At(FVector::ZeroVector, FRotator(-22, 0, -10));
	Kop::PickModel(K, L);
	K.X = FTransform::Identity;
	K.Paint(FLinearColor(.50f, .30f, .10f)).Ball(FVector(0, 0, -5), FVector(6.5f, 6, 6.5f), 14);
	K.Paint(FLinearColor(.55f, .50f, .42f)).Cyl(FVector(-6, 1, -9), 5.5f, 8, 34, 12, true, FVector(-1, .35f, -.55f));
	UProceduralMeshComponent* P = Kop::Make(this, Hand, K);
	P->SetOnlyOwnerSee(true);
	P->SetRelativeScale3D(FVector(L == 0 ? .5f : .66f));
	P->SetCastShadow(false);
	P->SetLightingChannels(false, true, false); // celovka by drzadlo tesne pred sebou prepalila
	PickVis.Add(P);
}

void AKopChar::MultiSwing_Implementation() { if (!IsLocallyControlled()) SwingT = 0; }

void AKopChar::LocalTick(float Dt)
{
	AKopPC* PC = Cast<AKopPC>(GetController());
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bMenu = PC && (PC->Menu.IsValid() || PC->bTalents);
	const AKopState* G = AKopState::Get(this);
	if (G && bFire && !bMenu && CanDig(G->Run) && Now - LastSwing >= G->Run.SwingDelay())
	{
		LastSwing = Now;
		SwingT = 0;
		Shake = .17f;
		Kop::Sfx2D(this, TEXT("S_Swing"), .25f, FMath::FRandRange(.9f, 1.1f));
		ServerUse(-1);
	}
	// ruka: pohupovani a svih
	const float Sp = GetVelocity().Size2D();
	const float Bob = Now * 9.5f;
	const float t = FMath::Clamp(SwingT / (G ? FMath::Min(.32f, G->Run.SwingDelay()) : .32f), 0.f, 1.f), Sw = FMath::Sin(t * PI) * (t < 1);
	Hand->SetRelativeLocation(FVector(46 + Sw * 12, 25 - Sw * 14, -25 + Sw * 5) + FVector(0, FMath::Sin(Bob * .5f) * 1.6f, FMath::Abs(FMath::Cos(Bob * .5f)) * 1.8f) * FMath::Min(1.f, Sp / 400));
	Hand->SetRelativeRotation(FRotator(-72 * Sw, -14 * Sw, 0));
	Shake = FMath::Max(0.f, Shake - Dt * .9f);
	Cam->SetRelativeLocation(FVector(0, 0, 60 + FMath::Sin(Bob) * 1.6f * FMath::Min(1.f, Sp / 400)) + FMath::VRand() * Shake * 5);
	if (GetCharacterMovement()->IsMovingOnGround() && Sp > 80)
	{
		StepDist += Sp * Dt;
		if (StepDist > 165) { StepDist = 0; Kop::Sfx2D(this, TEXT("S_Step"), .16f, FMath::FRandRange(.8f, 1.2f)); }
	}
}

void AKopChar::Tick(float Dt)
{
	Super::Tick(Dt);
	const AKopState* G = AKopState::Get(this);
	UCharacterMovementComponent* M = GetCharacterMovement();
	if (G) M->MaxWalkSpeed = G->Run.WalkSpeed();
	SwingT += Dt;
	if (HasAuthority() && GetActorLocation().Z < -180) SetActorLocation(FVector(100,0,100));
	if (GetNetMode() == NM_DedicatedServer) return;
	if (!bBuilt && ColorIx >= 0) BuildBody();
	BuildPick();
	const FRotator Aim = GetBaseAimRotation();
	Head->SetWorldRotation(FRotator(FRotator::NormalizeAxis(Aim.Pitch), GetActorRotation().Yaw, 0));
	const float Dark = 1.f;
	if (IsLocallyControlled())
	{
		// oci si zvyknou: tesne u steny celovku ztlumim, jinak by ji prepalila
		FHitResult H;
		FCollisionQueryParams Q(NAME_None, false, this);
		const FVector O = Lamp->GetComponentLocation();
		const float D = GetWorld()->LineTraceSingleByChannel(H, O, O + Lamp->GetForwardVector() * 600, ECC_Visibility, Q) ? H.Distance : 600;
		Close = FMath::FInterpTo(Close, FMath::Clamp(FMath::Square(D / 480), .06f, 1.f), Dt, 7);
	}
	Lamp->SetIntensity(90 * Dark * Close);
	Near->SetIntensity(IsLocallyControlled() ? 1.6f * Dark : 0);
	if (ArmR)
	{
		const float Sp = GetVelocity().Size2D(), Wk = FMath::Sin(GetWorld()->GetTimeSeconds() * 10.5f) * FMath::Min(1.f, Sp / 350);
		const bool bAir = M->IsFalling();
		const float t = FMath::Clamp(SwingT / .34f, 0.f, 1.f), Sw = FMath::Sin(t * PI) * (t < 1);
		LegR->SetRelativeRotation(FRotator(bAir ? 35 : Wk * 42, 0, 0));
		LegL->SetRelativeRotation(FRotator(bAir ? -30 : -Wk * 42, 0, 0));
		ArmL->SetRelativeRotation(FRotator(bAir ? 150 : 8 + Wk * 36, 0, bAir ? 25 : -8));
		ArmR->SetRelativeRotation(FRotator(bAir ? 150 : 38 - Wk * 18 + Sw * 115, 0, 8));
		Body->SetRelativeLocation(FVector(0, 0, -82 + FMath::Abs(Wk) * 5));
		Body->SetRelativeRotation(FRotator(0, 0, Wk * 4));
	}
	if (IsLocallyControlled()) LocalTick(Dt);
}
