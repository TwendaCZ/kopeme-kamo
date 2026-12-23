#include "Kop.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "ProceduralMeshComponent.h"

void AKopState::BeginPlay()
{
	Super::BeginPlay();
	using namespace Kop;
	Cave = NewObject<USceneComponent>(this);
	Cave->RegisterComponent();
	auto Block = [this](FVector P, FVector Size)
	{
		UBoxComponent* B = NewObject<UBoxComponent>(this);
		B->SetupAttachment(Cave);
		B->SetRelativeLocation(P);
		B->InitBoxExtent(Size*.5);
		B->SetCollisionProfileName(TEXT("BlockAll"));
		B->RegisterComponent();
		return B;
	};
	auto Light = [this](FVector P, FLinearColor C, float Power)
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(Cave);
		L->SetRelativeLocation(P);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(Power);
		L->SetAttenuationRadius(740);
		L->SetLightColor(C);
		L->SetCastShadows(false);
		L->RegisterComponent();
	};

	FKit K;
	const FLinearColor Slate(.115f,.135f,.16f), Clay(.34f,.15f,.065f), Ice(.34f,.76f,1);
	auto Solid = [&](FVector P, FVector Size, FLinearColor C)
	{
		Block(P,Size);
		K.Paint(C).Box(P,Size,0);
	};
	Solid({2000,0,-25},{5100,700,50},WoodDark);
	Solid({1800,0,350},{4700,700,60},Slate);
	Solid({-510,0,160},{60,700,350},Slate);
	Block({4530,0,180},{50,700,400});
	FRandomStream Rand(9387);
	for (int Side : {-1,1})
	{
		Solid(FVector(2000,Side*315,160),{5100,60,350},Slate);
		for (int x=-470; x<4140; x+=92)
		{
			for (int z=0; z<360; z+=80)
				K.Paint((z == 160 ? Clay : Slate)*Rand.FRandRange(.6f,1.4f))
					.Rock(FVector(x,Side*305,z+Rand.RandRange(-20,20)),{105,65,84},Rand.RandRange(1,9999));
			K.Paint(Slate).Rock(FVector(x,Side*195,347),{120,160,82},x);
			K.Paint(WoodDark).Rock(FVector(x,Side*240,0),{60,50,24},x);
		}
		for (int x=-200; x<4140; x+=540)
		{
			K.Paint(Wood).Box(FVector(x,Side*236,145),{25,25,290},4);
			K.Paint(Steel,.7f).Box(FVector(x,Side*236,65),{27,27,22});
			K.Paint(Warm,0,4).Cyl(FVector(x,Side*214,210),7,7,23);
			K.Paint(Dark).Box(FVector(x,Side*219,235),{26,32,5});
			if (Side == 1) K.Paint(Wood).Box(FVector(x,0,282),{28,500,24});
		}
		K.Paint(Steel,.7f).Box(FVector(1850,Side*80,1),{4600,6,3},1);
	}
	for (int x=-200; x<4140; x+=540)
		Light(FVector(x,65,214),x%1080 == 340 ? Ice : Warm,36);
	for (int x=-230; x<4130; x+=85)
		K.Paint(Wood).Box(FVector(x,0,0),{19,196,3},1);

	// Brass weigh station, turquoise illuminated rim and matching return markers.
	Solid({-320,0,52},{106,205,104},Teal);
	K.Paint(Dark).Box({-320,0,108},{115,220,10});
	K.Paint(Ice,0,3).Box({-320,0,115},{118,224,4});
	K.Paint(Steel,.7f).Cyl({-320,0,117},32,47,19);
	for (int i=0; i<5; ++i) K.Paint(Yellow,.6f).Box(FVector(-262,i*30-60,61),{6,14,55});
	Light({-170,0,180},Ice,48);
	for (int x=75; x<4100; x+=280)
		for (int side : {-1,1})
			K.At(FVector(x,side*12,4),FRotator(0,side*34,0)).Paint(Ice,0,1.1f).Box(FVector::ZeroVector, {46,6,2},0);
	K.At();

	// Daylight and distant snowy peaks beyond the portal.
	K.Paint(Ice,0,2).Box({5700,0,500},{40,4200,2700});
	K.Paint(Cream,0,5).Ball({5460,260,490},{84,84,84});
	for (int i=-5; i<=5; ++i)
	{
		const float H = Rand.FRandRange(350,690);
		K.Paint(Slate,0,.7f).Cyl(FVector(5060,i*240,-300),330,65,H,7,false);
		K.Paint(Cream,0,1.5f).Cyl(FVector(5060,i*240,H-300),66,1,H*.23f,7,false);
	}
	Light({4330,0,245},Ice,110);
	Make(this,Cave,K);

	Face = Block({420,0,160},{80,590,340});
	FKit Back;
	Back.Paint(Clay*.58f).Box({24,0,0},{34,620,370});
	Make(this,Face,Back);
	for (int y=-280; y<=280; y+=40)
		for (int z=-160; z<=160; z+=40)
		{
			FKit Tile;
			Tile.Paint(Clay*Rand.FRandRange(.68f,1.34f)).Rock(FVector::ZeroVector, {31,38,38},Rand.RandRange(1,9999));
			Stones.Add(Make(this,Face,Tile,FVector(-24,y,z)));
		}
	Refresh();
}

void AKopState::Refresh()
{
	if (!Face) return;
	Face->SetRelativeLocation(FVector(Mountain::Face(Run.Dug)+40,0,160));
	Face->SetVisibility(!Run.Outside(),true);
	Face->SetCollisionEnabled(Run.Outside() ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	for (auto* S : Stones)
	{
		FVector P = S->GetRelativeLocation();
		P.X = -24;
		const double Stratum = (Mountain::Face(Run.Dug)-380.)/320.;
		const double Ripple = FMath::Sin(Stratum + P.Y*.04 + P.Z*.02);
		P.X += 5*Ripple;
		for (const FVector& Cut : Run.Cuts)
		{
			const double D = FVector2D(P.Y-Cut.Y,P.Z+160-Cut.Z).Size();
			P.X += FMath::Max(0., Cut.X - D*.48);
		}
		P.X = FMath::Min(P.X, 19.);
		S->SetRelativeLocation(P);
	}
	int i = 0;
	for (const FMountainClod& D : Run.Dirt)
	{
		if (D.Carrier >= 0) continue;
		if (i >= Pieces.Num())
		{
			FKit K;
			K.Paint(Kop::Wood,0,.55f).Rock(FVector::ZeroVector, {19,17,15},i+13);
			K.Paint(Kop::Yellow,0,2).Cyl({0,0,18},4,0,7,5);
			Pieces.Add(Kop::Make(this,Cave,K));
		}
		Pieces[i]->SetRelativeLocation(D.Pos);
		Pieces[i++]->SetVisibility(true);
	}
	while (i < Pieces.Num()) Pieces[i++]->SetVisibility(false);
}
