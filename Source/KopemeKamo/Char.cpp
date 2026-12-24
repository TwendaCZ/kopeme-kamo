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
#include "InputCoreTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "ProceduralMeshComponent.h"

AKopChar::AKopChar()
{
	PrimaryActorTick.bCanEverTick = true;
	bUseControllerRotationYaw = true;
	SetNetUpdateFrequency(60);
	GetCapsuleComponent()->InitCapsuleSize(32, 82);
	// A rival cannot barricade the depot or the finish with their character.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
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
	DOREPLIFETIME(AKopChar, Side);
}
void Kop::PickModel(FKit& K, int32 L)
{
	if (L == 0) // tupa lzicka
	{
		K.Paint(Steel * 1.3f, .8f).Cyl(FVector(0, 0, -12), 2, 1.6f, 34, 8).Ball(FVector(1, 0, 31), FVector(3, 8, 12), 14);
		K.Paint(Steel * .65f, .65f).Ball(FVector(-.5, 0, 31), FVector(1.9, 6.8, 10.4), 14);
		K.Paint(Red).Cyl(FVector(0,0,6),2.1f,2.1f,5,8);
		return;
	}
	if (L >= 18)
	{
		const bool bDiamond = L >= 48;
		const FLinearColor Ice(.1f,.88f,1.f);
		K.Paint(Dark).Cyl(FVector(0,0,-15), 3, 3, 40);
		K.Paint(bDiamond ? Teal : Yellow, .35f).Box(FVector(0,0,23), FVector(18,16,24), 4);
		for (int i=0; i<3; ++i)
			K.Paint(Dark).Box(FVector(-9,0,18+i*3),FVector(1,11,1.5),.3f);
		K.Paint(Dark,.55f).Cyl(FVector(0,0,32),10,10,5);
		if (L >= 32)
		{
			// Twin pressure cylinders flank the motor, with a luminous collar at 48.
			for (int S : {-1,1})
			{
				K.Paint(Steel,.7f).Cyl(FVector(0,S*9,13),3,3,18,8);
				K.Paint(bDiamond ? Ice : Red,.2f,bDiamond ? .7f : 0.f).Cyl(FVector(0,S*9,16),3.3f,3.3f,11,8);
			}
		}
		if (bDiamond)
		{
			K.Paint(Ice,.1f,.9f).Cyl(FVector(0,0,34),10.4f,10.4f,2);
			K.Paint(Teal,.45f).Cyl(FVector(0,0,37),6,9,7,6,false);
			K.Paint(Ice,.2f,.45f).Cyl(FVector(0,0,44),9,.4f,17,6,false);
			for (int S : {-1,1})
				K.Paint(Steel,.7f).Cyl(FVector(0,S*8,37),3,.25f,14,5,false,FVector(0,S*.2,1));
		}
		else
		{
			for (int i=0; i<6; ++i)
				K.Paint(i%2 ? Steel : Dark, .65f).Cyl(FVector(0,0,37+i*4), 9-i*1.4f, 6.5f-i*1.25f, 4,8,false);
		}
		return;
	}
	K.Paint(Wood).Cyl(FVector(0, 0, -16), 2.7f, 2.3f, 62, 8);
	const FLinearColor C = L == 1 ? Rust : Steel * 1.25f;
	K.Paint(C, L == 1 ? .5f : 1).Box(FVector(0, 0, 42), FVector(10, 8, 9), 2);
	for (int32 s = -1; s <= 1; s += 2)
		K.Cyl(FVector(s * 3, 0, 42), 4.2f, 3.2f, 16, 6, false, FVector(s, 0, .05f)).Cyl(FVector(s * 18, 0, 42.8f), 3.2f, .5f, 14, 6, false, FVector(s, 0, -.35f));
	if (L > 1) K.Paint(Yellow, .3f).Box(FVector(0, 0, 42), FVector(11.5f, 9.5f, 4), 1).Paint(Red).Cyl(FVector(0, 0, -16), 3.3f, 3.3f, 14, 8);
	if (L >= 8)
	{
		K.Paint(Dark,.45f).Cyl(FVector(0,0,20),3,4,18,8);
		for (int i=0; i<3; ++i)
			K.Paint(Yellow,.6f).Cyl(FVector(0,0,22+i*5),4,4,2,8);
		K.Paint(Steel,.75f).Box(FVector(-20,0,42),FVector(13,10,12),2);
	}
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
		UKopGameInstance* GI = GetGameInstance<UKopGameInstance>();
		if (GI && GI->bDuelSlot)
		{
			if (AKopGameMode* GM = AKopGameMode::Get(this)) GM->Remember(this);
		}
		else if (AKopState* State = AKopState::Get(this)) if (AMountainSide* G = State->LaneFor(Side))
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
	const AKopState* State = AKopState::Get(this);
	const AMountainSide* G = State ? State->LaneFor(Side) : nullptr;
	const int32 L = G ? G->Run.Levels[0] : 0;
	// Rebuild only at visible milestones, including when a replicated pawn is possessed.
	const int32 Tier = L >= 48 ? 48 : L >= 32 ? 32 : L >= 18 ? 18 : L >= 8 ? 8 : L >= 2 ? 2 : L;
	const int32 Want = Tier * 2 + (IsLocallyControlled() ? 1 : 0);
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
	K.At(FVector::ZeroVector, FRotator(L >= 18 ? -42 : -22, 0, -7));
	Kop::PickModel(K, L);
	K.X = FTransform::Identity;
	K.Paint(FLinearColor(.50f, .30f, .10f)).Ball(FVector(0, 0, -5), FVector(6.5f, 6, 6.5f), 14);
	for (int i=0; i<3; ++i)
		K.Paint(FLinearColor(.39f,.20f,.065f)).Ball(FVector(1,-4,-7+i*3),FVector(5,3,1.8),10);
	K.Paint(FLinearColor(.60f,.34f,.13f)).Ball(FVector(-3,-4,-1),FVector(3,3,5),10);
	K.Paint(FLinearColor(.55f, .50f, .42f)).Cyl(FVector(-6, 1, -9), 5.5f, 8, 34, 12, true, FVector(-1, .35f, -.55f));
	UProceduralMeshComponent* P = Kop::Make(this, Hand, K);
	P->SetOnlyOwnerSee(true);
	P->SetRelativeScale3D(FVector(L == 0 ? .53f : .62f));
	P->SetCastShadow(false);
	P->SetLightingChannels(false, true, false); // celovka by drzadlo tesne pred sebou prepalila
	PickVis.Add(P);
}

void AKopChar::MultiSwing_Implementation() { if (!IsLocallyControlled()) SwingT = 0; }

void AKopChar::LocalTick(float Dt)
{
	AKopPC* PC = Cast<AKopPC>(GetController());
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bMenu = PC && (PC->Menu.IsValid() || PC->bTalents || PC->bFleet);
	const AKopState* State = AKopState::Get(this);
	const AMountainSide* G = State ? State->LaneFor(Side) : nullptr;
	// The initial E press is handled by the controller. Never repeat a sale.
	if (G && PC && !bMenu && !AtCounter() && PC->IsInputKeyDown(EKeys::E))
	{
		GatherHeld = FMath::Min(.32f, GatherHeld + Dt);
		if (GatherHeld >= .32f && G->Run.Bag(ColorIx) < G->Run.Capacity() && G->Run.Nearest(Mountain::WorldPoint(GetActorLocation(),Side)) != INDEX_NONE)
		{
			GatherHeld -= .18f;
			ServerUse(17);
		}
	}
	else GatherHeld = 0;

	const int Level = G ? G->Run.Levels[0] : 0;
	const bool bDrill = Level >= 18;
	const float Delay = G ? G->Run.SwingDelay() : .72f;
	const float Cycle = FMath::Min(bDrill ? .24f : .39f, Delay);
	const float Contact = Cycle * (bDrill ? .23f : .29f);
	if (!G || bMenu) bSwingPending = false;
	if (G && bFire && !bMenu && !bSwingPending && Now - LastSwing >= Delay && CanDig(G->Run))
	{
		LastSwing = Now;
		SwingT = 0;
		bSwingPending = true;
		Kop::Sfx2D(this, bDrill ? TEXT("S_Machine") : TEXT("S_Swing"), bDrill ? .1f : .25f,
			bDrill ? (Level >= 48 ? 1.65f : 1.3f) : FMath::FRandRange(.95f, 1.1f));
	}
	// A tap commits the stroke. Recheck the face at impact in case the player turned.
	const bool bContactFrame = bSwingPending && SwingT >= Contact;
	if (bContactFrame)
	{
		bSwingPending = false;
		if (G && CanDig(G->Run))
		{
			const bool bGold = AimingAtVein(G->Run);
			Shake = bGold ? .25f : bDrill ? .065f : .12f;
			if (bGold) Kop::Sfx2D(this, TEXT("S_Clink"), .24f, 1.25f);
			const bool bCatch = G->Run.Crew.Owned[FShiftCrew::Rake] && PC && PC->IsInputKeyDown(EKeys::E);
			ServerUse(bCatch ? -2 : -1);
		}
	}

	// Accelerate into the face, show the full extension for one frame even
	// at low frame rates, then ease the wrist back without moving the aim.
	const float Sp = GetVelocity().Size2D();
	const bool bWalking = GetCharacterMovement()->IsMovingOnGround() && Sp>80;
	// Lengthen the stride at high speed instead of firing a footstep every few frames.
	if (bWalking)
	{
		StepDist += FMath::Min(Sp,740.f)*Dt;
		if (StepDist>=165.f)
		{
			StepDist = FMath::Fmod(StepDist,165.f);
			Kop::Sfx2D(this,TEXT("S_Step"),.16f,FMath::FRandRange(.8f,1.2f));
		}
	}
	const float Bob = StepDist*(2.f*PI/165.f);
	const float Time = bContactFrame ? Contact : SwingT;
	const float Attack = FMath::Min(1.f, Time / Contact);
	const float Return = FMath::Clamp((Time - Contact) / (Cycle - Contact), 0.f, 1.f);
	const float Pull = FMath::Sin(PI * Attack);
	const float Strike = Attack * Attack * (1 - Return * Return * (3 - 2 * Return));
	const float Recoil = Shake * FMath::Sin(PI * FMath::Min(1.f, Return * 3.f));
	const float Motor = bDrill ? FMath::Sin(Time * 105.f) * Strike : 0.f;
	const float Walk = bWalking ? FMath::Min(1.f, Sp / 400) : 0.f;
	const float Lift = Level == 0 ? 8.f : bDrill ? 6.f : 13.f;
	Hand->SetRelativeLocation(FVector(46 + 18*Strike - 6*Pull - 19*Recoil, 25 - 11*Strike + 4*Pull, -25 + Lift*Strike + 7*Pull + .4f*Motor)
		+ FVector(0, FMath::Sin(Bob) * .9f, FMath::Abs(FMath::Cos(Bob * .5f)) * 1.4f) * Walk * (1 - Strike));
	Hand->SetRelativeRotation(FRotator((bDrill ? -18.f : Level == 0 ? -24.f : -8.f)*Strike + (bDrill ? 4 : 19)*Pull + 28*Recoil,
		-12*Strike + 6*Pull, 5*Strike - 9*Pull + 2*Motor));
	Cam->SetRelativeLocation(FVector(-3*Shake, 0, 60 + FMath::Sin(Bob) * .9f * Walk - Shake));
	Shake = FMath::Max(0.f, Shake - Dt * 1.65f);
}

void AKopChar::Tick(float Dt)
{
	Super::Tick(Dt);
	const AKopState* State = AKopState::Get(this);
	const AMountainSide* G = State ? State->LaneFor(Side) : nullptr;
	UCharacterMovementComponent* M = GetCharacterMovement();
	if (G)
	{
		const int Boots = G->Run.Crew.Owned[FShiftCrew::Boots];
		const bool bLoaded = Boots && ColorIx>=0 && G->Run.Bag(ColorIx)>0;
		// Stack footwear with walking talents additively. Keep the braking
		// time short enough to stop inside the counter radius on a full build.
		const float Speed = G->Run.WalkSpeed() + (bLoaded ? .15f*Boots*Mountain::Speed(G->Run.Levels[3]) : 0.f);
		const float Handling = FMath::Max(1.f,Speed/650.f);
		M->MaxAcceleration = 3200.f*Handling;
		M->BrakingDecelerationWalking = 2600.f*Handling;
		M->MaxWalkSpeed = State->Locked() ? 0.f : Speed;
		if (State->Locked())
		{
			bSwingPending = false;
			GatherHeld = 0;
			M->StopMovementImmediately();
		}
	}
	SwingT += Dt;
	if (HasAuthority() && GetActorLocation().Z < -180) SetActorLocation(Mountain::WorldPoint(FVector(100,0,100),Side));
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
		// The multicast arrives at contact. Other players see the extended
		// arm immediately and recover before the next possible strike.
		const float t = FMath::Clamp(SwingT / (G ? FMath::Min(.28f, G->Run.SwingDelay()) : .28f), 0.f, 1.f);
		const float Sw = 1 - t*t*(3 - 2*t);
		LegR->SetRelativeRotation(FRotator(bAir ? 35 : Wk * 42, 0, 0));
		LegL->SetRelativeRotation(FRotator(bAir ? -30 : -Wk * 42, 0, 0));
		ArmL->SetRelativeRotation(FRotator(bAir ? 150 : 8 + Wk * 36, 0, bAir ? 25 : -8));
		ArmR->SetRelativeRotation(FRotator(bAir ? 150 : 38 - Wk * 18 + Sw * 57, -Sw * 14, 8));
		Body->SetRelativeLocation(FVector(0, 0, -82 + FMath::Abs(Wk) * 5));
		Body->SetRelativeRotation(FRotator(0, 0, Wk * 4));
	}
	if (IsLocallyControlled() && G && !State->Locked()) LocalTick(Dt);
}
