#include "Kop.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "ProceduralMeshComponent.h"

void AKopState::BeginPlay()
{
	Super::BeginPlay();
	// The game state owns both the cave meshes and their collision volumes.
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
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

	// Paired crystal outcrops mark each layer on the way back to the counter.
	for (const FMountainSeam& Seam : Mountain::Seams)
	{
		const double X = Mountain::Face(Seam.Threshold)-36;
		for (int Side : {-1,1})
		{
			for (int i=0; i<17; ++i)
			{
				const FVector Start(X+Rand.RandRange(-72,72),Side*265,Rand.RandRange(10,168));
				const FVector Axis = FVector(Rand.FRandRange(-.4f,.4f),-Side*.7f,1).GetSafeNormal();
				const float Len = Rand.FRandRange(42.f,91.f);
				const float Radius = Rand.FRandRange(6.f,18.f);
				K.Paint(Seam.Tint*Rand.FRandRange(.5f,1.f),.24f,.33f).Cyl(Start,Radius,Radius*.8f,Len,5,false,Axis);
				K.Paint(Seam.Tint,.14f,.72f).Cyl(Start+Axis*Len,Radius*.8f,.2f,Radius*1.6f,5,false,Axis);
			}
		}
	}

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
	BuildBots();
	Refresh();
}

void AKopState::BuildBots()
{
	if (GetNetMode() == NM_DedicatedServer) return;
	using namespace Kop;
	const FLinearColor Mint(.22f,1.f,.82f);
	const FVector Forward(1,0,0);
	// Shared tracked chassis. The drill operator looks back down the tunnel.
	auto Chassis = [&](FKit& K, FLinearColor Coat, int Look)
	{
		K.Paint(Dark).Box({0,0,21},{76,50,18},5);
		K.Paint(Coat,.3f).Box({0,0,32},{86,66,12},4);
		for (int S : {-1,1})
		{
			const FVector Axis(0,S,0);
			K.Paint(Dark).Box(FVector(0,27*S,14),{82,16,28},10);
			for (int X : {-26,0,26})
			{
				K.Paint(Steel,.7f).Cyl(FVector(X,34*S,14),10,10,2,10,false,Axis);
				K.Paint(Coat,.4f).Cyl(FVector(X,36*S,14),6,5,3,6,false,Axis);
			}
			for (int X=-30; X<=30; X+=10)
				K.Paint(Dark*2).Box(FVector(X,27*S,3),{6,17,5},1);
			K.Paint(Warm,0,.8f).Box(FVector(43,24*S,32),{3,10,5});
			K.Paint(Red,0,.6f).Box(FVector(-43,24*S,32),{3,10,5});
		}
		K.At(FVector(28*Look,0,38),FRotator(0,Look<0 ? 180 : 0,0));
		K.Paint(Steel,.7f).Cyl({0,0,0},10,9,21);
		K.Paint(Coat,.25f).Box({0,0,30},{30,49,32},7);
		K.Paint(Dark).Box({13,0,30},{9,43,23},4);
		for (int S : {-1,1})
		{
			K.Paint(Mint,0,1).Ball(FVector(18,9*S,31),{2,3,6},10);
			K.Paint(Steel,.6f).Cyl(FVector(0,23*S,31),8,7,5,10,false,FVector(0,S,0));
		}
		K.Paint(Yellow).Box({2,0,46},{40,55,6},2);
		K.Paint(Yellow).Ball({0,0,47},{16,23,11},12,false);
		K.Paint(Dark).Cyl({11,0,52},7,7,7,10,false,Forward);
		K.Paint(Warm,0,1).Cyl({18,0,52},5,5,2,10,false,Forward);
		K.At();
	};

	FKit Rig, Bit;
	Chassis(Rig,Yellow,-1);
	Rig.Paint(Yellow,.3f).Box({15,0,55},{48,51,40},6);
	for (int S : {-1,1})
		for (int X=0; X<=27; X+=9)
			Rig.At(FVector(X,S*25,56),FRotator(20,0,0)).Paint(Dark).Box({0,0,0},{5,3,21},1);
	Rig.At().Paint(Dark).Cyl({36,0,56},20,20,10,12,false,Forward);
	Rig.Paint(Steel,.8f).Cyl({46,0,56},12,12,16,12,true,Forward);
	Digger = Make(this,Cave,Rig);
	Bit.Paint(Dark*3,.65f).Cyl({0,0,0},18,1,55,12,false,Forward);
	// Two tapered helical rows of carbide teeth.
	for (int Row : {0,180})
		for (int I=0; I<24; ++I)
		{
			const double Radius = 18.-I*.67;
			Bit.At(FVector(I*2,0,0),FRotator(0,0,Row+I*32))
				.Paint(I%6 == 0 ? Yellow : Steel,.65f)
				.Box(FVector(0,0,Radius),FVector(4,Radius*.62+2,Radius*.52+2),1);
		}
	Auger = Make(this,Digger,Bit,{54,0,56});

	FKit Truck, Load;
	Chassis(Truck,Teal,1);
	Truck.Paint(Dark).Box({-12,0,39},{57,59,5});
	for (int S : {-1,1})
	{
		Truck.Paint(Teal,.25f).Box(FVector(-12,29*S,53),{59,5,30});
		Truck.Paint(Teal,.25f).Box(FVector(-12+27*S,0,53),{5,55,30});
		Truck.Paint(Steel,.6f).Box(FVector(-12,29*S,68),{61,7,4},1);
		for (int X : {-30,-12,6})
			Truck.Paint(Cream).Box(FVector(X,32*S,53),{4,3,26},1);
	}
	Hauler = Make(this,Cave,Truck,CartPos);
	for (int X : {-12,10})
		for (int Y : {-11,11})
			Load.Paint(Wood,0,.32f).Rock(FVector(X,Y,0),{13,14,14},133+X+Y*2);
	Load.Paint(Rust,0,.45f).Rock({0,0,12},{15,15,12},541);
	Load.Paint(Yellow,0,1).Cyl({0,0,23},4,0,7,5);
	Cargo = Make(this,Hauler,Load,{-12,0,50});
}

void AKopState::AnimateBots(float Dt)
{
	if (!Digger || !Hauler) return;
	const float Time = GetWorld()->GetTimeSeconds();
	if (bAugerRunning)
	{
		const float Stroke = 54.f + 5.f*FMath::Sin(Time*13.f);
		Auger->SetRelativeLocation(FVector(Stroke,0,56));
		Auger->AddRelativeRotation(FRotator(0,0,Dt*(380+55*Run.Drill)));
	}

	if (Run.Cart <= 0) return;
	const FVector Here = Hauler->GetRelativeLocation();
	const FVector Delta = CartPos - Here;
	const double Blend = FMath::Min(1.f,Dt*14.f);
	Hauler->SetRelativeLocation(Here + Delta*Blend);
	if (Delta.Size2D() > 2)
	{
		const double Heading = Hauler->GetRelativeRotation().Yaw;
		const double Target = FMath::Atan2(Delta.Y,Delta.X)*180./PI;
		double Turn = Target-Heading;
		if (Turn > 180) Turn -= 360;
		if (Turn < -180) Turn += 360;
		Hauler->SetRelativeRotation(FRotator(1.5f*FMath::Sin(Time*18.f),Heading+Turn*Blend,0));
	}
	else Hauler->SetRelativeRotation(FRotator(0,Hauler->GetRelativeRotation().Yaw,0));
}

void AKopState::Refresh()
{
	if (!Face) return;
	if (Digger && Hauler)
	{
		const bool bDrill = Run.Drill > 0 && !Run.Outside();
		Digger->SetVisibility(bDrill);
		Auger->SetVisibility(bDrill);
		Digger->SetRelativeLocation(FVector(Mountain::Face(Run.Dug)-100,-155,0));
		bAugerRunning = bDrill && !Run.bDrillPaused && Run.Dirt.Num() < Mountain::MaxLoose - 4
			&& Run.Bag(-1) < Mountain::GroundLimit - 4;
		if (!bAugerRunning) Auger->SetRelativeLocation(FVector(46,0,56));

		Hauler->SetVisibility(Run.Cart > 0);
		if (!Run.Cart) Hauler->SetRelativeLocation(FVector(-190,100,0));
		const int Count = Run.Cart > 0 ? Run.Bag(Mountain::HaulerId) : 0;
		Cargo->SetVisibility(Count > 0);
		if (Count > 0)
		{
			const float Fill = float(Count)/Run.CartCapacity();
			Cargo->SetRelativeLocation(FVector(-12,0,49+22*Fill));
		}
	}
	if (RenderedDug != Run.Dug)
	{
		RenderedDug = Run.Dug;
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
