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

static const TCHAR* Shouts[] = {
	TEXT("Kopeme, kámo!"), TEXT("Kde je ta lopata?!"), TEXT("Já ten strop podepřel… asi."), TEXT("Ještě jeden kámen a jdu domů!"),
	TEXT("Zdař bůh!"), TEXT("Kdo mi sebral lžičku?"), TEXT("Tohle je určitě zlato! …Není."), TEXT("Neboj, dynamit mám pod kontrolou!"),
	TEXT("Franta nás okrádá!"), TEXT("Moje záda!"), TEXT("Slyšels to taky?"), TEXT("Drž to, já to pustím!") };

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
	GhostArrow = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GhostArrow"));
	for (UStaticMeshComponent* G : { GhostArrow })
	{
		G->SetupAttachment(GetCapsuleComponent());
		G->SetUsingAbsoluteLocation(true); G->SetUsingAbsoluteRotation(true); G->SetUsingAbsoluteScale(true);
		G->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		G->SetCastShadow(false);
		G->SetVisibility(false);
	}
}

void AKopChar::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKopChar, Bag);
	DOREPLIFETIME(AKopChar, Hp);
	DOREPLIFETIME(AKopChar, ColorIx);
	DOREPLIFETIME(AKopChar, Slow);
}

void Kop::PickModel(FKit& K, int32 L)
{
	if (L == 0) // tupa lzicka
	{
		K.Paint(Steel * 1.3f, 1).Cyl(FVector(0, 0, -12), 2, 1.6f, 34, 8).Ball(FVector(1, 0, 31), FVector(3, 8, 12), 14);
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
	GhostArrow->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone")));
	if (UMaterialInterface* M = Kop::Mat(TEXT("M_Ghost")))
	{
		GhostMid = UMaterialInstanceDynamic::Create(M, this);
		ArrowMid = UMaterialInstanceDynamic::Create(M, this);
		ArrowMid->SetScalarParameterValue(TEXT("Mix"), 1);
		GhostArrow->SetMaterial(0, ArrowMid);
	}
	if (ColorIx >= 0) BuildBody();
	OnRep_Bag();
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
	const AKopState* G = GS();
	const int32 L = G ? G->Lvl(ELvl::Pick) : 0;
	const int32 Want = L + Held * 10;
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
	if (Held == 0) { K.At(FVector::ZeroVector, FRotator(-22, 0, -10)); Kop::PickModel(K, L); }
	else if (Held == 7) { for (int32 i = 0; i < 3; ++i) K.Paint(Kop::Red).Cyl(FVector(i == 1 ? 3 : 0, (i - 1) * 5, 0), 3, 3, 18, 8); K.Paint(Kop::Dark).Box(FVector(1, 0, 9), FVector(10, 17, 3), 1); }
	else
	{
		FKit T; // zmensenina stavene veci v ruce
		AMachine::Full(T, EKind(Held - 1), 200);
		const float Sc = Held - 1 == int32(EKind::Support) ? .11f : (Held - 1 == int32(EKind::Lamp) ? .38f : .15f);
		for (int32 i = 0; i < T.V.Num(); ++i) T.V[i] = FRotator(0, 25, 0).RotateVector(T.V[i]) * Sc + FVector(0, 0, 4);
		K = T;
	}
	K.X = FTransform::Identity;
	K.Paint(FLinearColor(.50f, .30f, .10f)).Ball(FVector(0, 0, -5), FVector(6.5f, 6, 6.5f), 14);
	K.Paint(FLinearColor(.55f, .50f, .42f)).Cyl(FVector(-6, 1, -9), 5.5f, 8, 34, 12, true, FVector(-1, .35f, -.55f));
	UProceduralMeshComponent* P = Kop::Make(this, Hand, K);
	P->SetOnlyOwnerSee(true);
	P->SetRelativeScale3D(FVector(Held == 0 && L == 0 ? .5f : .66f));
	P->SetCastShadow(false);
	P->SetLightingChannels(false, true, false); // celovka by drzadlo tesne pred sebou prepalila
	PickVis.Add(P);
}

void AKopChar::OnRep_Bag()
{
	if (!HasActorBegunPlay() || GetNetMode() == NM_DedicatedServer) return;
	for (UProceduralMeshComponent* P : BagVis) if (P) P->DestroyComponent();
	BagVis.Reset();
	for (int32 i = 0; i < Bag.Num(); ++i)
	{
		FKit K;
		K.At(FVector::ZeroVector, FRotator(0, i * 53, 0));
		AItem::Model(K, Bag[i], .8f);
		BagVis.Add(Kop::Make(this, Body, K, FVector(-50, i & 1 ? 11 : -11, 68 + (i / 2) * 19)));
		BagVis.Last()->SetOwnerNoSee(true);
	}
}

bool AKopChar::AddBag(uint8 Code)
{
	const AKopState* G = GS();
	if (!G || Bag.Num() >= Kop::BagCap(G->Lvl(ELvl::Bag))) return false;
	Bag.Add(Code);
	OnRep_Bag();
	return true;
}

AActor* AKopChar::Look(float Dist) const
{
	const FVector O = Cam->GetComponentLocation(), D = GetBaseAimRotation().Vector();
	FHitResult H;
	FCollisionQueryParams Q(NAME_None, false, this);
	for (TActorIterator<AItem> It(GetWorld()); It; ++It) Q.AddIgnoredActor(*It);
	if (GetWorld()->SweepSingleByChannel(H, O, O + D * Dist, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(10), Q)) return H.GetActor();
	return nullptr;
}

FSpot FindSpot(const AKopChar* C, EKind Kind, FVector O, FVector Dir, uint8 Rot)
{
	FSpot S;
	UWorld* W = C->GetWorld();
	const AWorldGen* G = AWorldGen::Get(C);
	if (!G) return S;
	FHitResult H;
	FCollisionQueryParams Q(NAME_None, false, C);
	for (TActorIterator<AItem> It(W); It; ++It) Q.AddIgnoredActor(*It);
	const bool bHit = W->LineTraceSingleByChannel(H, O, O + Dir * 520, ECC_Visibility, Q);
	if (Kind == EKind::Tnt) { S.bOk = true; return S; }
	if (Kind == EKind::Drill)
	{
		float Di;
		const int32 N = G->NodeAt(O, Dir, 900, Di);
		if (N < 0 || !G->Nodes[N].bVein) { S.Why = TEXT("Vrták patří na bohatou žílu (velké svítící hroty). Najde ji čmuchadlo – klávesa Q."); return S; }
		FRotator R = Dir.Rotation();
		R.Pitch = FMath::Clamp(R.Pitch, -40, 40); R.Roll = 0;
		S.bShow = true; S.Node = N; S.Rot = R; S.Loc = G->Nodes[N].Pos - R.Vector() * 92;
		if (Di > 420) { S.Why = TEXT("Pojď k žíle blíž."); return S; }
		if (bHit && H.Distance < Di - 45) { S.Why = TEXT("Něco je v cestě. Prokopej se až k žíle."); return S; }
		for (TActorIterator<AMachine> It(W); It; ++It) if (It->Kind == EKind::Drill && It->Node == N) { S.Why = TEXT("Tady už jeden vrták dře."); return S; }
		S.bOk = true;
		return S;
	}
	if (!bHit) { S.Why = TEXT("Moc daleko."); return S; }
	if (Kind == EKind::Lamp || Kind == EKind::Support)
	{
		S.bShow = true; S.Loc = H.ImpactPoint; S.Rot = FRotator(0, Dir.Rotation().Yaw, 0);
		if (H.ImpactNormal.Z < .5f || !Cast<AWorldGen>(H.GetActor())) { S.Why = TEXT("Musí to stát na zemi."); return S; }
		if (Kind == EKind::Support)
		{
			if (S.Loc.Z > -420) { S.Why = TEXT("Podpěry patří dolů do dolu."); return S; }
			FHitResult Up;
			const bool bUp = W->LineTraceSingleByChannel(Up, S.Loc + FVector(0, 0, 20), S.Loc + FVector(0, 0, 700), ECC_WorldStatic, Q);
			if (!bUp || Up.Distance < 110 || Up.Distance > 560) { S.Why = TEXT("Strop je tu moc vysoko nebo moc nízko."); return S; }
			S.Height = Up.Distance + 26;
		}
		S.bOk = true;
		return S;
	}
	// stroje na dvorku drzi mrizku
	const FIntPoint Cl = Kop::CellAt(H.ImpactPoint + H.ImpactNormal * 20);
	S.Loc = Kop::CellPos(Cl); S.Rot = FRotator(0, (Rot & 3) * 90, 0);
	S.bShow = FMath::Abs(H.ImpactPoint.Z) < 250;
	if (H.ImpactPoint.Z < -200 || !Kop::YardCell(Cl)) { S.Why = TEXT("Továrna patří nahoru na dvorek."); return S; }
	for (TActorIterator<AMachine> It(W); It; ++It) if (It->OnGrid() && It->CellXY() == Cl) { S.Why = TEXT("Tady už něco stojí."); return S; }
	for (TActorIterator<AKopChar> It(W); It; ++It) if (Kop::CellAt(It->GetActorLocation()) == Cl && It->GetActorLocation().Z < 200) { S.Why = TEXT("Někdo tu stojí a překáží."); return S; }
	S.bOk = true;
	return S;
}

void AKopChar::Fire(bool bDown)
{
	bFire = bDown;
	if (!bDown || Held == 0) return;
	const EKind K = EKind(Held - 1);
	AKopState* G = GS();
	if (!G || !G->Items.IsValidIndex(Held - 1) || G->Items[Held - 1] <= 0) { Kop::Sfx2D(this, TEXT("S_Nope"), .5f); if (AKopHUD* H = AKopHUD::Get(this)) H->Toast(TEXT("Došlo! Kup další u strejdy Franty."), 2); return; }
	const FVector O = Cam->GetComponentLocation(), D = GetControlRotation().Vector();
	const FSpot S = FindSpot(this, K, O, D, PlaceDir);
	if (!S.bOk) { Kop::Sfx2D(this, TEXT("S_Nope"), .5f); if (AKopHUD* H = AKopHUD::Get(this)) H->Toast(S.Why, 2); return; }
	SwingT = 0;
	ServerPlace(K, O, D, PlaceDir);
}

void AKopChar::Select(int32 Dlt)
{
	Held = (Held + Dlt + NumItems + 1) % (NumItems + 1);
	SwingT = 9;
	Kop::Sfx2D(this, TEXT("S_Pop"), .2f, 1.6f);
}

void AKopChar::Scan()
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - ScanT < 7) return;
	ScanT = Now;
	Kop::Sfx2D(this, TEXT("S_Scan"), .6f);
}

void AKopChar::Interact()
{
	AActor* A = Look();
	if (AMachine* M = Cast<AMachine>(A)) if (M->Kind == EKind::Shop) { if (AKopPC* PC = Cast<AKopPC>(GetController())) PC->OpenMenu(1); return; }
	ServerInteract(A);
}

void AKopChar::ServerInteract_Implementation(AActor* A)
{
	AKopState* G = GS();
	AKopGameMode* GM = AKopGameMode::Get(this);
	if (!GM || !G) return;
	// co drzim, pustim
	for (TActorIterator<ACart> It(GetWorld()); It; ++It) if (It->Holder == this && (Bag.Num() == 0 || A != *It)) { It->Holder = nullptr; Slow = 1; return; }
	for (TActorIterator<ABigOre> It(GetWorld()); It; ++It) if (It->Holders.Contains(this)) { It->Toggle(this); return; }
	if (A && FVector::Dist(A->GetActorLocation(), GetActorLocation()) > 520) A = nullptr;
	if (ABigOre* B = Cast<ABigOre>(A)) { B->Toggle(this); G->MultiSfx(TEXT("S_Creak"), B->GetActorLocation(), .4f, 1.3f); return; }
	if (ACart* C = Cast<ACart>(A))
	{
		if (Bag.Num() && C->Load.Num() < ACart::Cap)
		{
			while (Bag.Num() && C->Load.Num() < ACart::Cap) C->Load.Add(Bag.Pop());
			OnRep_Bag(); C->OnRep_Load();
			G->MultiSfx(TEXT("S_Pop"), C->GetActorLocation(), .8f, .9f);
		}
		else if (!C->Holder) { C->Holder = this; }
		return;
	}
	if (AMachine* M = Cast<AMachine>(A))
	{
		if (M->Kind == EKind::LiftCall) { if (ALift* L = ALift::Get(this)) L->Go(Kop::FloorOf(M->GetActorLocation().Z + 50)); return; }
		if (M->Kind == EKind::Hopper || M->Kind == EKind::Seller)
		{
			if (!Bag.Num()) return;
			int32 Sum = 0, i = 0;
			for (uint8 C : Bag) { if (M->Kind == EKind::Hopper) GM->SendUp(C, 2 + .1f * i++); else Sum += Kop::Value(C); }
			if (Sum) GM->Earn(Sum, M->GetActorLocation() + FVector(0, 0, 170));
			else G->MultiSfx(TEXT("S_Pop"), M->GetActorLocation(), .8f, .8f);
			Bag.Reset();
			OnRep_Bag();
			return;
		}
		if (M->OnGrid() && M->Kind != EKind::Outlet)
		{
			if (!Bag.Num()) return;
			if (!M->Accepts(nullptr)) { if (AKopPC* PC = Cast<AKopPC>(GetController())) PC->ClientToast(TEXT("Plno, chvilku počkej."), 0); return; }
			M->Take(AItem::Spawn(GetWorld(), Bag.Pop(), M->GetActorLocation() + FVector(0, 0, 120), FVector::ZeroVector));
			OnRep_Bag();
			G->MultiSfx(TEXT("S_Pop"), M->GetActorLocation(), .6f, 1.1f);
			return;
		}
	}
	if (ALift* L = ALift::Get(this)) if (L->Has(this)) L->Go(L->Target + 1);
}

void AKopChar::ServerLift_Implementation(int32 Dlt) { if (ALift* L = ALift::Get(this)) if (L->Has(this)) L->Go(L->Target + (Dlt > 0 ? 1 : -1)); }

void AKopChar::ServerThrow_Implementation(FVector_NetQuantizeNormal Dir)
{
	if (!Bag.Num()) return;
	const uint8 C = Bag.Pop();
	OnRep_Bag();
	AItem::Spawn(GetWorld(), C, Cam->GetComponentLocation() + FVector(Dir) * 70 - FVector(0, 0, 12), FVector(Dir) * 640 + GetVelocity() * .6f + FVector(0, 0, 110));
	GS()->MultiSfx(TEXT("S_Swing"), GetActorLocation(), .6f, .9f);
}

void AKopChar::ServerRemove_Implementation(AMachine* M)
{
	if (!M || int32(M->Kind) >= NumItems || FVector::Dist(M->GetActorLocation(), GetActorLocation()) > 600) return;
	AKopState* G = GS();
	G->Items[int32(M->Kind)]++;
	G->MultiDebris(M->GetActorLocation() + FVector(0, 0, 50), Kop::Wood, 7, 8);
	G->MultiSfx(TEXT("S_Pop"), M->GetActorLocation(), .8f, .7f);
	M->Destroy();
}

void AKopChar::ServerPlace_Implementation(EKind Kind, FVector_NetQuantize O, FVector_NetQuantizeNormal Dir, uint8 Rot)
{
	if (FVector::Dist(O, Cam->GetComponentLocation()) > 220) return;
	if (AKopGameMode* GM = AKopGameMode::Get(this)) GM->Place(this, Kind, O, Dir, Rot);
}

void AKopChar::ServerShout_Implementation() { MultiShout(uint8(FMath::RandHelper(UE_ARRAY_COUNT(Shouts)))); }

void AKopChar::MultiShout_Implementation(uint8 Line)
{
	Bubble = Shouts[Line % UE_ARRAY_COUNT(Shouts)];
	BubbleT = GetWorld()->GetTimeSeconds();
	Kop::Sfx(this, *FString::Printf(TEXT("S_Yell%d"), Line % 4), GetActorLocation(), 1, ColorIx & 1 ? 1.25f : .9f);
}

void AKopChar::MultiSwing_Implementation() { if (!IsLocallyControlled()) SwingT = 0; }

void AKopChar::Knock(FVector V) { LaunchCharacter(V, true, true); }

void AKopChar::ServerSwing_Implementation(FVector_NetQuantize InO, FVector_NetQuantizeNormal InD)
{
	const float Now = GetWorld()->GetTimeSeconds();
	const FVector O = InO, D = FVector(InD).GetSafeNormal();
	if (Now - SrvSwing < .2f || FVector::Dist(O, Cam->GetComponentLocation()) > 220) return;
	SrvSwing = Now;
	MultiSwing();
	AKopState* G = GS();
	AWorldGen* W = AWorldGen::Get(this);
	AKopPC* PC = Cast<AKopPC>(GetController());
	if (!G || !W || !W->bReady) return;
	const int32 L = G->Lvl(ELvl::Pick);
	auto Nope = [&](const TCHAR* Msg) { if (PC && Now - NopeT > 3) { NopeT = Now; PC->ClientToast(Msg, 2); } };

	FHitResult H;
	FCollisionQueryParams Q(NAME_None, false, this);
	for (TActorIterator<AItem> It(GetWorld()); It; ++It) Q.AddIgnoredActor(*It);
	for (TActorIterator<AKopChar> It(GetWorld()); It; ++It) Q.AddIgnoredActor(*It);
	const bool bHit = GetWorld()->LineTraceSingleByChannel(H, O, O + D * 290, ECC_Visibility, Q);
	const float Wall = bHit ? H.Distance : 290;

	for (TActorIterator<AKopChar> It(GetWorld()); It; ++It) // kamos dostane do helmy
	{
		if (*It == this) continue;
		const FVector M = It->GetActorLocation() - O;
		const float t = FVector::DotProduct(M, D);
		if (t > 0 && t < FMath::Min(Wall, 250.f) + 30 && (M - D * t).Size() < 78)
		{
			It->Knock(FVector(D.X, D.Y, 0).GetSafeNormal() * 720 + FVector(0, 0, 520));
			G->MultiSfx(TEXT("S_Bonk"), It->GetActorLocation(), 1, 0);
			G->MultiPop(It->GetActorLocation() + FVector(0, 0, 90), TEXT("BONK!"), Kop::Yellow);
			return;
		}
	}
	float Nd;
	const int32 N = W->NodeAt(O, D, 300, Nd);
	const bool bNode = N >= 0 && Nd < Wall + 40 && (!bHit || Cast<AWorldGen>(H.GetActor()) || Nd < Wall);
	if (bNode)
	{
		const FNode& Nn = W->Nodes[N];
		const FVector P = O + D * Nd;
		if (Nn.Ore == EOre::Iron && L < 1) { G->MultiSfx(TEXT("S_Clink"), P, .7f, 0); Nope(TEXT("Železo lžičkou? Kup si krumpáč!")); return; }
		static const int32 NHp[3] = { 3, 4, 6 };
		const int32 Need = NHp[int32(Nn.Ore)] * (Nn.bBig ? 3 : (Nn.bVein ? 2 : 1));
		int32& Got = NodeHits.FindOrAdd(N);
		Got += 1 + L;
		G->MultiDebris(P, Kop::OreColor(Nn.Ore), 5, 5);
		G->MultiSfx(TEXT("S_Clink"), P, .5f, .8f + .4f * Got / Need);
		if (Got < Need) return;
		Got = 0;
		G->MultiSfx(TEXT("S_Ore"), P, .8f, 0);
		if (Nn.bVein) { AItem::Spawn(GetWorld(), Kop::Code(Nn.Ore, 0), P - D * 25, -D * 160 + FVector(0, 0, 200)); return; }
		W->KillNode(N);
		G->MultiDebris(P, Kop::OreColor(Nn.Ore), 10, 8);
		if (Nn.bBig)
		{
			ABigOre* B = GetWorld()->SpawnActorDeferred<ABigOre>(ABigOre::StaticClass(), FTransform(Nn.Pos), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			B->Ore = Nn.Ore;
			B->FinishSpawning(FTransform(Nn.Pos));
			W->ServerDig(Nn.Pos, 95);
			G->MultiToast(TEXT("VELKÝ KUS! Chyťte ho oba (E) a odneste k násypce."), 1);
		}
		else for (int32 i = 0; i < 2; ++i) AItem::Spawn(GetWorld(), Kop::Code(Nn.Ore, 0), P - D * 25 + FVector(0, i * 18 - 9, 0), -D * FMath::FRandRange(120.f, 220.f) + FVector(FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-60.f, 60.f), 210));
		return;
	}
	if (!bHit) return;
	if (AMachine* M = Cast<AMachine>(H.GetActor()))
	{
		if (M->Kind == EKind::Drill && M->Rubble)
		{
			M->Rubble = uint8(FMath::Max(0, M->Rubble - 1 - L));
			M->OnRep_Rubble();
			G->MultiDebris(H.ImpactPoint, FLinearColor(.16f, .2f, .27f), 9, 10);
			G->MultiSfx(TEXT("S_Dig0"), H.ImpactPoint, .9f, 0);
			if (!M->Rubble) { G->MultiToast(TEXT("Vrták je zase venku. Jedeme dál!"), 1); G->MultiSfx(TEXT("S_Buy"), H.ImpactPoint, .7f, 1); }
		}
		else G->MultiSfx(TEXT("S_Clink"), H.ImpactPoint, .5f, .8f);
		return;
	}
	if (ACart* C = Cast<ACart>(H.GetActor())) { if (!C->Holder) C->Vel += FVector(D.X, D.Y, 0) * 620; G->MultiSfx(TEXT("S_Bonk"), H.ImpactPoint, .8f, .7f); return; }
	if (!Cast<AWorldGen>(H.GetActor())) return;
	static const float Rad[3] = { 66, 84, 104 };
	const FVector P = H.ImpactPoint + D * Rad[L] * .3f;
	if (!W->CanDig(P))
	{
		G->MultiSfx(TEXT("S_Dig2"), H.ImpactPoint, .4f, 1.3f);
		Nope(H.ImpactPoint.Z > -100 ? TEXT("Dvorek si nerozkopeme! Jeď výtahem dolů.") : TEXT("Tohle drží pohromadě šachtu a dvorek. Kopej jinam."));
		return;
	}
	const bool bHard = H.ImpactPoint.Z < -1425;
	if (bHard && L < 1) { G->MultiSfx(TEXT("S_Clink"), H.ImpactPoint, .7f, 0); Nope(TEXT("Tvrdá skála! Na tu potřebuješ krumpáč.")); return; }
	W->ServerDig(P, bHard ? Rad[L] - 14 : Rad[L]);
	G->MultiDebris(H.ImpactPoint, AWorldGen::RockColor(P, 0) * 1.3f, 7, 7);
	G->MultiSfx(*FString::Printf(TEXT("S_Dig%d"), FMath::RandHelper(3)), H.ImpactPoint, .8f, 0);
}

void AKopChar::Hurt(float Dmg, const FString& Why)
{
	if (!HasAuthority() || Dmg <= 0) return;
	Hp -= Dmg;
	if (Hp > 0) return;
	Hp = 100;
	const int32 Lost = (Bag.Num() + 1) / 2;
	const FVector P = GetActorLocation();
	for (int32 i = 0; i < Lost; ++i) AItem::Spawn(GetWorld(), Bag.Pop(), P + FVector(0, 0, 30), FMath::VRand() * 200 + FVector(0, 0, 200));
	OnRep_Bag();
	Slow = 1;
	GetCharacterMovement()->StopMovementImmediately();
	TeleportTo(FVector(-300, ColorIx & 1 ? 120 : 0, 110), FRotator::ZeroRotator, false, true);
	const FString Nm = GetPlayerState() ? GetPlayerState()->GetPlayerName() : TEXT("Kopáč");
	GS()->MultiToast(FString::Printf(TEXT("%s: %s"), *Nm, *Why), 2);
}

void AKopChar::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	const float V = -GetCharacterMovement()->Velocity.Z;
	if (V > 500) Kop::Sfx(this, TEXT("S_Step"), GetActorLocation(), 1, .7f);
	if (HasAuthority() && V > 1050) Hurt((V - 1000) / 8, TEXT("zapomněl, že šachta má dno."));
}

void AKopChar::LocalTick(float Dt)
{
	const AWorldGen* W = AWorldGen::Get(this);
	AKopPC* PC = Cast<AKopPC>(GetController());
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bMenu = PC && PC->Menu.IsValid();
	if (bFire && Held == 0 && !bMenu && Now - LastSwing > .36f)
	{
		LastSwing = Now;
		SwingT = 0;
		Kop::Sfx2D(this, TEXT("S_Swing"), .25f, FMath::FRandRange(.9f, 1.1f));
		ServerSwing(Cam->GetComponentLocation(), GetControlRotation().Vector());
	}
	// duch stavby
	Spot = FSpot();
	if (Held > 0 && Held != 7) Spot = FindSpot(this, EKind(Held - 1), Cam->GetComponentLocation(), GetControlRotation().Vector(), PlaceDir);
	if (Spot.bShow && GhostKind != Held)
	{
		// nahled = skutecny model veci, kterou drzim
		GhostKind = Held;
		if (GhostVis) GhostVis->DestroyComponent();
		FKit K;
		AMachine::Full(K, EKind(Held - 1), 200);
		GhostVis = Kop::Make(this, GetCapsuleComponent(), K);
		GhostVis->SetAbsolute(true, true, true);
		GhostVis->SetCastShadow(false);
		GhostVis->SetMaterial(0, GhostMid);
	}
	if (GhostVis) GhostVis->SetVisibility(Spot.bShow);
	GhostArrow->SetVisibility(Spot.bShow && Held <= 3);
	if (Spot.bShow)
	{
		GhostVis->SetWorldLocationAndRotation(Spot.Loc, Spot.Rot);
		GhostVis->SetWorldScale3D(FVector(1, 1, Held == 5 ? Spot.Height / 200 : 1)); // podpera sahne az ke stropu
		GhostArrow->SetWorldLocationAndRotation(Spot.Loc + Spot.Rot.Vector() * 85 + FVector(0, 0, 60), FRotator(-90, Spot.Rot.Yaw, 0));
		GhostArrow->SetWorldScale3D(FVector(.35f, .35f, .45f));
		for (UMaterialInstanceDynamic* M : { GhostMid, ArrowMid }) if (M) M->SetVectorParameterValue(TEXT("Color"), Spot.bOk ? FLinearColor(.1f, 1.f, .35f) : FLinearColor(1.f, .12f, .05f));
	}
	// napoveda, co udela E
	Hint.Reset();
	const ALift* Lf = ALift::Get(this);
	const bool bOnLift = Lf && Lf->Has(this);
	if (bOnLift && !Lf->Moving()) Hint = Lf->Target == 0 ? TEXT("E  dolů") : (Lf->Target == 1 && GS() && GS()->bFloor2 ? TEXT("E  dolů      Q  nahoru") : TEXT("Q  nahoru"));
	AActor* A = Look();
	if (const AMachine* M = Cast<AMachine>(A))
	{
		switch (M->Kind)
		{
		case EKind::Shop: Hint = TEXT("E  nakupovat"); break;
		case EKind::LiftCall: Hint = TEXT("E  přivolat výtah"); break;
		case EKind::Hopper: Hint = Bag.Num() ? TEXT("E  poslat rudu nahoru") : TEXT("Násypka: sem s rudou z krosny i z vozíku"); break;
		case EKind::Seller: Hint = Bag.Num() ? TEXT("E  prodat všechno") : TEXT("Výkupna: hoď sem rudu, nebo ji přivez pásem"); break;
		case EKind::Outlet: Hint = TEXT("Tudy padá ruda z dolu. Postav před něj pás."); break;
		case EKind::Drill: Hint = M->Rubble ? TEXT("Odkopej závał krumpáčem!") : TEXT("X  sbalit vrták"); break;
		case EKind::Belt: case EKind::Crusher: case EKind::Furnace: Hint = M->Label() + (Bag.Num() ? TEXT("      E  vložit kousek") : TEXT("")) + TEXT("      X  sbalit"); break;
		default: Hint = M->Label() + TEXT("      X  sbalit"); break;
		}
	}
	else if (const ACart* C = Cast<ACart>(A)) Hint = C->Holder == this ? TEXT("E  pustit vozík") : (Bag.Num() ? TEXT("E  naložit rudu do vozíku") : TEXT("E  chytit vozík"));
	else if (Cast<ABigOre>(A)) Hint = TEXT("E  chytit / pustit velký kus (ve dvou je to rychlejší)");

	// ruka: pohupovani a svih
	const float Sp = GetVelocity().Size2D();
	const float Bob = Now * 9.5f;
	const float t = FMath::Clamp(SwingT / .32f, 0.f, 1.f), Sw = FMath::Sin(t * PI) * (t < 1);
	Hand->SetRelativeLocation(FVector(46 + Sw * 12, 25 - Sw * 14, -25 + Sw * 5) + FVector(0, FMath::Sin(Bob * .5f) * 1.6f, FMath::Abs(FMath::Cos(Bob * .5f)) * 1.8f) * FMath::Min(1.f, Sp / 400));
	Hand->SetRelativeRotation(FRotator(-72 * Sw, -14 * Sw, 0));
	Shake = FMath::Max(0.f, Shake - Dt * .9f);
	Cam->SetRelativeLocation(FVector(0, 0, 60 + FMath::Sin(Bob) * 1.6f * FMath::Min(1.f, Sp / 400)) + FMath::VRand() * Shake * 5);
	if (GetCharacterMovement()->IsMovingOnGround() && Sp > 80)
	{
		StepDist += Sp * Dt;
		if (StepDist > 165) { StepDist = 0; Kop::Sfx2D(this, TEXT("S_Step"), .16f, FMath::FRandRange(.8f, 1.2f)); }
	}
	(void)W;
}

void AKopChar::Tick(float Dt)
{
	Super::Tick(Dt);
	const AKopState* G = GS();
	const AWorldGen* W = AWorldGen::Get(this);
	UCharacterMovementComponent* M = GetCharacterMovement();
	const bool bReady = W && W->bReady;
	if (M->IsComponentTickEnabled() != bReady) M->SetComponentTickEnabled(bReady); // dokud nemam teren, nepadam
	if (G) M->MaxWalkSpeed = 480 * (1 + .14f * G->Lvl(ELvl::Boots)) * Slow;
	SwingT += Dt;
	if (HasAuthority())
	{
		Hp = FMath::Min(100.f, Hp + Dt * 4);
		if (GetActorLocation().Z < -2560) Hurt(999, TEXT("se prokopal až na druhou stranu."));
		// kousky u nohou se sbiraji samy
		for (TActorIterator<AItem> It(GetWorld()); It; ++It)
			if (!It->Ride.bOn && It->Loose > 1.f && FVector::Dist(It->GetActorLocation(), GetActorLocation() - FVector(0, 0, 45)) < 105 && AddBag(It->Code))
			{
				AKopState::Get(this)->MultiSfx(TEXT("S_Pop"), GetActorLocation(), .5f, 1.1f + .05f * Bag.Num());
				It->Destroy();
			}
	}
	if (GetNetMode() == NM_DedicatedServer) return;
	if (!bBuilt && ColorIx >= 0) BuildBody();
	BuildPick();
	const FRotator Aim = GetBaseAimRotation();
	Head->SetWorldRotation(FRotator(FRotator::NormalizeAxis(Aim.Pitch), GetActorRotation().Yaw, 0));
	const float Dark = FMath::Clamp((-float(GetActorLocation().Z) - 100) / 300, 0.f, 1.f);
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
	if (IsLocallyControlled() && bBuilt)
	{
		// na dvorku vrham stin, pod zemi by mi prekazel v celovce
		TInlineComponentArray<UProceduralMeshComponent*> Ms(this);
		for (UProceduralMeshComponent* P : Ms) if (P->bOwnerNoSee) P->SetCastHiddenShadow(Dark < .5f);
	}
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
